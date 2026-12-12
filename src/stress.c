#define _GNU_SOURCE
#include <stdio.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <pthread.h>
#include "shared.h"

void *analytics_thread(void *a){
    set_prio(10);
    for(;;){
        pthread_mutex_lock(&state_lock);
        busy_ms(8);                       /* short critical section */
        pthread_mutex_unlock(&state_lock);
        usleep(2000);
    }
    return NULL;
}

void *hog_thread(void *a){
    set_prio(35);
    for(;;){ usleep(100000); busy_ms(150); }   /* medium-priority CPU load */
    return NULL;
}

/* Breach injector: signals the actuator without taking state_lock */
void *injector_thread(void *a){
    set_prio(40);
    for(;;){
        usleep(1000000);                  /* one breach per second */
        pthread_mutex_lock(&breach_mx);
        g_release_ns = now_ns(); breach = 1;
        pthread_cond_signal(&breach_cv);
        pthread_mutex_unlock(&breach_mx);
    }
    return NULL;
}

static pthread_mutex_t dl_a = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t dl_b = PTHREAD_MUTEX_INITIALIZER;

static int timed_lock(pthread_mutex_t *m){
    struct timespec ts; clock_gettime(CLOCK_REALTIME,&ts); ts.tv_sec += 1;
    return pthread_mutex_timedlock(m,&ts);
}

void *dl_thread1(void *a){          /* always locks A then B */
    set_prio(20);
    for(;;){
        pthread_mutex_lock(&dl_a);
        usleep(100000);
        if (timed_lock(&dl_b) == ETIMEDOUT){
            printf("DEADLOCK detected: T1 holds A, timed out waiting for B\n"); fflush(stdout);
            pthread_mutex_unlock(&dl_a); sleep(1); continue;
        }
        pthread_mutex_unlock(&dl_b); pthread_mutex_unlock(&dl_a);
        sleep(1);
    }
    return NULL;
}

void *dl_thread2(void *a){          /* baseline: B then A (opposite order); fixed: A then B */
    set_prio(20);
    pthread_mutex_t *first  = fixed_mode ? &dl_a : &dl_b;
    pthread_mutex_t *second = fixed_mode ? &dl_b : &dl_a;
    for(;;){
        pthread_mutex_lock(first);
        usleep(100000);
        if (timed_lock(second) == ETIMEDOUT){
            printf("DEADLOCK detected: T2 holds %s, timed out waiting for %s\n",
                   fixed_mode?"A":"B", fixed_mode?"B":"A"); fflush(stdout);
            pthread_mutex_unlock(first); sleep(1); continue;
        }
        pthread_mutex_unlock(second); pthread_mutex_unlock(first);
        sleep(1);
    }
    return NULL;
}