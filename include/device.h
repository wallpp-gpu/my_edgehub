#ifndef DEVICE_H
#define DEVICE_H

typedef enum
{
    DEVICE_IDLE,
    DEVICE_RUNNING,
    DEVICE_ERROR,
}DeviceStatus;

typedef struct 
{
    DeviceStatus status;
    int speed;

}Device;

void device_init(void);

int device_start(void);
int device_stop(void);
int device_set_speed(int speed);

void device_get_status_json(char *buffer, int size);


#endif