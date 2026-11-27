#ifndef ALERT_H
#define ALERT_H

#include "event.h"

typedef enum
{
    ALERT_CPU_HIGH,
    ALERT_TEMP_HIGH,
    ALERT_DEVICE_OFFLINE,
    ALERT_DISK_HIGH
}AlertType;

typedef struct 
{
    AlertType type;
    EventLevel level;
    char source[64];
    char message[256];
    
}Alert;

//event是系统发生的事件 alert是异常情况描述

int alert_init(void);
void alert_event_handler(const Event *event);

#endif