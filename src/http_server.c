#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/epoll.h>

#include "net_socket.h"
#include "storage.h"
#include "http_server.h"
#include "router.h"

#define MAX_EVENTS 64
#define READ_BUFFER_SIZE 4096

int http_server_start(int port)
{
    int server_fd = net_socket_create_server(port,128);
    if(server_fd < 0){
        return -1;
    }

    int epoll_fd = epoll_create1(0);

    if(epoll_fd < 0){
        perror("epoll_create1");
        close(server_fd);
        return -1;
    }

    struct epoll_event event = {0};

    event.events = EPOLLIN;
    event.data.fd = server_fd;

    if(epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_fd, &event) < 0 ){
        perror("epoll_ctl_server");
        close(epoll_fd);
        close(server_fd);
        return -1;
    }
    
    struct epoll_event events[MAX_EVENTS];

    while(1){
        int ready = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
        if(ready < 0){
            if(errno == EINTR){
                continue;
            }
            perror("epoll_wait");
            break;
        }

        for(int i = 0; i < ready; i++){
            int fd = events[i].data.fd;
            uint32_t ev = events[i].events;
        }
    }
}

int receive_upload(int client_fd, const char *filename, char *request_buffer, int first_recv_size)
{
    char *body = strstr(request_buffer, "\r\n\r\n");
    if(body == NULL){
        return -1;
    }
    int content_length = get_content_length(request_buffer);     //内容大小
    if(content_length <= 0){
        return -1;
    }
    body += 4;

    size_t header_size = body - request_buffer;                  //指针减法，得到header大小
    size_t body_receive = first_recv_size - header_size;         //first_recv_size为第一次tcp连接时的字节数

    int fd = storage_open_write(filename);

    if(fd < 0){
        return -1;
    }

    if(body_receive > 0){                         //先写入第一次tcp内容
        if(write(fd, body, body_receive) !=(ssize_t)body_receive){
            close(fd);
            return -1;
        }
    }

    size_t total_received = body_receive;         //总共写了多少
    char buffer[8192];

    while(total_received < (size_t)content_length){
        size_t remaining = content_length - total_received;     //还剩多少没写

        size_t want = remaining < sizeof(buffer) ? remaining : sizeof(buffer);

        ssize_t n = recv(client_fd, buffer, want, 0);

        if(n <= 0){
            close(fd);
            return -1;
        }

        ssize_t written = 0;

        while(written < n){             //保证全部写完
            ssize_t w = write(fd, buffer + written, n - written);

            if(w <= 0){
                close(fd);
                return -1;
            }
            written += w;
        }
        total_received += n;             //更新total
    }
    close(fd);
    return 0;
}