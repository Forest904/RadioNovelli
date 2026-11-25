#include "platform/eq_settings.h"
#include <pthread.h>
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static eq_preferences_t current;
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
