#ifndef EVENT_H
#define EVENT_H

#include <stdint.h>
#include <time.h>

#define EVENT_PAYLOAD_SIZE 256

typedef enum{
    EVENT_SYSTEM_STATUS,
    EVENT_DEVICE_STARTED,
    EVENT_DEVICE_STOPPED,
    EVENT_DEVICE_SPEED_CHANGED,
    EVENT_FILE_UPLOADED,

    EVENT_CPU_HIGH,
    EVENT_TEMP_HIGH,

    EVENT_TYPE_COUNT
}EventType;

typedef enum{
    EVENT_LEVEL_INFO,     //普通记录
    EVENT_LEVEL_WARNING,  //需要注意
    EVENT_LEVEL_CRITIAL   //马上处理
}EventLevel;

typedef struct
{
    EventType type;
    EventLevel level;
    time_t timestamp;
    char source[64];
    char payload[EVENT_PAYLOAD_SIZE];

}Event;           //一个事件

#endif