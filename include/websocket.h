#ifndef WEBSOCKET_H
#define WEBSOCKET_H

#include "event.h"
#include "event_center.h"
#include "event_worker.h"

int websocket_add_client(int client_fd);
void websocket_remove_client(int client_fd);
void websocket_event_handler(const Event *event);

int websocket_handshake(int client_fd, const char *request);
int websocket_send_text(int client_fd, const char *text);

#endif