// SPDX-License-Identifier: GPL-2.0-only
/* One-shot framebuffer color bars for the RAM-only LVDS test. */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <linux/fb.h>

static uint32_t channel(unsigned int value, const struct fb_bitfield *field)
{
	uint64_t max;

	if (!field->length)
		return 0;
	max = (UINT64_C(1) << field->length) - 1;
	return (uint32_t)(((uint64_t)value * max / 255) << field->offset);
}

static uint32_t pixel(const struct fb_var_screeninfo *var,
		      unsigned int red, unsigned int green, unsigned int blue)
{
	return channel(red, &var->red) | channel(green, &var->green) |
	       channel(blue, &var->blue);
}

int main(int argc, char **argv)
{
	static const unsigned char bars[][3] = {
		{255, 255, 255}, {255, 255, 0}, {0, 255, 255}, {0, 255, 0},
		{255, 0, 255}, {255, 0, 0}, {0, 0, 255}, {0, 0, 0},
	};
	const char *path = argc > 1 ? argv[1] : "/dev/fb0";
	struct fb_fix_screeninfo fix;
	struct fb_var_screeninfo var;
	unsigned char *map;
	size_t map_len;
	unsigned int bytes_per_pixel;
	int fd;

	fd = open(path, O_RDWR);
	if (fd < 0) {
		fprintf(stderr, "open %s: %s\n", path, strerror(errno));
		return 1;
	}
	if (ioctl(fd, FBIOGET_FSCREENINFO, &fix) < 0 ||
	    ioctl(fd, FBIOGET_VSCREENINFO, &var) < 0) {
		fprintf(stderr, "framebuffer ioctl: %s\n", strerror(errno));
		close(fd);
		return 1;
	}
	bytes_per_pixel = (var.bits_per_pixel + 7) / 8;
	if (bytes_per_pixel < 2 || bytes_per_pixel > 4 || !fix.line_length ||
	    !var.xres || !var.yres) {
		fprintf(stderr, "unsupported framebuffer geometry/bpp\n");
		close(fd);
		return 1;
	}
	map_len = fix.smem_len;
	map = mmap(NULL, map_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (map == MAP_FAILED) {
		fprintf(stderr, "mmap: %s\n", strerror(errno));
		close(fd);
		return 1;
	}

	for (unsigned int y = 0; y < var.yres; ++y) {
		for (unsigned int x = 0; x < var.xres; ++x) {
			const unsigned int bar = (x * 8U) / var.xres;
			const uint32_t value = pixel(&var, bars[bar][0], bars[bar][1],
						     bars[bar][2]);
			const size_t offset = (size_t)(y + var.yoffset) * fix.line_length +
					      (size_t)(x + var.xoffset) * bytes_per_pixel;

			if (offset + bytes_per_pixel > map_len) {
				fprintf(stderr, "framebuffer bounds exceeded\n");
				munmap(map, map_len);
				close(fd);
				return 1;
			}
			memcpy(map + offset, &value, bytes_per_pixel);
		}
	}
	if (msync(map, map_len, MS_SYNC) < 0)
		fprintf(stderr, "warning: msync: %s\n", strerror(errno));
	printf("FB_PATTERN_OK device=%s id=%.*s xres=%u yres=%u bpp=%u line=%u\n",
	       path, (int)sizeof(fix.id), fix.id, var.xres, var.yres,
	       var.bits_per_pixel, fix.line_length);
	munmap(map, map_len);
	close(fd);
	return 0;
}
