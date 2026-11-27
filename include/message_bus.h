#ifndef MESSAGE_BUS_H
#define MESSAGE_BUS_H

#include <stddef.h>

#include "event.h"

#define MESSAGE_PAYLOAD_SIZE 256


int message_bus_init(void);
int message_bus_publish(const Event *event);
int message_bus_receive(Event *event);
void message_bus_stop(void);
void message_bus_destroy(void);


#endif