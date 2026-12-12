#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <signal.h>
#include <sched.h>
#include <errno.h>
#include <sys/neutrino.h>
#include <sys/siginfo.h>
#include <sys/dispatch.h>
#include "common.h"
#include "shared.h"

#define PULSE_TICK (_PULSE_CODE_MINAVAIL+1)
int fixed_mode = 0;
pthread_mutex_t state_lock;
static pthread_mutex_t seq_lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  breach_cv = PTHREAD_COND_INITIALIZER;
pthread_mutex_t breach_mx = PTHREAD_MUTEX_INITIALIZER;
volatile int breach = 0;
float g_soil = 40.0f;
static volatile uint32_t g_seq = 0;
volatile uint64_t g_release_ns;
static int broker_coid;
FILE *wcet_log;
static volatile uint64_t max_sensor_ns = 0;
const char *fault_mode = "";
volatile uint64_t g_sensor_hb = 0;
uint64_t now_ns(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec*1000000000ULL+t.tv_nsec; }
void busy_ms(int ms){ uint64_t e = now_ns()+ms*1000000ULL; while(now_ns()<e); }
void set_prio(int p){
    struct sched_param sp={.sched_priority=p};
    int r = pthread_setschedparam(pthread_self(),SCHED_FIFO,&sp);
    if (r) fprintf(stderr,"set_prio(%d) failed: %d\n",p,r);
}

static uint32_t next_seq(void){
    if (fixed_mode){ pthread_mutex_lock(&seq_lock); uint32_t s=++g_seq; pthread_mutex_unlock(&seq_lock); return s; }
    uint32_t tmp = g_seq; sched_yield(); g_seq = tmp+1; return g_seq;   /* RACE */
}

static void inject(sample_msg_t *m){
    static unsigned n = 0;
    if (!*fault_mode || ++n % 10) return;          /* every 10th sample */
    if (!strcmp(fault_mode,"chk")) { m->chk = chk_calc(m) ^ 0xFFFF; return; }
    if (!strcmp(fault_mode,"replay")) m->seq = 1;                 /* old sequence */
    else if (!strcmp(fault_mode,"ttl")) m->ts_ns -= 1000000000ULL; /* 1 s stale */
    m->chk = chk_calc(m);
}

static void *sensor_thread(void *a){
    set_prio(30);
    int chid = ChannelCreate(0);
    int coid = ConnectAttach(0,0,chid,_NTO_SIDE_CHANNEL,0);
    struct sigevent ev; SIGEV_PULSE_INIT(&ev,coid,30,PULSE_TICK,0);
    timer_t tid; timer_create(CLOCK_MONOTONIC,&ev,&tid);
    struct itimerspec its={{0,100000000},{0,100000000}};   /* 100 ms */
    timer_settime(tid,0,&its,NULL);
    struct _pulse p;
    for(;;){
        if (MsgReceive(chid,&p,sizeof p,NULL)!=0) continue;
        g_sensor_hb = now_ns();
        { static unsigned loops = 0;
          if (!strcmp(fault_mode,"stall") && ++loops == 100) sleep(2); }
        uint64_t t0 = now_ns();
        pthread_mutex_lock(&state_lock);
        g_soil += ((rand()%100)-55)/50.0f;
        if (rand()%50==0) g_soil = 5.0f;                   /* injected fault */
        float soil = g_soil;
        pthread_mutex_unlock(&state_lock);
        sample_msg_t m = {.type=MSG_SAMPLE,.seq=next_seq(),.ts_ns=now_ns(),
                          .soil=soil,.flow=1.2f,.pressure=3.1f};
        m.chk = chk_calc(&m);
        inject(&m);
        MsgSend(broker_coid,&m,sizeof m,NULL,0);
        if (soil < 20.0f){
            pthread_mutex_lock(&breach_mx);
            g_release_ns = now_ns(); breach=1;
            pthread_cond_signal(&breach_cv);
            pthread_mutex_unlock(&breach_mx);
        }
        uint64_t d = now_ns()-t0; 
        if (d > max_sensor_ns) max_sensor_ns = d;
    }
    return NULL;
}

static void *seq_racer(void *a){
    set_prio(30);
    for(;;){ next_seq(); usleep(20000); }
    return NULL;
}




int main(int argc,char**argv){
    fixed_mode = (argc>1 && !strcmp(argv[1],"fixed"));
    printf("mode: %s\n", fixed_mode?"FIXED":"BASELINE");
    pthread_mutexattr_t at; pthread_mutexattr_init(&at);
    pthread_mutexattr_setprotocol(&at, fixed_mode?PTHREAD_PRIO_INHERIT:PTHREAD_PRIO_NONE);
    pthread_mutex_init(&state_lock,&at);
    
    fault_mode = (argc>2) ? argv[2] : "";
    char fn[64];
    snprintf(fn,sizeof fn,"wcet_%s%s%s.csv", fixed_mode?"fixed":"baseline", *fault_mode?"_":"", fault_mode);
    wcet_log = fopen(fn,"w");

    fprintf(wcet_log,"t_ns,latency_ms,status\n");
    while((broker_coid=name_open(BROKER_NAME,0))==-1) sleep(1);
    pthread_t t[9];
    pthread_create(&t[0],0,sensor_thread,0);    pthread_create(&t[1],0,actuator_thread,0);
    pthread_create(&t[2],0,analytics_thread,0); pthread_create(&t[3],0,hog_thread,0);
    pthread_create(&t[4],0,seq_racer,0);        pthread_create(&t[5],0,watchdog_thread,0);
    pthread_create(&t[6],0,injector_thread,0);
    if (!strcmp(fault_mode,"deadlock")){
        pthread_create(&t[7],0,dl_thread1,0);
        pthread_create(&t[8],0,dl_thread2,0);
    }
    sleep(60);
    printf("sensor loop max: %.3f ms\n", max_sensor_ns/1e6);
    printf("done\n");
    return 0;
}