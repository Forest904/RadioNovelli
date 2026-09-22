/*
 * RAM-only T4B DAB diagnostic.  It deliberately clears only the tuner's
 * station database, then performs the same Band III 0..40 scan as Oceanus.
 * It never enables the external speaker amplifier or writes board storage.
 */
#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define UART "/dev/ttymxc4"
#define FIFO "/run/board.fifo"

struct reply {
    uint8_t type, msg, serial;
    size_t len;
    uint8_t data[512];
};

static int uart_fd = -1;
static uint8_t serial_no;

static int64_t now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void delay_ms(unsigned int ms)
{
    struct timespec t = {ms / 1000, (long)(ms % 1000) * 1000000};
    while (nanosleep(&t, &t) && errno == EINTR) {}
}

static int board_set(const char *name, unsigned int value)
{
    int fd = open(FIFO, O_WRONLY | O_CLOEXEC);
    char line[80];
    int n;
    if (fd < 0) { perror(FIFO); return -1; }
    n = snprintf(line, sizeof(line), "%s %u\n", name, value);
    if (write(fd, line, (size_t)n) != n) { perror("board fifo"); close(fd); return -1; }
    close(fd);
    return 0;
}

static void safe_hardware(void)
{
    board_set("amp_unmute", 0);
    board_set("amp_fault", 1);
    board_set("amp_power", 0);
    board_set("speaker_l", 0);
    board_set("speaker_r", 0);
}

static void tuner_off(void)
{
    board_set("dab_power", 0);
    board_set("dab_enable", 0);
    board_set("dab_reset_n", 1);
}

