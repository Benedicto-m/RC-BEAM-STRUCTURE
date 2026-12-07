# MOTEUR DE DIMENSIONNEMENT DE STRUCTURES EN BÉTON ARMÉ

#### Démo Vidéo : [À CONFIRMER : URL de la vidéo]

#### Description :

Ce projet est un moteur de calcul en C couplé à un rendu web sous Flask. Il s'appuie sur les principes français de prédimensionnement appelés **BAEL** (Béton Armé aux États Limites).

> **Avertissement** : Ces résultats constituent uniquement une aide au calcul et ne doivent pas être utilisés sans validation par un ingénieur qualifié avant toute exécution.

## Fonctionnalités

- Semelle isolée centrée (méthode des bielles)
- Poutre rectangulaire : flexion simple à l'ELU (section simplement ou doublement armée), vérification à l'ELS, effort tranchant (cadres verticaux), dispense de calcul de flèche (travée sur appuis simples)
- Entrées et sorties au format JSON
- Exportation de rapports PDF depuis l'application Flask

## Structure du projet

```text
PROJECT/
├── app/                        # Application Flask / Rendu Python
├── engine/                     # Moteur de calcul
│   ├── include/                # Fichiers d'en-tête (headers)
│   │   ├── bael.h
│   │   ├── common.h
│   │   ├── fleche.h
│   │   ├── json_flat.h
│   │   ├── poutre.h
│   │   └── semelle.h
│   ├── src/                    # Code source du moteur
│   │   ├── bael.c
│   │   ├── fleche.c
│   │   ├── json_flat.c
│   │   ├── main.c
│   │   ├── poutre.c
│   │   └── semelle.c
│   └── Makefile                # Makefile de compilation du moteur
├── tests/                      # Tests automatisés Python
├── .gitignore
├── exemple_poutre.json         # Exemple d'entrée (poutre)
├── exemple.json                # Exemple d'entrée (projet complet)
├── README.md
├── requirements.txt            # Dépendances Python - Flask, fpdf2
└── run.py                      # Point d'entrée Python
```

**Note** : Les commentaires et les unités dans le code source sont en français (ma langue maternelle) ; les principaux termes d'ingénierie sont répertoriés dans le glossaire ci-dessous.

## Description des fichiers

- `run.py` : Point d'entrée Python, démarre l'application Flask.
- `app/` : Application Flask, rendu web et route d'exportation PDF `POST /api/export-pdf` (PDF généré avec `fpdf`).
- `engine/src/main.c` : Point d'entrée en ligne de commande (CLI). Transforme la bibliothèque de calcul en outil exécutable ; lit le JSON depuis `stdin` et écrit le JSON vers `stdout`.
- `engine/src/bael.c` : Enveloppe JSON pour les calculs. Appelle `bael_run`, reçoit la requête JSON, valide les données d'entrée et le dimensionnement de la structure demandée, puis formate les résultats (ou les erreurs) en JSON.
- `engine/src/semelle.c` : Règles de dimensionnement d'une semelle isolée rigide en béton armé sous poteau centré ; module métier appelé par `bael_run` lorsqu'une semelle est demandée.
- `engine/src/poutre.c` : Moteur de calcul principal pour les poutres rectangulaires en béton armé selon les règles BAEL.
- `engine/src/fleche.c` : Déformation verticale d'une poutre rectangulaire en béton armé sur appuis simples ; module de calcul pur déterminant si une poutre respecte les critères réglementaires de déformation (notamment pour éviter la fissuration des cloisons).
- `engine/src/json_flat.c` : Analyseur (parser) JSON léger, brique de base de `bael_run`. Transforme les objets imbriqués en une liste linéaire de paires clé-valeur, avec des clés concaténées par des points.
- `engine/include/` : Fichiers d'en-tête correspondant à chaque fichier source, ainsi que `common.h`.
- `engine/Makefile` : Compile le moteur vers `engine\build\bael_cli.exe`.
- `exemple.json` et `exemple_poutre.json` : Exemples de fichiers d'entrée pour l'ensemble du projet et pour une poutre.

## Choix de conception

- Le moteur de calcul est écrit en C et l'interface en Python avec Flask. Flask appelle le moteur sous forme d'exécutable en ligne de commande ; le C est choisi pour sa rapidité et sa précision de calcul.
- Les entrées/sorties au format JSON garantissent l'indépendance du moteur vis-à-vis de l'interface.
- Le rapport PDF est généré via la bibliothèque `fpdf` depuis une route Flask.
- Les commentaires et les unités dans le code sont en français, langue de la norme BAEL et ma langue maternelle.

## Installation (Windows)

### Prérequis

- Python 3 avec `pip`
- GCC (via MinGW) et `make` [`mingw32-make`]

### Étapes

1. Ouvrez l'invite de commandes (CMD) dans le dossier du projet.

2. Compilez le moteur :

```text
cd engine
make
cd ..
```

Cela génère l'exécutable `engine\build\bael_cli.exe`.

3. Installez les dépendances Python :

```text
pip install -r requirements.txt
```

4. Démarrez l'application Flask :

```text
python run.py
```

5. Ouvrez l'adresse affichée dans le terminal dans votre navigateur (généralement `http://127.0.0.1:5000`).

## Utilisation

### Moteur principal (CLI)

```text
engine\build\bael_cli.exe < exemple.json
```

Entrée / Sortie : JSON. Codes de retour : `0` = OK, `1` = erreur de données/calcul, `2` = erreur du moteur.

### Exportation PDF

Le rapport PDF est généré par l'application Flask via la route `POST /api/export-pdf`.

## Limites

- Le moteur ne couvre pas l'ensemble des structures en béton armé ; il se limite actuellement à deux éléments : la semelle isolée et la poutre, mais d'autres structures seront progressivement ajoutées.

## Glossaire

- **BAEL** : Béton Armé aux États Limites (règles françaises de calcul du béton armé aux états limites)
- **kPa** : kilopascal
- **FISSURATION** : état de fissuration du béton (cracking)
- **SEMELLE** : fondation superficielle (footing)
- **ENROBAGE** : épaisseur de béton protégeant les armatures (concrete cover)
