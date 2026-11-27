#include "system_monitor.h"
#include "device.h"
#include "event.h"
#include "message_bus.h"
#include "event_center.h"
#include "event_worker.h"
#include "storage.h"
#include "database.h"
#include "alert.h"

#include "plugin_manager.h"
#include "device_plugin.h"

#include "v3_server_bridge.h"

#define PORT 8080

int main(void)
{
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

    event_subscribe(EVENT_CPU_HIGH, alert_event_handler);
    event_subscribe(EVENT_TEMP_HIGH, alert_event_handler);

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