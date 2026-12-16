@echo off
chcp 65001 >nul
set PYTHONIOENCODING=utf-8
cd /d "%~dp0"
"%LOCALAPPDATA%\Programs\Python\Python312-x64\python.exe" sam_brein.py --pc-mic
pause
