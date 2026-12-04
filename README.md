# Moteur de dimensionnement BAEL 91 (C + Flask)

Etat : semelle isolee centree. Prochains modules : semelle filante, excentree, poutres.

## Installation
    cd engine && make && cd ..
    pip install -r requirements.txt
    python run.py            # http://127.0.0.1:5000

## Tests
    python -m unittest discover -s tests -t . -v

## Moteur seul (CLI)
    ./engine/build/bael_cli < exemple.json

Entree/sortie : JSON (voir app/static/js/form.js pour le format d'entree).
Code retour : 0 ok, 1 erreur de donnees/calcul, 2 erreur interne.
Les resultats sont une aide au calcul : a verifier par un ingenieur avant execution.
