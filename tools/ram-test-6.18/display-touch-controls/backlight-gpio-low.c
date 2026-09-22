// SPDX-License-Identifier: GPL-2.0-only
/*
 * Bounded no-libc diagnostic for the RN_BOARD PWM1 signal.
 *
 * Run only after unbinding pwm-backlight. Live enumeration established that
 * /dev/gpiochip0 is GPIO1 (209c000.gpio). The utility verifies that label,
 * requests only GPIO1_IO09 as push-pull low for ten seconds, then releases it.
 */
#include <linux/gpio.h>

#define __NR_exit 1
#define __NR_write 4
#define __NR_open 5
#define __NR_close 6
#define __NR_ioctl 54
#define __NR_nanosleep 162
#define BACKLIGHT_OFFSET 9U

static struct gpio_v2_line_request request;
static struct gpiochip_info info;

struct old_timespec {
	long tv_sec;
	long tv_nsec;
};

static long syscall1(long number, long first)
{
	register long r7 __asm__("r7") = number;
	register long r0 __asm__("r0") = first;

	__asm__ volatile("svc 0" : "+r"(r0) : "r"(r7) : "memory");
	return r0;
}

static long syscall2(long number, long first, long second)
{
	register long r7 __asm__("r7") = number;
	register long r0 __asm__("r0") = first;
	register long r1 __asm__("r1") = second;

	__asm__ volatile("svc 0" : "+r"(r0) : "r"(r7), "r"(r1) : "memory");
	return r0;
}

static long syscall3(long number, long first, long second, long third)
{
	register long r7 __asm__("r7") = number;
	register long r0 __asm__("r0") = first;
	register long r1 __asm__("r1") = second;
	register long r2 __asm__("r2") = third;

	__asm__ volatile("svc 0" : "+r"(r0) : "r"(r7), "r"(r1), "r"(r2)
			 : "memory");
	return r0;
}

static unsigned int text_length(const char *text)
{
	unsigned int length = 0;

	while (text[length])
		++length;
	return length;
}

static void print(const char *text)
{
	(void)syscall3(__NR_write, 1, (long)text, text_length(text));
}

static int same_text(const char *left, const char *right)
{
	while (*left && *left == *right) {
		++left;
		++right;
	}
	return *left == *right;
}

static void copy_text(char *destination, const char *source,
		      unsigned int capacity)
{
	unsigned int index = 0;

	while (index + 1 < capacity && source[index]) {
		destination[index] = source[index];
		++index;
	}
	destination[index] = '\0';
}

__attribute__((noreturn)) void _start(void)
{
	static const char device[] = "/dev/gpiochip0";
	static const char expected[] = "209c000.gpio";
	static const char consumer[] = "ram-backlight-low";
	struct old_timespec delay = { 10, 0 };
	long chip = syscall3(__NR_open, (long)device, 0, 0);
	int status = 1;

	if (chip < 0) {
		print("BACKLIGHT_GPIO_ERROR open\n");
		goto done;
	}
	if (syscall3(__NR_ioctl, chip, GPIO_GET_CHIPINFO_IOCTL,
		     (long)&info) < 0 || !same_text(info.label, expected)) {
		print("BACKLIGHT_GPIO_ERROR unexpected-chip\n");
		goto close_chip;
	}
	request.offsets[0] = BACKLIGHT_OFFSET;
	request.num_lines = 1;
	copy_text(request.consumer, consumer, sizeof(request.consumer));
	request.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;
	request.config.num_attrs = 1;
	request.config.attrs[0].mask = 1;
	request.config.attrs[0].attr.id =
		GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
	request.config.attrs[0].attr.values = 0;
	if (syscall3(__NR_ioctl, chip, GPIO_V2_GET_LINE_IOCTL,
		     (long)&request) < 0) {
		print("BACKLIGHT_GPIO_ERROR request-low\n");
		goto close_chip;
	}
	print("BACKLIGHT_GPIO_LOW chip=209c000.gpio offset=9 seconds=10\n");
	(void)syscall2(__NR_nanosleep, (long)&delay, 0);
	(void)syscall1(__NR_close, request.fd);
	print("BACKLIGHT_GPIO_RELEASED\n");
	status = 0;

close_chip:
	(void)syscall1(__NR_close, chip);
done:
	(void)syscall1(__NR_exit, status);
	__builtin_unreachable();
}
