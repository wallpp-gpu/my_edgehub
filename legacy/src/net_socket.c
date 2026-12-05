#include "net_socket.h"

#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

int net_socket_set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);

    if(flags < 0){
        perror("fcntl F_GETFL");
        return -1;
    }

    if(fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0){
        perror("fcntl F_SETFL");
        return -1; 
    }

    return 0;
}

int net_socket_create_server(
    int port,
    int backlog)
{
    int server_fd = socket(
        AF_INET,
        SOCK_STREAM,
        0
    );

    if(server_fd < 0)
    {
        perror("socket");
        return -1;
    }

    int reuse = 1;

    if(setsockopt(
        server_fd,
        SOL_SOCKET,
        SO_REUSEADDR,
        &reuse,
        sizeof(reuse)
    ) < 0)
    {
        perror("setsockopt");

        close(server_fd);
        return -1;
    }

    if(net_socket_set_nonblocking(
        server_fd
    ) < 0)
    {
        close(server_fd);
        return -1;
    }

    struct sockaddr_in addr;

    addr.sin_family =
        AF_INET;

    addr.sin_addr.s_addr =
        htonl(INADDR_ANY);

    addr.sin_port =
        htons(port);

    if(bind(
        server_fd,
        (struct sockaddr *)&addr,
        sizeof(addr)
    ) < 0)
    {
        perror("bind");

        close(server_fd);
        return -1;
    }

    if(listen(
        server_fd,
        backlog
    ) < 0)
    {
        perror("listen");

        close(server_fd);
        return -1;
    }

    printf("EdgeHub server running on port %d\n", port);

    return server_fd;
}

int net_socket_accept(
    int server_fd)
{
    return accept4(
        server_fd,
        NULL,
        NULL,
        SOCK_NONBLOCK
    );
}