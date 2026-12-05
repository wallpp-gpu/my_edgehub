#ifndef HTTP_SERVER_H
#define HTTP_SERVER_H

int http_seerver_start(int port);

int receive_upload(int client_fd, const char *filename, char *request_buffer, int first_recv_size);

#endif