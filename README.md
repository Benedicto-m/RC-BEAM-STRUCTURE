# MOTEUR DE DIMENSIONEMENT DES STRUCTURES EN BETON ARME
This project is C engine with Flask rendering, it uses the french principles of pre dimensionment called BAEL (Beton Ame aux Etats Limites)

- Spread Footing centered  (strut-and-tie method) 
- Poutre rectangulaire : flexion simple ELU (armatures simples ou doubles), verification ELS,
  effort tranchant (cadres droits), dispense de calcul de la fleche (travee sur appuis simples)

## Project structure : files & Directories

```text
PROJECT/
├── app/                        # Application / python rendering
├── engine/                     # Engine of calculations
│   ├── include/                # Header files
│   │   ├── bael.h
│   │   ├── common.h
│   │   ├── fleche.h
│   │   ├── json_flat.h
│   │   ├── poutre.h
│   │   └── semelle.h
│   ├── src/                    # source code of the engine
│   │   ├── bael.c              
│   │   ├── fleche.c
│   │   ├── json_flat.c
│   │   ├── main.c
│   │   ├── poutre.c
│   │   └── semelle.c
│   └── Makefile                # engine compilation makefile
├── tests/                      # Automatized python tests
├── .gitignore
├── exemple_poutre.json         # Input data sample (Beam)
├── exemple.json                # Input data sample (entire project)
├── README.md
├── requirements.txt            # Python dependences - Flask
├── run.py                      # Entry point python 
```



**Notes** : The comments and units used in the codebase (all files ) are in french since it my primary language and some engineering norms re below in glossary

### Core Engine (CLI)

>engine\build\bael_cli.exe < exemple.json

Input / Output : JSON. return code : 0 ok, 1 data error/calculations, 2 engine error


This results are just helper in calculations and can only be used without a qualified engineer before execution. 

