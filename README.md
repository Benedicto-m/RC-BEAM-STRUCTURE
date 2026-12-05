# Moteur de dimensionnement BAEL 91 (C + Flask)

Modules disponibles
- Semelle isolee centree (methode des bielles)
- Poutre rectangulaire : flexion simple ELU (armatures simples ou doubles), verification ELS,
  effort tranchant (cadres droits), dispense de calcul de la fleche (travee sur appuis simples)

# Structure du projet 
## Structure du projet

```text
PROJECT/
├── app/                        # Application / interface Python
├── engine/                     # Moteur de calcul en C
│   ├── include/                # Fichiers d'en-tête (.h)
│   │   ├── bael.h
│   │   ├── common.h
│   │   ├── fleche.h
│   │   ├── json_flat.h
│   │   ├── poutre.h
│   │   └── semelle.h
│   ├── src/                    # Code source C (.c)
│   │   ├── bael.c              
│   │   ├── fleche.c
│   │   ├── json_flat.c
│   │   ├── main.c
│   │   ├── poutre.c
│   │   └── semelle.c
│   ├── tests/                  # Tests unitaires du moteur C
│   └── Makefile                # Compilation du moteur
├── tests/                      # Tests globaux du projet
├── .gitignore
├── build.bat                   # Script de compilation (Windows)
├── exemple_poutre.json         # Exemple de données d'entrée (poutre)
├── exemple.json                # Exemple de données d'entrée général
├── README.md
├── requirements.txt            # Dépendances Python
├── run.bat                     # Script d'exécution (Windows)
├── run.py                      # Point d'entrée principal Python
└── test.bat                    # Script d'exécution des tests
```


Les pages éditoriales utilisent les composants serveur ; les formulaires et scènes interactives utilisent les composants clients. La palette et les classes partagées se trouvent dans `src/app/globals.css`, avec des feuilles dédiées aux scènes.


## Utilisation quotidienne (Windows)
    build.bat     compile le moteur C
    test.bat      compile + lance tous les tests
    run.bat       lance l'application sur http://127.0.0.1:5000

Regle d'or : si vous modifiez du C, relancez build.bat.
Si vous ajoutez un fichier .c, ajoutez-le dans build.bat et engine/Makefile.

## Moteur seul (CLI)
    engine\build\bael_cli.exe < exemple.json

Entree/sortie : JSON. Code retour : 0 ok, 1 erreur de donnees/calcul, 2 erreur interne.
Les resultats sont une aide au calcul : a verifier par un ingenieur avant execution.
