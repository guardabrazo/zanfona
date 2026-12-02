#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Zanfoña: scripted backup -> install -> verify with the M-Flasher CLI.
#
#   tools/flash.sh info                 what is on the unit (read only)
#   tools/flash.sh backup               full 1 MiB flash backup into backups/ (read only)
#   tools/flash.sh install PKG.fwsc     backup first, then install the package
#   tools/flash.sh restore BACKUP.bin   put a full backup back
#   tools/flash.sh stock PKG.fwsc       same as install, for M-VAVE's official package
#   tools/flash.sh download-mode        ask running firmware to switch to download mode
#
# Every write needs a typed "yes" here AND M-Flasher's own typed "yes" after it shows
# the plan (what changes). Never pass --yes from scripts. M-Flasher verifies every write;
# after a write this script reads the unit again (info) as a check.
#
# M-Flasher location: $MFLASHER, else `m-flasher` on PATH, else the macOS app (Applications, or its disk image mounted).
# On macOS M-Flasher asks for the admin password (root helper for USB); run from a
# local Terminal, not over SSH.
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BACKUPS="$ROOT/backups"

find_mflasher() {
    if [ -n "${MFLASHER:-}" ]; then echo "$MFLASHER"; return; fi
    if command -v m-flasher >/dev/null 2>&1; then command -v m-flasher; return; fi
    for app in "/Applications/M-Flasher.app" "$HOME/Applications/M-Flasher.app" /Volumes/M-Flasher*/M-Flasher.app; do
        if [ -x "$app/Contents/MacOS/M-Flasher" ]; then echo "$app/Contents/MacOS/M-Flasher"; return; fi
    done
    echo "M-Flasher not found. Install it from https://jvitkauskas.github.io/m-apps/flasher/" >&2
    echo "or set MFLASHER=/path/to/m-flasher" >&2
    exit 2
}

confirm() {
    printf '%s\nType "flash" to continue: ' "$1"
    read -r answer
    [ "$answer" = "flash" ] || { echo "Cancelled."; exit 1; }
}

backup() {
    mkdir -p "$BACKUPS"
    stamp="$(date +%Y%m%d-%H%M%S)"
    dir="$BACKUPS/$stamp"
    mkdir -p "$dir"
    echo "== Backing up the whole flash into $dir"
    "$MF" backup "$dir"
    ls -l "$dir"
    # keep a checksum next to it so a later restore can be checked
    (cd "$dir" && shasum -a 256 ./* > SHA256SUMS)
    echo "$dir" > "$BACKUPS/LATEST"
    echo "== Backup done: $dir"
}

check_pkg() {
    pkg="$1"
    [ -f "$pkg" ] || { echo "No such package: $pkg" >&2; exit 2; }
    case "$pkg" in *.fwsc) ;; *) echo "Not a .fwsc package: $pkg" >&2; exit 2 ;; esac
    echo "== Package: $pkg"
    shasum -a 256 "$pkg"
}

MF="$(find_mflasher)"

# The writes need the unit in download mode. A running unit (stock, Felucca or Zanfona) is sent
# there over USB MIDI; one already in download mode makes this fail harmlessly, and the next
# step then finds it.
to_download_mode() {
    echo "== Switching the unit to download mode (if it is running)"
    "$MF" download-mode || echo "   (not switched: already in download mode, or not found; going on)"
}
cmd="${1:-}"
[ -n "$cmd" ] || { sed -n '3,10p' "$0"; exit 2; }
shift

case "$cmd" in
    info)          "$MF" info ;;
    download-mode) "$MF" download-mode "$@" ;;
    backup)        to_download_mode; backup ;;
    install|stock)
        [ $# -ge 1 ] || { echo "usage: $0 $cmd PKG.fwsc" >&2; exit 2; }
        check_pkg "$1"
        to_download_mode
        "$MF" info
        backup
        confirm "About to WRITE $1 to the FM-1 (M-Flasher shows the plan next and asks again)."
        "$MF" firmware "$1" --restart
        echo "== Written and verified by M-Flasher. Unit restarting."
        ;;
    restore)
        [ $# -ge 1 ] || { echo "usage: $0 restore BACKUP.bin" >&2; exit 2; }
        [ -f "$1" ] || { echo "No such backup: $1" >&2; exit 2; }
        shasum -a 256 "$1"
        to_download_mode
        confirm "About to RESTORE the full backup $1 to the FM-1."
        "$MF" restore "$1" --restart
        ;;
    *) echo "unknown command: $cmd" >&2; exit 2 ;;
esac
