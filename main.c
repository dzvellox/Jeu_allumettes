#include "P2P/lan.h"
#include "Allumette/alumette.h"
#include "IHM/ihm.h"
#include "P2P/p2p.h"
#include <unistd.h>
#include <inttypes.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>

static int mode_console(void)
{
    Jeu jeu; int nombre=10, prise, c;
    printf("Combien d'allumettes (1-%d) ? ",MAX_ALLUMETTES);
    if(scanf("%d",&nombre)!=1 || !jeu_initialiser(&jeu,nombre)) {
        jeu_initialiser(&jeu,10);
        while((c=getchar())!='\n' && c!=EOF) {}
    }
    while(!jeu.gagnant) {
        printf("\nIl reste %d allumette(s).\n",jeu.restantes);
        for(int k=0;k<jeu.restantes;k++) printf("| ");
        printf("\nJoueur %d, combien prenez-vous (1, 2 ou 3) ? ",jeu.joueur);
        if(scanf("%d",&prise)!=1) {
            if(feof(stdin)) return 0;
            while((c=getchar())!='\n' && c!=EOF) {}
            puts("Entrez un entier."); continue;
        }
        if(!jeu_jouer(&jeu,jeu.joueur,prise)) puts("Prise invalide.");
    }
    printf("Joueur %d a gagne !\n",jeu.gagnant);
    return 0;
}

