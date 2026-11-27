#include <stdio.h>

#include "alert.h"
#include "event_center.h"
#include "event_worker.h"
#include "message_bus.h"

#define CPU_WARNING_THRESHOLD 85.0
#define CPU_RECOVERY_THRESHOLD 75.0

#define TEMP_WARNING_THRESHOLD 75.0
#define TEMP_RECOVERY_THRESHOLD 65.0

static int cpu_alert_active = 0;
static int temp_alert_active = 0;

int alert_init(void)
{
    event_subscribe(EVENT_SYSTEM_STATUS, alert_event_handler);
    return 0;
}

void alert_event_handler(const Event *event)
{
    if(event == NULL){
        return;
    }

    if(event->type != EVENT_SYSTEM_STATUS){
        return;
    }

    double cpu = 0.0;
    double temperature = 0.0;

    if(sscanf(event->payload,"{\"cpu\":%lf,\"temperature\":%lf}", &cpu, &temperature) != 2){
        return;
    }

    if(cpu > CPU_WARNING_THRESHOLD){
        if(!cpu_alert_active){
            cpu_alert_active = 1;

        Event alert_event = {0};
        alert_event.type = EVENT_CPU_HIGH;
        alert_event.level = EVENT_LEVEL_WARNING;
        alert_event.timestamp = time(NULL);

        snprintf(alert_event.source, sizeof(alert_event.source), "alert_engine");

        snprintf(alert_event.payload, sizeof(alert_event.payload), "{" "\"cpu\":%.1f," "\"message\":\"CPU usage too high\"" "}", cpu);

        message_bus_publish(&alert_event);
        }
        else if(cpu < CPU_RECOVERY_THRESHOLD){
            cpu_alert_active = 0;
        }
    }

    if(temperature > TEMP_WARNING_THRESHOLD){
        if(!temp_alert_active){
            temp_alert_active = 1;
            Event alert_event = {0};
            alert_event.type = EVENT_TEMP_HIGH;
            alert_event.level = EVENT_LEVEL_CRITIAL;
            alert_event.timestamp = time(NULL);

            snprintf(alert_event.source, sizeof(alert_event.source), "alert_engine");

            snprintf(alert_event.payload, sizeof(alert_event.payload), "{" "\"temperature\":%.1f," "\"message\":\"Temperature usage too high\"" "}", temperature);

            message_bus_publish(&alert_event);
        }
        else if(TEMP_RECOVERY_THRESHOLD){
            temp_alert_active = 0;
        }
    }
}