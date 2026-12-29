#!/bin/sh
here=$(CDPATH= cd -- "$(dirname "$0")" && pwd) || exit 1
if ! command -v python3 >/dev/null 2>&1; then
    echo "Install Python 3.9 or newer, then open this updater again."
    result=1
else
    python3 -I "$here/harmonic_thread_update.py" "$@"
    result=$?
fi
if [ "$#" -eq 0 ] && [ -t 0 ]; then
    printf 'Press Return to close. '
    read -r answer
fi
exit "$result"
