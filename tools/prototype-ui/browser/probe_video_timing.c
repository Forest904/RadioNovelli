/* Diagnostic LD_PRELOAD for mpv. Redirect stderr to RAM, off the serial link. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static int64_t micros(clockid_t clock)
{
    struct timespec value;
    if (clock_gettime(clock, &value))
        abort();
    return (int64_t)value.tv_sec * 1000000 + value.tv_nsec / 1000;
}

static void *resolve(const char *name)
{
    void *symbol = dlsym(RTLD_NEXT, name);
    if (!symbol) {
        fprintf(stderr, "video timing: missing %s\n", name);
        abort();
    }
    return symbol;
}

static void report(const char *name, int64_t start, int64_t cpu, int result)
{
    int saved_errno = errno;
    int64_t end = micros(CLOCK_MONOTONIC);
    int64_t used = micros(CLOCK_THREAD_CPUTIME_ID) - cpu;
    fprintf(stderr, "video_timing %s start_us=%lld wall_us=%lld cpu_us=%lld result=%d\n",
            name, (long long)start, (long long)(end - start), (long long)used, result);
    errno = saved_errno;
}

struct SwsContext;
int sws_scale(struct SwsContext *context, const uint8_t *const source[],
              const int stride[], int y, int height, uint8_t *const dest[],
              const int dest_stride[])
{
    __typeof__(&sws_scale) original = resolve("sws_scale");
    int64_t start = micros(CLOCK_MONOTONIC), cpu = micros(CLOCK_THREAD_CPUTIME_ID);
    int result = original(context, source, stride, y, height, dest, dest_stride);
    report("sws_scale", start, cpu, result);
    return result;
}

struct AVFrame;
struct _snd_pcm;
long snd_pcm_writei(struct _snd_pcm *pcm, const void *buffer, unsigned long frames)
{
    __typeof__(&snd_pcm_writei) original = resolve("snd_pcm_writei");
    int64_t start = micros(CLOCK_MONOTONIC), cpu = micros(CLOCK_THREAD_CPUTIME_ID);
    long result = original(pcm, buffer, frames);
    report("snd_pcm_writei", start, cpu, (int)result);
    return result;
}

struct AVFormatContext;
struct AVPacket;
int av_read_frame(struct AVFormatContext *context, struct AVPacket *packet)
{
    __typeof__(&av_read_frame) original = resolve("av_read_frame");
    int64_t start = micros(CLOCK_MONOTONIC), cpu = micros(CLOCK_THREAD_CPUTIME_ID);
    int result = original(context, packet);
    report("av_read_frame", start, cpu, result);
    return result;
}

struct zimg_filter_graph;
struct zimg_image_buffer_const;
struct zimg_image_buffer;
typedef int (*line_callback)(void *, unsigned, unsigned, unsigned);
int zimg_filter_graph_process(const struct zimg_filter_graph *graph,
                              const struct zimg_image_buffer_const *source,
                              const struct zimg_image_buffer *dest, void *scratch,
                              line_callback unpack, void *input,
                              line_callback pack, void *output)
{
    __typeof__(&zimg_filter_graph_process) original = resolve("zimg_filter_graph_process");
    int64_t start = micros(CLOCK_MONOTONIC), cpu = micros(CLOCK_THREAD_CPUTIME_ID);
    int result = original(graph, source, dest, scratch, unpack, input, pack, output);
    report("zimg_filter_graph_process", start, cpu, result);
    return result;
}

int sws_scale_frame(struct SwsContext *context, struct AVFrame *dest,
                    const struct AVFrame *source)
{
    __typeof__(&sws_scale_frame) original = resolve("sws_scale_frame");
    int64_t start = micros(CLOCK_MONOTONIC), cpu = micros(CLOCK_THREAD_CPUTIME_ID);
    int result = original(context, dest, source);
    report("sws_scale_frame", start, cpu, result);
    return result;
}

int drmModePageFlip(int fd, uint32_t crtc, uint32_t buffer, uint32_t flags, void *data)
{
    __typeof__(&drmModePageFlip) original = resolve("drmModePageFlip");
    int64_t start = micros(CLOCK_MONOTONIC), cpu = micros(CLOCK_THREAD_CPUTIME_ID);
    int result = original(fd, crtc, buffer, flags, data);
    report("drmModePageFlip", start, cpu, result);
    return result;
}
