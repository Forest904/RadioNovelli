// SPDX-License-Identifier: GPL-2.0-only
/* Generic raw input recorder for encoder and button validation. */
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

static long long monotonic_ms(void)
{
	struct timespec ts;

	if (clock_gettime(CLOCK_MONOTONIC, &ts) < 0)
		return -1;
	return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

int main(int argc, char **argv)
{
	const char *path = argc > 1 ? argv[1] : "/dev/input/event0";
	const int seconds = argc > 2 ? atoi(argv[2]) : 30;
	unsigned int key_press[KEY_MAX + 1] = { 0 };
	unsigned int key_release[KEY_MAX + 1] = { 0 };
	long long rel_positive[REL_MAX + 1] = { 0 };
	long long rel_negative[REL_MAX + 1] = { 0 };
	char name[256] = "unknown";
	long long deadline;
	unsigned int events_seen = 0;
	int fd;

	if (seconds < 1 || seconds > 600) {
		fprintf(stderr, "duration must be 1..600 seconds\n");
		return 2;
	}
	fd = open(path, O_RDONLY | O_NONBLOCK);
	if (fd < 0) {
		fprintf(stderr, "open %s: %s\n", path, strerror(errno));
		return 1;
	}
	(void)ioctl(fd, EVIOCGNAME(sizeof(name)), name);
	printf("DEVICE path=%s name=%s duration=%d\n", path, name, seconds);
	fflush(stdout);
	deadline = monotonic_ms() + (long long)seconds * 1000;
	while (monotonic_ms() < deadline) {
		struct pollfd pollfd = { .fd = fd, .events = POLLIN };
		struct input_event events[32];
		int timeout = (int)(deadline - monotonic_ms());
		ssize_t bytes;

		if (timeout > 250)
			timeout = 250;
		if (poll(&pollfd, 1, timeout) <= 0)
			continue;
		bytes = read(fd, events, sizeof(events));
		if (bytes < 0) {
			if (errno == EAGAIN || errno == EINTR)
				continue;
			fprintf(stderr, "read: %s\n", strerror(errno));
			close(fd);
			return 1;
		}
		for (size_t i = 0; i < (size_t)bytes / sizeof(events[0]); ++i) {
			const struct input_event *event = &events[i];

			printf("RAW %lld.%06ld type=%u code=%u value=%d\n",
			       (long long)event->input_event_sec,
			       (long)event->input_event_usec,
			       event->type, event->code, event->value);
			if (event->type == EV_KEY && event->code <= KEY_MAX) {
				if (event->value == 1)
					key_press[event->code]++;
				else if (event->value == 0)
					key_release[event->code]++;
			} else if (event->type == EV_REL && event->code <= REL_MAX) {
				if (event->value > 0)
					rel_positive[event->code] += event->value;
				else
					rel_negative[event->code] += event->value;
			}
			if (event->type != EV_SYN)
				events_seen++;
		}
		fflush(stdout);
	}
	printf("SUMMARY events=%u\n", events_seen);
	for (unsigned int code = 0; code <= KEY_MAX; ++code)
		if (key_press[code] || key_release[code])
			printf("KEY code=%u press=%u release=%u\n", code,
			       key_press[code], key_release[code]);
	for (unsigned int code = 0; code <= REL_MAX; ++code)
		if (rel_positive[code] || rel_negative[code])
			printf("REL code=%u positive=%lld negative=%lld net=%lld\n",
			       code, rel_positive[code], rel_negative[code],
			       rel_positive[code] + rel_negative[code]);
	close(fd);
	return 0;
}
