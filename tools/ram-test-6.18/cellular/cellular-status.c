/* Read the active-low Telit PWRMON/status input without legacy GPIO numbers. */
#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int chip_open(const char *label)
{
    for (int i = 0; i < 32; i++) {
        char path[64];
        struct gpiochip_info info = {0};
        snprintf(path, sizeof(path), "/dev/gpiochip%d", i);
        int fd = open(path, O_RDONLY);
        if (fd < 0) continue;
        if (!ioctl(fd, GPIO_GET_CHIPINFO_IOCTL, &info) && !strcmp(info.label, label))
            return fd;
        close(fd);
    }
    errno = ENODEV;
    return -1;
}

int main(int argc, char **argv)
{
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "on") && strcmp(argv[1], "off"))) {
        fprintf(stderr, "usage: cellular-status [on|off]\n");
        return 2;
    }
    int chip = chip_open("20a0000.gpio");
    if (chip < 0) { perror("GPIO2"); return 2; }
    struct gpio_v2_line_request req = {0};
    req.offsets[0] = 4;
    req.num_lines = 1;
    strcpy(req.consumer, "ram-cellular-status");
    req.config.flags = GPIO_V2_LINE_FLAG_INPUT;
    if (ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &req)) {
        perror("GPIO2_IO04 request"); close(chip); return 2;
    }
    close(chip);
    struct gpio_v2_line_values values = {.mask = 1};
    if (ioctl(req.fd, GPIO_V2_LINE_GET_VALUES_IOCTL, &values)) {
        perror("GPIO2_IO04 read"); close(req.fd); return 2;
    }
    close(req.fd);
    unsigned int physical = (unsigned int)(values.bits & 1);
    unsigned int powered = !physical;
    if (argc == 1) {
        printf("PWRMON_PHYSICAL=%u\nMODEM_POWERED=%u\n", physical, powered);
        return 0;
    }
    return !strcmp(argv[1], "on") ? !powered : powered;
}
