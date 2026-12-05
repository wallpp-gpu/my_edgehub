#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>

#include "device.h"
#include "event.h"
#include "message_bus.h"
#include "event_center.h"
#include "event_worker.h"
#include "database.h"
#include "alert.h"

#include "plugin_manager.h"

#include "v3_server_bridge.h"

#define PORT 8080

static int ensure_directory(const char *path)
{
    if (mkdir(path, 0750) == 0) {
        return 0;
    }

    if (errno == EEXIST) {
        struct stat info;
        if (stat(path, &info) == 0 && S_ISDIR(info.st_mode)) {
            return 0;
        }
    }

    fprintf(stderr, "EdgeHub: cannot create or use directory '%s'\n", path);
    return -1;
}

int main(void)
{
    if (ensure_directory("data") < 0 || ensure_directory("storage") < 0) {
        return 1;
    }

    if(message_bus_init() < 0){
        return 1;
    }

    if(event_center_init() < 0){
        return 1;
    }

    if(database_init("data/edgehub.db") < 0){
        return 1;
    }

    alert_init();

    event_subscribe(EVENT_DEVICE_STARTED, database_event_handler);

    event_subscribe(EVENT_CPU_HIGH, database_event_handler);
    event_subscribe(EVENT_TEMP_HIGH, database_event_handler);

    plugin_manager_init();

    plugin_manager_load_directory("plugins");

    device_init();

    event_worker_start();
    //所有消费者和资源准备好以后，再启动 Worker

    int result = v3_server_start(PORT);

    plugin_manager_destroy();
    event_worker_stop();
    message_bus_destroy();
    event_center_destroy();
    database_close();

    return result;
}
