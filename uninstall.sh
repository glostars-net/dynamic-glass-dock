#!/usr/bin/env bash
# Removes what install.sh added. Your Noctalia settings stay.
set -euo pipefail

prefix=${DGD_PREFIX:-$HOME/.local/opt/dynamic-glass-dock}
bindir=${DGD_BINDIR:-$HOME/.local/bin}
work=${XDG_CACHE_HOME:-$HOME/.cache}/dynamic-glass-dock

[[ $prefix == /* && $prefix != / && $bindir == /* ]] || { echo "DGD_PREFIX and DGD_BINDIR must be full paths" >&2; exit 1; }
if [[ -e $prefix && ! -x $prefix/bin/noctalia ]]; then
    echo "$prefix is not a Dynamic Glass Dock install; nothing was removed" >&2
    exit 1
fi
rm -rf "$prefix" "$prefix.previous" "$work"
rm -f "$bindir/dynamic-glass-dock"
cat <<EOF
Dynamic Glass Dock is removed.
If your compositor's autostart still runs 'dynamic-glass-dock', change it back to 'noctalia' before you log out.
EOF
