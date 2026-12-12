#define _GNU_SOURCE
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include "shared.h"

void *actuator_thread(void *a){
    set_prio(50);
    for(;;){
        pthread_mutex_lock(&breach_mx);
        while(!breach) pthread_cond_wait(&breach_cv,&breach_mx);
        breach=0; uint64_t rel=g_release_ns;
        pthread_mutex_unlock(&breach_mx);

        pthread_mutex_lock(&state_lock);
        g_soil = 45.0f;                                    /* open valve */
        busy_ms(1);
        pthread_mutex_unlock(&state_lock);

        double lat_ms = (now_ns()-rel)/1e6;
        fprintf(wcet_log,"%llu,%.3f,%s\n",(unsigned long long)now_ns(),lat_ms,lat_ms>20.0?"MISS":"OK");
        fflush(wcet_log);
    }
    return NULL;
}

void *watchdog_thread(void *a){
    set_prio(45);
    for(;;){
        usleep(200000);
        uint64_t hb = g_sensor_hb;
        if (hb && now_ns() - hb > 500000000ULL)
            printf("WATCHDOG: sensor stalled %.0f ms\n", (now_ns()-hb)/1e6);
    }
    return NULL;
}