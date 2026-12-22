#ifndef RADIO_CONNECTED_INTERNAL_H
#define RADIO_CONNECTED_INTERNAL_H
#define _GNU_SOURCE
#include "src/platform/connected/connected_runner.h"
#include "src/platform/connected/connected_jobs.h"
#include "src/services/connected/web_directory_client.h"
#include "src/services/connected/support_report.h"
#include "src/platform/storage/persist_file.h"
#include "src/platform/storage/persistent_state.h"
#include "src/platform/workers/thread_reap.h"
#include "src/platform/workers/child_reap.h"
#include <fcntl.h>
#include <dirent.h>
#include <cJSON.h>
#include <openssl/sha.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <spawn.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>

#define DIRECTORY "/persist/radio4g-data"
#define STAGED "/tmp/radio4g-connected-update.elf"
extern char **environ;

void connected_read_previous_version(char version[80]);
void connected_report_ota_events(const connected_config_t *cfg,const atomic_bool *cancel);
void *connected_support_work(void *context);
void connected_cancel_youtube_locked(connected_runner_t *r,youtube_search_state_t state);
void *connected_youtube_work(void *context);
void *connected_work(void *context);
#endif
