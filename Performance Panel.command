#!/bin/sh
cd "$(dirname "$0")" || exit 1
python3 -B install.py
result=$?
printf '\nEnter / Ввод '
read -r answer
exit "$result"
