# Compilateur et options
CC = gcc
CFLAGS = -Wall
CPPFLAGS ?=
LDFLAGS ?=
LIBSDIR ?=
DEPFLAGS = -MMD -MP

# Dossiers a exclure, relativement a la racine (exemple : Old tests)
EXCLUDE_DIRS ?= Old tests

# Detection automatique du systeme
ifeq ($(OS),Windows_NT)
    SHELL := cmd.exe
    .SHELLFLAGS := /C
    EXEC = main.exe
    LIBS ?=
    PS = powershell.exe -NoProfile -NonInteractive -Command
else
    SHELL := /bin/sh
    EXEC = main.out
    CPPFLAGS += $(shell pkg-config --cflags xft)
    LIBS ?= -lX11 -lm -lXft
endif

.DEFAULT_GOAL := all
.PHONY: all run clean mproper cleanwin mproperwin list help

# Ne pas rechercher les sources ni lire les .d pour les commandes utilitaires seules.
# Une commande comme 'make clean all' conserve la recherche des sources.
NO_SCAN_GOALS := clean mproper cleanwin mproperwin help
NEED_SCAN := yes
ifneq ($(strip $(MAKECMDGOALS)),)
ifeq ($(strip $(filter-out $(NO_SCAN_GOALS),$(MAKECMDGOALS))),)
    NEED_SCAN := no
endif
endif

ifeq ($(NEED_SCAN),yes)
    # Recherche recursive native : pas de fonction wildcard recursive.
ifeq ($(OS),Windows_NT)
    FILES := $(shell $(PS) "$$ErrorActionPreference='Stop'; $$root=(Get-Location).Path; Get-ChildItem -LiteralPath . -Recurse -File | ForEach-Object { if ($$_.Extension -cin '.c','.h') { $$p=$$_.FullName.Substring($$root.TrimEnd([char]92).Length+1).Replace([char]92,[char]47); if ($$p -notmatch '(^|/)\.') { $$p } } }; Write-Output __SCAN_OK__")
else
    FILES := $(shell find . -type d -name '.*' ! -name . -prune -o -type f ! -name '.*' \( -name '*.c' -o -name '*.h' \) -print && printf '__SCAN_OK__\n')
endif
    ifeq ($(filter __SCAN_OK__,$(FILES)),)
        $(error Echec de la recherche des fichiers C/H)
    endif
    FILES := $(sort $(patsubst ./%,%,$(filter-out __SCAN_OK__,$(FILES))))
    FILES := $(filter-out $(addsuffix /%,$(EXCLUDE_DIRS)),$(FILES))
    SRC := $(filter %.c,$(FILES))
    HDR := $(filter %.h,$(FILES))
    OBJ := $(SRC:.c=.o)
    DEP := $(OBJ:.o=.d)
    INCDIRS := $(sort ./ $(dir $(HDR)))
    INCLUDES := $(addprefix -I,$(INCDIRS))
endif

all: $(EXEC)

%.o: %.c
	$(CC) $(CPPFLAGS) $(INCLUDES) $(CFLAGS) $(DEPFLAGS) -c "$<" -o "$@"

$(EXEC): $(OBJ)
	$(CC) $(LDFLAGS) -o "$@" $^ $(LIBSDIR) $(LIBS)

# Suppression recursive des objets et dependances, meme orphelins.
clean:
ifeq ($(OS),Windows_NT)
	@$(PS) "$$ErrorActionPreference='Stop'; Get-ChildItem -LiteralPath . -Recurse -File | ForEach-Object { if ($$_.Extension -in '.o','.d' -and $$_.FullName.Substring((Get-Location).Path.TrimEnd([char]92).Length+1).Replace([char]92,[char]47) -notmatch '(^|/)\.[^/]+/') { Remove-Item -LiteralPath $$_.FullName -Force } }"
else
	@find . -type d -name '.*' ! -name . -prune -o -type f \( -iname '*.o' -o -iname '*.d' \) -exec rm -f -- {} +
endif
	@echo Nettoyage termine.

# Nettoyage complet et recursif, y compris les executables des deux systemes.
mproper: clean
ifeq ($(OS),Windows_NT)
	@$(PS) "$$ErrorActionPreference='Stop'; Get-ChildItem -LiteralPath . -Recurse -File | ForEach-Object { if ($$_.Extension -in '.out','.exe' -and $$_.FullName.Substring((Get-Location).Path.TrimEnd([char]92).Length+1).Replace([char]92,[char]47) -notmatch '(^|/)\.[^/]+/') { Remove-Item -LiteralPath $$_.FullName -Force } }"
else
	@find . -type d -name '.*' ! -name . -prune -o -type f \( -iname '*.out' -o -iname '*.exe' \) -exec rm -f -- {} +
endif
	@echo Nettoyage complet termine.

cleanwin: clean
mproperwin: mproper

run: $(EXEC)
ifeq ($(OS),Windows_NT)
	.\$(EXEC)
else
	./$(EXEC)
endif

# Aide disponible sans compilation ni recherche des sources.
ifeq ($(OS),Windows_NT)
    HELP_LINE = echo $(1)
else
    HELP_LINE = printf '%s\n' '$(1)'
endif
help:
	@$(call HELP_LINE,============================================================)
	@$(call HELP_LINE,                  AIDE DU MAKEFILE)
	@$(call HELP_LINE,============================================================)
	@$(call HELP_LINE,Commandes disponibles :)
	@$(call HELP_LINE,  make             Compile le projet)
	@$(call HELP_LINE,  make all         Identique a make)
	@$(call HELP_LINE,  make run         Compile puis lance le programme)
	@$(call HELP_LINE,  make -j4         Compile avec 4 taches en parallele)
	@$(call HELP_LINE,  make list        Affiche les sources C et les headers et includes)
	@$(call HELP_LINE,  make clean       Supprime les fichiers .o et .d recursivement)
	@$(call HELP_LINE,  make mproper     Supprime aussi tous les .out et .exe recursivement)
	@$(call HELP_LINE,  make cleanwin    Alias de make clean)
	@$(call HELP_LINE,  make mproperwin  Alias de make mproper)
	@$(call HELP_LINE,  make help        Affiche cette aide)
	@$(call HELP_LINE,============================================================)
	@$(call HELP_LINE,Options :)
	@$(call HELP_LINE,  make EXCLUDE_DIRS=Old    Exclut Old de la compilation)
	@$(call HELP_LINE,  make CC=gcc              Choisit le compilateur)
	@$(call HELP_LINE,  make CFLAGS="-Wall -O2"  Choisit les options de compilation)
	@$(call HELP_LINE,  make LIBS="-lm"          Choisit les bibliotheques a lier)
	@$(call HELP_LINE,============================================================)
	@$(call HELP_LINE,Executable actuel : $(EXEC))
	@$(call HELP_LINE,Attention : mproper supprime aussi les executables des sous-dossiers.)

# Afficher les fichiers detectes sans compiler.
list:
	@echo Sources : $(SRC)
	@echo Headers : $(HDR)
	@echo Includes : $(INCDIRS)

ifeq ($(NEED_SCAN),yes)
-include $(DEP)
endif
