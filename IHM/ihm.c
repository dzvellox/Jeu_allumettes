#include "ihm.h"
#include <X11/Xlib.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 980
#define H 660
#define N 15
typedef struct { int x,y,w,h; } Rect;
enum { FOND, VERT, PAPIER, BORD, GRIS, PALE, ROUGE, BOIS, MENTHE, CORAIL, OMBRE, DORE, NC };
enum { PETIT, NORMAL, GRAS, TITRE, GRAND, NF };
enum { LOCAL, HOTE, INVITE, EXPERT };
enum { ID, PORT, JOUEURS, NOMBRE, SESSION, TOTAL, PAIR, IP=13, DISTANT };
struct IHM {
    Display *d; Window fenetre; GC gc; Pixmap tampon; Atom fermer;
    XftDraw *dessin; XftFont *fonts[NF]; XftColor couleurs[NC];
    int nombre,mode,udp,details;
    char v[N][64];
};
static int dedans(Rect r,int x,int y) { return x>=r.x && x<r.x+r.w && y>=r.y && y<r.y+r.h; }
static void couleur(IHM *i,int c) { XSetForeground(i->d,i->gc,i->couleurs[c].pixel); }
static void rect(IHM *i,Rect r,int c) {
    couleur(i,c); XFillRectangle(i->d,i->tampon,i->gc,r.x,r.y,r.w,r.h);
}
static void rond(IHM *i,int x,int y,int r,int c) {
    couleur(i,c); XFillArc(i->d,i->tampon,i->gc,x-r,y-r,2*r,2*r,0,360*64);
}
static void bloc(IHM *i,Rect a,int r,int c) {
    rect(i,(Rect){a.x+r,a.y,a.w-2*r,a.h},c);
    rect(i,(Rect){a.x,a.y+r,a.w,a.h-2*r},c);
    for(int x=0;x<2;x++) for(int y=0;y<2;y++)
        rond(i,a.x+r+x*(a.w-2*r),a.y+r+y*(a.h-2*r),r,c);
}
static void trait(IHM *i,int x,int y,int u,int v,int ep,int c) {
    couleur(i,c);
    XSetLineAttributes(i->d,i->gc,ep,LineSolid,CapRound,JoinRound);
    XDrawLine(i->d,i->tampon,i->gc,x,y,u,v);
}
static int largeur(IHM *i,const char *s,int f) {
    XGlyphInfo g;
    XftTextExtentsUtf8(i->d,i->fonts[f],(const FcChar8*)s,strlen(s),&g);
    return g.xOff;
}
static void texte(IHM *i,int x,int y,const char *s,int c,int f) {
    XftDrawStringUtf8(i->dessin,&i->couleurs[c],i->fonts[f],x,y,(const FcChar8*)s,strlen(s));
}
static void centre(IHM *i,Rect a,const char *s,int c,int f) {
    XftFont *p=i->fonts[f];
    texte(i,a.x+(a.w-largeur(i,s,f))/2,a.y+(a.h+p->ascent-p->descent)/2,s,c,f);
}
static void bouton(IHM *i,Rect a,const char *s,int fond,int encre) {
    bloc(i,a,11,fond); centre(i,a,s,encre,GRAS);
}
static void montrer(IHM *i) {
    XCopyArea(i->d,i->tampon,i->fenetre,i->gc,0,0,W,H,0,0); XFlush(i->d);
}
IHM *ihm_ouvrir(void) {
    static const char *hex[]={"#f6f1e7","#103f3b","#fffef9","#d4ded7","#536b65","#e7f1e9",
        "#ba3926","#f6c982","#baf1ce","#ff714c","#24554e","#ffce68"};
    const char *fonts[]={"sans:pixelsize=14","sans:pixelsize=16","sans:bold:pixelsize=16",
                         "sans:bold:pixelsize=24","sans:bold:pixelsize=34"};
    IHM *i=calloc(1,sizeof *i);
    if(!i) return NULL;
    Display *d=i->d=XOpenDisplay(NULL);
    if(!d) { free(i); return NULL; }
    int e=DefaultScreen(d);
    Visual *vis=DefaultVisual(d,e); Colormap cm=DefaultColormap(d,e);
    for(int k=0;k<NC;k++) XftColorAllocName(d,vis,cm,hex[k],&i->couleurs[k]);
    i->fenetre=XCreateSimpleWindow(d,RootWindow(d,e),20,20,W,H,0,0,i->couleurs[FOND].pixel);
    i->gc=XCreateGC(d,i->fenetre,0,NULL);
    i->tampon=XCreatePixmap(d,i->fenetre,W,H,DefaultDepth(d,e));
    i->dessin=XftDrawCreate(d,i->tampon,vis,cm);
    for(int k=0;k<NF;k++) {
        i->fonts[k]=XftFontOpenName(d,e,fonts[k]);
        if(!i->fonts[k]) { ihm_fermer(i); return NULL; }
    }
    XStoreName(d,i->fenetre,"Les Allumettes");
    XSizeHints hints={0}; hints.flags=PMinSize|PMaxSize; hints.min_width=hints.max_width=W; hints.min_height=hints.max_height=H;
    XSetWMNormalHints(d,i->fenetre,&hints);
    i->fermer=XInternAtom(d,"WM_DELETE_WINDOW",False);
    XSetWMProtocols(d,i->fenetre,&i->fermer,1);
    XSelectInput(d,i->fenetre,ExposureMask|ButtonPressMask|KeyPressMask);
    const char *init[]={"1","5050","2","10","partie1","2","2@127.0.0.1:5001"};
    for(int k=0;k<=PAIR;k++) strcpy(i->v[k],init[k]);
    XMapWindow(d,i->fenetre); XFlush(d);
    return i;
}
void ihm_nombre_initial(IHM *i,int nombre) { i->nombre=nombre; }
void ihm_fermer(IHM *i) {
    for(int k=0;k<NF;k++) if(i->fonts[k]) XftFontClose(i->d,i->fonts[k]);
    XftDrawDestroy(i->dessin);
    XFreePixmap(i->d,i->tampon); XFreeGC(i->d,i->gc);
    XDestroyWindow(i->d,i->fenetre); XCloseDisplay(i->d); free(i);
}
int ihm_fd(const IHM *i) { return ConnectionNumber(i->d); }
int ihm_evenements_en_attente(IHM *i) { return XPending(i->d); }

