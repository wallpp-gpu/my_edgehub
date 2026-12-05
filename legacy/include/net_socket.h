#ifndef NET_SOCKET_H
#define NET_SOCKET_H

int net_socket_set_nonblocking(int fd);
int net_socket_create_server(int port, int backlog);
int net_socket_accept(int server_fd);

#endif