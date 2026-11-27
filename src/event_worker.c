#include <pthread.h>
#include <string.h>

#include "event.h"
#include "message_bus.h"
#include "event_center.h"
#include "event_worker.h"

static pthread_t g_worker_thread;

static int g_worker_started = 0;

static void *event_worker_main(void *arg)
{
    (void)arg;
    Event event;

    while(1){
        if(message_bus_receive(&event) < 0){
            break;
        }
        
        event_publish(&event);
    }

    return NULL;
}

int event_worker_start(void)
{
    if(pthread_create(&g_worker_thread, NULL, event_worker_main, NULL) != 0){
        return -1;
    }

    g_worker_started = 1;
    return 0;
}

void event_worker_stop(void)
{
    if(!g_worker_started){
        return;
    }

    message_bus_stop();
    pthread_join(g_worker_thread, NULL);

    g_worker_started = 0;
}