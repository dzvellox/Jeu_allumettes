#include "transport.h"
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>
static void deconnecter(SortieTCP *s,uint64_t now) { if(s->fd>=0) close(s->fd); *s=(SortieTCP){.fd=-1,.prochain=now+300}; }
void tcp_envoyer(Transport *t,int id,const char *msg) {
    SortieTCP *s=&t->sorties[id-1]; size_t n=strlen(msg);
    if(s->fd<0 || s->connexion) return; /* Le protocole reemet les messages utiles. */
    if(s->envoye) { memmove(s->file,s->file+s->envoye,s->longueur-s->envoye); s->longueur-=s->envoye; s->envoye=0; }
    if(n<=sizeof s->file-s->longueur) { memcpy(s->file+s->longueur,msg,n); s->longueur+=n; }
}
static int lire(int fd,EntreeTCP *e,Reception cb,void *ctx) {
    char buf[2048]; ssize_t n=recv(fd,buf,sizeof buf,0);
    if(n<=0) return n<0 && (errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR);
    for(ssize_t p=0;p<n;p++) {
        if(buf[p]=='\n') {
            e->ligne[e->longueur]=0;
            if(e->longueur) cb(ctx,e->ligne,e->ip,0);
            e->longueur=0;
        } else if(buf[p]==0 || e->longueur>=MESSAGE_MAX-1) return 0;
        else e->ligne[e->longueur++]=buf[p];
    }
    return 1;
}
static void sorties(Transport *t,uint64_t now,Reception cb,void *ctx) {
    for(int k=0;k<t->config.total;k++) {
        if(k+1==t->config.id) continue;
        SortieTCP *s=&t->sorties[k];
        if(s->fd<0 && t->config.duplex && t->config.id==1) {
            struct sockaddr_in addr; socklen_t len=sizeof addr;
            int fd=accept(t->fd,(struct sockaddr *)&addr,&len);
            if(fd<0) continue;
            if(addr.sin_addr.s_addr!=t->adresses[k].sin_addr.s_addr || !nonbloquant(fd)) {
                close(fd); continue;
            }
            s->fd=fd;
        } else if(s->fd<0 && now>=s->prochain) {
            s->fd=socket_nonbloquante(SOCK_STREAM); s->prochain=now+300;
            if(s->fd<0) continue;
            int r=connect(s->fd,(struct sockaddr *)&t->adresses[k],sizeof(struct sockaddr_in));
            if(r<0 && errno!=EINPROGRESS) { deconnecter(s,now); continue; }
            s->connexion=r<0; s->prochain=now+3000;
        }
        if(s->fd<0) continue;
        if(s->connexion) {
            struct pollfd p={.fd=s->fd,.events=POLLOUT};
            if(poll(&p,1,0)>0) { int err=0; socklen_t len=sizeof err; if(getsockopt(s->fd,SOL_SOCKET,SO_ERROR,&err,&len)<0 || err) { deconnecter(s,now); continue; } s->connexion=0; }
            else { if(now>=s->prochain) deconnecter(s,now); continue; }
        }
        if(t->config.duplex) {
            /* Le descripteur appartient a la sortie, seule la ligne est tamponnee ici. */
            EntreeTCP *e=&t->entrees[0];
            e->ip=t->adresses[k].sin_addr.s_addr;
            if(!lire(s->fd,e,cb,ctx)) { e->longueur=0; deconnecter(s,now); continue; }
        } else {
            char ch; ssize_t r=recv(s->fd,&ch,1,MSG_PEEK);
            if(r>=0 || (errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR)) { deconnecter(s,now); continue; }
        }
        if(s->envoye<s->longueur) {
            ssize_t n=send(s->fd,s->file+s->envoye,s->longueur-s->envoye,MSG_NOSIGNAL);
            if(n>0) s->envoye+=(size_t)n;
            else if(n<0 && errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR) deconnecter(s,now);
        }
        if(s->envoye==s->longueur) s->envoye=s->longueur=0;
    }
}
void tcp_tick(Transport *t,uint64_t now,Reception cb,void *ctx) {
    sorties(t,now,cb,ctx);
    if(t->config.duplex) return;
    for(int a=0;a<ENTRANTS_MAX;a++) {
        struct sockaddr_in addr; socklen_t len=sizeof addr;
        int fd=accept(t->fd,(struct sockaddr *)&addr,&len); if(fd<0) break;
        int k=0; while(k<ENTRANTS_MAX && t->entrees[k].fd>=0) k++;
        int connu=0; for(int j=0;j<t->config.total;j++) if(j+1!=t->config.id && t->adresses[j].sin_addr.s_addr==addr.sin_addr.s_addr) connu=1;
        if(k==ENTRANTS_MAX || !connu || !nonbloquant(fd)) { close(fd); continue; }
        t->entrees[k]=(EntreeTCP){.fd=fd,.ip=addr.sin_addr.s_addr};
    }
    for(int k=0;k<ENTRANTS_MAX;k++) {
        EntreeTCP *e=&t->entrees[k]; if(e->fd<0) continue;
        if(!lire(e->fd,e,cb,ctx)) { close(e->fd); e->fd=-1; }
    }
}
