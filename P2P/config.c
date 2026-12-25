#include "config.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void config_defaut(Config *c) {
    *c=(Config){.mode=MODE_LOCAL,.id=1,.port=5000,.joueurs=2,.nombre=10,.total=2};
    strcpy(c->session,"partie1");
}
int config_nombre(const char *s,int min,int max,int *out) {
    char *fin; long n;
    if(!s || !*s) return 0;
    for(const char *p=s;*p;p++) if(!isdigit((unsigned char)*p)) return 0;
    errno=0; n=strtol(s,&fin,10);
    if(errno || *fin || n<min || n>max) return 0;
    *out=(int)n; return 1;
}
int config_pair(Config *c,const char *s) {
    char tmp[96]; struct in_addr a; int id,port;
    if(strlen(s)>=sizeof tmp) return 0;
    strcpy(tmp,s); char *at=strchr(tmp,'@'); if(!at) return 0; *at++=0;
    char *sep=strchr(at,':'); if(!sep) return 0; *sep++=0;
    if(!config_nombre(tmp,1,MAX_PAIRS,&id) || !config_nombre(sep,1,65535,&port) ||
       inet_pton(AF_INET,at,&a)!=1 || a.s_addr==0 || c->pairs[id-1].id) return 0;
    AdressePair *p=&c->pairs[id-1]; p->id=id; p->port=port; strcpy(p->ip,at);
    return 1;
}
int config_valide(const Config *c,char *e,unsigned n) {
#define ERREUR(s) do { snprintf(e,n,"%s",s); return 0; } while(0)
    if(c->nombre<1 || c->nombre>MAX_ALLUMETTES || c->joueurs<2 || c->joueurs>MAX_JOUEURS) ERREUR("Nombre de joueurs ou d'allumettes invalide");
    if(c->duplex && (c->mode!=MODE_TCP || c->total!=2)) ERREUR("Duplex : TCP avec deux joueurs uniquement");
    if(c->mode==MODE_LOCAL) return 1;
    if(c->mode!=MODE_TCP && c->mode!=MODE_UDP) ERREUR("Mode invalide");
    if(c->total<c->joueurs || c->total>MAX_PAIRS || c->id<1 || c->id>c->total || c->port<1 || c->port>65535) ERREUR("Identifiant, port ou nombre de pairs invalide");
    if(!c->session[0] || strlen(c->session)>=TAILLE_SESSION) ERREUR("Session invalide");
    for(const char *p=c->session;*p;p++) if(!isalnum((unsigned char)*p) && *p!='_' && *p!='-') ERREUR("Session : lettres, chiffres, _ ou -");
    for(int k=0;k<MAX_PAIRS;k++) {
        const AdressePair *p=&c->pairs[k];
        if(k+1==c->id || k>=c->total) { if(p->id) ERREUR("Pair local ou hors liste"); continue; }
        if(p->id!=k+1) ERREUR("Indiquez tous les autres pairs (IDs consecutifs)");
        for(int l=0;l<k;l++) if(c->pairs[l].id && p->port==c->pairs[l].port && !strcmp(p->ip,c->pairs[l].ip)) ERREUR("Deux pairs ont la meme adresse");
    }
    return 1;
#undef ERREUR
}