static void illustration(IHM *i) {
    rond(i,174,128,88,OMBRE);
    for(int k=-2;k<=2;k++) {
        int x=174+34*k,y=66+10*abs(k);
        trait(i,174+9*k,174,x,y,10,BOIS);
        trait(i,x-2*k,y+6,x+k,y-4,17,CORAIL);
        rond(i,x-2,y-3,3,DORE);
    }
    bloc(i,(Rect){99,132,150,78},8,BOIS);
    bloc(i,(Rect){99,140,150,75},8,CORAIL);
    bloc(i,(Rect){111,150,126,55},6,VERT);
    centre(i,(Rect){111,150,126,55},"1 · 2 · 3",DORE,TITRE);
    for(int k=-1;k<=1;k+=2) {
        int x=174+k*99,y=k==1?148:110;
        trait(i,x-7,y,x+7,y,3,DORE); trait(i,x,y-7,x,y+7,3,DORE);
    }
}
static Rect onglet(int k) { return (Rect){44,302+k*63,260,52}; }
static const Rect quitter={44,558,260,48}, lancer={391,550,520,57};
static const Rect tcp={391,166,156,42},udp={557,166,156,42},suite={723,166,188,42};
static Rect champ(IHM *i,int k) {
    if(i->mode==EXPERT) {
        if(k>=PAIR) return (Rect){391+269*((k-PAIR)%2),251+67*((k-PAIR)/2),251,36};
        return (Rect){391+269*(k%2),263+91*(k/2),251,46};
    }
    if(i->mode==LOCAL) return (Rect){391,236+118*(k-JOUEURS),520,62};
    if(k==IP || k==DISTANT) return (Rect){391,k==IP?199:290,520,49};
    if(k==PORT) return (Rect){391,385,200,48};
    if(k==NOMBRE) return (Rect){608,385,303,48};
    return (Rect){391,199,520,48};
}
static int actif(IHM *i,int k) {
    if(i->mode==LOCAL) return k==JOUEURS || k==NOMBRE;
    if(i->mode==EXPERT) return i->details ? k>=PAIR && k<IP : k<PAIR;
    return k==PORT || k==NOMBRE || k==DISTANT || (i->mode==HOTE && k==IP);
}
static int compteur(IHM *i,int k) { return i->mode!=EXPERT && (k==NOMBRE || k==JOUEURS); }
static Rect pas(Rect a,int plus) { return (Rect){plus?a.x+a.w-a.h+5:a.x+5,a.y+5,a.h-10,a.h-10}; }
static void formulaire(IHM *i,int focus,int selection,const char *erreur) {
    static const char *titres[]={"Sur ce PC","Héberger","Rejoindre","Mode avancé"};
    static const char *entetes[]={"Partie locale","Créer une partie","Rejoindre une partie","Réseau avancé"};
    static const char *aide[]={"Passez-vous le clavier à chaque tour.","Donnez votre IP et le port au joueur 2.",
        "Entrez l’adresse du joueur qui héberge.","Joueurs et spectateurs en connexion directe."};
    static const char *actions[]={"Commencer la partie","Ouvrir la partie","Se connecter","Lancer la partie"};
    const char *labels[]={"Mon identifiant","Port local","Joueurs (2 à 8)","Allumettes (1 à 60)","Session","Total avec spectateurs"};
    rect(i,(Rect){0,0,W,H},FOND);
    bloc(i,(Rect){22,22,304,616},25,VERT);
    illustration(i);
    centre(i,(Rect){22,222,304,50},"Les Allumettes",PAPIER,TITRE);
    for(int k=0;k<4;k++) {
        Rect r=onglet(k);
        if(k==i->mode) bloc(i,r,13,MENTHE);
        int c=k==i->mode?VERT:PAPIER;
        int x=r.x+29,y=r.y+26;
        if(!k) {
            for(int j=-1;j<=1;j+=2) { rond(i,x+j*6,y-5,4,c); trait(i,x+j*6-3,y+5,x+j*6+3,y+5,5,c); }
        } else if(k==1) {
            trait(i,x-8,y,x+8,y,3,c); trait(i,x,y-8,x,y+8,3,c);
        } else if(k==2) {
            trait(i,x-9,y,x+8,y,3,c); for(int j=-1;j<=1;j+=2) trait(i,x+1,y+7*j,x+8,y,3,c);
        } else for(int j=-1;j<=1;j++) {
            trait(i,x-9,y+7*j,x+9,y+7*j,2,c); rond(i,x+(j?4:-4),y+7*j,3,c);
        }
        texte(i,r.x+57,y+6,titres[k],c,GRAS);
    }
    bouton(i,quitter,"Quitter",OMBRE,PAPIER);
    bloc(i,(Rect){346,22,612,616},25,PAPIER);
    texte(i,391,77,i->mode==LOCAL?"AUTOUR DE LA TABLE":i->mode==EXPERT?"P2P   /   TCP ET UDP":"RÉSEAU LOCAL   /   DUO",GRIS,PETIT);
    texte(i,391,121,entetes[i->mode],VERT,GRAND);
    texte(i,391,151,aide[i->mode],GRIS,NORMAL);
    if(i->mode==EXPERT) {
        bouton(i,tcp,"TCP",i->udp?PALE:VERT,i->udp?VERT:PAPIER);
        bouton(i,udp,"UDP",i->udp?VERT:PALE,i->udp?PAPIER:VERT);
        bouton(i,suite,i->details?"← Réglages":"Adresses →",MENTHE,VERT);
    } else if(i->mode==INVITE) {
        bloc(i,(Rect){391,185,520,63},12,PALE);
        texte(i,408,211,"Vous êtes le joueur 2",VERT,GRAS);
        texte(i,408,233,"Choisissez le même port et le même nombre d’allumettes.",GRIS,PETIT);
    }
    for(int k=0;k<N;k++) if(actif(i,k)) {
        Rect a=champ(i,k); char label[80];
        if(k==IP) strcpy(label,"Mon adresse IPv4");
        else if(k==DISTANT) strcpy(label,i->mode==HOTE?"IPv4 du joueur 2":"IPv4 de l’hôte");
        else if(k>=PAIR) snprintf(label,sizeof label,"Pair %d   ·   ID@IPv4:port",k-PAIR+1);
        else strcpy(label,k==PORT && i->mode!=EXPERT?"Port TCP":labels[k]);
        texte(i,a.x,a.y-9,label,VERT,i->mode==EXPERT?PETIT:GRAS);
        bloc(i,a,10,k==focus?VERT:BORD);
        bloc(i,(Rect){a.x+2,a.y+2,a.w-4,a.h-4},8,k==focus&&selection?PALE:PAPIER);
        const char *s=i->v[k];
        if(compteur(i,k)) {
            if(strlen(s)>3) s="…";
            bouton(i,pas(a,0),"−",PALE,VERT); bouton(i,pas(a,1),"+",PALE,VERT);
            centre(i,a,s,VERT,TITRE);
        } else {
            while(*s && largeur(i,s,GRAS)>a.w-28) s++;
            int y=a.y+a.h/2+6;
            if(!*s && k==DISTANT && focus!=k) texte(i,a.x+14,y,"Ex. 192.168.1.25",GRIS,NORMAL);
            texte(i,a.x+14,y,s,VERT,GRAS);
            int x=a.x+14+largeur(i,s,GRAS);
            if(focus==k) trait(i,x,y-17,x,y+3,2,CORAIL);
        }
    }
    if(i->mode==LOCAL) {
        bloc(i,(Rect){391,449,520,58},12,PALE);
        texte(i,408,473,"Retirez 1, 2 ou 3 allumettes à chaque tour.",VERT,NORMAL);
        texte(i,408,495,"Qui prend la dernière gagne !",VERT,GRAS);
    } else if(i->mode!=EXPERT) {
        texte(i,391,473,"Chaque joueur utilise son propre PC sur le même réseau.",GRIS,PETIT);
        texte(i,391,497,i->mode==HOTE?"Le joueur 1 commence dès que les deux PC sont connectés.":"L’hôte doit ouvrir la partie avant votre premier coup.",GRIS,PETIT);
    }
    texte(i,391,533,erreur,ROUGE,PETIT);
    bouton(i,lancer,actions[i->mode],VERT,PAPIER);
    montrer(i);
}

