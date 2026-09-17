/* RAM-only nonblocking capture diagnostic for the MAX98089 INB path. */
#include <tinyalsa/asoundlib.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

static double seconds_since(const struct timespec *start)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec - start->tv_sec +
           (now.tv_nsec - start->tv_nsec) / 1000000000.0;
}

int main(void)
{
    struct pcm_config cfg = {
        .channels = 2,
        .rate = 48000,
        .period_size = 1024,
        .period_count = 4,
        .format = PCM_FORMAT_S16_LE,
        .start_threshold = 1,
        .stop_threshold = 4096,
        .silence_threshold = 0,
    };
    int16_t samples[2048];
    uint64_t frames = 0, nonzero[2] = {0, 0}, absolute[2] = {0, 0};
    int16_t minimum[2] = {INT16_MAX, INT16_MAX};
    int16_t maximum[2] = {INT16_MIN, INT16_MIN};
    unsigned int timeouts = 0, errors = 0;
    struct timespec start;
    struct pcm *pcm = pcm_open(0, 0, PCM_IN | PCM_NONBLOCK, &cfg);

    if (!pcm || !pcm_is_ready(pcm)) {
        fprintf(stderr, "capture open failed: %s\n",
                pcm ? pcm_get_error(pcm) : "allocation");
        if (pcm)
            pcm_close(pcm);
        return 1;
    }
    if (pcm_prepare(pcm) != 0) {
        fprintf(stderr, "capture prepare failed: %s\n", pcm_get_error(pcm));
        pcm_close(pcm);
        return 2;
    }
    if (pcm_start(pcm) != 0) {
        fprintf(stderr, "capture start failed: %s\n", pcm_get_error(pcm));
        pcm_close(pcm);
        return 3;
    }

    clock_gettime(CLOCK_MONOTONIC, &start);
    while (seconds_since(&start) < 5.0) {
        int ready = pcm_wait(pcm, 100);
        if (ready == 0) {
            timeouts++;
            continue;
        }
        if (ready < 0) {
            errors++;
            if (errors > 10)
                break;
            continue;
        }

        int got = pcm_readi(pcm, samples, 1024);
        if (got < 0) {
            errors++;
            continue;
        }
        for (int frame = 0; frame < got; frame++) {
            for (int channel = 0; channel < 2; channel++) {
                int value = samples[frame * 2 + channel];
                if (value < minimum[channel])
                    minimum[channel] = value;
                if (value > maximum[channel])
                    maximum[channel] = value;
                if (value)
                    nonzero[channel]++;
                absolute[channel] += value < 0 ? -(int64_t)value : value;
            }
        }
        frames += got;
    }

    double elapsed = seconds_since(&start);
    pcm_stop(pcm);
    pcm_close(pcm);
    if (!frames) {
        printf("capture frames=0 elapsed=%.3f timeouts=%u errors=%u\n",
               elapsed, timeouts, errors);
        return 4;
    }
    printf("capture frames=%llu elapsed=%.3f timeouts=%u errors=%u "
           "left[min=%d max=%d nonzero=%llu mean_abs=%.2f] "
           "right[min=%d max=%d nonzero=%llu mean_abs=%.2f]\n",
           (unsigned long long)frames, elapsed, timeouts, errors,
           minimum[0], maximum[0], (unsigned long long)nonzero[0],
           absolute[0] / (double)frames,
           minimum[1], maximum[1], (unsigned long long)nonzero[1],
           absolute[1] / (double)frames);
    return 0;
}
