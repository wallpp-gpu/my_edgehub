#ifndef PLUGIN_MANAGER_H      //负责加载，保存，查找，卸载插件
#define PLUGIN_MANAGER_H

#include "device_plugin.h"

#define MAX_PLUGINS 16

int plugin_manager_init(void);

int plugin_manager_load(const char *path);

int plugin_manager_load_directory(const char *directory);

DevicePlugin *plugin_manager_get(const char *name);

void plugin_manager_destroy(void);

#endif