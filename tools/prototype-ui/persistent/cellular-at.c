/* Minimal AT transaction helper for the RAM-only Telit bring-up.
 * It deliberately performs one command per invocation and never echoes the
 * command, so a SIM PIN supplied on stdin cannot leak into the serial log or
 * process list.  Telit's Linux guide requires DTR asserted for AT replies.
 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define COMMAND_MAX 512
#define RESPONSE_MAX 8192

static long long milliseconds(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) return -1;
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* Integrated successor: only complete terminal lines conclude a command.
 * Late identical OK responses remain indistinguishable in the AT protocol. */
static int terminal_result(const char *response)
{
    const char *line=response;
    while(*line) {
        const char *end=strstr(line,"\r\n");
        if(!end) return 0;
        size_t n=(size_t)(end-line);
        if(n==2 && !memcmp(line,"OK",2)) return 1;
        if(n==7 && !memcmp(line,"CONNECT",7)) return 1;
        if(n>8 && !memcmp(line,"CONNECT ",8)) {
            size_t i=8;
            while(i<n && line[i]>='0' && line[i]<='9') ++i;
            if(i==n) return 1;
        }
        if((n==5 && !memcmp(line,"ERROR",5)) ||
           (n>=11 && !memcmp(line,"+CME ERROR:",11)) ||
           (n>=11 && !memcmp(line,"+CMS ERROR:",11))) return -1;
        line=end+2;
    }
    return 0;
}

static int read_stdin_command(char *command, size_t size)
{
    if (!fgets(command, (int)size, stdin)) return -1;
    command[strcspn(command, "\r\n")] = '\0';
    return command[0] ? 0 : -1;
}

static int write_command(int fd, const char *data, size_t length, long long deadline)
{
    size_t written = 0;
    while (written < length) {
        ssize_t count = write(fd, data + written, length - written);
        if (count > 0) { written += (size_t)count; continue; }
        if (count < 0 && errno == EINTR) continue;
        if (count < 0 && errno == EAGAIN) {
            int remaining = (int)(deadline - milliseconds());
            if (remaining <= 0) { errno = ETIMEDOUT; return -1; }
            struct pollfd pfd = {.fd = fd, .events = POLLOUT};
            if (poll(&pfd, 1, remaining) > 0) continue;
        }
        return -1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 3 || argc > 4) {
        fprintf(stderr, "usage: cellular-at DEVICE COMMAND|- [TIMEOUT_SECONDS]\n");
        return 2;
    }
    int timeout = argc == 4 ? atoi(argv[3]) : 5;
    if (timeout < 1 || timeout > 120) {
        fprintf(stderr, "timeout must be between 1 and 120 seconds\n");
        return 2;
    }

    char command[COMMAND_MAX];
    if (!strcmp(argv[2], "-")) {
        if (read_stdin_command(command, sizeof(command))) {
            fprintf(stderr, "missing command on stdin\n");
            return 2;
        }
    } else {
        if (strlen(argv[2]) >= sizeof(command)) {
            fprintf(stderr, "command too long\n");
            return 2;
        }
        strcpy(command, argv[2]);
    }
    for (size_t i = 0; command[i]; i++) {
        if ((unsigned char)command[i] < 0x20 || (unsigned char)command[i] > 0x7e) {
            fprintf(stderr, "command contains non-printable characters\n");
            return 2;
        }
    }

    int fd = open(argv[1], O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) { perror(argv[1]); return 1; }
    struct termios tty;
    if (tcgetattr(fd, &tty)) { perror("tcgetattr"); close(fd); return 1; }
    cfmakeraw(&tty);
    cfsetispeed(&tty, B115200);
    cfsetospeed(&tty, B115200);
    tty.c_cflag |= CLOCAL | CREAD;
    if (tcsetattr(fd, TCSANOW, &tty)) { perror("tcsetattr"); close(fd); return 1; }
    int dtr = TIOCM_DTR;
    if (ioctl(fd, TIOCMBIS, &dtr) && errno != ENOTTY) {
        perror("assert DTR"); close(fd); return 1;
    }
    tcflush(fd, TCIOFLUSH);

    char outgoing[COMMAND_MAX + 2];
    int outgoing_len = snprintf(outgoing, sizeof(outgoing), "%s\r", command);
    long long deadline = milliseconds() + (long long)timeout * 1000;
    if (outgoing_len < 1 ||
        write_command(fd, outgoing, (size_t)outgoing_len, deadline)) {
        perror("write AT command"); close(fd); return 1;
    }

    char response[RESPONSE_MAX] = {0};
    size_t used = 0;
    int result = 0;
    while (milliseconds() < deadline && used + 1 < sizeof(response)) {
        int remaining = (int)(deadline - milliseconds());
        struct pollfd pfd = {.fd = fd, .events = POLLIN | POLLHUP | POLLERR};
        int polled = poll(&pfd, 1, remaining);
        if (polled < 0 && errno == EINTR) continue;
        if (polled < 0) { perror("poll"); result = 1; break; }
        if (!polled) break;
        ssize_t count = read(fd, response + used, sizeof(response) - used - 1);
        if (count > 0) {
            used += (size_t)count;
            response[used] = '\0';
            int terminal = terminal_result(response);
            if (terminal) { result = terminal > 0 ? 0 : 4; break; }
            continue;
        }
        if (!count || (count < 0 && errno == EIO)) break;
        if (count < 0 && (errno == EAGAIN || errno == EINTR)) continue;
        if (count < 0) { perror("read AT response"); result = 1; break; }
    }
    if (used) {
        if (write(STDOUT_FILENO, response, used) < 0) result = 1;
    }
    if (!result && !terminal_result(response)) {
        fprintf(stderr, "AT response timed out or device disconnected\n");
        result = 3;
    }
    close(fd);
    return result;
}
