#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>

#include <unistd.h>
#include <limits.h>

#include "system_monitor.h"

int get_system_status(char *buffer, size_t size)
{
    char hostname[HOST_NAME_MAX];
    struct sysinfo info;
    
    if(gethostname(hostname, sizeof(hostname)) < 0){
        perror("gethostname");
        return -1;
    }

    if(sysinfo(&info) < 0){
        perror("sysinfo");
        return -1;
    }

    snprintf(
        buffer,
        size, 
        "{"
        "\"hostname\":\"%s\","
        "\"uptime\":\"%ld\","
        "\"status\":\"online\""
        "}",
        hostname,              //获取主机名
        info.uptime);          //获取系统运行时间
    return 0;
}

int read_cpu_stat(CpuStat *stat)
{
    FILE *fp = fopen("/proc/stat", "r");
    if(fp == NULL){
        perror("fopen /proc/stat");
        return -1;
    }
    unsigned long long user, nice, system;
    unsigned long long idle, iowait;
    unsigned long long irq, softirq, steal;

    fscanf(fp, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &user, &nice, &system, &idle, &iowait, &irq, &softirq, &steal);
    fclose(fp);
    stat->total = user + nice + system + idle + iowait + irq + softirq + steal;
    stat->idle = idle + iowait;
    return 0;
}

double get_cpu_usage(void)
{
    CpuStat first;
    CpuStat second;
    
    if(read_cpu_stat(&first) < 0){
        return -1.0;
    }

    usleep(100000);

    if(read_cpu_stat(&second) < 0){
        return -1.0;
    }

    unsigned long long total_diff = second.total - first.total;
    unsigned long long idle_diff = second.idle - first.idle;

    if(total_diff == 0){
        return 0.0;
    }
    return (1.0 - (double)idle_diff / total_diff) * 100.0;
}

int get_memory_info(unsigned long *total_mb, unsigned long *used_mb)
{
    FILE *fp = fopen("/proc/meminfo", "r");
    if(fp == NULL){
        perror("fopen /proc/meminfo");
        return -1;
    }
    char key[64];
    unsigned long value;
    char unit[16];

    unsigned long total_kb = 0;
    unsigned long idle_kb = 0;

    while (fscanf(fp, "%63s %lu %15s", key, &value, unit) == 3){
        if(strcmp(key, "MemTotal:") == 0){
            total_kb = value;
        }
        else if(strcmp(key, "MemAvailable:") == 0){
            idle_kb = value;
        }
        if(total_kb && idle_kb){
            break;
        }
    }

    fclose(fp);
    *total_mb = total_kb / 1024;
    *used_mb = (total_kb - idle_kb) /1024;
    return 0;
}

double get_temperature(void)
{
    FILE *fp = fopen("/sys/class/thermal/thermal_zone0/temp", "r");
    if(fp == NULL){
        return -1.0;
    }

    long temp;
    fscanf(fp, "%ld", &temp);
    fclose(fp);
    return temp / 1000.0;
}

int get_system_json(char *buffer, size_t size)
{
    double cpu_usage;
    double temperature;

    unsigned long memory_total;
    unsigned long memory_used;

    struct sysinfo info;
    cpu_usage = get_cpu_usage();
    temperature = get_temperature();
    if(get_memory_info(&memory_total, &memory_used) < 0){
        return -1;
    }
    if(sysinfo(&info) < 0){                //sysinfo函数是一次性调用linux系统信息函数，信息在info结构体中
        return -1;
    }
    snprintf(buffer, size, "{"
        "\"cpu_usage\":%.1f,"
        "\"memory_used_mb\":%lu,"
        "\"memory_total_mb\":%lu,"
        "\"temperature_c\":%.1f,"
        "\"uptime\":%ld"
        "}",
        cpu_usage,
        memory_used,
        memory_total,
        temperature,
        info.uptime);
    return 0;
}