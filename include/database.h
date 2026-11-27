#ifndef DATABASE_H
#define DATABASE_H

#include "event.h"

int database_init(const char *db_path);

void database_close(void);

int database_insert_event(const Event *event);

int database_update_device(int device_id, const char *status, int speed);

int database_insert_alert(const Event *event);

void database_event_handler(const Event *event);

#endif