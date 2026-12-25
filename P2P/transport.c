#define _POSIX_C_SOURCE 200809L
#include "transport.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
uint64_t temps_ms(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC,&ts); return (uint64_t)ts.tv_sec*1000+ts.tv_nsec/1000000; }
int nonbloquant(int fd) { int flags=fcntl(fd,F_GETFL); return flags>=0 && fcntl(fd,F_SETFL,flags|O_NONBLOCK)==0 && fd<FD_SETSIZE; }
int socket_nonbloquante(int type) { int fd=socket(AF_INET,type,0); if(fd>=0 && !nonbloquant(fd)) { close(fd); return -1; } return fd; }
int transport_ouvrir(Transport *t,const Config *c) {
    memset(t,0,sizeof *t); t->config=*c; t->fd=-1;
    for(int k=0;k<MAX_PAIRS;k++) { t->sorties[k].fd=-1; t->adresses[k].sin_family=AF_INET; t->adresses[k].sin_port=htons(c->pairs[k].port); inet_pton(AF_INET,c->pairs[k].ip,&t->adresses[k].sin_addr); }
    for(int k=0;k<ENTRANTS_MAX;k++) t->entrees[k].fd=-1;
    if(c->duplex && c->id==2) return 1;
    t->fd=socket_nonbloquante(c->mode==MODE_TCP?SOCK_STREAM:SOCK_DGRAM);
    if(t->fd<0) return 0;
    if(c->mode==MODE_TCP) { int oui=1; setsockopt(t->fd,SOL_SOCKET,SO_REUSEADDR,&oui,sizeof oui); }
    struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(c->port),.sin_addr.s_addr=htonl(INADDR_ANY)};
    if(c->relais) a.sin_port=0; /* Port interne libre choisi par Linux. */
    if(*c->interface) inet_pton(AF_INET,c->interface,&a.sin_addr);
    if(bind(t->fd,(struct sockaddr *)&a,sizeof a)<0 || (c->mode==MODE_TCP && listen(t->fd,MAX_PAIRS*2)<0)) { transport_fermer(t); return 0; }
    return 1;
}
void transport_fermer(Transport *t) {
    if(t->fd>=0) close(t->fd);
    t->fd=-1;
    for(int k=0;k<MAX_PAIRS;k++) { if(t->sorties[k].fd>=0) close(t->sorties[k].fd); t->sorties[k].fd=-1; }
    for(int k=0;k<ENTRANTS_MAX;k++) { if(t->entrees[k].fd>=0) close(t->entrees[k].fd); t->entrees[k].fd=-1; }
}
void transport_envoyer(Transport *t,int id,const char *s) { if(id==t->config.id || id<1 || id>t->config.total) return; if(t->config.mode==MODE_TCP) tcp_envoyer(t,id,s); else udp_envoyer(t,id,s); }
void transport_tick(Transport *t,uint64_t now,Reception cb,void *ctx) { if(t->config.mode==MODE_TCP) tcp_tick(t,now,cb,ctx); else udp_tick(t,cb,ctx); }
void transport_select(const Transport *t,fd_set *fds,int *max) {
    if(t->config.duplex) {
        int fd=t->sorties[2-t->config.id].fd;
        if(fd>=0) { FD_SET(fd,fds); if(fd>*max) *max=fd; }
        if(fd>=0) return;
    }
    if(t->fd>=0) { FD_SET(t->fd,fds); if(t->fd>*max) *max=t->fd; }
    if(t->config.mode==MODE_TCP) for(int k=0;k<ENTRANTS_MAX;k++) { int fd=t->entrees[k].fd; if(fd>=0) { FD_SET(fd,fds); if(fd>*max) *max=fd; } }
}
