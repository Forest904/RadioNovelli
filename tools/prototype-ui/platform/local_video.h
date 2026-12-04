#ifndef RADIO_LOCAL_VIDEO_H
#define RADIO_LOCAL_VIDEO_H

/* The DVD probe uses exit codes 101..199 for title numbers 1..99. */
enum { LOCAL_VIDEO_RUNTIME_MISSING=200, LOCAL_VIDEO_SETUP_FAILED=201 };

int local_video_exec(int input,const char *offset,int dvd);

#endif
