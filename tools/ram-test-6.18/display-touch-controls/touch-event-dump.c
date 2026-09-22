// SPDX-License-Identifier: GPL-2.0-only
/* Raw multitouch event recorder for non-persistent Radio4G RAM tests. */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/input.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define MAX_SLOTS 32

static long long monotonic_ms(void)
{
	struct timespec ts;

	if (clock_gettime(CLOCK_MONOTONIC, &ts) < 0)
		return -1;
	return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void print_abs(int fd, unsigned int code, const char *name)
{
	struct input_absinfo abs;

	if (ioctl(fd, EVIOCGABS(code), &abs) == 0)
		printf("ABS %s min=%d max=%d fuzz=%d flat=%d resolution=%d\n",
		       name, abs.minimum, abs.maximum, abs.fuzz, abs.flat,
		       abs.resolution);
}

int main(int argc, char **argv)
{
	const char *path = argc > 1 ? argv[1] : "/dev/input/event0";
	const int seconds = argc > 2 ? atoi(argv[2]) : 30;
	bool active[MAX_SLOTS] = { false };
	char name[256] = "unknown";
	int current_slot = 0, max_active = 0, reports = 0;
	int min_x = INT_MAX, max_x = INT_MIN, min_y = INT_MAX, max_y = INT_MIN;
	long long deadline;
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
	print_abs(fd, ABS_X, "X");
	print_abs(fd, ABS_Y, "Y");
	print_abs(fd, ABS_MT_SLOT, "MT_SLOT");
	print_abs(fd, ABS_MT_POSITION_X, "MT_POSITION_X");
	print_abs(fd, ABS_MT_POSITION_Y, "MT_POSITION_Y");
	print_abs(fd, ABS_MT_TRACKING_ID, "MT_TRACKING_ID");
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
			if (event->type == EV_ABS && event->code == ABS_MT_SLOT &&
			    event->value >= 0 && event->value < MAX_SLOTS)
				current_slot = event->value;
			else if (event->type == EV_ABS &&
				 event->code == ABS_MT_POSITION_X) {
				if (event->value < min_x)
					min_x = event->value;
				if (event->value > max_x)
					max_x = event->value;
			} else if (event->type == EV_ABS &&
				   event->code == ABS_MT_POSITION_Y) {
				if (event->value < min_y)
					min_y = event->value;
				if (event->value > max_y)
					max_y = event->value;
			}
			else if (event->type == EV_ABS &&
				 event->code == ABS_MT_TRACKING_ID) {
				active[current_slot] = event->value >= 0;
			} else if (event->type == EV_SYN && event->code == SYN_REPORT) {
				int count = 0;

				for (int slot = 0; slot < MAX_SLOTS; ++slot)
					count += active[slot] ? 1 : 0;
				if (count > max_active)
					max_active = count;
				++reports;
				printf("REPORT active=%d max_active=%d\n", count, max_active);
			}
		}
		fflush(stdout);
	}
	printf("SUMMARY reports=%d max_active=%d five_point=%s ", reports,
	       max_active, max_active >= 5 ? "PASS" : "NOT_OBSERVED");
	if (min_x == INT_MAX)
		printf("bounds=NOT_OBSERVED\n");
	else
		printf("x_observed=%d..%d y_observed=%d..%d\n",
		       min_x, max_x, min_y, max_y);
	close(fd);
	return max_active >= 5 ? 0 : 3;
}
