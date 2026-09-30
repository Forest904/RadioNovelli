/* Non-destructive RAM-only T4B FM regression probe for Module 5 cleanup. */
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
	if (write(fd, line, (size_t)n) != n) {
		perror("board fifo");
		close(fd);
		return -1;
	}
	close(fd);
	return 0;
}

static void tuner_off(void)
{
	(void)board_set("dab_power", 0);
	(void)board_set("dab_enable", 0);
	(void)board_set("dab_reset_n", 1);
}

static int uart_open_port(void)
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
			memmove(buf, buf + frame_len, used - frame_len);
			used -= frame_len;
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
		perror("write uart");
		return -1;
	}
	if (receive_serial(sn, r, timeout_ms)) return -1;
	if (r->type == 0 && r->msg == 2 && r->len == 1 && r->data[0] >= 0xf8) {
		fprintf(stderr, "NAK serial=%u code=%u\n", sn, r->data[0]);
		return -1;
	}
	return 0;
}

static int expect_ack(uint8_t type, uint8_t msg, const uint8_t *data,
		size_t len, const char *label)
{
	struct reply r;
	if (command(type, msg, data, len, &r, 4000)) return -1;
	if (r.type != 0 || r.msg != 1 || r.len != 0) {
		fprintf(stderr, "%s: expected ACK, got type=%u msg=%u len=%zu\n",
			label, r.type, r.msg, r.len);
		return -1;
	}
	printf("OK %s\n", label);
	return 0;
}

static int query(uint8_t msg, struct reply *r, const char *label)
{
	if (command(1, msg, NULL, 0, r, 3000)) return -1;
	if (r->type != 1 || r->msg != msg) {
		fprintf(stderr, "%s: unexpected type=%u msg=%u\n", label, r->type, r->msg);
		return -1;
	}
	return 0;
}

static int wait_ready(void)
{
	int i;
	for (i = 0; i < 40; i++) {
		struct reply r;
		if (!command(0, 0, NULL, 0, &r, 1000) &&
			r.type == 0 && r.msg == 1 && r.len == 0) {
			printf("OK System_GetSysRdy attempts=%d\n", i + 1);
			return 0;
		}
		delay_ms(100);
	}
	return -1;
}

int main(int argc, char **argv)
{
	unsigned long frequency = 99600, seconds = 15;
	const uint8_t reset_mode = 0, volume = 2;
	const uint8_t forward = 1;
	int search = argc == 4 && !strcmp(argv[3], "search");
	uint8_t play[5];
	struct reply r;
	int rc = 1, i;
	char *end;
	if (argc > 1) {
		frequency = strtoul(argv[1], &end, 10);
		if (*end || frequency < 87600 || frequency > 107900) return 2;
	}
	if (argc > 2) {
		seconds = strtoul(argv[2], &end, 10);
		if (*end || seconds < 8 || seconds > 200) return 2;
	}
	if (argc > 4 || (argc == 4 && !search)) return 2;
	setvbuf(stdout, NULL, _IOLBF, 0);
	puts("T4B_FM_SMOKE version=1 destructive=0");
	(void)board_set("dab_enable", 0);
	(void)board_set("dab_power", 0);
	(void)board_set("dab_reset_n", 0);
	delay_ms(100);
	(void)board_set("dab_reset_n", 1);
	delay_ms(100);
	(void)board_set("dab_power", 1);
	delay_ms(5000);
	if (uart_open_port()) goto out;
	if (expect_ack(0, 1, &reset_mode, 1, "System_Reset")) goto out;
	delay_ms(1000);
	if (wait_ready()) goto out;
	if (command(0, 2, NULL, 0, &r, 3000) || r.type != 0 || r.msg != 2 || r.len != 4)
		goto out;
	printf("MCU_VERSION=%u.%u.%u.%u\n", r.data[0], r.data[1], r.data[2], r.data[3]);
	if (expect_ack(1, 0x22, &volume, 1, "SetVolume 2")) goto out;
	play[0] = 1;
	play[1] = (uint8_t)(frequency >> 24);
	play[2] = (uint8_t)(frequency >> 16);
	play[3] = (uint8_t)(frequency >> 8);
	play[4] = (uint8_t)frequency;
	if (expect_ack(1, 0, play, sizeof(play), "Play FM")) goto out;
	for (i = 0; i < 50; i++) {
		if (query(0x10, &r, "GetPlayStatus") || r.len < 1) goto out;
		printf("PLAY_STATUS=%u elapsed_ms=%d\n", r.data[0], i * 100);
		if (r.data[0] == 0) break;
		delay_ms(100);
	}
	if (i == 50) goto out;
	if (search) {
		if (expect_ack(1, 3, &forward, 1, "Search Forward")) goto out;
		for (i = 0; i < 400; i++) {
			if (query(0x10, &r, "GetPlayStatus") || r.len < 1) goto out;
			printf("SEARCH_STATUS=%u elapsed_ms=%d\n", r.data[0], i * 100);
			if (r.data[0] == 0) break;
			delay_ms(100);
		}
		if (i == 400) goto out;
	}
	if (query(0x11, &r, "GetPlayMode") || r.len != 1 || r.data[0] != 1)
		goto out;
	if (query(0x12, &r, "GetPlayIndex") || r.len != 4) goto out;
	unsigned long actual_frequency = ((unsigned long)r.data[0] << 24) |
		((unsigned long)r.data[1] << 16) | ((unsigned long)r.data[2] << 8) | r.data[3];
	printf("FM_INDEX_KHZ=%lu\n", actual_frequency);
	if (!search && actual_frequency != frequency) goto out;
	if (query(0x15, &r, "GetSignalStrength") || r.len < 1) goto out;
	printf("SIGNAL_STRENGTH=%u\n", r.data[0]);
	if (query(0x16, &r, "GetStereo") || r.len < 1) goto out;
	printf("STEREO=%u\n", r.data[0]);
	printf("FM_READY frequency_khz=%lu hold_seconds=%lu search=%d\n",
		actual_frequency, seconds, search);
	sleep((unsigned int)seconds);
	if (query(0x10, &r, "GetPlayStatus") || r.len < 1 || r.data[0] != 0)
		goto out;
	puts("FM_HOLD_PASS=1");
	rc = 0;

out:
	if (uart_fd >= 0) {
		(void)expect_ack(1, 2, NULL, 0, "Stop");
		close(uart_fd);
	}
	tuner_off();
	printf("FM_CLEANUP safe=1 exit=%d\n", rc);
	return rc;
}
