#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>
#include <sys/neutrino.h>
#include <sys/dispatch.h>
#include "common.h"

static uint64_t now_ns(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec*1000000000ULL+t.tv_nsec; }
static uint64_t max_ns = 0; 
static unsigned cnt = 0;
int main(void){
    name_attach_t *att = name_attach(NULL,BROKER_NAME,0);
    if(!att){ perror("name_attach"); return 1; }
    printf("broker ready\n"); fflush(stdout);
    telem_t tel = {0}; uint32_t last_seq = 0;
    union { uint16_t type; struct _pulse pulse; sample_msg_t s; } msg;
    for(;;){
        int rcvid = MsgReceive(att->chid,&msg,sizeof msg,NULL);
        if (rcvid == 0){
            if (msg.pulse.code == _PULSE_CODE_DISCONNECT) ConnectDetach(msg.pulse.scoid);
            continue;
        }
        if (rcvid < 0) continue;
        if (msg.type == _IO_CONNECT){ MsgReply(rcvid,EOK,NULL,0); continue; }  /* needed for name_open */
        uint64_t t0 = now_ns();
        if (msg.type == MSG_SAMPLE){
            int status = 0;
            if (msg.s.chk != chk_calc(&msg.s))            { tel.rejected_chk++;    status = 1; }
            else if (msg.s.seq <= last_seq)               { tel.rejected_replay++; status = 2; }
            else if (now_ns() - msg.s.ts_ns > TTL_NS)     { tel.rejected_ttl++;    status = 3; }
            if (!status){ last_seq = msg.s.seq; tel.accepted++; tel.last_soil = msg.s.soil; }
            MsgReply(rcvid,status,NULL,0);
            uint64_t d = now_ns()-t0; 
            if (d > max_ns) max_ns = d; 
            if (++cnt % 100 == 0) { 
                printf("broker max: %.3f ms\n", max_ns/1e6); 
                fflush(stdout); 
            }
        } else if (msg.type == MSG_GET_TELEM){
            MsgReply(rcvid,EOK,&tel,sizeof tel);
        } else MsgError(rcvid,ENOSYS);
    }
}