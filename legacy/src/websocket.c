#include <stdio.h>
#include <string.h>

#include <sys/socket.h>
#include <openssl/sha.h>
#include <openssl/evp.h>

#include "websocket.h"
#include <pthread.h>

#define MAX_WS_CLIENTS 16

static int g_ws_clients[MAX_WS_CLIENTS];
static int g_ws_client_count = 0;

static pthread_mutex_t g_ws_mutex = PTHREAD_MUTEX_INITIALIZER;

int websocket_add_client(int client_fd)
{
    pthread_mutex_lock(&g_ws_mutex);

    if(g_ws_client_count >= MAX_WS_CLIENTS){
        pthread_mutex_unlock(&g_ws_mutex);
        return -1;
    }

    g_ws_clients[g_ws_client_count++] = client_fd;

    pthread_mutex_unlock(&g_ws_mutex);

    return 0;
}

void websocket_remove_client(int client_fd)
{
    pthread_mutex_lock(&g_ws_mutex);

    for(int i = 0; i < g_ws_client_count; i++){
        if(g_ws_clients[i] == client_fd){
            for(int j = i; j < g_ws_client_count - 1; j++){
                g_ws_clients[j] = g_ws_clients[j+1];
            }
            g_ws_client_count--;
            pthread_mutex_unlock(&g_ws_mutex);
            return;
        }
    }
    pthread_mutex_unlock(&g_ws_mutex);
}

static int event_to_json(const Event *event, char *buffer, size_t size)
{
    if(event == NULL || buffer == NULL){
        return -1;
    }
    snprintf(buffer, size, "{" "\"type\":%d,"
        "\"level\":%d,"
        "\"timestamp\":%lld,"
        "\"source\":\"%s\","
        "\"payload\":%s"
        "}",
        event->type,
        event->level,
        (long long)event->timestamp,
        event->source,
        event->payload);
        return 0;
}

int websocket_create_accept_key(const char *client_key, char *output, size_t output_size)   //这是一个解密代码
{
    //固定GUID，SHA1，Base64，Sec-WebSocket-Accept,使用openssl
    const char *guid = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    char combined[256];
    snprintf(combined, sizeof(combined), "%s%s", client_key, guid);
    unsigned char hash[SHA_DIGEST_LENGTH];

    SHA1((unsigned char *)combined, strlen(combined), hash);

    if(output_size < 32){
        return -1;
    }

    EVP_EncodeBlock((unsigned char *)output, hash, SHA_DIGEST_LENGTH);

    return 0;
}

static int get_websocket_key(const char *request, char *key, size_t size)
{
    const char *p = strstr(request, "Sec-WebSocket-Key:");
    if(p == NULL)  return -1;

    p += strlen("Sec-WebSocket-Key:");

    while(*p == ' ')
        p++;
    const char *end = strstr(p, "\r\n");

    if(end == NULL)
        return -1;
    
    size_t len = end - p;
    if(len >= size)
        return -1;

    memcpy(key, p, len);

    key[len] = '\0';

    return 0;
}

int websocket_handshake(int client_fd, const char *request)
{
    char key[128];
    if(get_websocket_key(request, key, sizeof(key)) < 0){
        return -1;
    }

    char accept_key[128];

    if(websocket_create_accept_key(key, accept_key, sizeof(accept_key)) < 0){
        return -1;
    }

    char response[512];

    int n = snprintf(response, sizeof(response),     //101状态码表示改用websocket协议
        "HTTP/1.1 101 Switching Protocols\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Accept: %s\r\n"
        "\r\n", accept_key);

    send(client_fd, response, n, 0);

    return 0;
}

int websocket_send_text(int client_fd, const char *text)    //websocket有自己的文本协议
{
    unsigned char frame[2048];
    size_t length = strlen(text);

    if(length >= 126){
        return -1;
    }
    frame[0] = 0x81;
    frame[1] = (unsigned char)length;

    memcpy(frame + 2, text, length);

    send(client_fd, frame, length + 2, 0);

    return 0;
}

void websocket_event_handler(const Event *event)
{
    if(event == NULL){
        return;
    }
    char json[512];
    if(event_to_json(event, json, sizeof(json)) < 0){
        return;
    }

    for(int i = 0; i < g_ws_client_count; i++){
        websocket_send_text(g_ws_clients[i], json);
    }
}
