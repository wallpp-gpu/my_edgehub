#ifndef SYSTEM_MONITOR_H
#define SYSTEM_MONITOR_H

#include <stddef.h>

typedef struct
{
    unsigned long long total;
    unsigned long long idle;
}CpuStat;

int get_system_status(char *buffer, size_t size);
int read_cpu_stat(CpuStat *stat);
double get_cpu_usage(void);
int get_memory_info(unsigned long *total_mb, unsigned long *used_mb);
double get_temperature(void);
int get_system_json(char *buffer, size_t size);

#endif