#include "lan.h"
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>

static int adresse(const char *commande,char *ip) {
    FILE *f=popen(commande,"r");
    if(!f) return 0;
    char ligne[64]="";
    if(fgets(ligne,sizeof ligne,f)) ligne[strcspn(ligne,"\r\n")]=0;
    pclose(f);
    struct in_addr a;
    if(inet_pton(AF_INET,ligne,&a)!=1) return 0;
    strcpy(ip,ligne);
    return 1;
}

void lan_detecter(Lan *l) {
    *l=(Lan){.controle=-1};
    if(getenv("WSL_INTEROP") &&
       adresse("ip -4 route show default | awk 'NR==1 {print $3}'",l->passerelle) &&
       adresse("ip -4 route get $(ip -4 route show default | awk 'NR==1 {print $3}') "
               "| awk 'NR==1 {for(i=1;i<NF;i++) if($i==\"src\") print $(i+1)}'",l->wsl) &&
       adresse("powershell.exe -NoProfile -ExecutionPolicy Bypass -File lan.ps1 -Detect",l->locale)) {
        if(strcmp(l->locale,l->wsl)) return;
    }
    l->passerelle[0]=0;
    struct ifaddrs *liste;
    if(!getifaddrs(&liste)) {
        for(struct ifaddrs *p=liste;p;p=p->ifa_next) {
            if(p->ifa_addr && p->ifa_addr->sa_family==AF_INET &&
               (p->ifa_flags&IFF_UP) && !(p->ifa_flags&IFF_LOOPBACK)) {
                inet_ntop(AF_INET,&((struct sockaddr_in *)p->ifa_addr)->sin_addr,l->locale,16);
                break;
            }
        }
        freeifaddrs(liste);
    }
}

void lan_arreter(Lan *l) {
    if(l->controle<0) return;
    close(l->controle);
    l->controle=-1;
    while(waitpid(l->pid,NULL,0)<0 && errno==EINTR) {}
}

/* Les adresses validees sont passees comme arguments, sans interpreteur de commandes. */
int lan_relayer(Lan *l,const Config *c,int fd) {
    struct sockaddr_in a;
    socklen_t taille=sizeof a;
    int entree[2],sortie[2];
    if(getsockname(fd,(struct sockaddr *)&a,&taille) || pipe(entree)) return 0;
    if(pipe(sortie)) { close(entree[0]); close(entree[1]); return 0; }
    char port[8],interne[8];
    snprintf(port,sizeof port,"%d",c->port);
    snprintf(interne,sizeof interne,"%u",ntohs(a.sin_port));
    l->pid=fork();
    if(l->pid==0) {
        dup2(entree[0],STDIN_FILENO);
        dup2(sortie[1],STDOUT_FILENO);
        close(entree[0]); close(entree[1]); close(sortie[0]); close(sortie[1]); close(fd);
        execlp("powershell.exe","powershell.exe","-NoProfile","-ExecutionPolicy","Bypass",
               "-File","lan.ps1","-LocalIP",l->locale,"-PeerIP",c->pairs[1].ip,
               "-WslIP",l->wsl,"-Port",port,"-Interne",interne,(char *)NULL);
        _exit(1);
    }
    close(entree[0]); close(sortie[1]);
    if(l->pid<0) { close(entree[1]); close(sortie[0]); return 0; }
    l->controle=entree[1];
    struct pollfd p={.fd=sortie[0],.events=POLLIN};
    char reponse[16]={0};
    int ok=poll(&p,1,10000)>0 && read(p.fd,reponse,sizeof reponse)>=5 && !memcmp(reponse,"READY",5);
    close(p.fd);
    if(!ok) lan_arreter(l);
    return ok;
}
