#ifndef DEVICE_PLUGIN_H
#define DEVICE_PLUGIN_H

#include <stddef.h>

#define DEVICE_PLUGIN_NAME_SIZE 64

typedef struct DevicePlugin DevicePlugin;

struct DevicePlugin
{
    char name[DEVICE_PLUGIN_NAME_SIZE];

    int (*init)(DevicePlugin *plugin);

    int (*start)(DevicePlugin *plugin);

    int (*stop)(DevicePlugin *plugin);

    int (*set_value)(DevicePlugin *plugin, int value);

    int (*get_status)(DevicePlugin *plugin, char *buffer, size_t size);

    void (*destroy)(DevicePlugin *plugin);

    void *private_data;
};


#endif