/* Supervised speaker volume from the right rotary encoder only. */
#define _POSIX_C_SOURCE 200809L
#include <tinyalsa/mixer.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t stopping;
static void stop(int signo) { (void)signo; stopping = 1; }

static int right_encoder(char *path, size_t size)
{
    for (int i = 0; i < 16; i++) {
        char namepath[128], name[80];
        snprintf(namepath, sizeof(namepath),
                 "/sys/class/input/event%d/device/name", i);
        FILE *f = fopen(namepath, "r");
        if (!f) continue;
        int found = fgets(name, sizeof(name), f) &&
                    !strcmp(name, "rotary-right\n");
        fclose(f);
        if (found) {
            snprintf(path, size, "/dev/input/event%d", i);
            return 0;
        }
    }
    return -1;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: speaker-knob INITIAL MAX SECONDS\n");
        return 2;
    }
    char *end;
    long initial = strtol(argv[1], &end, 10);
    if (*end || initial < 0 || initial > 31) return 2;
    long maximum = strtol(argv[2], &end, 10);
    if (*end || maximum < initial || maximum > 31) return 2;
    long seconds = strtol(argv[3], &end, 10);
    if (*end || seconds < 1 || seconds > 240) return 2;
    char path[64];
    if (right_encoder(path, sizeof(path))) {
        fputs("rotary-right input missing\n", stderr);
        return 1;
    }
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) { perror(path); return 1; }
    struct mixer *mixer = mixer_open(0);
    if (!mixer) { fputs("mixer_open failed\n", stderr); close(fd); return 1; }
    struct mixer_ctl *ctl = mixer_get_ctl_by_name(mixer, "Speaker Volume");
    if (!ctl || mixer_ctl_get_num_values(ctl) != 2) {
        fputs("stereo Speaker Volume missing\n", stderr);
        mixer_close(mixer); close(fd); return 1;
    }
    int value = (int)initial;
    if (mixer_ctl_set_value(ctl, 0, value) ||
        mixer_ctl_set_value(ctl, 1, value)) {
        fputs("initial mixer write failed\n", stderr);
        mixer_close(mixer); close(fd); return 1;
    }
    signal(SIGINT, stop); signal(SIGTERM, stop); signal(SIGHUP, stop);
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("KNOB_READY device=%s initial=%d max=%ld step=1\n",
           path, value, maximum);
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    time_t deadline = t.tv_sec + seconds;
    int rc = 0;
    while (!stopping) {
        clock_gettime(CLOCK_MONOTONIC, &t);
        if (t.tv_sec >= deadline) break;
        struct pollfd p = {fd, POLLIN, 0};
        int n = poll(&p, 1, 500);
        if (n < 0) { if (errno == EINTR) continue; perror("poll"); rc = 1; break; }
        if (!n) continue;
        if (p.revents & (POLLERR | POLLHUP | POLLNVAL)) { rc = 1; break; }
        struct input_event event;
        ssize_t got = read(fd, &event, sizeof(event));
        if (got < 0 && (errno == EAGAIN || errno == EINTR)) continue;
        if (got != sizeof(event)) { perror("input read"); rc = 1; break; }
        if (event.type != EV_REL || event.code != REL_DIAL || !event.value)
            continue;
        long next = value + event.value;
        if (next < 0) next = 0;
        if (next > maximum) next = maximum;
        if (next == value) continue;
        if (mixer_ctl_set_value(ctl, 0, (int)next) ||
            mixer_ctl_set_value(ctl, 1, (int)next)) {
            fputs("mixer write failed\n", stderr); rc = 1; break;
        }
        value = (int)next;
        printf("KNOB_VOLUME raw=%d/31 delta=%d\n", value, event.value);
    }
    printf("KNOB_END raw=%d/31 rc=%d\n", value, rc);
    mixer_close(mixer); close(fd);
    return rc;
}