static int valide_ip(const char *s) {
    struct in_addr a;
    return inet_pton(AF_INET,s,&a)==1 && a.s_addr!=0 && (ntohl(a.s_addr)>>24)<224;
}
static int lire(IHM *i,Config *c,char *locale,char *err) {
    char (*v)[64]=i->v;
    config_defaut(c);
    if(!config_nombre(v[NOMBRE],1,60,&c->nombre)) { strcpy(err,"Choisissez entre 1 et 60 allumettes."); return 0; }
    if((i->mode==LOCAL || i->mode==EXPERT) && !config_nombre(v[JOUEURS],2,8,&c->joueurs)) {
        strcpy(err,"Choisissez entre 2 et 8 joueurs."); return 0;
    }
    if(i->mode==LOCAL) return 1;
    c->mode=MODE_TCP;
    if(!config_nombre(v[PORT],1,65535,&c->port)) { strcpy(err,"Le port doit être compris entre 1 et 65535."); return 0; }
    if(i->mode==EXPERT) {
        if(i->udp) c->mode=MODE_UDP;
        if(!config_nombre(v[ID],1,8,&c->id) || !config_nombre(v[TOTAL],2,8,&c->total) ||
           strlen(v[SESSION])>=sizeof c->session) { strcpy(err,"Vérifiez l’identifiant, le total et la session."); return 0; }
        strcpy(c->session,v[SESSION]);
        for(int k=PAIR;k<IP;k++) if(*v[k] && !config_pair(c,v[k])) {
            snprintf(err,128,"Pair %d invalide ou en double. Exemple : 2@192.168.1.25:5050",k-PAIR+1); return 0;
        }
    } else {
        if(!valide_ip(v[DISTANT])) { strcpy(err,"Saisissez une adresse IPv4 valide pour l’autre PC."); return 0; }
        if(i->mode==HOTE) {
            if(!valide_ip(v[IP])) { strcpy(err,"Vérifiez votre adresse IPv4 locale."); return 0; }
            strcpy(locale,v[IP]); strcpy(c->interface,locale);
        }
        c->duplex=1; c->id=i->mode==HOTE?1:2;
        strcpy(c->session,"AllumettesLAN");
        AdressePair *p=&c->pairs[2-c->id];
        p->id=3-c->id; p->port=c->port; strcpy(p->ip,v[DISTANT]);
    }
    return config_valide(c,err,128);
}
static void saisir(char *s,const char *buf,int taille,int *selection) {
    int n=strlen(s);
    for(int k=0;k<taille;k++) if(buf[k]>=33 && buf[k]<=126) {
        if(*selection) { n=0; *selection=0; }
        if(n<63) s[n++]=buf[k];
    }
    s[n]=0;
}
int ihm_configurer(IHM *i,Config *c,char *locale,const char *erreur) {
    if(!*i->v[IP]) strcpy(i->v[IP],locale);
    int focus=-1,selection=0;
    char err[128]; snprintf(err,sizeof err,"%s",erreur);
    Atom presse=XInternAtom(i->d,"CLIPBOARD",False);
    Atom contenu=XInternAtom(i->d,"ALLUMETTES_TEXTE",False);
    for(;;) {
        formulaire(i,focus,selection,err);
        XEvent x; XNextEvent(i->d,&x);
        int valider=0;
        if(x.type==ClientMessage && (Atom)x.xclient.data.l[0]==i->fermer) return 0;
        if(x.type==ButtonPress && x.xbutton.button==Button1) {
            int u=x.xbutton.x,y=x.xbutton.y;
            focus=-1; err[0]=0;
            if(dedans(quitter,u,y)) return 0;
            for(int k=0;k<4;k++) if(dedans(onglet(k),u,y)) i->mode=k;
            if(i->mode==EXPERT) {
                if(dedans(tcp,u,y)) i->udp=0;
                if(dedans(udp,u,y)) i->udp=1;
                if(dedans(suite,u,y)) i->details=!i->details;
            }
            for(int k=0;k<N;k++) if(actif(i,k) && dedans(champ(i,k),u,y)) {
                Rect a=champ(i,k); focus=k; selection=1;
                if(compteur(i,k)) for(int j=0;j<2;j++) if(dedans(pas(a,j),u,y)) {
                    int min=k==NOMBRE?1:2,max=k==NOMBRE?60:8,n=min;
                    config_nombre(i->v[k],min,max,&n);
                    if(j && n<max) n++;
                    if(!j && n>min) n--;
                    snprintf(i->v[k],64,"%d",n);
                }
            }
            valider=dedans(lancer,u,y);
        } else if(x.type==SelectionNotify && x.xselection.property==contenu && focus>=0) {
            Atom type; int format; unsigned long n,reste; unsigned char *data=NULL;
            if(XGetWindowProperty(i->d,i->fenetre,contenu,0,64,True,AnyPropertyType,&type,&format,&n,&reste,&data)==Success &&
               format==8 && n<64 && !reste) saisir(i->v[focus],(char*)data,n,&selection);
            if(data) XFree(data);
        } else if(x.type==KeyPress) {
            KeySym k; char buf[32]; int l=XLookupString(&x.xkey,buf,sizeof buf,&k,NULL);
            if(k==XK_Escape) return 0;
            if(k==XK_Return || k==XK_KP_Enter) valider=1;
            else if(k==XK_Tab || k==XK_ISO_Left_Tab) {
                int dir=(x.xkey.state&ShiftMask)?-1:1;
                if(focus<0 && dir>0 && (i->mode==INVITE || i->mode==HOTE)) focus=IP-1;
                if(focus<0 && dir<0) focus=0;
                do { focus=(focus+dir+N)%N; } while(!actif(i,focus));
                selection=1;
            } else if(focus>=0) {
                char *s=i->v[focus]; size_t n=strlen(s); err[0]=0;
                if(x.xkey.state&ControlMask) {
                    if(k==XK_a || k==XK_A) selection=1;
                    if(k==XK_v || k==XK_V) XConvertSelection(i->d,presse,XInternAtom(i->d,"UTF8_STRING",False),contenu,i->fenetre,CurrentTime);
                } else if(k==XK_BackSpace || k==XK_Delete) {
                    if(selection) s[0]=0; else if(n) s[n-1]=0;
                    selection=0;
                } else saisir(s,buf,l,&selection);
            }
        }
        if(valider && lire(i,c,locale,err)) {
            if(i->mode==HOTE) formulaire(i,-1,0,"Ouverture de la partie…");
            return 1;
        }
    }
}

