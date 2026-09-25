/* RAM research only. GPIO character-device v2, physical levels, no flash I/O.
 * Mapping: carrier schematic pp.7/17/18/24 and Leila manual pp.19/21-25.
 * Keep running to retain exclusive GPIO requests. No automatic tuner startup.
 */
#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

struct control { const char *name, *chip; unsigned int offset, initial; int fd; };
static struct control lines[] = {
    {"amp_power", "20ac000.gpio", 27, 0, -1},
    {"amp_fault", "20a8000.gpio", 18, 1, -1},
    {"amp_unmute", "20a8000.gpio", 17, 0, -1},
    {"speaker_r", "20a0000.gpio", 22, 0, -1},
    {"speaker_l", "20b0000.gpio", 16, 0, -1},
    {"dab_enable", "20a0000.gpio", 5, 0, -1},
    {"dab_power", "20a0000.gpio", 25, 0, -1},
    {"dab_reset_n", "20b4000.gpio", 12, 1, -1},
    /* Hub RESET_N GPIOs are controller supplies in DT so they are released
     * before EHCI probe and returned low when the controllers are unbound.
     * boardctl retains only the common downstream 5 V gate.
     */
    {"usb_5v_enable", "209c000.gpio", 28, 1, -1},
    /* Carrier sheet 9: active-high DVD_EN; low removes USB1_VBUS.  Exact
     * vendor U-Boot sequence drives legacy GPIO 38 = GPIO2_IO06 low before
     * printing "DVD_EN: DISABLE".
     */
    {"dvd_power", "20a0000.gpio", 6, 0, -1},
    /* PCA9685 OE is active-low: physical high keeps every LED output off. */
    {"pca_oe", "20ac000.gpio", 5, 1, -1},
    /* Module 7 cellular controls.  The CPU-side translators assert the
     * active-low Telit pulse inputs when the corresponding physical GPIOs
     * are high.  Keep the rail, USB VBUS switch and pulse inputs inactive
     * until the explicit cellular harness is invoked.
     */
    {"cellular_3v8", "20a8000.gpio", 31, 0, -1},
    {"cellular_usb_vbus", "20a8000.gpio", 29, 0, -1},
    {"cellular_on_off", "20ac000.gpio", 16, 0, -1},
    {"cellular_hw_shutdown", "209c000.gpio", 4, 0, -1},
};

static int chip_open(const char *label)
{
    for (int i = 0; i < 32; i++) {
        char path[64]; struct gpiochip_info info = {0};
        snprintf(path, sizeof(path), "/dev/gpiochip%d", i);
        int fd = open(path, O_RDONLY);
        if (fd < 0) continue;
        if (!ioctl(fd, GPIO_GET_CHIPINFO_IOCTL, &info) && !strcmp(info.label, label)) return fd;
        close(fd);
    }
    errno = ENODEV; return -1;
}

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "usage: boardctl /run/board.fifo\n"); return 2; }
    setvbuf(stdout, NULL, _IOLBF, 0);
    for (unsigned int i = 0; i < sizeof(lines)/sizeof(lines[0]); i++) {
        struct control *c = &lines[i];
        int chip = chip_open(c->chip);
        if (chip < 0) { perror(c->chip); return 1; }
        struct gpio_v2_line_request req = {0};
        req.offsets[0] = c->offset; req.num_lines = 1;
        snprintf(req.consumer, sizeof(req.consumer), "ram-%s", c->name);
        req.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;
        req.config.num_attrs = 1;
        req.config.attrs[0].mask = 1;
        req.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
        req.config.attrs[0].attr.values = c->initial;
        if (ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &req)) { perror(c->name); close(chip); return 1; }
        close(chip); c->fd = req.fd;
        printf("READY %s %u\n", c->name, c->initial);
    }
    if (mkfifo(argv[1], 0600) && errno != EEXIST) { perror("mkfifo"); return 1; }
    int fifo = open(argv[1], O_RDWR);
    if (fifo < 0) { perror("fifo"); return 1; }
    FILE *in = fdopen(fifo, "r");
    if (!in) { perror("fdopen"); return 1; }
    char buf[128], name[64], extra; unsigned int value;
    while (fgets(buf, sizeof(buf), in)) {
        if (sscanf(buf, "%63s %u %c", name, &value, &extra) != 2 || value > 1) {
            printf("ERROR invalid command\n"); continue;
        }
        unsigned int i;
        for (i = 0; i < sizeof(lines)/sizeof(lines[0]); i++) {
            if (strcmp(name, lines[i].name)) continue;
            struct gpio_v2_line_values v = {.bits=value, .mask=1};
            if (ioctl(lines[i].fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &v)) perror(name);
            else printf("SET %s %u\n", name, value);
            break;
        }
        if (i == sizeof(lines)/sizeof(lines[0])) printf("ERROR unknown control\n");
    }
    return 0;
}
