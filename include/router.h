#ifndef ROUTER_H
#define ROUTER_H

#ifdef __cplusplus
extern "C" {
#endif

#define REQUEST_BUFFER_SIZE 4096
#define FILE_BUFFER_SIZE 8192


int read_file(const char *path, char *buffer, size_t buffer_size);
void handle_websocket(int client_fd);

int get_content_length(const char *request);
void handle_request(int client_fd, const char *request, int request_size);

#ifdef __cplusplus
}
#endif

#endif