#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static volatile sig_atomic_t stop;

static void request_stop(int signal_number)
{
	(void)signal_number;
	stop = 1;
}

int main(int argc, char **argv)
{
	struct gpio_v2_line_request request = { 0 };
	struct gpio_v2_line_values low = { .mask = 1, .bits = 0 };
	char *end;
	long offset;
	long timeout;
	int chip;

	if (argc != 4) {
		fprintf(stderr, "usage: %s /dev/gpiochipN offset timeout-seconds\n",
			argv[0]);
		return 2;
	}
	offset = strtol(argv[2], &end, 0);
	if (*end || offset < 0 || offset >= GPIOHANDLES_MAX) {
		fprintf(stderr, "invalid GPIO offset: %s\n", argv[2]);
		return 2;
	}
	timeout = strtol(argv[3], &end, 0);
	if (*end || timeout < 1 || timeout > 300) {
		fprintf(stderr, "timeout must be between 1 and 300 seconds\n");
		return 2;
	}

	chip = open(argv[1], O_RDONLY | O_CLOEXEC);
	if (chip < 0) {
		fprintf(stderr, "open %s: %s\n", argv[1], strerror(errno));
		return 1;
	}
	request.num_lines = 1;
	request.offsets[0] = (unsigned int)offset;
	request.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;
	request.config.num_attrs = 1;
	request.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
	request.config.attrs[0].attr.values = 1;
	request.config.attrs[0].mask = 1;
	strncpy(request.consumer, "camera-rail-diagnostic",
		sizeof(request.consumer) - 1);
	if (ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &request) < 0) {
		fprintf(stderr, "request %s offset %ld: %s\n", argv[1], offset,
			strerror(errno));
		close(chip);
		return 1;
	}
	close(chip);

	signal(SIGINT, request_stop);
	signal(SIGTERM, request_stop);
	signal(SIGALRM, request_stop);
	alarm((unsigned int)timeout);
	printf("GPIO_HOLD_READY chip=%s offset=%ld timeout=%ld\n", argv[1],
		offset, timeout);
	fflush(stdout);
	while (!stop)
		pause();

	if (ioctl(request.fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &low) < 0) {
		fprintf(stderr, "drive-low failed: %s\n", strerror(errno));
		close(request.fd);
		return 1;
	}
	close(request.fd);
	puts("GPIO_HOLD_LOW");
	return 0;
}
