#ifndef CONFIG_H
#define CONFIG_H
#include "Allumette/alumette.h"
#define MAX_PAIRS MAX_JOUEURS
#define TAILLE_SESSION 32
typedef enum { MODE_LOCAL, MODE_TCP, MODE_UDP } Mode;
typedef struct { int id; char ip[16]; int port; } AdressePair;
typedef struct {
    Mode mode; int id, port, joueurs, nombre, total, duplex;
    char session[TAILLE_SESSION];
    char interface[16];
    int relais;
    AdressePair pairs[MAX_PAIRS]; /* index = id - 1; entree locale inutilisee */
} Config;
void config_defaut(Config *c);
int config_pair(Config *c, const char *s);
int config_valide(const Config *c, char *erreur, unsigned taille);
int config_nombre(const char *s, int min, int max, int *out);
#endif
