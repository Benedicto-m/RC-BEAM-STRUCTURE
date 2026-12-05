@echo off
call "%~dp0build.bat"
cd /d "%~dp0"
call venv\Scripts\activate
python -m unittest discover -s tests -t . -v
