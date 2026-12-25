#ifndef LAN_H
#define LAN_H
#include "config.h"
typedef struct {
    char locale[16], passerelle[16], wsl[16];
    int controle, pid;
} Lan;
void lan_detecter(Lan *lan);
int lan_relayer(Lan *lan, const Config *config, int fd);
void lan_arreter(Lan *lan);
#endif
