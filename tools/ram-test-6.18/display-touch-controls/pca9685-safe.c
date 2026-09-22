// SPDX-License-Identifier: GPL-2.0-only
/* Read-only PCA9685 identification and guarded single-channel low-duty pulse. */
#include <errno.h>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static volatile sig_atomic_t interrupted;

static void stop_handler(int signal_number)
{
	(void)signal_number;
	interrupted = 1;
}

static int read_regs(int fd, uint8_t address, uint8_t reg, uint8_t *data,
		     size_t length)
{
	struct i2c_msg messages[2] = {
		{ .addr = address, .flags = 0, .len = 1, .buf = &reg },
		{ .addr = address, .flags = I2C_M_RD, .len = (uint16_t)length,
		  .buf = data },
	};
	struct i2c_rdwr_ioctl_data transfer = {
		.msgs = messages,
		.nmsgs = 2,
	};

	return ioctl(fd, I2C_RDWR, &transfer) == 2 ? 0 : -1;
}

static int write_reg(int fd, uint8_t address, uint8_t reg, uint8_t value)
{
	uint8_t data[2] = { reg, value };
	struct i2c_msg message = {
		.addr = address,
		.flags = 0,
		.len = sizeof(data),
		.buf = data,
	};
	struct i2c_rdwr_ioctl_data transfer = {
		.msgs = &message,
		.nmsgs = 1,
	};

	return ioctl(fd, I2C_RDWR, &transfer) == 1 ? 0 : -1;
}

static int read_reg(int fd, uint8_t address, uint8_t reg, uint8_t *value)
{
	return read_regs(fd, address, reg, value, 1);
}

static bool fingerprint(const uint8_t regs[6])
{
	return (regs[2] & 0xfe) == 0xe2 && (regs[3] & 0xfe) == 0xe4 &&
	       (regs[4] & 0xfe) == 0xe8 && (regs[5] & 0xfe) == 0xe0;
}

static int probe_one(int fd, uint8_t address, uint8_t regs[6])
{
	for (uint8_t reg = 0; reg < 6; ++reg) {
		if (read_reg(fd, address, reg, &regs[reg]) < 0) {
			printf("PROBE address=0x%02x response=no reg=0x%02x errno=%d\n",
			       address, reg, errno);
			return -1;
		}
	}
	printf("PROBE address=0x%02x response=yes mode1=0x%02x mode2=0x%02x "
	       "sub1=0x%02x sub2=0x%02x sub3=0x%02x allcall=0x%02x "
	       "pca_fingerprint=%s\n", address, regs[0], regs[1], regs[2],
	       regs[3], regs[4], regs[5], fingerprint(regs) ? "yes" : "no");
	return 0;
}

static int set_oe(const char *fifo, unsigned int physical_value)
{
	char command[32];
	int fd = open(fifo, O_WRONLY | O_NONBLOCK);
	int length;

	if (fd < 0)
		return -1;
	length = snprintf(command, sizeof(command), "pca_oe %u\n",
			  physical_value);
	if (write(fd, command, (size_t)length) != (ssize_t)length) {
		close(fd);
		return -1;
	}
	close(fd);
	usleep(100000);
	return 0;
}

