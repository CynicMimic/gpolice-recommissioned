#!/bin/sh
set -eu
dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
case $(dpkg --print-architecture) in amd64|i386) ;; *) echo 'Beta 2 requires amd64 or i386 Linux.' >&2; exit 1;; esac
if [ "$(id -u)" -eq 0 ]; then
    echo 'Start this installer as your normal desktop user. Only APT requires administrator access.' >&2
    exit 1
fi
pkg="$dir/gpolice-recommissioned_0.2.0-beta.2-1_all.deb"
as_admin() {
    if command -v sudo >/dev/null 2>&1; then
        sudo "$@"
    elif command -v pkexec >/dev/null 2>&1; then
        pkexec "$@"
    else
        su root -c 'exec "$@"' sh "$@"
    fi
}
if ! apt-get -s install "$pkg" >/dev/null 2>&1; then
    as_admin /usr/bin/apt-get update
fi
as_admin /usr/bin/apt-get install "$pkg"
exec /usr/bin/gpolice-setup "$dir" "$@"
