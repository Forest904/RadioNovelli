/* Nonblocking boardctl writer for the baseline BusyBox without timeout. */
#define _DEFAULT_SOURCE
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef BOARD_FIFO
#define BOARD_FIFO "/run/board.fifo"
#endif

int main(int argc, char **argv)
{
    const char *names[] = {"amp_unmute", "amp_fault", "amp_power", "speaker_l",
                          "speaker_r", "dab_power", "dab_enable", "dab_reset_n"};
    if (argc != 3 || (strcmp(argv[2], "0") && strcmp(argv[2], "1"))) return 2;
    unsigned i;
    for (i=0; i<sizeof(names)/sizeof(names[0]); ++i)
        if (!strcmp(argv[1], names[i])) break;
    if (i==sizeof(names)/sizeof(names[0])) return 2;
    signal(SIGPIPE, SIG_IGN);
    int fd=open(BOARD_FIFO, O_WRONLY|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
    if (fd<0) { perror("board fifo"); return 1; }
    struct stat st;
    if (fstat(fd,&st) || !S_ISFIFO(st.st_mode)) { close(fd); return 1; }
    char line[64];
    int length=snprintf(line,sizeof(line),"%s %s\n",argv[1],argv[2]);
    int ok=write(fd,line,(size_t)length)==length;
    if (!ok) perror("board fifo write");
    close(fd);
    return ok?0:1;
}
