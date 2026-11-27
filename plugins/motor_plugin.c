#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "device_plugin.h"

typedef struct 
{
    int running;
    int speed;
}MotorData;

static int motor_init(DevicePlugin *plugin)
{
    MotorData *data = malloc(sizeof(MotorData));

    if(data == NULL){
        return -1;
    }
    data->running = 0;
    data->speed = 0;

    plugin->private_data = data;

    return 0;
}

static int motor_start(DevicePlugin *plugin)
{
    MotorData *data = plugin->private_data;

    if(data == NULL){
        return -1;
    }

    data->running = 1;
    
    return 0;
}

static int motor_stop(DevicePlugin *plugin)
{
    MotorData *data = plugin->private_data;

    if(data == NULL){
        return -1;
    }

    data->running  = 0;
    data->speed = 0;

    return 0;
}

static int motor_set_value(DevicePlugin *plugin, int value)
{
    MotorData *data = plugin->private_data;

    if(data == NULL){
        return -1;
    }

    if(value < 0 || value > 100){
        return -1;
    }

    data->speed = value;

    return 0;
}

static int motor_get_status(DevicePlugin *plugin, char *buffer, size_t size)
{
    MotorData *data = plugin->private_data;

    if(data == NULL){
        return -1;
    }

    snprintf(buffer, size, "{" "\"running\":%s," "\"speed\":%d" "}", data->running ? "true":"false", data->speed);
    return 0;
}

static void motor_destroy(DevicePlugin *plugin)
{
    if(plugin == NULL){
        return;
    }
    free(plugin->private_data);

    plugin->private_data = NULL;
}

DevicePlugin *create_plugin(void)
{
    DevicePlugin *plugin = calloc(1, sizeof(DevicePlugin));

    if(plugin == NULL){
        return NULL;
    }
    snprintf(plugin->name, sizeof(plugin->name), "motor");

    plugin->init = motor_init;

    plugin->start = motor_start;

    plugin->stop = motor_stop;

    plugin->set_value = motor_set_value;

    plugin->get_status = motor_get_status;

    plugin->destroy = motor_destroy;

    return plugin;
}