static int pulse(int fd, unsigned int channel, unsigned int duty,
		 unsigned int seconds, const char *fifo)
{
	const uint8_t address = 0x60;
	const uint8_t base = (uint8_t)(0x06 + 4 * channel);
	uint8_t identification[6], saved[4];
	int result = 1;

	if (set_oe(fifo, 1) < 0) {
		fprintf(stderr, "cannot force PCA9685 OE inactive through %s: %s\n",
			fifo, strerror(errno));
		return 1;
	}
	if (probe_one(fd, address, identification) < 0 ||
	    !fingerprint(identification)) {
		fprintf(stderr, "0x60 is not positively identified as PCA9685\n");
		return 1;
	}
	if (identification[0] & 0x10) {
		fprintf(stderr, "PCA9685 is asleep; refusing an implicit mode change\n");
		return 1;
	}
	for (unsigned int i = 0; i < sizeof(saved); ++i) {
		if (read_reg(fd, address, base + i, &saved[i]) < 0) {
			fprintf(stderr, "cannot save channel %u register %u: %s\n",
				channel, i, strerror(errno));
			return 1;
		}
	}
	if (write_reg(fd, address, base + 0, 0) < 0 ||
	    write_reg(fd, address, base + 1, 0) < 0 ||
	    write_reg(fd, address, base + 2, duty & 0xff) < 0 ||
	    write_reg(fd, address, base + 3, (duty >> 8) & 0x0f) < 0) {
		fprintf(stderr, "cannot program guarded pulse: %s\n", strerror(errno));
		goto restore;
	}
	if (set_oe(fifo, 0) < 0) {
		fprintf(stderr, "cannot enable PCA9685 outputs: %s\n", strerror(errno));
		goto restore;
	}
	printf("PULSE address=0x60 channel=%u duty=%u/4096 seconds=%u\n",
	       channel, duty, seconds);
	fflush(stdout);
	while (seconds-- && !interrupted)
		sleep(1);
	result = 0;

restore:
	if (set_oe(fifo, 1) < 0) {
		fprintf(stderr, "CRITICAL: failed to disable PCA9685 OE\n");
		result = 1;
	}
	for (unsigned int i = 0; i < sizeof(saved); ++i)
		if (write_reg(fd, address, base + i, saved[i]) < 0)
			result = 1;
	printf("CLEANUP pca_oe=inactive channel_restored=%s\n",
	       result ? "uncertain" : "yes");
	return result;
}

int main(int argc, char **argv)
{
	const char *device = argc > 2 ? argv[2] : "/dev/i2c-2";
	uint8_t individual[6], allcall[6];
	int fd;

	if (argc < 2) {
		fprintf(stderr, "usage: %s probe [i2c-dev] | pulse [i2c-dev] "
			"channel duty seconds [fifo]\n", argv[0]);
		return 2;
	}
	fd = open(device, O_RDWR);
	if (fd < 0) {
		fprintf(stderr, "open %s: %s\n", device, strerror(errno));
		return 1;
	}
	if (!strcmp(argv[1], "probe")) {
		const int individual_result = probe_one(fd, 0x60, individual);
		const int allcall_result = probe_one(fd, 0x70, allcall);
		const bool identified = individual_result == 0 &&
			fingerprint(individual);

		printf("NOTE address=0x70 is the PCA9685 power-up ALLCALL alias and "
		       "must not be used as an individual slave address\n");
		printf("SUMMARY individual_0x60=%s allcall_0x70=%s\n",
		       identified ? "IDENTIFIED" : "NOT_IDENTIFIED",
		       allcall_result == 0 ? "RESPONDS" : "NO_RESPONSE");
		close(fd);
		return identified ? 0 : 3;
	}
	if (!strcmp(argv[1], "pulse") && argc >= 6) {
		const unsigned int channel = (unsigned int)strtoul(argv[3], NULL, 0);
		const unsigned int duty = (unsigned int)strtoul(argv[4], NULL, 0);
		const unsigned int seconds = (unsigned int)strtoul(argv[5], NULL, 0);
		const char *fifo = argc > 6 ? argv[6] : "/run/board.fifo";
		int result;

		if (channel > 15 || duty < 1 || duty > 256 || seconds < 1 ||
		    seconds > 10) {
			fprintf(stderr, "pulse limits: channel 0..15, duty 1..256, "
				"seconds 1..10\n");
			close(fd);
			return 2;
		}
		signal(SIGINT, stop_handler);
		signal(SIGTERM, stop_handler);
		result = pulse(fd, channel, duty, seconds, fifo);
		close(fd);
		return result;
	}
	fprintf(stderr, "invalid command\n");
	close(fd);
	return 2;
}