static const Rect menu={790,25,156,45},moins={674,496,44,44},plus={888,496,44,44},rejouer={674,556,258,54};
static Rect prise(int k) { return (Rect){674+k*90,359,78,67}; }
static int permis(const VueIHM *v,int p) {
    return v->autoriser_coup && jeu_coup_valide(v->jeu,v->jeu->joueur,p);
}
void ihm_afficher(IHM *i,const VueIHM *v) {
    const Jeu *j=v->jeu; char buf[128];
    rect(i,(Rect){0,0,W,H},FOND);
    texte(i,34,58,"Les Allumettes",VERT,GRAND);
    bouton(i,menu,"← Menu",PAPIER,VERT);
    bloc(i,(Rect){24,94,604,542},24,VERT);
    snprintf(buf,sizeof buf,"%d sur %d",j->restantes,j->initial);
    texte(i,56,153,buf,PAPIER,GRAND);
    texte(i,56,182,"Allumettes restantes",MENTHE,NORMAL);
    snprintf(buf,sizeof buf,"Tour %u",j->tour+!j->gagnant);
    centre(i,(Rect){465,126,133,44},buf,MENTHE,GRAS);
    bloc(i,(Rect){56,204,540,8},4,OMBRE);
    if(j->restantes) bloc(i,(Rect){56,204,540*j->restantes/j->initial,8},4,DORE);
    int cols=j->initial<=12?j->initial:12,rows=(j->initial+cols-1)/cols;
    int dy=rows==1?198:320/rows;
    for(int k=0;k<j->initial;k++) {
        int n=j->initial-k/cols*cols; if(n>cols) n=cols;
        int x=326+(2*(k%cols)-n+1)*22;
        int y=392+(2*(k/cols)-rows+1)*dy/2;
        int h=(dy-36)/2;
        trait(i,x,y-h,x,y+h,10,k<j->restantes?BOIS:OMBRE);
        trait(i,x,y-h-5,x,y-h+5,18,k<j->restantes?CORAIL:OMBRE);
        if(k<j->restantes) rond(i,x-2,y-h-5,3,DORE);
    }
    if(j->gagnant) {
        snprintf(buf,sizeof buf,"Victoire du joueur %d !",j->gagnant);
        centre(i,(Rect){24,330,604,100},buf,DORE,GRAND);
    }
    centre(i,(Rect){24,563,604,45},"Prenez 1, 2 ou 3 allumettes. La dernière fait gagner !",PAPIER,NORMAL);
    bloc(i,(Rect){650,94,306,542},24,PAPIER);
    texte(i,674,141,v->mode,GRIS,PETIT);
    snprintf(buf,sizeof buf,j->gagnant?"Joueur %d gagne":"Joueur %d",j->gagnant?j->gagnant:j->joueur);
    texte(i,674,194,buf,VERT,TITRE);
    if(v->joueur_local>0) snprintf(buf,sizeof buf,"Vous jouez en J%d",v->joueur_local);
    else snprintf(buf,sizeof buf,"%d joueurs",j->joueurs);
    texte(i,674,227,buf,GRIS,NORMAL);
    snprintf(buf,sizeof buf,"%s",v->statut);
    char *suite=NULL;
    if(largeur(i,buf,PETIT)>256) {
        suite=strchr(buf+15,' ');
        if(suite) *suite++=0;
    }
    texte(i,674,268,buf,VERT,PETIT);
    if(suite) texte(i,674,289,suite,VERT,PETIT);
    texte(i,674,341,"Combien en prendre ?",VERT,GRAS);
    for(int k=0;k<3;k++) {
        int ok=permis(v,k+1);
        bloc(i,prise(k),13,ok?DORE:PALE);
        snprintf(buf,sizeof buf,"%d",k+1);
        centre(i,prise(k),buf,ok?VERT:GRIS,TITRE);
    }
    if(v->autoriser_rejouer) {
        texte(i,674,482,"Prochaine partie",GRIS,PETIT);
        bouton(i,moins,"−",PALE,VERT); bouton(i,plus,"+",PALE,VERT);
        snprintf(buf,sizeof buf,"%d allumettes",i->nombre);
        centre(i,(Rect){718,496,170,44},buf,VERT,GRAS);
        bouton(i,rejouer,"Rejouer",VERT,PAPIER);
    } else {
        bloc(i,(Rect){674,478,258,103},14,PALE);
        if(v->adresse) {
            texte(i,690,515,v->joueur_local==1?"Adresse à partager":"Adresse de l’hôte",GRIS,PETIT);
            texte(i,690,548,v->adresse,VERT,GRAS);
        } else {
            texte(i,690,515,"Pour relancer une partie,",GRIS,NORMAL);
            texte(i,690,548,"revenez au menu.",VERT,GRAS);
        }
    }
    montrer(i);
}
ActionIHM ihm_evenement(IHM *i,const VueIHM *v) {
    XEvent e; ActionIHM a={IHM_RIEN,0};
    XNextEvent(i->d,&e);
    if(e.type==ClientMessage && (Atom)e.xclient.data.l[0]==i->fermer) a.type=IHM_QUITTER;
    else if(e.type==Expose && e.xexpose.count==0) ihm_afficher(i,v);
    else if(e.type==ButtonPress && e.xbutton.button==Button1) {
        int x=e.xbutton.x,y=e.xbutton.y;
        if(dedans(menu,x,y)) a.type=IHM_MENU;
        for(int k=0;k<3;k++) if(dedans(prise(k),x,y) && permis(v,k+1)) a=(ActionIHM){IHM_PRENDRE,k+1};
        if(v->autoriser_rejouer && dedans(rejouer,x,y)) a=(ActionIHM){IHM_REJOUER,i->nombre};
        if(v->autoriser_rejouer) {
            if(dedans(moins,x,y) && i->nombre>1) { i->nombre--; ihm_afficher(i,v); }
            if(dedans(plus,x,y) && i->nombre<MAX_ALLUMETTES) { i->nombre++; ihm_afficher(i,v); }
        }
    } else if(e.type==KeyPress) {
        KeySym k=XLookupKeysym(&e.xkey,0);
        if(k==XK_Escape) a.type=IHM_MENU;
        else if(k>=XK_1 && k<=XK_3 && permis(v,k-XK_1+1)) a=(ActionIHM){IHM_PRENDRE,k-XK_1+1};
        else if((k==XK_r||k==XK_R) && v->autoriser_rejouer) a=(ActionIHM){IHM_REJOUER,i->nombre};
    }
    return a;
}
