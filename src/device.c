#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "device.h"
#include "event.h"
#include "message_bus.h"

static Device g_device;

void device_init(void)
{
    g_device.status = DEVICE_IDLE;
    g_device.speed = 0;
}

int device_start(void)
{
    g_device.status = DEVICE_RUNNING;
    Event event = {0};

    event.type = EVENT_DEVICE_STARTED;
    event.level = EVENT_LEVEL_INFO;
    event.timestamp = time(NULL);

    snprintf(event.source, sizeof(event.source), "device");
    snprintf(event.payload, sizeof(event.payload), "{" "\"status\":\"running\"," "\"speed\":%d" "}", g_device.speed);

    message_bus_publish(&event);

    return 0;
}

int device_stop(void)
{
    g_device.status = DEVICE_IDLE;

    Event event = {0};

    event.type = EVENT_DEVICE_STOPPED;
    event.level = EVENT_LEVEL_INFO;
    event.timestamp = time(NULL);
    snprintf(event.source, sizeof(event.source), "device");
    snprintf(event.payload, sizeof(event.payload), "{" "\"status\":\"idle\"," "\"speed\":%d" "}", g_device.speed);

    message_bus_publish(&event);

    return 0;
}

int device_set_speed(int speed)
{
    if(speed < 0 || speed > 100){
        return -1;
    }
    g_device.status = DEVICE_RUNNING;
    g_device.speed = speed;

    Event event = {0};

    event.type = EVENT_DEVICE_SPEED_CHANGED;
    event.level = EVENT_LEVEL_INFO;
    event.timestamp = time(NULL);
    snprintf(event.source, sizeof(event.source), "device");
    snprintf(event.payload, sizeof(event.payload), "{" "\"status\":\"running\"," "\"speed\":%d" "}", g_device.speed);

    message_bus_publish(&event);

    return 0;
}

void device_get_status_json(char *buffer, int size)
{
    const char *status_string;
    switch(g_device.status)
    {
        case DEVICE_IDLE:
            status_string = "idle";
            break;
        case DEVICE_RUNNING:
            status_string = "running";
            break;
        case DEVICE_ERROR:
            status_string = "error";
            break;
        default:
            status_string = "unknown";
            break;
    }
    snprintf(buffer, size,
        "{"
        "\"status\":\"%s\","
        "\"speed\":%d"
        "}", status_string, g_device.speed);
}