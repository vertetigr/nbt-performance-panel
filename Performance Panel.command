#!/bin/sh
cd "$(dirname "$0")" || exit 1
if ! command -v python3 >/dev/null 2>&1 || ! python3 -S -B -c 'import sys; sys.exit(sys.version_info < (3,9))'; then
    printf '\nPython 3.9+ required / Нужен Python 3.9 или новее.\n'
    result=1
else
    python3 -S -B install.py
    result=$?
fi
printf '\nEnter / Ввод '
read -r answer
exit "$result"
