# Jeu des allumettes — Projet réseaux P2P

**Polytech Sorbonne — Électronique et Informatique (EI4) — 2026–2027**

Jeu des allumettes écrit en C sous Linux, avec une interface graphique X11 et une architecture réseau pair à pair (P2P). Le même exécutable permet de jouer en local, en TCP ou en UDP, à deux ou à plusieurs joueurs, avec éventuellement des spectateurs. Aucun serveur central n'est nécessaire : chaque pair conserve sa propre copie de la partie, vérifie les actions reçues et communique directement avec les autres.

![Langage C](https://img.shields.io/badge/Langage-C11-555555) ![Linux](https://img.shields.io/badge/Plateforme-Linux%20%2F%20WSL-555555) ![X11](https://img.shields.io/badge/IHM-X11-555555) ![TCP UDP](https://img.shields.io/badge/R%C3%A9seau-TCP%20%2F%20UDP-555555)

![Menu de configuration TCP](captures/01_menu_tcp.png)

## Sommaire

- [1. Objectif et cahier des charges](#1-objectif-et-cahier-des-charges)
- [2. Règles du jeu](#2-règles-du-jeu)
- [3. Installation et compilation](#3-installation-et-compilation)
- [4. Utilisation](#4-utilisation)
- [5. Architecture du code](#5-architecture-du-code)
- [6. Structures de données](#6-structures-de-données)
- [7. Fonctionnement général](#7-fonctionnement-général)
- [8. Interface graphique X11](#8-interface-graphique-x11)
- [9. Protocole applicatif](#9-protocole-applicatif)
- [10. Transport TCP](#10-transport-tcp)
- [11. Transport UDP](#11-transport-udp)
- [12. Synchronisation et gestion des erreurs](#12-synchronisation-et-gestion-des-erreurs)
- [13. Description des fonctions](#13-description-des-fonctions)
- [14. Fonctionnement du Makefile](#14-fonctionnement-du-makefile)
- [15. Tests et résultats](#15-tests-et-résultats)
- [16. Analyse avec Wireshark](#16-analyse-avec-wireshark)
- [17. Sécurité et limites](#17-sécurité-et-limites)
- [18. Dépannage](#18-dépannage)
- [19. Sources et état du projet](#19-sources-et-état-du-projet)

## 1. Objectif et cahier des charges

Ce projet s'inscrit dans le cadre du [sujet de réseaux 2026–2027](PROJET-RES-2026-2027-P2P.pdf). Il consiste à adapter un jeu à une architecture distribuée, puis à étudier les échanges réseau et les vulnérabilités associées.

| Exigence du sujet | Réalisation |
| --- | --- |
| Même programme sur tous les pairs | Un seul `main.out`, configurable au lancement |
| Aucun serveur central | Chaque pair assure les rôles client et serveur en TCP ; émission et réception en UDP |
| Mise en relation sans serveur | Saisie manuelle des identifiants, IPv4 et ports |
| Copie locale du jeu | Structure `Jeu` indépendante dans chaque processus |
| Validation des actions | Contrôle du tour, de l'auteur, de la prise et de l'état |
| Cohérence des copies | Historique, empreintes et confirmations applicatives |
| Deux pairs en TCP et UDP | Deux modes implémentés |
| Plusieurs pairs | Jusqu'à huit pairs, joueurs et spectateurs compris |
| Analyse Wireshark et vulnérabilités | Procédure et scénarios documentés ; captures réseau réelles et rapport à compléter |

Le choix de X11, le format des messages V1, les valeurs des temporisations et les limites de capacité sont des décisions d'implémentation, pas des exigences supplémentaires du sujet.

## 2. Règles du jeu

- De 1 à 60 allumettes au départ (10 par défaut).
- De 2 à 8 joueurs, identifiés de 1 à J.
- Le joueur 1 commence. Chaque joueur retire 1, 2 ou 3 allumettes sans dépasser le nombre restant.
- Celui qui prend la dernière allumette **gagne**. Il ne s'agit pas de la variante où prendre la dernière fait perdre.
- Les spectateurs, d'identifiants J+1 à N, observent la partie et participent aux confirmations, mais ne jouent pas.

Exemple à deux joueurs :

| Tour appliqué | Auteur | Prise | Restantes | Joueur suivant |
| ---: | --- | ---: | ---: | --- |
| 0 | — | — | 10 | J1 |
| 1 | J1 | 2 | 8 | J2 |
| 2 | J2 | 3 | 5 | J1 |
| 3 | J1 | 2 | 3 | J2 |
| 4 | J2 | 3 | 0 | J2 gagne |

## 3. Installation et compilation

### Prérequis

Linux (Debian, Ubuntu ou WSL2 avec WSLg pour l'affichage graphique), GCC, GNU Make et les en-têtes X11. Python 3 sert uniquement aux tests réseau. Le programme utilise les sockets POSIX et ne nécessite aucun service externe.

```bash
sudo apt update
sudo apt install build-essential libx11-dev xfonts-base xfonts-75dpi python3
```

Depuis la racine du dépôt :

```bash
make mproper
make
./main.out
```

Pour lancer directement le jeu : `make run`. Pour afficher les possibilités : `make help` et `./main.out --help`.

| Commande | Description |
| --- | --- |
| `make` / `make all` | Compile et lie les modules du jeu |
| `make -j4` | Compile avec quatre tâches parallèles |
| `make run` | Compile si nécessaire et ouvre l'IHM |
| `make console` | Jeu local à deux joueurs dans le terminal |
| `make test` | Tests unitaires de la logique |
| `make test-network` | Tests réseau automatisés avec Python |
| `make list` | Liste les sources, en-têtes et chemins d'inclusion |
| `make clean` | Supprime récursivement les fichiers `.o` et `.d` |
| `make mproper` | Supprime en plus les exécutables `.out` et `.exe` |
| `make cleanwin` / `make mproperwin` | Alias des commandes de nettoyage |
| `make help` | Aide du Makefile |

Attention : `make mproper` supprime aussi les anciens exécutables dans les sous-dossiers non cachés. Ne pas y conserver un fichier `.exe` ou `.out` à sauvegarder. La compilation du jeu sous Windows natif n'est pas prise en charge : utiliser Linux ou WSL.

## 4. Utilisation

### 4.1. Menu graphique

Lancer `./main.out` sans argument. Choisir **Local**, **P2P TCP** ou **P2P UDP**. En local, seuls le nombre de joueurs et le nombre d'allumettes sont nécessaires. En réseau, remplir les champs suivants :

| Champ | Valeur / règle |
| --- | --- |
| Identifiant local | Entier de 1 à N |
| Port local | 1 à 65535 ; préférer un port non privilégié et disponible, par exemple 5000 |
| Nombre de joueurs J | 2 à 8 |
| Allumettes | 1 à 60 |
| Nom de session | 1 à 31 caractères : lettres, chiffres, `_` ou `-` |
| Nombre total de pairs N | J à 8, spectateurs compris |
| Pairs distants | Une entrée `ID@IPv4:PORT` pour chaque autre pair |

Les identifiants doivent être uniques et consécutifs de 1 à N. Ne pas saisir son propre pair dans les champs distants. Tous les participants doivent utiliser le même mode, le même nom de session, les mêmes nombres J, N et d'allumettes, ainsi qu'une association cohérente entre identifiants et adresses. Préférer un nouveau nom de session pour chaque partie.

Cliquer sur un champ pour sélectionner son contenu, utiliser Tab (ou Maj+Tab) pour changer de champ et Entrée ou le bouton de démarrage pour valider.

### 4.2. Commandes en jeu

| Commande | Action |
| --- | --- |
| Clic sur Prendre 1, 2, 3 / touches `1`, `2`, `3` | Retirer le nombre d'allumettes indiqué si le coup est autorisé |
| `+` / `-` à l'écran | Choisir le nombre d'allumettes de la prochaine partie locale |
| `R` / Nouvelle partie | Rejouer en local uniquement |
| Échap / Quitter / fermeture de fenêtre | Quitter |

En réseau, attendre la synchronisation initiale. Pour rejouer, quitter et relancer tous les pairs avec une nouvelle session. Un spectateur ne peut pas retirer d'allumettes.

### 4.3. Options de la ligne de commande

| Option | Signification |
| --- | --- |
| `--local`, `--tcp`, `--udp` | Sélection du mode |
| `--id N` | Identifiant local (1 par défaut) |
| `--port N` | Port local (5000 par défaut) |
| `--peer ID@IPv4:PORT` | Pair distant ; répéter l'option pour chacun |
| `--players N` | Nombre de joueurs (2 par défaut) |
| `--matches N` | Nombre d'allumettes (10 par défaut) |
| `--total N` | Nombre total de pairs ; déduit de la liste des pairs distants + 1 si absent |
| `--session NOM` | Session (`partie1` par défaut) |
| `--headless` | Mode réseau sans fenêtre, pour les tests |
| `--console` | Mode local terminal à deux joueurs (à utiliser seul) |
| `--help` | Aide (à utiliser seul) |

Les options fournies sur la ligne de commande remplacent le menu initial. Exemple local :

```bash
./main.out --local --players 3 --matches 20
```

### 4.4. Deux pairs sur un seul ordinateur

Ouvrir deux terminaux dans le même environnement Linux/WSL. L'adresse `127.0.0.1` désigne la machine locale ; les ports doivent être distincts.

| Paramètre | Pair 1 | Pair 2 |
| --- | --- | --- |
| Identifiant | 1 | 2 |
| Port local | 5000 | 5001 |
| Joueurs / total | 2 / 2 | 2 / 2 |
| Allumettes | 10 | 10 |
| Pair distant | `2@127.0.0.1:5001` | `1@127.0.0.1:5000` |

**TCP** — lancer une ligne par terminal :

```bash
./main.out --tcp --id 1 --port 5000 --peer 2@127.0.0.1:5001 --session demoTCP
./main.out --tcp --id 2 --port 5001 --peer 1@127.0.0.1:5000 --session demoTCP
```

**UDP** — après fermeture de la partie TCP :

```bash
./main.out --udp --id 1 --port 5000 --peer 2@127.0.0.1:5001 --session demoUDP
./main.out --udp --id 2 --port 5001 --peer 1@127.0.0.1:5000 --session demoUDP
```

| Joueur 1 | Joueur 2 |
| --- | --- |
| ![Joueur 1 TCP](captures/02_joueur1_tcp.png) | ![Joueur 2 TCP](captures/03_joueur2_tcp.png) |
| ![Joueur 1 après le coup](captures/04_joueur1_apres_coup.png) | ![Joueur 2 après le coup](captures/05_joueur2_apres_coup.png) |

### 4.5. Deux ordinateurs sur un réseau local

#### Windows avec Ubuntu sous WSL2 en mode NAT

Sur les deux PC, décompresser la même version du projet et installer les dépendances dans Ubuntu avec `sudo apt install build-essential libx11-dev`. WSLg doit fonctionner. Fermer les anciennes fenêtres du jeu.

1. Sur **192.168.1.156**, lancer `J1-Heberger.bat` par clic droit **Exécuter en tant qu’administrateur** pour autoriser le port TCP 5050 uniquement depuis 192.168.1.110. Si le pare-feu autorise déjà ce trafic, un double-clic suffit.
2. Sur **192.168.1.110**, double-cliquer sur `J2-Rejoindre.bat`. Les lanceurs compilent le jeu et ouvrent directement la même session de dix allumettes.
3. Attendre la synchronisation. J1 commence. Garder les consoles ouvertes et fermer le jeu par sa fenêtre graphique pour que le lanceur retire la règle à la sortie. En cas d’arrêt brutal, supprimer si nécessaire la règle « Allumettes J1 temporaire » dans le pare-feu Windows.

Si les adresses changent, modifier `$PC1` et `$PC2` au début de `lan.ps1` sur les deux PC. Le relais Windows de J1 vérifie l’adresse de J2 et transmet les données à Ubuntu sur le port interne 5051. L’option `--tcp --duplex` utilise une seule connexion bidirectionnelle à deux joueurs. J2 n’a besoin d’aucun port entrant. Les deux lanceurs sont nécessaires pour ce mode.

#### Linux avec adresses directement accessibles

Relever l'adresse IPv4 accessible de chaque machine avec `ip -4 addr`. Exemple fictif : PC1 = `192.168.1.10`, PC2 = `192.168.1.11`. Remplacer ces valeurs par les véritables adresses.

```bash
# PC1
./main.out --tcp --id 1 --port 5000 --peer 2@192.168.1.11:5000 --session LAN1
# PC2
./main.out --tcp --id 2 --port 5000 --peer 1@192.168.1.10:5000 --session LAN1
```

Pour UDP, remplacer `--tcp` par `--udp` sur les deux ordinateurs et changer la session. Le même port est possible sur deux machines différentes. Le pare-feu doit autoriser les échanges entrants sur le port choisi. Exemple si UFW est actif et que le LAN de confiance est réellement `192.168.1.0/24` :

```bash
sudo ufw allow from 192.168.1.0/24 to any port 5000 proto tcp
sudo ufw allow from 192.168.1.0/24 to any port 5000 proto udp
```

Adapter le sous-réseau. Ne pas ouvrir les ports vers Internet. Sous WSL2, le NAT peut empêcher les connexions entrantes depuis un autre ordinateur, notamment en UDP. Selon la configuration, utiliser le réseau en mode mirrored et les règles de pare-feu Windows/Hyper-V adéquates, ou deux installations Linux. Les tests sur deux PC physiques restent à réaliser.

### 4.6. Trois joueurs et un spectateur

Chaque pair connaît les trois autres. Lancer les quatre commandes dans quatre terminaux :

```bash
./main.out --udp --id 1 --port 5000 --players 3 --total 4 --matches 10 --session multi1 --peer 2@127.0.0.1:5001 --peer 3@127.0.0.1:5002 --peer 4@127.0.0.1:5003
./main.out --udp --id 2 --port 5001 --players 3 --total 4 --matches 10 --session multi1 --peer 1@127.0.0.1:5000 --peer 3@127.0.0.1:5002 --peer 4@127.0.0.1:5003
./main.out --udp --id 3 --port 5002 --players 3 --total 4 --matches 10 --session multi1 --peer 1@127.0.0.1:5000 --peer 2@127.0.0.1:5001 --peer 4@127.0.0.1:5003
./main.out --udp --id 4 --port 5003 --players 3 --total 4 --matches 10 --session multi1 --peer 1@127.0.0.1:5000 --peer 2@127.0.0.1:5001 --peer 3@127.0.0.1:5002
```

Le pair 4 est spectateur. Pour TCP, changer le mode et le nom de session sur les quatre commandes.

```mermaid
flowchart TD
    J1[Pair 1 - Joueur 1] <--> J2[Pair 2 - Joueur 2]
    J1 <--> J3[Pair 3 - Joueur 3]
    J2 <--> J3
    J1 <--> S[Pair 4 - Spectateur]
    J2 <--> S
    J3 <--> S
```

Topologie maillée complète : N pairs ont N(N-1)/2 relations bilatérales. En TCP, cette implémentation ouvre N(N-1) connexions dirigées (une par direction). À huit pairs, cela représente 56 connexions à l'échelle de la partie. Il n'y a pas de pair maître, même si J1 joue en premier.

### 4.7. Mode terminal réseau

Ajouter `--headless` aux commandes TCP ou UDP pour fonctionner sans écran X11. Saisir `1`, `2`, `3` puis Entrée, ou `q` pour quitter. Chaque changement significatif produit une ligne `STATE` dans la sortie du terminal :

```text
STATE tour=0 restantes=10 joueur=1 gagnant=0 pret=1 synchro=1 hash=... | Synchronise - a vous de jouer
```

Cette ligne est un exemple de journal, pas un message réseau V1. `pret=1` signifie que le pair local peut jouer ; `synchro=1` signifie que les confirmations requises ont été reçues. Le hash réel comporte huit chiffres hexadécimaux.

## 5. Architecture du code

```text
Jeu_allumettes/
├── Allumette/
│   ├── alumette.c
│   └── alumette.h
├── IHM/
│   ├── ihm.c
│   └── ihm.h
├── P2P/
│   ├── config.c / config.h
│   ├── p2p.c / p2p.h
│   ├── protocole.c / protocole.h
│   ├── transport.c / transport.h
│   ├── tcp.c
│   ├── udp.c
│   └── pair.h
├── tests/
│   ├── test_jeu.c
│   └── test_reseau.py
├── captures/
│   ├── 01_menu_tcp.png ... 07_victoire_tcp.png
│   └── tests_reseau.txt
├── main.c
├── Makefile
├── README.md
├── .gitignore
├── git_push.bat
└── PROJET-RES-2026-2027-P2P.pdf
```

Cette arborescence présente le dépôt après remplacement de l'ancienne documentation par ce fichier. Un dossier `Old/` peut être conservé localement : il est exclu de la compilation principale.

```mermaid
flowchart TD
    MAIN[main.c - Contrôleur] --> IHM[IHM/ihm.c - Vue et événements]
    MAIN --> JEU[Allumette/alumette.c - Règles]
    MAIN --> P2P[P2P/p2p.c - Coordination]
    IHM --> JEU
    IHM --> CONF[P2P/config.c - Configuration]
    P2P --> CONF
    P2P --> JEU
    P2P --> PROTO[P2P/protocole.c - Messages et empreintes]
    P2P --> PAIR[P2P/pair.h - Confirmations]
    P2P --> TRANS[P2P/transport.c - Interface transport]
    TRANS --> TCP[P2P/tcp.c]
    TRANS --> UDP[P2P/udp.c]
    TCP --> NET[Réseau IPv4]
    UDP --> NET
```

| Module | Responsabilité | Indépendance |
| --- | --- | --- |
| `Allumette` | Règles, tour, victoire | Aucun code X11 ou socket |
| `IHM` | Affichage et saisies | Consulte l'état, produit des actions ; ne valide pas seule un coup réseau |
| `config` | Paramètres et liste des adresses | Commune aux modes TCP et UDP |
| `p2p` | Validation distante, historique, confirmations | Utilise un transport abstrait |
| `protocole` | Sérialisation et empreintes | Format commun aux deux transports |
| `transport`, `tcp`, `udp` | Connexions, envois et réceptions | Ne décident pas des règles du jeu |
| `main` | Relie les modules et ordonnance les événements | Point d'entrée unique du jeu |

## 6. Structures de données

Les déclarations suivantes sont décrites d'après les fichiers `.h` et le code effectif.

### `Jeu` — `Allumette/alumette.h`

| Champ | Type | Rôle |
| --- | --- | --- |
| `initial` | `int` | Nombre initial d'allumettes |
| `restantes` | `int` | Nombre d'allumettes encore disponibles |
| `joueur` | `int` | Joueur courant, ou dernier joueur si la partie est terminée |
| `joueurs` | `int` | Nombre de joueurs actifs |
| `gagnant` | `int` | 0 avant la victoire, identifiant du gagnant ensuite |
| `tour` | `unsigned int` | Nombre de coups appliqués, initialement 0 |

### Structures réseau et graphiques

| Structure | Champs principaux et rôle |
| --- | --- |
| `Config` | `mode`, `id`, `port`, `joueurs`, `nombre`, `total`, `session`, `pairs[]` : configuration locale |
| `AdressePair` | `id`, `ip[16]`, `port` : adresse IPv4 d'un pair, rangée à l'indice ID-1 |
| `Pair` | `connu`, `tour`, `hash`, `derniere_vue` : dernière confirmation distante connue |
| `Message` | `type`, `session`, `id`, `joueurs`, `total`, `initial`, `tour`, `prise`, `avant`, `apres`, `hash`, `precedent` |
| `P2P` | `config`, `transport`, `jeu` (pointeur), `pairs[]`, `historique[]`, `hashes[]`, `prochain`, `erreur`, `refusees`, `raison` |
| `Transport` | `config`, `fd`, `adresses[]`, `sorties[]`, `entrees[]` : ressources réseau |
| `SortieTCP` | `fd`, `connexion`, `longueur`, `envoye`, `file[]`, `prochain` : connexion sortante et file d'envoi |
| `EntreeTCP` | `fd`, `longueur`, `ligne[]`, `ip` : réception d'une ligne TCP |
| `IHM` | `Display`, fenêtre, contexte graphique, pixmap, polices, couleurs, nombre de la prochaine partie |
| `VueIHM` | Pointeur constant vers `Jeu`, identifiant local, autorisations, mode, statut |
| `ActionIHM` | `type`, `valeur` : rien, prise, rejouer ou quitter |

Les constantes principales sont `MAX_ALLUMETTES=60`, `MAX_JOUEURS=8`, `MAX_PAIRS=8`, `TAILLE_SESSION=32`, `MESSAGE_MAX=256`, `FILE_TCP=8192`, `ENTRANTS_MAX=24`. Les tableaux d'historique possèdent 61 entrées, y compris le tour initial 0. `historique[0]` ne correspond à aucun coup.

Les structs ne sont pas envoyées directement sur le réseau : la sérialisation ASCII évite de dépendre de leur alignement mémoire ou du boutisme de la machine.

## 7. Fonctionnement général

### 7.1. Initialisation et boucle principale

```mermaid
flowchart TD
    A([Lancement]) --> B{Option help ou console seule ?}
    B -- Oui --> C[Afficher aide ou jouer en console]
    C --> Z([Fin])
    B -- Non --> D[Lire et valider les arguments]
    D --> E{Configuration valide ?}
    E -- Non --> X[Afficher erreur]
    X --> Z
    E -- Oui --> F{Mode headless ?}
    F -- Non --> G[Ouvrir X11]
    G --> H{Sans argument ?}
    H -- Oui --> I[Menu graphique et validation]
    H -- Non --> J[Initialiser Jeu]
    I --> J
    F -- Oui --> J
    J --> K{Mode réseau ?}
    K -- Oui --> L[Ouvrir transport et initialiser P2P]
    K -- Non --> M[Boucle principale]
    L --> M
    M --> N[Traiter réseau si actif et calculer autorisations]
    N --> O[Actualiser IHM ou journal terminal]
    O --> P[Traiter événements graphiques disponibles]
    P --> Q{Quitter ?}
    Q -- Oui --> R[Fermer réseau et IHM]
    R --> Z
    Q -- Non --> S[select sur entrée et sockets de lecture]
    S --> T[Traiter saisie terminal si headless]
    T --> M
```

Les chemins d'erreur d'ouverture X11 ou réseau interrompent également l'exécution après libération des ressources déjà ouvertes.

### 7.2. Pourquoi `select()` ?

Un appel bloquant à `recv()` dans le thread graphique empêcherait la fenêtre de réagir tant qu'aucun message n'arrive. Le programme utilise donc des sockets non bloquantes, `XPending()` pour les événements X11 déjà disponibles, et `select()` pour attendre les descripteurs de lecture (X11 ou stdin, socket principale et connexions TCP entrantes).

En mode réseau, le délai de `select()` est de 50 ms pour permettre les traitements périodiques et les tentatives de connexion, même sans paquet entrant. En local, l'attente peut être indéfinie jusqu'au prochain événement. Les connexions TCP sortantes sont suivies séparément dans `tcp_tick()` avec `poll()` et `getsockopt(SO_ERROR)` ; elles ne sont pas inscrites dans l'ensemble de lecture de `select()`.

### 7.3. Logigramme de la logique du jeu

```mermaid
flowchart TD
    A([Demande de prise]) --> B{Partie active et bon joueur ?}
    B -- Non --> X[Retour 0 - état inchangé]
    B -- Oui --> C{Prise entre 1 et 3 et assez d'allumettes ?}
    C -- Non --> X
    C -- Oui --> D[Soustraire la prise et incrémenter le tour]
    D --> E{Restantes égales à zéro ?}
    E -- Oui --> F[Enregistrer le gagnant]
    E -- Non --> G[Joueur suivant : joueur modulo J + 1]
    F --> H([Retour 1])
    G --> H
```

Extrait réel de `jeu_jouer()` :

```c
if (!jeu_coup_valide(jeu, joueur, prise))
    return 0;
jeu->restantes -= prise;
jeu->tour++;
if (jeu->restantes == 0)
    jeu->gagnant = joueur;
else
    jeu->joueur = joueur % jeu->joueurs + 1;
return 1;
```

La formule modulo assure le retour au joueur 1 après le dernier joueur. La même fonction est utilisée pour les coups locaux et pour vérifier les coups distants.

## 8. Interface graphique X11

L'IHM est développée directement avec Xlib, sans framework graphique. La fenêtre mesure 960 × 650 pixels et sa taille est fixe. Le plateau contient des allumettes rectangulaires en bois à tête rouge. Les cases vides représentent les allumettes retirées. Le panneau de droite indique le mode, le tour, le joueur courant, le statut réseau et les prises possibles.

| Couleur | Valeur | Usage |
| --- | --- | --- |
| Fond | `#f4f2ec` | Arrière-plan |
| Encre | `#222722` | Titres et boutons actifs |
| Blanc | `#ffffff` | Panneaux |
| Bord | `#d1d1c7` | Cadres |
| Gris | `#656b63` | Informations secondaires |
| Clair | `#e8e8e1` | Boutons désactivés et barre de progression |
| Rouge | `#a72b35` | Têtes des allumettes et erreurs |
| Bois | `#d1a26d` | Tiges |

L'affichage est construit dans un `Pixmap` hors écran, puis copié dans la fenêtre par `XCopyArea()`. Cette technique limite le scintillement. `XFlush()` transmet les commandes X11. Le plateau utilise cinq colonnes pour 20 allumettes ou moins, dix au-delà.

```mermaid
flowchart TD
    A[Événement X11] --> B{Type ?}
    B -- Expose --> C[Redessiner la fenêtre]
    B -- Clic ou touche --> D{Commande reconnue ?}
    B -- Fermeture --> E[Action IHM_QUITTER]
    D -- Non --> F[Action IHM_RIEN]
    D -- Prise --> G{peut_prendre ?}
    G -- Non --> F
    G -- Oui --> H[Action IHM_PRENDRE]
    D -- Rejouer en local --> I[Action IHM_REJOUER]
    H --> J[main.c]
    I --> J
    E --> J
    J --> K{Mode réseau ?}
    K -- Oui --> L[p2p_jouer pour une prise]
    K -- Non --> M[jeu_jouer ou réinitialisation]
    L --> N[Mettre à jour la vue]
    M --> N
```

L'IHM ne modifie pas directement `Jeu`. Elle retourne une `ActionIHM` au contrôleur, qui effectue la modification. En réseau, `p2p_jouer()` vérifie à nouveau les autorisations, même si le bouton était actif juste avant le clic.

![Victoire synchronisée](captures/06_victoire_tcp.png)

## 9. Protocole applicatif

### 9.1. Différence entre transport et application

TCP et UDP transportent les octets entre machines. Ils ne connaissent ni le joueur courant, ni le nombre d'allumettes, ni la validité d'un coup. Le protocole V1, défini dans `P2P/protocole.c`, apporte cette sémantique commune. Tous les pairs utilisent le même format quel que soit le transport.

### 9.2. Format des messages

Les messages sont des lignes ASCII terminées par LF (`\n`), séparées par `|`, de moins de 256 octets. L'en-tête commun contient sept champs :

```text
V1|session|id|type|joueurs|total|initial
```

| Champ | Description |
| --- | --- |
| `V1` | Version du protocole |
| `session` | Nom de la partie |
| `id` | Identifiant du pair émetteur |
| `type` | `STATE`, `MOVE`, `QUIT` ou `ERROR` |
| `joueurs` | Nombre de joueurs actifs |
| `total` | Nombre total de pairs |
| `initial` | Nombre initial d'allumettes |

| Type | Champs supplémentaires | Nombre total de champs |
| --- | --- | ---: |
| `STATE` | `tour`, `hash` | 9 |
| `MOVE` | `tour`, `prise`, `avant`, `apres`, `hash_precedent`, `hash_apres` | 13 |
| `QUIT` | Aucun | 7 |
| `ERROR` | Aucun | 7 |

- `STATE` annonce la présence du pair, son tour appliqué et son empreinte. Il sert à la fois de découverte de présence parmi les pairs déjà configurés, de confirmation et de comparaison des états. Il n'existe pas de message `ACK` applicatif distinct.
- `MOVE` transporte un coup. Le numéro de tour indiqué est celui **après** application du coup : le premier coup porte le numéro 1.
- `QUIT` indique un départ volontaire et `ERROR` signale une erreur bloquante. Ces deux messages ne contiennent pas le texte de la raison.

Les champs d'empreinte sont codés sur exactement huit chiffres hexadécimaux. Le récepteur valide la version, le nombre de champs, la longueur, les valeurs numériques et les caractères autorisés de la session.

### 9.3. Exemple calculé du premier coup

Pour une session `demoTCP`, deux joueurs, deux pairs et dix allumettes, le joueur 1 retire deux allumettes. Les valeurs suivantes sont calculées selon l'algorithme FNV-1a du code ; elles ne constituent pas une capture Wireshark.

```text
V1|demoTCP|1|STATE|2|2|10|0|458cbb47
V1|demoTCP|1|MOVE|2|2|10|1|2|10|8|458cbb47|8ab822ef
V1|demoTCP|2|STATE|2|2|10|1|8ab822ef
```

Après réception, le joueur 2 ne se contente pas de croire la valeur `apres=8` : il reproduit l'action sur une copie de son état, calcule sa propre empreinte et compare les résultats.

### 9.4. Calcul des empreintes

`hash_initial()` initialise une empreinte FNV-1a sur 32 bits à `2166136261` et traite successivement les octets du nom de session, puis le nombre initial d'allumettes, le nombre de joueurs et le nombre total de pairs. La fonction interne `ajouter()` incorpore chaque entier sur quatre octets, du moins significatif au plus significatif, indépendamment de l'architecture matérielle.

Pour chaque octet b : `h = (h XOR b) × 16777619 modulo 2^32`.

`hash_coup()` repart de l'empreinte du tour précédent et ajoute, dans l'ordre : auteur, prise, numéro du tour, allumettes restantes, joueur courant et gagnant. Cette chaîne permet de comparer non seulement le nombre d'allumettes, mais aussi l'historique des coups. Deux états différents peuvent néanmoins avoir la même empreinte (collision) : FNV-1a n'est ni une signature ni un mécanisme cryptographique d'authentification.

### 9.5. Déroulement d'un échange

```mermaid
sequenceDiagram
    participant A as Pair 1
    participant B as Pair 2
    Note over A,B: 10 allumettes, tour 0, joueur 1
    A->>B: STATE tour 0 hash H0
    B->>A: STATE tour 0 hash H0
    Note over A: Autoriser une prise de J1
    A->>A: Appliquer prise de 2 et calculer H1
    A->>B: MOVE tour 1 prise 2 avant 10 apres 8 H0 H1
    A->>B: STATE tour 1 H1
    B->>B: Vérifier et appliquer le coup localement
    B->>A: STATE tour 1 H1
    Note over A,B: 8 allumettes, tour 1, joueur 2
    Note over B: J2 peut jouer après confirmation de A
    B->>B: Appliquer prise de 3 et calculer H2
    B->>A: MOVE tour 2 prise 3 avant 8 apres 5 H1 H2
    B->>A: STATE tour 2 H2
    A->>A: Vérifier et appliquer
    A->>B: STATE tour 2 H2
```

Le diagramme illustre un ordre nominal. En UDP, les messages peuvent arriver dans un ordre différent ; en TCP, l'ordre est garanti dans chaque flux, et non globalement entre plusieurs flux. Les confirmations périodiques et la validation par tour traitent ces situations.

## 10. Transport TCP

TCP (Transmission Control Protocol) est orienté connexion et fournit un flux d'octets fiable et ordonné tant que la connexion fonctionne. Il ne préserve pas les frontières des messages applicatifs et ne garantit pas que le programme distant a effectivement appliqué un coup.

Dans ce projet, chaque pair ouvre une socket d'écoute TCP, puis établit une connexion sortante vers chaque autre pair. Chaque relation utilise deux connexions indépendantes, une dans chaque sens applicatif. Les connexions TCP elles-mêmes sont bidirectionnelles, mais le programme réserve un flux aux messages émis et l'autre à ceux reçus.

```mermaid
sequenceDiagram
    participant A as Pair A
    participant B as Pair B
    Note over A,B: Les deux exécutent socket, bind, listen
    A->>B: SYN (connexion sortante A)
    B-->>A: SYN-ACK
    A->>B: ACK
    Note over B: accept du canal A vers B
    B->>A: SYN (connexion sortante B)
    A-->>B: SYN-ACK
    B->>A: ACK
    Note over A: accept du canal B vers A
    A->>B: Messages V1 via send
    B->>A: Messages V1 via send sur son autre connexion
```

### 10.1. Initialisation et connexions

`transport_ouvrir()` crée une socket `AF_INET`, `SOCK_STREAM`, la configure en non bloquant, active `SO_REUSEADDR`, exécute `bind()` sur `INADDR_ANY` et `listen()`.

Dans `sorties()`, chaque destination possède sa propre connexion. `connect()` peut renvoyer `EINPROGRESS`, ce qui est normal en mode non bloquant. `poll(POLLOUT)` permet de vérifier si la connexion a progressé et `getsockopt(SO_ERROR)` confirme son succès ou son échec. La temporisation d'une tentative est de trois secondes ; après déconnexion, une nouvelle tentative est prévue 300 ms plus tard.

### 10.2. Envoi partiel et réception

`tcp_envoyer()` ajoute une ligne dans une file de 8192 octets par destination connectée. `sorties()` utilise `send()` avec `MSG_NOSIGNAL` et avance l'indice `envoye` en fonction du nombre d'octets réellement transmis. Si une file est pleine ou un canal indisponible, le message peut ne pas être ajouté : le protocole applicatif rediffuse les confirmations et les coups encore non confirmés.

`tcp_tick()` accepte les connexions provenant d'IPv4 configurées, dans la limite de 24 connexions entrantes, et reçoit au maximum un bloc de 2048 octets par connexion à chaque appel. Un bloc peut contenir plusieurs lignes ou une ligne incomplète. Le tampon `ligne[]` reconstitue les messages jusqu'au caractère LF. Un octet nul ou un dépassement de longueur ferme la connexion concernée. Le callback applicatif reçoit une ligne sans LF.

```mermaid
flowchart TD
    A[Appel tcp_tick] --> B[Traiter connexions sortantes et envois]
    B --> C[Accepter connexions disponibles]
    C --> D{Adresse connue et place disponible ?}
    D -- Non --> E[Fermer connexion refusée]
    D -- Oui --> F[Enregistrer la connexion]
    E --> G[Lire connexions entrantes]
    F --> G
    G --> H{recv renvoie des octets ?}
    H -- Oui --> I[Accumuler octets dans le tampon]
    I --> J{Fin de ligne LF ?}
    J -- Oui --> K[Appeler Reception et vider le tampon]
    J -- Non --> L[Conserver ligne partielle]
    H -- Non --> M[Attendre ou fermer selon le résultat]
    K --> N[Continuer le traitement]
    L --> N
    M --> N
```

Un ACK TCP confirme le transport des octets ; un `STATE` confirme le tour et l'empreinte annoncés par l'application distante. Ces mécanismes sont complémentaires.

## 11. Transport UDP

UDP (User Datagram Protocol) fonctionne sans connexion préalable. Il transporte des datagrammes indépendants ; une perte, un doublon ou un changement d'ordre est possible. L'application doit donc gérer les confirmations et les retransmissions.

`transport_ouvrir()` crée une socket `AF_INET`, `SOCK_DGRAM`, puis l'associe au port local avec `bind()`. `udp_envoyer()` utilise `sendto()` pour adresser chaque datagramme au pair destinataire. Une socket liée au port local est utilisée pour l'émission et la réception.

`udp_tick()` utilise `recvfrom()` et obtient l'IPv4 ainsi que le port source. Il limite le nombre de lectures à 128 par itération pour préserver la réactivité de l'IHM. Un datagramme doit contenir exactement une ligne terminée par LF, sans octet nul ni LF interne, et respecter la limite de taille. Le LF final est retiré avant l'appel du callback `Reception`.

```mermaid
flowchart TD
    A[Appel udp_tick] --> B[recvfrom en non bloquant]
    B --> C{Datagramme reçu ?}
    C -- Non --> Z([Fin de cette itération])
    C -- Oui --> D{Taille et format de ligne corrects ?}
    D -- Non --> E[Ignorer datagramme]
    D -- Oui --> F[Retirer LF et transmettre au callback]
    E --> G{Limite de 128 lectures atteinte ?}
    F --> G
    G -- Non --> B
    G -- Oui --> Z
```

### Comparaison TCP / UDP dans le projet

| Critère | TCP | UDP |
| --- | --- | --- |
| Connexion | `listen`, `accept`, `connect` | Aucune connexion préalable |
| Envoi / réception | `send` / `recv` | `sendto` / `recvfrom` |
| Unité | Flux d'octets | Datagramme |
| Découpage applicatif | Tampon et LF | Un message par datagramme |
| Ordre et fiabilité du transport | Fournis par TCP sur chaque connexion | Non garantis |
| Confirmation de l'état du jeu | `STATE` | `STATE` |
| Retransmission applicative | Oui, si coup non confirmé | Oui, si coup non confirmé |
| Identité source contrôlée | IPv4 et ID annoncé | IPv4, port et ID annoncé |
| Chiffrement dans ce projet | Non | Non |

TCP ne remplace donc pas la logique de synchronisation. Les deux modes utilisent exactement les mêmes règles et le même protocole V1.

## 12. Synchronisation et gestion des erreurs

### 12.1. Barrière de confirmation

`p2p_synchronise()` vérifie, pour tous les autres pairs, qu'une confirmation a été reçue, qu'elle date de 3,5 secondes au maximum et que son numéro de tour et son empreinte correspondent à l'état local. `p2p_peut_jouer()` ajoute deux conditions : la partie n'est pas terminée et l'identifiant local est celui du joueur courant.

Chaque coup est appliqué d'abord localement par son auteur, inscrit dans l'historique puis diffusé. Les autres pairs reproduisent le calcul avant validation. Les copies peuvent diverger **temporairement** pendant la propagation : il n'existe pas de mise à jour atomique sur toutes les machines. Avec des pairs honnêtes et communicants, la barrière empêche le joueur suivant d'agir tant qu'il ne dispose pas des confirmations attendues.

```mermaid
flowchart TD
    A[Demande de coup local] --> B{Tous les pairs synchronisés ?}
    B -- Non --> X[Refuser la prise]
    B -- Oui --> C{Mon tour et partie active ?}
    C -- Non --> X
    C -- Oui --> D[Construire MOVE avec état précédent]
    D --> E{jeu_jouer accepte la prise ?}
    E -- Non --> X
    E -- Oui --> F[Calculer hash du nouvel état]
    F --> G[Enregistrer historique et hash]
    G --> H[Diffuser MOVE puis STATE]
    H --> I[Attendre les confirmations distantes]
```

### 12.2. Validation à la réception

```mermaid
flowchart TD
    A[recevoir : message distant] --> B{Erreur bloquante déjà présente ?}
    B -- Oui --> X[Ignorer]
    B -- Non --> C{Format V1 valide ?}
    C -- Non --> R[Refuser et journaliser]
    C -- Oui --> D{Session et ID distants valides ?}
    D -- Non --> X
    D -- Oui --> E{IPv4 et port si UDP corrects ?}
    E -- Non --> R
    E -- Oui --> F{Configuration identique ?}
    F -- Non --> STOP[Bloquer la partie]
    F -- Oui --> G{Type de message ?}
    G -- QUIT ou ERROR --> STOP
    G -- STATE --> H[Comparer tour et hash avec historique]
    H --> I{Contradiction détectée ?}
    I -- Oui --> STOP
    I -- Non --> J[Actualiser confirmation si non obsolète]
    G -- MOVE --> K{Numéro du tour ?}
    K -- Ancien ou identique --> L{Coup identique à historique ?}
    L -- Oui --> M[Rediffuser STATE sans modifier Jeu]
    L -- Non --> R
    K -- Futur au-delà du prochain --> X
    K -- Prochain tour --> N[Simuler le coup sur une copie de Jeu]
    N --> O{Règles et empreintes concordantes ?}
    O -- Non --> R
    O -- Oui --> P[Appliquer copie et enregistrer historique]
    P --> Q[Vérifier confirmations connues et diffuser STATE]
```

Un `STATE` dont le tour dépasse le nombre initial d'allumettes est refusé. Un `STATE` plus ancien que la dernière confirmation enregistrée ne fait pas reculer celle-ci ; les empreintes des anciens tours connus restent comparées à l'historique local.

Pour `MOVE`, le contrôle porte sur l'auteur (joueur courant), le nombre pris, la disponibilité des allumettes, l'état avant et après le coup, le numéro de tour et les deux empreintes. L'action reçue est simulée sur `Jeu copie = *p->jeu`. Si un seul contrôle échoue, l'état original reste inchangé.

### 12.3. Retransmission et perte de messages

Toutes les 250 ms, `p2p_tick()` diffuse `STATE` et recherche, pour chaque pair, le plus ancien coup émis par le pair local qui n'a pas encore été confirmé. Il le retransmet directement au destinataire. Chaque auteur est responsable de ses propres coups. Un doublon identique ne retire pas à nouveau des allumettes : le destinataire renvoie son état. Un coup futur qui ne correspond pas au prochain tour est ignoré ; l'auteur peut le renvoyer plus tard.

```mermaid
sequenceDiagram
    participant A as Auteur du coup
    participant B as Pair distant
    A->>B: MOVE tour 1
    B->>B: Appliquer une seule fois
    B--xA: STATE tour 1 perdu
    Note over A: Confirmation absente
    A->>B: Retransmission MOVE tour 1
    B->>B: Comparer historique, détecter doublon
    B->>A: STATE tour 1
    Note over A,B: États confirmés sans double retrait
```

| Paramètre | Valeur | Utilité |
| --- | ---: | --- |
| `PERIODE` | 250 ms | Diffusion des états et retransmission |
| `TIMEOUT` | 3500 ms | Âge maximal de la dernière confirmation |
| Délai réseau `select` | 50 ms | Réveil périodique de la boucle |
| Nouvelle tentative TCP après déconnexion | 300 ms | Rétablissement d'une connexion |
| Délai d'une connexion TCP en cours | 3000 ms | Abandon d'une tentative trop longue |

### 12.4. États réseau et arrêt

- **Attente pairs** : tous les autres pairs n'ont pas encore été observés récemment.
- **Synchronisation du tour** : ils sont présents mais leurs confirmations ne correspondent pas toutes au tour courant.
- **Synchronisé** : tous les états attendus correspondent ; seul le joueur courant peut jouer.
- **Partie terminée** : un gagnant existe ; aucun nouveau coup n'est permis, même lorsque tous les états sont confirmés.
- **Erreur bloquante** : divergence, configuration incompatible, départ explicite ou erreur signalée par un pair. Le programme diffuse alors `ERROR` périodiquement et les actions restent bloquées.

Un silence de plus de 3,5 s bloque les nouvelles actions mais ne constitue pas à lui seul une erreur irréversible ; les confirmations peuvent revenir. `QUIT` est envoyé au mieux lors de la fermeture, sans garantie de livraison, notamment en UDP. Une panne définitive, une partition réseau durable ou le redémarrage d'un processus nécessite de relancer toute la partie. Il n'existe ni restauration depuis un fichier ni changement dynamique de la liste des pairs.

## 13. Description des fonctions

Les tableaux ci-dessous inventorient les fonctions C de la version fournie, y compris les fonctions `static` internes. Une fonction `static` est limitée à son fichier de définition ; les fonctions publiques sont exposées par les en-têtes correspondants. Les fonctions de validation qui retournent un `int` utilisent généralement 1 pour le succès et 0 pour le refus ; `main()` suit la convention Unix (0 = succès, 1 = erreur).

### 13.1. `Allumette/alumette.c`

| Fonction | Paramètres et comportement |
| --- | --- |
| `jeu_initialiser(Jeu*, int nombre)` | Initialise une partie à deux joueurs en appelant `jeu_initialiser_multi()`. |
| `jeu_initialiser_multi(Jeu*, int nombre, int joueurs)` | Vérifie les bornes, met `initial` et `restantes` à `nombre`, démarre avec J1, tour 0 et gagnant 0. |
| `jeu_coup_valide(const Jeu*, int joueur, int prise)` | Vérifie l'existence de l'état, l'absence de gagnant, le tour, l'identité, les bornes de prise et les allumettes disponibles. Ne modifie rien. |
| `jeu_jouer(Jeu*, int joueur, int prise)` | Valide puis soustrait la prise, incrémente le tour, fixe le gagnant ou calcule le joueur suivant. |

### 13.2. `main.c`

| Fonction | Rôle |
| --- | --- |
| `mode_console()` | Partie locale à deux joueurs en terminal ; gère les entrées invalides et la fin de fichier. |
| `aide(const char *nom)` | Affiche les options de lancement. |
| `lire_args(int argc, char **argv, Config*, int *headless)` | Charge les valeurs par défaut, interprète les options, déduit le nombre de pairs et refuse un mode headless local. |
| `main(int argc, char **argv)` | Sélectionne le mode, initialise l'IHM et le jeu, ouvre le P2P, traite les événements et les sockets, actualise la vue et libère les ressources. |

### 13.3. `P2P/config.c`

| Fonction | Rôle |
| --- | --- |
| `config_defaut(Config*)` | Définit Local, ID 1, port 5000, deux joueurs, dix allumettes, total 2, session `partie1`. |
| `config_nombre(const char*, int min, int max, int *out)` | Vérifie que la chaîne contient uniquement des chiffres et que sa conversion `strtol()` respecte les bornes ; écrit le résultat via `out`. |
| `config_pair(Config*, const char*)` | Découpe `ID@IPv4:PORT`, vérifie l'IPv4 avec `inet_pton()`, refuse un ID déjà renseigné et remplit le tableau. |
| `config_valide(const Config*, char *erreur, unsigned taille)` | Vérifie la configuration globale, les identifiants consécutifs, les adresses distantes dupliquées et la session ; renvoie un texte explicatif en cas d'erreur. |

### 13.4. `P2P/protocole.c`

| Fonction | Rôle |
| --- | --- |
| `lire_hash(const char*, uint32_t*)` | Vérifie les huit caractères hexadécimaux et convertit l'empreinte. |
| `message_lire(const char*, Message*)` | Décompose une ligne sans LF, vérifie les champs et remplit une structure `Message`. |
| `message_ecrire(const Message*, char*, unsigned n)` | Sérialise le message avec `snprintf()`, ajoute LF et vérifie que le tampon est suffisamment grand. |
| `ajouter(uint32_t h, uint32_t x)` | Intègre quatre octets d'un entier dans FNV-1a. |
| `hash_initial(const Config*)` | Calcule l'empreinte commune du tour 0. |
| `hash_coup(uint32_t h, const Jeu*, int auteur, int prise)` | Calcule l'empreinte chaînée du nouvel état. |

### 13.5. `P2P/p2p.c`

| Fonction | Rôle |
| --- | --- |
| `base(const P2P*, TypeMessage)` | Construit l'en-tête commun d'un message depuis la configuration locale. |
| `envoyer(P2P*, int id, const Message*)` | Sérialise puis transmet à un destinataire. |
| `diffuser(P2P*, const Message*)` | Parcourt tous les IDs ; `transport_envoyer()` exclut le pair local. |
| `etat(P2P*)` | Construit et diffuse `STATE` avec le tour et le hash courants. |
| `arret(P2P*, const char*, int id)` | Enregistre la première erreur bloquante, sa cause et le pair concerné. |
| `refuser(P2P*, const char*, int id)` | Compte les messages refusés ; journalise les vingt premiers refus. |
| `verifier(P2P*)` | Compare les confirmations distantes connues avec les empreintes historiques locales. |
| `recevoir(void *ctx, const char*, uint32_t ip, unsigned port)` | Callback réseau ; analyse, contrôle la provenance et la configuration, traite STATE/MOVE/QUIT/ERROR. |
| `p2p_ouvrir(P2P*, const Config*, Jeu*)` | Valide, initialise le jeu et les empreintes, ouvre le transport. |
| `p2p_fermer(P2P*)` | Diffuse `QUIT`, effectue un dernier traitement réseau et ferme les sockets. |
| `p2p_synchronise(const P2P*)` | Vérifie la fraîcheur, le tour et le hash de tous les autres pairs. |
| `p2p_peut_jouer(const P2P*)` | Exige la synchronisation, le bon joueur et l'absence de gagnant. |
| `p2p_jouer(P2P*, int prise)` | Valide un coup local, enregistre son message et son hash, diffuse MOVE puis STATE. |
| `p2p_tick(P2P*)` | Traite le transport, puis périodiquement les confirmations, retransmissions ou erreurs. |
| `p2p_statut(const P2P*, char*, unsigned n)` | Produit le libellé de statut destiné à l'IHM et au terminal. |

### 13.6. `P2P/transport.c`

| Fonction | Rôle |
| --- | --- |
| `temps_ms()` | Lit `CLOCK_MONOTONIC` avec `clock_gettime()` et retourne un temps en millisecondes. Évite les sauts de l'horloge civile pour les délais. |
| `nonbloquant(int fd)` | Active `O_NONBLOCK` avec `fcntl()` et vérifie la limite `FD_SETSIZE`. |
| `socket_nonbloquante(int type)` | Crée une socket IPv4 non bloquante ; retourne le descripteur ou -1. |
| `transport_ouvrir(Transport*, const Config*)` | Initialise les descripteurs et adresses, crée et lie la socket principale ; écoute en TCP. |
| `transport_fermer(Transport*)` | Ferme la socket principale et les descripteurs TCP entrants et sortants. |
| `transport_envoyer(Transport*, int id, const char*)` | Ignore les IDs invalides et l'ID local, puis délègue à TCP ou UDP. |
| `transport_tick(Transport*, uint64_t now, Reception cb, void *ctx)` | Délègue le traitement au transport choisi et fournit le callback de réception. |
| `transport_select(const Transport*, fd_set*, int *max)` | Ajoute la socket principale et les entrées TCP à l'ensemble de lecture et met à jour le descripteur maximal. |

### 13.7. `P2P/tcp.c` et `P2P/udp.c`

| Fonction | Rôle |
| --- | --- |
| `deconnecter(SortieTCP*, uint64_t now)` | Ferme et réinitialise une sortie TCP, programme la prochaine tentative. |
| `tcp_envoyer(Transport*, int id, const char *msg)` | Place un message dans la file TCP si le canal est connecté et si la capacité suffit. |
| `sorties(Transport*, uint64_t now)` | Gère `connect()`, `poll()`, `getsockopt()`, la déconnexion et les envois partiels. |
| `tcp_tick(Transport*, uint64_t now, Reception cb, void *ctx)` | Traite les sorties, accepte les connexions et assemble les lignes entrantes. |
| `udp_envoyer(Transport*, int id, const char*)` | Envoie une ligne complète par `sendto()`. |
| `udp_tick(Transport*, Reception cb, void *ctx)` | Reçoit les datagrammes, vérifie leur format et transmet la ligne et l'adresse source au callback. |

`pair.h` ne contient aucune fonction : il définit uniquement la structure `Pair`.

### 13.8. `IHM/ihm.c`

| Fonction | Rôle |
| --- | --- |
| `dedans(Rect, int x, int y)` | Teste l'appartenance d'un point à un rectangle pour les clics. |
| `couleur(IHM*, int c)` | Sélectionne une couleur dans le contexte graphique. |
| `rect(IHM*, Rect, int c)` | Dessine un rectangle plein dans le pixmap. |
| `cadre(IHM*, Rect, int c)` | Dessine le contour d'un rectangle. |
| `texte(IHM*, int x, int y, const char*, int c, XFontStruct*)` | Affiche une chaîne avec une police et une couleur. |
| `centre(IHM*, Rect, const char*, int c, XFontStruct*)` | Calcule les dimensions du texte puis le centre dans un rectangle. |
| `bouton(IHM*, Rect, const char*, int actif, int choisi)` | Dessine un bouton suivant son état visuel. |
| `police(Display*, const char*)` | Charge la police demandée ou la police X11 `fixed`. |
| `ihm_ouvrir()` | Alloue et initialise la fenêtre, les couleurs, le pixmap, les polices et les événements. Retourne un pointeur ou `NULL`. |
| `ihm_nombre_initial(IHM*, int nombre)` | Met à jour la valeur proposée pour la prochaine partie locale. |
| `ihm_fermer(IHM*)` | Libère polices, pixmap, contexte graphique, fenêtre, connexion X11 et mémoire. |
| `ihm_fd(const IHM*)` | Retourne le descripteur X11 pour `select()`. |
| `ihm_evenements_en_attente(IHM*)` | Indique le nombre d'événements X11 en attente (`XPending`). |
| `peut_prendre(const VueIHM*, int p)` | Vérifie l'autorisation du contrôleur et les règles avant d'activer une prise. |
| `baton(IHM*, int x, int y, int w, int h)` | Dessine une allumette avec tige et tête rectangulaires. |
| `ihm_afficher(IHM*, const VueIHM*)` | Redessine tout le plateau, les allumettes, les informations et les boutons. |
| `ihm_evenement(IHM*, const VueIHM*)` | Lit un événement disponible, traite souris/clavier/fermeture et retourne une `ActionIHM`. |
| `champ_rect(int k)` | Calcule la position des champs de configuration. |
| `champ_actif(int k, Mode mode)` | Détermine les champs éditables selon le mode. |
| `afficher_config(IHM*, Mode, char valeurs[CHAMPS][CHAMP_MAX], int focus, int selection, const char *erreur)` | Dessine le menu, les champs, la sélection et les erreurs. |
| `lire_config(Mode, char v[CHAMPS][CHAMP_MAX], Config*, char *e, unsigned n)` | Convertit et valide les valeurs saisies dans le menu. |
| `ihm_configurer(IHM*, Config*)` | Boucle d'événements du menu ; gère le choix du mode, les saisies, la validation ou l'annulation. |

### 13.9. Fonctions système et X11 importantes

| Fonction / macro | Explication |
| --- | --- |
| `socket(AF_INET, SOCK_STREAM/SOCK_DGRAM, 0)` | Crée une socket IPv4 TCP ou UDP. |
| `bind()` | Associe la socket à un port et une adresse locale. |
| `listen()` / `accept()` | Met la socket TCP en écoute puis accepte une connexion entrante. |
| `connect()` | Demande l'établissement d'une connexion TCP distante. |
| `send()` / `recv()` | Envoie ou reçoit des octets sur un flux TCP. |
| `sendto()` / `recvfrom()` | Envoie ou reçoit un datagramme avec son adresse. |
| `htons()` / `ntohs()` / `htonl()` | Convertit des entiers entre l'ordre des octets hôte et réseau. |
| `inet_pton()` | Convertit une IPv4 textuelle en adresse binaire. |
| `fcntl()` | Configure les descripteurs en non bloquant. |
| `poll()` / `getsockopt()` | Vérifie la fin d'une connexion TCP non bloquante. |
| `setsockopt()` | Configure notamment `SO_REUSEADDR`. |
| `FD_ZERO`, `FD_SET`, `FD_ISSET`, `select()` | Construit et surveille les ensembles de descripteurs. |
| `close()` | Libère un descripteur POSIX. |
| `XOpenDisplay()` | Ouvre la connexion au serveur graphique X11. Ce serveur graphique n'est pas un serveur central du jeu. |
| `XCreateSimpleWindow()` / `XCreateGC()` / `XCreatePixmap()` | Crée la fenêtre, le contexte graphique et le tampon d'affichage. |
| `XSelectInput()` / `XPending()` / `XNextEvent()` | Sélectionne et traite les événements graphiques. |
| `XFillRectangle()` / `XDrawRectangle()` / `XDrawString()` | Dessine des formes et du texte. |
| `XCopyArea()` / `XFlush()` | Copie le tampon vers la fenêtre et transmet les commandes. |

## 14. Fonctionnement du Makefile

GNU Make automatise la compilation séparée et l'édition de liens. Le Makefile recherche récursivement les fichiers C et H, exclut les dossiers cachés et les répertoires `Old/` et `tests/` de l'exécutable principal, et construit les listes `SRC`, `HDR`, `OBJ`, `DEP` et `INCLUDES`.

```mermaid
flowchart LR
    A[Recherche récursive C et H] --> B[Exclure Old et tests]
    B --> C[Fichiers C]
    B --> D[Headers et options -I]
    C --> E[GCC compilation séparée]
    D --> E
    E --> F[Fichiers .o et .d]
    F --> G[GCC édition de liens -lX11]
    G --> H[main.out]
```

| Option GCC | Rôle |
| --- | --- |
| `-std=c11` | Utilise le standard C11 |
| `-Wall -Wextra -Wpedantic` | Active des avertissements supplémentaires |
| `-I` | Ajoute un chemin de recherche des en-têtes |
| `-c` | Compile sans effectuer l'édition de liens |
| `-MMD -MP` | Génère les dépendances des en-têtes et les cibles auxiliaires |
| `-o` | Définit le nom du fichier produit |
| `-lX11` | Lie la bibliothèque X11 |

La règle `%.o: %.c` compile chaque source. `-include $(DEP)` permet de recompiler les objets dépendant d'un fichier d'en-tête modifié. Les tests sont compilés séparément : sinon, plusieurs fonctions `main()` provoqueraient une erreur de l'éditeur de liens.

Exemple d'exclusion supplémentaire : `make EXCLUDE_DIRS="Autre"`. Les exclusions `Old` et `tests` restent actives. Les nouveaux modules C/H dans `P2P/` sont automatiquement détectés ; ils ne doivent pas définir une autre fonction `main()`.

Le nettoyage est récursif, y compris pour les objets orphelins. Le Makefile contient aussi des branches de nettoyage pour Windows, mais la construction de l'IHM est prévue pour Linux/WSL uniquement.

## 15. Tests et résultats

### 15.1. Tests unitaires

```bash
make test
```

`tests/test_jeu.c` utilise `assert()` pour vérifier l'initialisation, les bornes de 1 à 60, les prises de 0 et 4 refusées, les coups hors tour, le dépassement du nombre restant, le changement de joueur, la victoire, l'interdiction de jouer après la fin et une partie à trois joueurs.

### 15.2. Tests d'intégration réseau

```bash
make test-network
```

`tests/test_reseau.py` lance des instances réelles de `main.out` en mode `--headless`, avec des sockets sur l'interface loopback, puis compare leurs journaux. Les fonctions principales du banc de test sont :

| Élément | Rôle |
| --- | --- |
| `ports(n, mode)` | Sélectionne des ports pour les processus de test. |
| `Pair` | Encapsule un processus de jeu et ses échanges de test. |
| `wait(pairs, condition, timeout=7)` | Attend une condition de test avec un délai maximal. |
| `synchronized(pairs, turn, left, winner)` | Vérifie le tour, le nombre restant, le gagnant et la cohérence des pairs. |
| `partie(mode, players, total)` | Exécute une partie complète en TCP ou UDP avec le nombre de participants choisi. |
| `faux_pair_udp()` | Vérifie refus, retransmission, doublon et divergence avec un pair de test contrôlé. |
| `config_incompatible()` | Vérifie la détection de configurations incompatibles en TCP. |

### 15.3. Résultats conservés avec le projet

Le fichier [captures/tests_reseau.txt](captures/tests_reseau.txt) contient les résultats de la campagne fournie :

| Test | Résultat consigné |
| --- | --- |
| TCP : 2 joueurs | OK — J1 gagne, hash `6b47eeb6` |
| TCP : 3 joueurs et 1 spectateur | OK — J3 gagne, hash `b3f16018` |
| UDP : 2 joueurs | OK — J1 gagne, hash `bf2acd16` |
| UDP : 3 joueurs et 1 spectateur | OK — J3 gagne, hash `9d99db15` |
| UDP : coup hors tour | Refusé |
| UDP : absence de confirmation | Retransmission observée |
| UDP : rejeu d'un coup | Pas de double application |
| UDP : divergence | Détectée |
| TCP : paramètres initiaux incompatibles | Détectés |

Les empreintes correspondent aux sessions et actions de ces tests, pas à une valeur universelle. Les captures graphiques sont disponibles dans `captures/` : menu, deux vues avant/après un coup et victoire. Elles proviennent des essais X11 de la version fournie. Elles ne constituent pas des captures de paquets réseau.

| Validation complémentaire | Statut |
| --- | --- |
| Deux ordinateurs physiques sur un LAN | À réaliser |
| WSL2 entre deux machines avec pare-feu réel | À réaliser |
| Captures TCP et UDP Wireshark | À réaliser |
| Rapport final avec analyse des traces réelles | À réaliser |

## 16. Analyse avec Wireshark

L'objectif est d'observer les échanges générés par le jeu, de comprendre les couches réseau et de relever les informations lisibles par un observateur. Effectuer les essais uniquement sur les machines et réseaux autorisés.

### 16.1. Procédure

1. Installer Wireshark si nécessaire (`sudo apt install wireshark`) et disposer des droits de capture appropriés.
2. Sélectionner l'interface `lo` pour deux processus sur la même machine, ou l'interface Ethernet/Wi-Fi utilisée sur le LAN.
3. Commencer la capture **avant** de lancer les pairs pour observer l'établissement TCP.
4. Jouer quelques tours, quitter les pairs puis arrêter la capture.
5. Enregistrer les fichiers réels dans `captures/tcp.pcapng` et `captures/udp.pcapng`.

Filtres d'affichage pour les ports 5000 et 5001 :

```text
tcp.port == 5000 || tcp.port == 5001
udp.port == 5000 || udp.port == 5001
```

En TCP, utiliser **Follow > TCP Stream** pour reconstruire les lignes d'une connexion. Examiner les deux flux correspondant aux deux directions applicatives. En UDP, ouvrir les datagrammes et consulter `Packet Bytes` pour voir les messages ASCII. Les filtres sont à adapter si les ports choisis sont différents.

### 16.2. Informations à relever

| Couche | Informations attendues à vérifier dans les traces |
| --- | --- |
| IP | Adresses source et destination |
| TCP | Ports, SYN/SYN-ACK/ACK, numéros de séquence, ACK, éventuelles retransmissions, FIN/RST |
| UDP | Ports, taille du datagramme, éventuelles répétitions de messages applicatifs |
| Application V1 | Session, identifiant, type, joueurs, total, initial, tour, prise, avant/après et empreintes |
| Temps | Intervalle entre confirmations, délai de propagation d'un coup et éventuelle retransmission |

Les ACK TCP et les messages `STATE` ont des significations différentes. Les numéros de séquence TCP comptent des octets, alors que le champ `tour` compte les coups appliqués. La période de 250 ms est un paramètre logiciel : les intervalles réels peuvent varier suivant l'ordonnancement et la charge.

Dans le rapport, annoter au moins un établissement de connexion TCP, un coup et ses confirmations pour chaque transport, puis comparer les résultats. Si une retransmission n'apparaît pas dans une trace réelle, ne pas prétendre l'avoir observée. La capture brute n'a pas été possible dans l'environnement de la campagne fournie faute de permissions ; aucun fichier pcap fictif n'est inclus.

## 17. Sécurité et limites

L'exercice demande d'analyser au moins deux manières d'exploiter les informations révélées par les traces. Les exemples ci-dessous sont des scénarios pédagogiques pour un environnement contrôlé, pas des preuves d'attaques réussies sur un réseau externe.

### 17.1. Scénario A — Triche et rejeu par un pair malveillant

Un pair connaît les règles, le format des messages et le dernier état. Il peut tenter de jouer hors de son tour, de prendre un nombre d'allumettes interdit ou de rejouer un ancien coup. Le programme vérifie les champs du message, le tour et l'historique, puis reproduit les calculs avec `jeu_jouer()`. Les coups invalides sont refusés et un ancien coup identique ne doit pas être appliqué deux fois. Les essais UDP fournis démontrent le refus d'un coup hors tour et la protection contre le double retrait lors d'un rejeu.

Limite : les empreintes FNV-1a sont publiques et calculables. Un pair peut mentir sur les confirmations, annoncer des empreintes contradictoires ou empêcher la progression en ne confirmant jamais son état. Le mécanisme détecte certaines divergences, mais il n'assure pas un consensus byzantin.

### 17.2. Scénario B — Écoute et usurpation de pair

Les messages circulent en clair. Un observateur ayant accès aux échanges peut lire les noms de session, les identifiants et les coups. Les contrôles d'IPv4 et, en UDP, de port source, ne constituent pas une authentification cryptographique. En TCP, des pairs partageant une même IPv4 ne sont pas distingués par ce contrôle d'adresse seul.

Un message contradictoire présenté comme provenant d'un pair connu, s'il franchit ces contrôles, peut déclencher le blocage de la partie ; un `QUIT` ou `ERROR` accepté peut également interrompre la progression. Le test de divergence fourni montre le blocage du protocole face à une confirmation incompatible, mais ne démontre pas une usurpation réseau externe réussie.

### 17.3. Protections et améliorations possibles

| Risque | Protection actuelle | Amélioration envisageable (non implémentée) |
| --- | --- | --- |
| Prise illégale | Validation des règles | Tests supplémentaires et fuzzing |
| Rejeu d'un coup | Tour et historique | Identifiants de session aléatoires et authentifiés |
| Divergence | Empreintes et blocage | Empreintes cryptographiques et protocole de récupération |
| Usurpation | Contrôles d'adresse, port UDP et ID | Authentification par clé ou signatures |
| Écoute | Aucune confidentialité | TLS pour TCP, DTLS pour UDP |
| Déni de service | Limites de taille et de connexions ; timeout | Limitation de débit, authentification, quotas |
| Pair absent | Blocage des actions après timeout | Reconfiguration et reprise de partie explicitement négociées |

### 17.4. Limites de conception

- IPv4 uniquement ; pas de découverte automatique, NAT traversal ou relais Internet.
- Maximum 8 pairs, 60 allumettes, 31 caractères pour une session ; l'IHM n'est pas redimensionnable.
- Toutes les adresses doivent être connues avant le démarrage. Pas de connexion dynamique d'un nouveau joueur ou spectateur.
- Chaque spectateur participe aux confirmations : son absence peut bloquer le jeu.
- Pas de sauvegarde sur disque, de récupération après redémarrage ni de consensus byzantin.
- Les messages ne sont ni chiffrés ni authentifiés. Une empreinte identique n'est pas une preuve cryptographique ; les confirmations sont des déclarations distantes.
- TCP et UDP utilisent une diffusion vers tous les pairs, donc le nombre d'échanges augmente quadratiquement avec N.
- Une livraison instantanée, une progression sous perte permanente ou la garantie de réception de `QUIT` ne sont pas assurées.

Ce projet vise un réseau local pédagogique de confiance, pas un service Internet en production.

## 18. Dépannage

| Symptôme | Vérification / solution |
| --- | --- |
| `multiple definition of main` | Utiliser le Makefile fourni ; vérifier que `Old/` et `tests/` sont exclus et qu'aucun autre module compilé ne contient `main()`. Faire `make mproper` puis `make`. |
| `X11/Xlib.h: No such file` | Installer `libx11-dev`. |
| `cannot find -lX11` | Vérifier les bibliothèques et en-têtes X11. |
| `Impossible d'ouvrir X11` | Vérifier `DISPLAY`, WSLg ou le serveur X11 ; utiliser `--headless` en réseau ou `--console` en local pour tester sans fenêtre. |
| `Impossible d'ouvrir le port` | Vérifier si le port est déjà utilisé, par exemple `ss -ltn` (TCP) ou `ss -lun` (UDP). Choisir un port libre. |
| `Attente pairs` | Vérifier les IP, ports, mode, session, pare-feu et lancement de tous les pairs. |
| `Configuration differente` | Harmoniser joueurs, total et nombre initial, puis redémarrer. |
| `Divergence d'etat` | Fermer toutes les instances et relancer une nouvelle session. Conserver les journaux pour l'analyse. |
| Boutons grisés | Ce n'est pas le tour local, une synchronisation manque, le pair est spectateur ou la partie est terminée. |
| Une IP distante ne répond pas sous WSL2 | Vérifier NAT, routage, pare-feu Windows/Hyper-V et possibilité de joindre l'adresse réelle. Tester d'abord `127.0.0.1`. |
| Pas de handshake TCP dans Wireshark | Démarrer la capture avant les instances et sélectionner la bonne interface. |
| Ancien exécutable encore présent | Lancer `make mproper` à la racine ; les répertoires cachés sont exclus du nettoyage. |

## 19. Sources et état du projet

### Sources indiquées par le sujet

| Référence | Lien | Application au projet |
| --- | --- | --- |
| IBM | [Tutoriel sockets](https://developer.ibm.com/tutorials/l-sock/) | Architecture et fonctions de communication réseau |
| Developpez.com | [Les sockets en C](https://broux.developpez.com/articles/c/sockets/#LV) | Sockets TCP/UDP et gestion des descripteurs |
| Université de Crète | [Socket programming tutorial](https://www.csd.uoc.gr/~hy556/material/tutorials/cs556-3rd-tutorial.pdf) | Programmation réseau client-serveur et multiplexage |
| Colby College | [Makefile tutorial](https://www.cs.colby.edu/maxwell/courses/tutorials/maketutor/) | Compilation séparée, dépendances et automatisation |

Ces références sont celles citées dans le sujet. Le code regroupe les rôles client et serveur au lieu de reprendre une architecture avec serveur de jeu central. Les détails d'implémentation documentés ici proviennent des fichiers sources du dépôt.

### Avancement

- [x] Logique du jeu en C
- [x] IHM locale X11
- [x] P2P TCP et UDP
- [x] Plusieurs joueurs et spectateurs
- [x] Validation des coups et comparaison des états
- [x] Tests unitaires et tests réseau sur loopback
- [x] Documentation d'utilisation et description du code
- [ ] Essais entre deux ordinateurs physiques
- [ ] Captures Wireshark TCP et UDP
- [ ] Analyse des traces et rapport final pour Moodle

Pour le dépôt GitHub, ce `README.md` constitue la documentation unique. Le sujet demande toutefois un fichier `Readme.txt` pour le rendu Moodle : si cette exigence de nommage est stricte, fournir lors du rendu une version texte issue de cette même documentation, sans maintenir deux README divergents dans le dépôt.
