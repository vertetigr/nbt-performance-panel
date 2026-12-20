@echo off
setlocal
cd /d "%~dp0"
py -3 -S -B -c "import sys; sys.exit(sys.version_info < (3,9))" >nul 2>&1
if not errorlevel 1 (
    py -3 -S -B install.py
    goto finish
)
python -S -B -c "import sys; sys.exit(sys.version_info < (3,9))" >nul 2>&1
if not errorlevel 1 (
    python -S -B install.py
    goto finish
)
echo Python 3.9+ required. See docs\INSTALL.md
:finish
pause
