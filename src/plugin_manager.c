#include <stdio.h>
#include <string.h>
#include <dlfcn.h>
#include <dirent.h>
#include <stdlib.h>

#include "plugin_manager.h"

typedef struct
{
    void *handle;       //handle是打开插件地址，包含路径，如dlopen(path, rtld_now)
    DevicePlugin *plugin;
}LoadedPlugin;

typedef DevicePlugin *(*CreatePluginFunc)(void);  //一个函数，没有参数，返回deviceplugin

static LoadedPlugin g_plugins[MAX_PLUGINS];

static int g_plugin_count = 0;

int plugin_manager_init(void)
{
    memset(g_plugins, 0, sizeof(g_plugins));

    g_plugin_count = 0;

    return 0;
}

int plugin_manager_load(const char *path)  //加载插件
{
    if(g_plugin_count >= MAX_PLUGINS){
        return -1;
    }

    void *handle = dlopen(path, RTLD_NOW);    //取出加载动态库

    if(handle == NULL){
        fprintf(stderr, "dlopen failed: %s\n", dlerror());
        return -1;
    }
    dlerror();

    CreatePluginFunc create_plugin = (CreatePluginFunc)dlsym(handle, "create_plugin");  //搜索create_plugin,返回函数地址
    //这是插件入口
    const char *error = dlerror();

    if(error != NULL){
        fprintf(stderr, "dlsym failed: %s\n", error);

        dlclose(handle);

        return -1;
    }

    DevicePlugin *plugin = create_plugin();

    if(plugin == NULL){
        dlclose(handle);
        return -1;
    }

    if(plugin->init != NULL){
        if(plugin->init(plugin) < 0){
            free(plugin);
            dlclose(handle);

            return -1;
        }
    }

    g_plugins[g_plugin_count].handle = handle;

    g_plugins[g_plugin_count].plugin = plugin;

    g_plugin_count++;

    printf("Loaded plugin: %s\n", plugin->name);

    return 0;
}

int plugin_manager_load_directory(const char *directory)      //自动遍历目录
{
    DIR *dir = opendir(directory);

    if(dir == NULL){
        perror("opendir");
        return -1;
    }

    struct dirent *entry;

    while((entry = readdir(dir)) != NULL){
        if(strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0){
            continue;
        }

        const char *ext = strrchr(entry->d_name, '.');

        if(ext == NULL){
            continue;
        }

        if(strcmp(ext, ".so") != 0){
            continue;
        }

        char path[512];

        snprintf(path, sizeof(path), "%s/%s", directory, entry->d_name);

        plugin_manager_load(path);
    }

    closedir(dir);

    return 0;
}

DevicePlugin *plugin_manager_get(const char *name)    //按名字获取插件
{
    for(int i = 0; i < g_plugin_count; i++){
        DevicePlugin *plugin = g_plugins[i].plugin;

        if(plugin != NULL && strcmp(plugin->name, name) == 0){
            return plugin;
        }
    }

    return NULL;
}

void plugin_manager_destroy(void)     //先plugin, 再handle
{
    for(int i = 0; i < g_plugin_count; i++){
        DevicePlugin *plugin = g_plugins[i].plugin;

        if(plugin != NULL){
            if(plugin->destroy != NULL){
                plugin->destroy(plugin);
            }

            free(plugin);

            g_plugins[i].plugin = NULL;
        }

        if(g_plugins[i].handle != NULL){
            dlclose(g_plugins[i].handle);

            g_plugins[i].handle = NULL;
        }
    }

    g_plugin_count = 0;
}