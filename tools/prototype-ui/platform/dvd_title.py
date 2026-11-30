"""Return 100 plus the longest DVD-Video title in the process exit status."""
import ctypes as c
import os
import sys


def main(device):
    try:
        c.CDLL("libdvdcss.so.2")
        nav = c.CDLL("libdvdnav.so.4")
    except OSError:
        return 200
    handle = c.c_void_p()
    count = c.c_int32()
    if nav.dvdnav_open(c.byref(handle), os.fsencode(device)) != 1:
        return 0
    try:
        if nav.dvdnav_get_number_of_titles(handle, c.byref(count)) != 1:
            return 0
        longest = title = 0
        free = c.CDLL(None).free
        for number in range(1, min(count.value, 99) + 1):
            duration = c.c_uint64()
            chapters = c.c_void_p()
            size = nav.dvdnav_describe_title_chapters(
                handle, number, c.byref(chapters), c.byref(duration))
            free(chapters)
            if size > 0 and duration.value > longest:
                longest, title = duration.value, number
        return 100 + title if title else 0
    finally:
        nav.dvdnav_close(handle)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
