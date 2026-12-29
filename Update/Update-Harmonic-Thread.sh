#!/bin/sh
set -eu
case "$0" in
    */*) script_parent=${0%/*} ;;
    *) script_parent=. ;;
esac
here=$(CDPATH= cd -- "$script_parent" && pwd)
exec python3 -I "$here/harmonic_thread_update.py" "$@"
