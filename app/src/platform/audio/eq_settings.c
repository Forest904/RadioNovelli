#include "src/platform/audio/eq_settings.h"
#include <pthread.h>
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static eq_preferences_t current;
static int manual_jack,sensed_jack;
void output_sensed_jack(int inserted)
{
    pthread_mutex_lock(&lock);
    sensed_jack=inserted;
    pthread_mutex_unlock(&lock);
}
void output_manual_jack(int enabled)
{
    pthread_mutex_lock(&lock);
    manual_jack=enabled;
    pthread_mutex_unlock(&lock);
}
output_endpoint_t output_requested(int bluetooth)
{
    pthread_mutex_lock(&lock);
    output_endpoint_t selected=output_resolve(current.route,manual_jack || sensed_jack,bluetooth);
    pthread_mutex_unlock(&lock);
    return selected;
}
void eq_settings_publish(eq_preferences_t preferences)
{
    pthread_mutex_lock(&lock);
    current=preferences;
    pthread_mutex_unlock(&lock);
}
eq_preferences_t eq_settings_snapshot(void)
{
    pthread_mutex_lock(&lock);
    eq_preferences_t snapshot=current;
    pthread_mutex_unlock(&lock);
    return snapshot;
}
