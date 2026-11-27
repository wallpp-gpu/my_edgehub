#include <stdio.h>
#include <string.h>
#include <dirent.h>           //目录操作头文件 /打开/读取/遍历目录名
#include <fcntl.h>
#include <unistd.h>

#include "storage.h"

#define STORAGE_DIR "storage"

static int is_safe_filename(const char *filename)   //防止路径穿越
{
    if(strstr(filename, "..") != NULL){       //查找字符串
        return 0;
    }
    if(strchr(filename, '/') != NULL){        //查找字符
        return 0;
    }
    return 1;
}

int storage_open_write(const char *filename)
{
    if(!is_safe_filename(filename)){
        return -1;
    }
    char path[512];

    snprintf(path, sizeof(path), "%s/%s", STORAGE_DIR, filename);

    return open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
}

int storage_get_file_list_json(char *buffer, size_t size)     //获取文件名，并写json
{
    DIR *dir;
    struct dirent *entry;

    dir = opendir(STORAGE_DIR);       //读取目录文件名列表

    if(dir == NULL){
        perror("opendir");
        return -1;
    }

    size_t used = 0;
    used += snprintf(buffer + used, size - used, "{\"files\":[");

    int first = 1;

    while((entry = readdir(dir)) != NULL){       //遍历目录项
        if(strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0){
            continue;
        }
        if(!first){
            used += snprintf(buffer + used, size - used, ",");

        }
        used += snprintf(buffer + used, size - used, "\"%s\"", entry->d_name);    //写入文件名
        first = 0;
        if(used >= size){
            closedir(dir);
            return -1;
        }
    }
    snprintf(buffer + used, size - used, "]}");
    closedir(dir);
    return 0;
}

int storage_read_file(const char *filename, char *buffer, size_t buffer_size)    //读取文件
{
    if(!is_safe_filename(filename)){
        return -1;
    }

    char path[512];
    snprintf(path, sizeof(path), "%s/%s", STORAGE_DIR, filename);

    int fd = open(path, O_RDONLY);

    if(fd < 0){
        perror("open");
        return -1;
    }
    ssize_t n = read(fd, buffer, buffer_size);

    close(fd);

    if(n < 0){
        perror("read");
        return -1;
    }
    return (int)n;
}

int storage_save_file(const char *filename, const char *data, size_t size)
{
    if(!is_safe_filename(filename)){
        return -1;
    }

    char path[512];

    snprintf(path, sizeof(path), "%s/%s", STORAGE_DIR, filename);

    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);  //存在就清空重新写

    if(fd < 0){
        perror("open");
        return -1;
    }

    size_t written = 0;

    while(written < size){      //类似write_all函数，保证全部写入
        ssize_t n = write(fd, data + written, size - written);

        if(n <= 0){
            perror("write");
            close(fd);
            return -1;
        }
        written += n;
    }

    close(fd);
    return 0;
}