static void aide(const char *nom) {
    printf("Usage : %s [--local | --tcp | --udp] [options]\n",nom);
    puts("Sans option : menu graphique. --console : jeu local terminal.\n"
         "--id N --port N --peer ID@IPv4:PORT (repeter pour chaque pair)\n"
         "--players N --matches N --total N --session NOM --headless\n"
         "--duplex : en TCP a deux, seul J1 ecoute et J2 se connecte.\n"
         "--headless : mode reseau terminal pour les tests ; saisir 1, 2, 3 ou q.");
}
static int lire_args(int argc,char **argv,Config *c,int *headless) {
    int total=0; config_defaut(c);
    for(int k=1;k<argc;k++) {
        const char *a=argv[k];
        if(!strcmp(a,"--tcp")) c->mode=MODE_TCP;
        else if(!strcmp(a,"--udp")) c->mode=MODE_UDP;
        else if(!strcmp(a,"--local")) c->mode=MODE_LOCAL;
        else if(!strcmp(a,"--headless")) *headless=1;
        else if(!strcmp(a,"--duplex")) c->duplex=1;
        else {
            if(k+1>=argc) return 0;
            const char *v=argv[++k];
            if(!strcmp(a,"--id")) { if(!config_nombre(v,1,MAX_PAIRS,&c->id)) return 0; }
            else if(!strcmp(a,"--port")) { if(!config_nombre(v,1,65535,&c->port)) return 0; }
            else if(!strcmp(a,"--players")) { if(!config_nombre(v,2,MAX_JOUEURS,&c->joueurs)) return 0; }
            else if(!strcmp(a,"--matches")) { if(!config_nombre(v,1,MAX_ALLUMETTES,&c->nombre)) return 0; }
            else if(!strcmp(a,"--total")) { if(!config_nombre(v,2,MAX_PAIRS,&total)) return 0; }
            else if(!strcmp(a,"--session")) { if(strlen(v)>=sizeof c->session) return 0; strcpy(c->session,v); }
            else if(!strcmp(a,"--peer")) { if(!config_pair(c,v)) return 0; }
            else return 0;
        }
    }
    if(c->mode!=MODE_LOCAL) { c->total=1; for(int k=0;k<MAX_PAIRS;k++) if(c->pairs[k].id) c->total++; if(total) c->total=total; }
    if(*headless && c->mode==MODE_LOCAL) return 0;
    return 1;
}
int main(int argc,char **argv) {
    if(argc==2 && !strcmp(argv[1],"--console")) return mode_console();
    if(argc==2 && !strcmp(argv[1],"--help")) { aide(argv[0]); return 0; }
    Config c; int headless=0;
    if(!lire_args(argc,argv,&c,&headless)) { aide(argv[0]); return 1; }
    char erreur[128];
    if(!config_valide(&c,erreur,sizeof erreur)) { fprintf(stderr,"%s\n",erreur); return 1; }
    IHM *ihm=headless?NULL:ihm_ouvrir();
    if(!headless && !ihm) { fprintf(stderr,"Impossible d'ouvrir X11. Activez WSLg/X11 ou utilisez --console / --headless.\n"); return 1; }
    Lan lan={.controle=-1};
    int menu=argc==1;
    if(menu) lan_detecter(&lan);
    erreur[0]=0;
    int code=0;
    do {
        if(menu && !ihm_configurer(ihm,&c,lan.locale,erreur)) break;
        erreur[0]=0;
        if(ihm) ihm_nombre_initial(ihm,c.nombre);
        Jeu jeu; jeu_initialiser_multi(&jeu,c.nombre,c.joueurs);
        P2P reseau; int en_reseau=c.mode!=MODE_LOCAL;
        Config interne=c;
        if(menu && c.duplex && c.id==1 && *lan.passerelle) {
            interne.relais=1;
            strcpy(interne.interface,lan.wsl);
            strcpy(interne.pairs[1].ip,lan.passerelle);
        }
        if(en_reseau && !p2p_ouvrir(&reseau,&interne,&jeu)) {
            snprintf(erreur,sizeof erreur,"IP locale indisponible ou port %d occupé.",c.port);
            if(menu) continue;
            fprintf(stderr,"%s\n",erreur); code=1; break;
        }
        if(interne.relais && !lan_relayer(&lan,&c,reseau.transport.fd)) {
            p2p_fermer(&reseau);
            strcpy(erreur,"Relais indisponible. Vérifiez votre IP et le port.");
            continue;
        }
        menu=0;
        if(headless) { setvbuf(stdin,NULL,_IONBF,0); setvbuf(stdout,NULL,_IOLBF,0); }
        char statut[128]="Joueurs sur ce PC", ancien[128]="";
        VueIHM vue={.jeu=&jeu,.joueur_local=en_reseau?(c.id<=c.joueurs?c.id:-1):0,.autoriser_coup=!en_reseau,.autoriser_rejouer=!en_reseau,.mode=c.mode==MODE_TCP?"MODE P2P TCP":c.mode==MODE_UDP?"MODE P2P UDP":"MODE LOCAL",.statut=statut};
        if(vue.joueur_local==-1) vue.mode=c.mode==MODE_TCP?"SPECTATEUR TCP":"SPECTATEUR UDP";
        char adresse[32];
        if(c.duplex && (c.id==2 || *c.interface)) {
            snprintf(adresse,sizeof adresse,"%s:%d",c.id==1?c.interface:c.pairs[0].ip,
                     c.id==1?c.port:c.pairs[0].port);
            vue.adresse=adresse;
            vue.mode=c.id==1?"HÔTE  /  TCP":"INVITÉ  /  TCP";
        }
        int fd=headless?STDIN_FILENO:ihm_fd(ihm), fini=0; unsigned ancien_tour=(unsigned)-1; int ancien_coup=-1, ancien_reste=-1;
        if(fd<0 || fd>=FD_SETSIZE) { if(en_reseau) p2p_fermer(&reseau); lan_arreter(&lan); code=1; break; }
        while(!fini) {
            if(en_reseau) { p2p_tick(&reseau); p2p_statut(&reseau,statut,sizeof statut); vue.autoriser_coup=p2p_peut_jouer(&reseau);
                if(c.duplex && !strncmp(statut,"Attente",7))
                    snprintf(statut,sizeof statut,c.id==1?"En attente de %s":"Connexion à %s",c.pairs[2-c.id].ip);
            }
            if(ancien_tour!=jeu.tour || ancien_reste!=jeu.restantes || ancien_coup!=vue.autoriser_coup || strcmp(ancien,statut)) {
                if(ihm) ihm_afficher(ihm,&vue);
                if(headless) printf("STATE tour=%u restantes=%d joueur=%d gagnant=%d pret=%d synchro=%d hash=%08" PRIx32 " | %s\n",jeu.tour,jeu.restantes,jeu.joueur,jeu.gagnant,vue.autoriser_coup,p2p_synchronise(&reseau),reseau.hashes[jeu.tour],statut);
                ancien_tour=jeu.tour; ancien_reste=jeu.restantes; ancien_coup=vue.autoriser_coup; strcpy(ancien,statut);
            }
            while(ihm && !fini && ihm_evenements_en_attente(ihm)) {
                ActionIHM a=ihm_evenement(ihm,&vue);
                if(a.type==IHM_QUITTER) fini=1;
                else if(a.type==IHM_MENU) {
                    fini=menu=1;
                } else if(a.type==IHM_PRENDRE) {
                    if(en_reseau) { p2p_jouer(&reseau,a.valeur); vue.autoriser_coup=p2p_peut_jouer(&reseau); }
                    else { int j=jeu.joueur; if(jeu_jouer(&jeu,j,a.valeur)) snprintf(statut,sizeof statut,"J%d a pris %d batonnet(s)",j,a.valeur); }
                    ihm_afficher(ihm,&vue);
                } else if(a.type==IHM_REJOUER && !en_reseau && jeu_initialiser_multi(&jeu,a.valeur,c.joueurs)) { snprintf(statut,sizeof statut,"Nouvelle partie locale"); ihm_afficher(ihm,&vue); }
            }
            if(fini) break;
            fd_set lecture; FD_ZERO(&lecture); FD_SET(fd,&lecture); int max=fd;
            if(en_reseau) transport_select(&reseau.transport,&lecture,&max);
            struct timeval delai={.tv_sec=0,.tv_usec=50000};
            int r=select(max+1,&lecture,NULL,NULL,en_reseau?&delai:NULL);
            if(r<0) { if(errno==EINTR) continue; perror("select"); code=1; break; }
            if(headless && r>0 && FD_ISSET(fd,&lecture)) {
                char ligne[64]; if(!fgets(ligne,sizeof ligne,stdin) || ligne[0]=='q') fini=1;
                else { ligne[strcspn(ligne,"\r\n")]=0; int prise; if(!config_nombre(ligne,1,3,&prise) || !p2p_jouer(&reseau,prise)) puts("REFUS action locale"); }
            }
        }
        if(en_reseau) p2p_fermer(&reseau);
        lan_arreter(&lan);
        if(menu && argc!=1 && !*lan.locale) lan_detecter(&lan);
    } while(menu);
    if(ihm) ihm_fermer(ihm);
    return code;
}
