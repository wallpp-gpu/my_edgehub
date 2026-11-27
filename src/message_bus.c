#include <stdio.h>
#include <string.h>
#include <pthread.h>

#include "message_bus.h"

#define MESSAGE_QUEUE_SIZE 64

typedef struct 
{
    Event queue[MESSAGE_QUEUE_SIZE];

    int head;
    int tail;
    int count;

    int running;

    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;

}MessageBus;                 //定义环形队列

static MessageBus g_bus;

int message_bus_init(void)
{
    memset(&g_bus, 0, sizeof(g_bus));

    g_bus.running = 1;

    if(pthread_mutex_init(&g_bus.mutex, NULL) != 0){
        return -1;
    }

    if(pthread_cond_init(&g_bus.not_empty, NULL) != 0){
        return -1;
    }
    if(pthread_cond_init(&g_bus.not_full, NULL) != 0){
        return -1;
    }

    return 0;
}

int message_bus_publish(const Event *event)       //发布事件
{
    if(event == NULL){
        return -1;
    }
    pthread_mutex_lock(&g_bus.mutex);
    while(g_bus.count == MESSAGE_QUEUE_SIZE && g_bus.running){
        pthread_cond_wait(&g_bus.not_full, &g_bus.mutex);
    }

    if(!g_bus.running){
        pthread_mutex_unlock(&g_bus.mutex);
        return -1;
    }

    g_bus.queue[g_bus.tail] = *event;

    g_bus.tail = (g_bus.tail + 1) % MESSAGE_QUEUE_SIZE;

    g_bus.count++;

    pthread_cond_signal(&g_bus.not_empty);

    pthread_mutex_unlock(&g_bus.mutex);

    return 0;
}

int message_bus_receive(Event *event)            //消费事件
{
    if(event == NULL){
        return -1;
    }

    pthread_mutex_lock(&g_bus.mutex);

    while(g_bus.count == 0 && g_bus.running){
        pthread_cond_wait(&g_bus.not_empty, &g_bus.mutex);
    }

    if(g_bus.count == 0 && !g_bus.running){
        pthread_mutex_unlock(&g_bus.mutex);
        return -1;
    }

    *event = g_bus.queue[g_bus.head];

    g_bus.head = (g_bus.head + 1) % MESSAGE_QUEUE_SIZE;

    g_bus.count --;

    pthread_cond_signal(&g_bus.not_full);

    pthread_mutex_unlock(&g_bus.mutex);
    return 0;
}

void message_bus_stop(void)            //停止函数 同时停止发送和消费事件，那eventcenter就没有事件收到
{
    pthread_mutex_lock(&g_bus.mutex);

    g_bus.running = 0;

    pthread_cond_broadcast(&g_bus.not_empty);

    pthread_cond_broadcast(&g_bus.not_full);

    pthread_mutex_unlock(&g_bus.mutex);
}

void message_bus_destroy(void)
{
    pthread_mutex_destroy(&g_bus.mutex);

    pthread_cond_destroy(&g_bus.not_empty);

    pthread_cond_destroy(&g_bus.not_full);
}