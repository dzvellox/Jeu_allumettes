#ifndef IHM_H
#define IHM_H
#include "Allumette/alumette.h"
#include "P2P/config.h"

typedef struct IHM IHM;
typedef enum { IHM_RIEN, IHM_PRENDRE, IHM_REJOUER, IHM_MENU, IHM_QUITTER } TypeAction;
typedef struct { TypeAction type; int valeur; } ActionIHM;

/* L'IHM lit une vue, mais ne modifie jamais l'etat du jeu. */
typedef struct {
    const Jeu *jeu;
    int joueur_local;  /* 0 = local, 1..8 = pair joueur, -1 = spectateur */
    int autoriser_coup; /* le controleur decide (connexion, tour, etc.) */
    int autoriser_rejouer;
    const char *mode;   /* libelle affiche */
    const char *adresse;
    const char *statut; /* court texte, ASCII */
} VueIHM;

IHM *ihm_ouvrir(void);
int ihm_configurer(IHM *ihm, Config *config, char *locale, const char *erreur);
void ihm_nombre_initial(IHM *ihm, int nombre);
void ihm_fermer(IHM *ihm);
int ihm_fd(const IHM *ihm);
int ihm_evenements_en_attente(IHM *ihm);
void ihm_afficher(IHM *ihm, const VueIHM *vue);
/* A appeler uniquement si un evenement est disponible. */
ActionIHM ihm_evenement(IHM *ihm, const VueIHM *vue);
#endif
