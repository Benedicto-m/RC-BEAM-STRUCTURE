@echo off
cd /d "%~dp0engine"
if not exist build mkdir build
gcc -std=c99 -Wall -Wextra -pedantic -O2 -Iinclude -o build\bael_cli src\main.c src\bael.c src\semelle.c src\poutre.c src\fleche.c src\json_flat.c -lm
if errorlevel 1 (echo ECHEC de la compilation) else (echo Compilation OK)
