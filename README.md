# Moteur de dimensionnement BAEL 91 (C + Flask)

Modules disponibles
- Semelle isolee centree (methode des bielles)
- Poutre rectangulaire : flexion simple ELU (armatures simples ou doubles), verification ELS,
  effort tranchant (cadres droits), dispense de calcul de la fleche (travee sur appuis simples)

A venir : semelle filante/excentree, fleche calculee, section en T, torsion, flexion composee, plusieurs lits d'armatures.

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
