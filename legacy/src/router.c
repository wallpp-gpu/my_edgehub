#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>

#include "router.h"
#include "system_monitor.h"
#include "device.h"
#include "storage.h"
#include "http_server.h"
#include "websocket.h"

int read_file(const char *path, char *buffer, size_t buffer_size)
{
    int fd;
    ssize_t n;
    fd = open(path, O_RDONLY);
    if(fd < 0){
        perror("open");
        return -1;
    }
    n = read(fd, buffer, buffer_size -1);
    if(n < 0){
        perror("read");
        close(fd);
        return -1;
    }
    buffer[n] = '\0';
    close(fd);
    return (int)n;
}

int get_content_length(const char *request)
{
    const char *p = strstr(request, "Content-Length:");

    if(p == NULL){
        return 0;
    }

    int length = 0;
    sscanf(p, "Content-Length:%d", &length);
    return length;
}

void send_response(int client_fd, const char *status, const char *content_type, const char *body, int body_length)
{
    char header[512];
    int header_length = snprintf(
                                        header, 
                                        sizeof(header),
                                        "HTTP/1.1 %s\r\n"
                                        "Content-Type: %s\r\n"
                                        "Content-Length: %d\r\n"
                                        "Connection: close\r\n"
                                        "\r\n",

                                        status,
                                        content_type,
                                        body_length);
    send(client_fd, header, header_length, 0);
    send(client_fd, body, body_length, 0); 
}

void handle_websocket(int client_fd)          //获得json文本
{
    while(1){
        char json[512];

        if(get_system_json(json, sizeof(json)) < 0){
            break;
        }
        if(websocket_send_text(client_fd, json) < 0){
            break;
        }
        sleep(1);
    }
}

void handle_request(int client_fd, const char *request, int request_size)           //解析http请求
{
    char method[16];
    char path[256];

    char file_buffer[FILE_BUFFER_SIZE];

    if(sscanf(request, "%15s %255s", method, path)  != 2){         //get /hello
        return;
    }
    printf("method=%s path=%s", method, path);

    if(strcmp(method, "POST") == 0){
        if(strcmp(path, "/api/device/start") == 0){
            device_start();
            const char *body = "{\"result\":\"ok\"}";
            send_response(client_fd, "200 OK", "application/json", body, strlen(body));
            return;
        }

        else if(strcmp(path, "/api/device/stop") == 0){
            device_stop();
            const char *body = "{\"result\":\"ok\"}";
            send_response(client_fd, "200 OK", "application/json", body, strlen(body));
            return;
        }

        else if(strncmp(path, "/api/device/speed?value=",  24) == 0){
            int speed;
            if(sscanf(path, "/api/device/speed?value=%d", &speed) != 1){
                return;
            }
            if(device_set_speed(speed) < 0){
                const char *body = "{\"error\":\"speed must be 0-100\"}";
                send_response(client_fd, "400 Bad Request", "application/json", body, strlen(body));
                return;
            }
            const char *body = "{\"result\":\"ok\"}";
            send_response(client_fd, "200 OK", "application/json", body, strlen(body));
            return;
        }

        else if(strncmp(path, "/api/upload?name=", 17) == 0){
            char filename[256];

            if(sscanf(path, "/api/upload?name=%255s", filename) != 1){
                return;
            }

            int content_length = get_content_length(request);
            if(content_length <= 0){
                const char *msg = "{\"error\":\"invalid content length\"}";
                send_response(client_fd, "400 Bad Request", "application/json", msg, strlen(msg));
                return;
            }
            else if(receive_upload(client_fd, filename, request, request_size) == 0){
                const char *msg = "{\"result\":\"upload success\"}";
                send_response(client_fd, "200 OK", "application/json", msg, strlen(msg));
            }
            else{
                const char *body = "{\"error\":\"upload failed\"}";
                send_response(client_fd, "500 Internal Server Error", "application/json", body, strlen(body));
            }
            return;
        }

        else{
            return;
        }
    }

    else if(strcmp(method, "GET") == 0){
        if(strcmp(path, "/") == 0){
            int file_size = read_file("web/index.html", file_buffer, sizeof(file_buffer));
            if(file_size > 0){
                send_response(client_fd, "200 OK", "text/html", file_buffer, file_size);
            }
            return;
        }
        else if(strcmp(path, "/hello") == 0){
            int file_size = read_file("web/hello.html", file_buffer, sizeof(file_buffer));
            if(file_size >= 0){
                send_response(client_fd, "200 OK", "text/html", file_buffer, file_size);
            }
            return;
        }
        else if(strcmp(path, "/api/test") == 0){
            const char *body = "{\"message\":\"EdgeHub API works\"}";
            send_response(client_fd, "200 OK", "application/json", body, strlen(body));
            return;
        }
        else if(strcmp(path, "/api/status") == 0){
            char json[512];
            if(get_system_status(json, sizeof(json)) == 0){
                send_response(client_fd, "200 OK", "application/json", json, strlen(json));
            }
            return;
        }
        else if(strcmp(path, "/api/system") == 0){
            char json[512];
            if(get_system_json(json, sizeof(json)) == 0){
                send_response(client_fd, "200 OK", "application/json", json, strlen(json));
            }
            return;
        }
        else if(strcmp(path, "/api/device/status") == 0){
            char json[512];
            device_get_status_json(json, sizeof(json));
            send_response(client_fd, "200 OK", "application/json", json, strlen(json));
            return;
        }
        else if(strcmp(path, "/api/files") == 0){
            char json[512];
            if(storage_get_file_list_json(json, sizeof(json)) == 0){
                send_response(client_fd, "200 OK", "application/json", json, strlen(json));

            }
            return;
        }
        else if(strncmp(path, "/download?name=", 15) == 0){
            char filename[256];
            if(sscanf(path, "/download?name=%255s", filename) !=1){
                return;
            }
            int file_size = storage_read_file(filename, file_buffer, sizeof(file_buffer));
            if(file_size < 0){
                const char *body = "File Not Found";
                send_response(client_fd, "404 Not Found", "text/plain", body, strlen(body));
                return;
            }
            send_response(client_fd, "200 OK", "application/octet-stream", file_buffer, file_size);  //这个类型会网页直接下载
        }
        else if(strcmp(path, "/ws") == 0){
            if(websocket_handshake(client_fd, request) == 0){
                websocket_add_client(client_fd);
                return;
            }
            return;
        }
        else{
            const char *body = "404 Not Found";
            send_response(client_fd, "404 Not Found", "text/html", body, strlen(body));
            return;
        }
    }
    else{
        const char *body = "405 Method Not Allowed";
        send_response(client_fd, "405 Method Not Allowed", "text/plain", body, strlen(body));
        return;
    }
}