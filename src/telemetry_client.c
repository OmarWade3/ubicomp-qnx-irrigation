#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <sys/neutrino.h>
#include <sys/dispatch.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "common.h"

int main(int argc,char**argv){
    const char *host = argc>1 ? argv[1] : "10.0.2.2";
    int coid; while((coid=name_open(BROKER_NAME,0))==-1) sleep(1);
    int s = socket(AF_INET,SOCK_DGRAM,0);
    struct sockaddr_in a; memset(&a,0,sizeof a);
    a.sin_family=AF_INET; a.sin_port=htons(5005);
    inet_pton(AF_INET,host,&a.sin_addr);
    for(;;){
        uint16_t req = MSG_GET_TELEM; telem_t t;
        if (MsgSend(coid,&req,sizeof req,&t,sizeof t) >= 0){
            char j[256];
            int n = snprintf(j,sizeof j,
              "{\"accepted\":%u,\"bad_chk\":%u,\"replay\":%u,\"ttl\":%u,\"soil\":%.1f}",
              t.accepted,t.rejected_chk,t.rejected_replay,t.rejected_ttl,t.last_soil);
            int r = sendto(s,j,n,0,(struct sockaddr*)&a,sizeof a);
            printf("sent %d bytes (r=%d)\n", n, r); fflush(stdout);;
        }
        sleep(1);
    }
}