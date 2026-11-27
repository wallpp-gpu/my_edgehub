#ifndef EVENT_CENTER_H
#define EVENT_CENTER_H

#include "event.h"

typedef void (*Eventhandler)(const Event *event);     //一个订阅者

int event_center_init(void);

int event_subscribe(EventType type, Eventhandler handle);

int event_publish(const Event *event);

void event_center_destroy(void);

#endif