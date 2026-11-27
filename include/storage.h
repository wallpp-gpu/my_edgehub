#ifndef STORAGE_H
#define STORAGE_H

#include <stddef.h>

int storage_get_file_list_json(char *buffer, size_t size); //遍历文件名
int storage_read_file(const char *filename, char *buffer, size_t buffer_size);

int storage_save_file(const char *filename, const char *data, size_t size);
int storage_open_write(const char *filename);


#endif