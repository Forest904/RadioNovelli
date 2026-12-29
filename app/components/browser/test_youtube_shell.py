"""Weston 13 headless regression for the actual Radio4G shell and controls."""
import os
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile
import time

SOURCE = Path(__file__).resolve().parent

# Keep the deployed paths and UID checks intact outside this test build.
COMMON = r'''
#define _GNU_SOURCE
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
static int fixture_open(const char *path, int flags) {
    return open(!strcmp(path,"/run/radio4g-native-ui") ? "ui" : path, flags);
}
#define open fixture_open
'''
SHELL = COMMON + r'''
#include <wayland-server.h>
static void credentials(struct wl_client *client, pid_t *pid, uid_t *uid, gid_t *gid) {
    wl_client_get_credentials(client,pid,uid,gid);
    if (*uid == getuid()) *uid = 0;
}
#define wl_client_get_credentials credentials
#include "youtube_shell.c"
'''
CONTROLS = COMMON + r'''
#include <wayland-client.h>
#include <stdlib.h>
static void done(void *data, struct wl_callback *callback, uint32_t time) {
    wl_callback_destroy(callback);
    _exit(0);
}
static const struct wl_callback_listener listener = {done};
static void commit(struct wl_surface *surface) {
    static unsigned commits;
    /* First commit negotiates xdg-shell. Require the actual buffer repaint. */
    if (++commits == 2)
        wl_callback_add_listener(wl_surface_frame(surface), &listener, NULL);
    wl_surface_commit(surface);
}
#define wl_surface_commit commit
#define main controls_main
#include "youtube_controls.c"
#undef main
int main(void) {
    controls_main();
    return 1; /* Disconnect or toplevel close before callback. */
}
'''


def main():
    with tempfile.TemporaryDirectory(prefix='radio-shell-') as tmp:
        work = Path(tmp)
        env = dict(os.environ, XDG_RUNTIME_DIR=tmp, WAYLAND_DISPLAY='bench')

        def run(*args, **kwargs):
            return subprocess.run(args, cwd=work, env=env, check=True, **kwargs)

        def flags(*packages):
            return shlex.split(run('pkg-config', '--cflags', '--libs', *packages,
                                   stdout=subprocess.PIPE, text=True).stdout)

        (work / 'ui').write_bytes(struct.pack('=4I', 2, 1, 0, 1) + b'\\xff' * (1024*600*2))
        (work / 'shell.c').write_text(SHELL)
        (work / 'controls.c').write_text(CONTROLS)
        xml = '/usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml'
        run('wayland-scanner', 'client-header', xml, 'xdg-shell-client.h')
        run('wayland-scanner', 'private-code', xml, 'xdg.c')
        run('cc', '-shared', '-fPIC', '-I', SOURCE, 'shell.c', '-o', 'radio-shell.so',
            *flags('libweston-13', 'wayland-server'))
        run('cc', '-I.', '-I', SOURCE, 'controls.c', 'xdg.c', '-o', 'controls', *flags('wayland-client'))
        cmd = [env.get('WESTON', 'weston'), '--no-config', '--backend=headless-backend.so',
               '--renderer=pixman', '--shell=' + str(work / 'radio-shell.so'),
               '--socket=bench', '--idle-time=0', '--width=1024', '--height=600']
        with subprocess.Popen(cmd, cwd=work, env=env) as weston:
            try:
                for _ in range(200):
                    if weston.poll() is not None:
                        raise RuntimeError('Weston exited before startup')
                    if (work / 'bench').is_socket():
                        break
                    time.sleep(.01)
                run('./controls', timeout=4)
            finally:
                weston.terminate()
                try:
                    weston.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    weston.kill()
                    raise
            if weston.returncode not in (0, -15):
                raise RuntimeError('Weston exit %d' % weston.returncode)
        print('PASS native RGB565 frame callback on Radio4G shell')


if __name__ == '__main__':
    main()