static int uart_open(void)
{
    struct termios t;
    uart_fd = open(UART, O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (uart_fd < 0) { perror(UART); return -1; }
    if (tcgetattr(uart_fd, &t)) { perror("tcgetattr"); return -1; }
    cfmakeraw(&t);
    cfsetispeed(&t, B115200);
    cfsetospeed(&t, B115200);
    t.c_cflag |= CLOCAL | CREAD;
    t.c_cflag &= ~(CRTSCTS | CSTOPB | PARENB);
    t.c_cflag = (t.c_cflag & ~CSIZE) | CS8;
    if (tcsetattr(uart_fd, TCSANOW, &t)) { perror("tcsetattr"); return -1; }
    tcflush(uart_fd, TCIOFLUSH);
    return 0;
}

static void print_frame(const char *prefix, const uint8_t *p, size_t n)
{
    size_t i;
    printf("%s", prefix);
    for (i = 0; i < n; i++) printf("%s%02X", i ? " " : "", p[i]);
    putchar('\n');
}

static int receive_serial(uint8_t wanted, struct reply *r, int timeout_ms)
{
    uint8_t buf[2048];
    size_t used = 0;
    int64_t deadline = now_ms() + timeout_ms;
    while (now_ms() < deadline) {
        struct pollfd pfd = {uart_fd, POLLIN, 0};
        int remain = (int)(deadline - now_ms());
        int pr = poll(&pfd, 1, remain > 0 ? remain : 0);
        if (pr < 0 && errno == EINTR) continue;
        if (pr < 0) { perror("poll"); return -1; }
        if (!pr) break;
        if (pfd.revents & POLLIN) {
            ssize_t n = read(uart_fd, buf + used, sizeof(buf) - used);
            if (n > 0) used += (size_t)n;
        }
        for (;;) {
            size_t start = 0, frame_len, payload;
            while (start < used && buf[start] != 0xfe) start++;
            if (start) { memmove(buf, buf + start, used - start); used -= start; }
            if (used < 7) break;
            payload = ((size_t)buf[4] << 8) | buf[5];
            if (payload > sizeof(r->data)) { memmove(buf, buf + 1, --used); continue; }
            frame_len = 7 + payload;
            if (used < frame_len) break;
            if (buf[frame_len - 1] != 0xfd) { memmove(buf, buf + 1, --used); continue; }
            print_frame("RX ", buf, frame_len);
            if (buf[3] == wanted) {
                r->type = buf[1]; r->msg = buf[2]; r->serial = buf[3]; r->len = payload;
                memcpy(r->data, buf + 6, payload);
                return 0;
            }
            memmove(buf, buf + frame_len, used - frame_len); used -= frame_len;
        }
        if (used == sizeof(buf)) used = 0;
    }
    fprintf(stderr, "TIMEOUT serial=%u\n", wanted);
    return -1;
}

static int command(uint8_t type, uint8_t msg, const uint8_t *data, size_t len,
                   struct reply *r, int timeout_ms)
{
    uint8_t frame[520], sn = serial_no++;
    size_t total = len + 7, sent = 0;
    if (len > 512) return -1;
    frame[0] = 0xfe; frame[1] = type; frame[2] = msg; frame[3] = sn;
    frame[4] = (uint8_t)(len >> 8); frame[5] = (uint8_t)len;
    if (len) memcpy(frame + 6, data, len);
    frame[6 + len] = 0xfd;
    print_frame("TX ", frame, total);
    while (sent < total) {
        ssize_t n = write(uart_fd, frame + sent, total - sent);
        if (n > 0) { sent += (size_t)n; continue; }
        if (n < 0 && (errno == EINTR || errno == EAGAIN)) { delay_ms(10); continue; }
        perror("write uart"); return -1;
    }
    if (receive_serial(sn, r, timeout_ms)) return -1;
    if (r->type == 0 && r->msg == 2 && r->len == 1 && r->data[0] >= 0xf8) {
        fprintf(stderr, "NAK serial=%u code=%s%u\n", sn, r->len ? "" : "missing-", r->len ? r->data[0] : 0);
        return -2;
    }
    return 0;
}

static int expect_ack(uint8_t type, uint8_t msg, const uint8_t *data, size_t len, const char *label)
{
    struct reply r;
    int rc = command(type, msg, data, len, &r, 4000);
    if (rc) return rc;
    if (r.type != 0 || r.msg != 1 || r.len != 0) {
        fprintf(stderr, "%s: expected generic ACK, got type=%u msg=%u len=%zu\n", label, r.type, r.msg, r.len);
        return -1;
    }
    printf("OK %s\n", label);
    return 0;
}

static int query(uint8_t msg, struct reply *r, const char *label)
{
    int rc = command(1, msg, NULL, 0, r, 3000);
    if (rc) return rc;
    if (r->type != 1 || r->msg != msg) {
        fprintf(stderr, "%s: unexpected response type=%u msg=%u\n", label, r->type, r->msg);
        return -1;
    }
    return 0;
}

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static int wait_ready(void)
{
    int i;
    for (i = 0; i < 40; i++) {
        struct reply r;
        int rc = command(0, 0, NULL, 0, &r, 1000);
        if (!rc && r.type == 0 && r.msg == 1 && r.len == 0) {
            printf("OK ready attempts=%d\n", i + 1);
            return 0;
        }
        delay_ms(100);
    }
    return -1;
}

static int scan_dab(uint32_t *total_out)
{
    const uint8_t range[2] = {0, 40};
    struct reply r;
    int searching_seen = 0, terminal_seen = 0, i;
    uint8_t last_status = 0xff, last_found = 0xff;
    if (expect_ack(1, 4, range, sizeof(range), "DAB AutoSearch 0..40")) return -1;
    for (i = 0; i < 900; i++) {
        uint8_t status;
        if (query(0x10, &r, "GetPlayStatus") || r.len < 1) return -1;
        status = r.data[0];
        if (status != last_status) { printf("SCAN status=%u elapsed_ms=%d\n", status, i * 100); last_status = status; }
        if (status == 1) {
            searching_seen = 1;
            if (!query(0x14, &r, "GetSearchProgram") && r.len >= 1 && r.data[0] != last_found) {
                last_found = r.data[0];
                printf("SCAN found=%u elapsed_ms=%d\n", last_found, i * 100);
            }
        } else if (searching_seen && (status == 0 || status == 3)) {
            terminal_seen = 1;
            break;
        }
        delay_ms(100);
    }
    if (!searching_seen || !terminal_seen) {
        fprintf(stderr, "SCAN incomplete searching_seen=%d terminal_seen=%d\n", searching_seen, terminal_seen);
        return -1;
    }
    if (query(0x13, &r, "GetTotalProgram") || r.len != 4) return -1;
    *total_out = be32(r.data);
    printf("RESULT fresh_dab_total=%u search_counter=%u\n", *total_out, last_found == 0xff ? 0 : last_found);
    return 0;
}

static int try_first_service(void)
{
    const uint8_t stereo = 1, volume = 2;
    const uint8_t play[5] = {0, 0, 0, 0, 0};
    struct reply r;
    int i;
    if (expect_ack(1, 0x20, &stereo, 1, "SetStereoMode 1")) return -1;
    if (expect_ack(1, 0x22, &volume, 1, "SetVolume 2")) return -1;
    if (expect_ack(1, 0, play, sizeof(play), "Play DAB index 0")) return -1;
    for (i = 0; i < 100; i++) {
        if (query(0x10, &r, "GetPlayStatus") || r.len < 1) return -1;
        printf("PLAY status=%u elapsed_ms=%d\n", r.data[0], i * 100);
        if (r.data[0] == 0) {
            if (!query(0x15, &r, "GetSignalStrength") && r.len >= 1)
                printf("RESULT signal_strength=%u\n", r.data[0]);
            printf("RESULT dab_playing=1\n");
            return 0;
        }
        delay_ms(100);
    }
    printf("RESULT dab_playing=0\n");
    return -1;
}

int main(void)
{
    const uint8_t clear_db_reboot = 1;
    struct reply r;
    uint32_t total = 0;
    int rc = 1;
    setvbuf(stdout, NULL, _IOLBF, 0);
    puts("T4B_DAB_PROBE version=1 destructive=tuner-station-db-only");
    safe_hardware();
    board_set("dab_enable", 0);
    board_set("dab_power", 0);
    board_set("dab_reset_n", 0);
    delay_ms(100);
    board_set("dab_reset_n", 1);
    delay_ms(100);
    board_set("dab_power", 1);
    delay_ms(5000);
    if (uart_open()) goto out;

    if (expect_ack(0, 1, &clear_db_reboot, 1, "ClearDBandReboot")) goto out;
    delay_ms(1000);
    if (wait_ready()) { fputs("module did not become ready\n", stderr); goto out; }
    if (!command(0, 2, NULL, 0, &r, 3000) && r.type == 0 && r.msg == 2 && r.len == 4)
        printf("MCU version=%u.%u.%u.%u\n", r.data[0], r.data[1], r.data[2], r.data[3]);
    if (scan_dab(&total)) goto out;
    if (!total) { puts("RESULT no_live_dab_services=1"); rc = 10; goto out; }
    rc = try_first_service() ? 11 : 0;

out:
    if (uart_fd >= 0) {
        (void)expect_ack(1, 2, NULL, 0, "Stop");
        close(uart_fd);
    }
    tuner_off();
    safe_hardware();
    printf("CLEANUP safe=1 exit=%d\n", rc);
    return rc;
}
