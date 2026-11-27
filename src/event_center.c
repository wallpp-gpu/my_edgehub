#include <stdio.h>
#include <string.h>
#include <pthread.h>

#include "event_center.h"
#include "message_bus.h"

#define MAX_SUBSCRIBERS 16

typedef struct 
{
    EventType type;
    Eventhandler handler;
}Subscription;            //订阅表

static Subscription subscriptions[MAX_SUBSCRIBERS];

static int subscriber_count = 0;

static pthread_mutex_t subscriber_mutex;

int event_center_init(void)
{
    subscriber_count = 0;
    if(pthread_mutex_init(&subscriber_mutex, NULL) != 0){
        return -1;
    }

    return 0;
}

int event_subscribe(EventType type, Eventhandler handler)       //订阅，订阅是订阅函数，不一定马上用，相当于注册一个函数在里面
{
    pthread_mutex_lock(&subscriber_mutex);

    if(subscriber_count >= MAX_SUBSCRIBERS){
        pthread_mutex_unlock(&subscriber_mutex);
        return -1;
    }
    subscriptions[subscriber_count].type = type;
    subscriptions[subscriber_count].handler = handler;

    subscriber_count++;

    pthread_mutex_unlock(&subscriber_mutex);

    return 0;
}

int event_publish(const Event *event)               //分发
{
    if(event == NULL){
        return -1;
    }

    Eventhandler handlers[MAX_SUBSCRIBERS];
    int handler_count = 0;

    pthread_mutex_lock(&subscriber_mutex);

    for(int i = 0; i < subscriber_count; i++){
        if(subscriptions[i].type == event->type){
            handlers[handler_count++] = subscriptions[i].handler;
        }
    }

    pthread_mutex_unlock(&subscriber_mutex);

    for(int i = 0; i < handler_count; i++){
        handlers[i](event);
    }

    return 0;
}

void event_center_destroy(void)
{
    pthread_mutex_destroy(&subscriber_mutex);
}