#pragma once
#include <stdio.h>
#include <stdint.h>
#include <pthread.h>

extern int fixed_mode;
extern const char *fault_mode;
extern pthread_mutex_t state_lock, breach_mx;
extern pthread_cond_t breach_cv;
extern volatile int breach;
extern volatile uint64_t g_release_ns;
extern volatile uint64_t g_sensor_hb;
extern float g_soil;
extern FILE *wcet_log;

uint64_t now_ns(void);
void busy_ms(int ms);
void set_prio(int p);

void *actuator_thread(void *a);
void *watchdog_thread(void *a);
void *analytics_thread(void *a);
void *hog_thread(void *a);
void *injector_thread(void *a);
void *dl_thread1(void *a);
void *dl_thread2(void *a);