#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
pin=$(cat evidence/pcrecomp-commit.txt)
if [ ! -e third_party/pcrecomp/.git ]; then
  git clone https://github.com/sp00nznet/pcrecomp.git third_party/pcrecomp
  git -C third_party/pcrecomp checkout --detach "$pin"
else
  current=$(git -C third_party/pcrecomp rev-parse HEAD)
  if [ "$current" != "$pin" ]; then
    printf '%s\n' "Refusing to change an existing upstream checkout at $current; expected pinned commit $pin." >&2
    exit 1
  fi
fi
# Reconstruct the entire patch stack from pristine pinned objects. Individual
# reverse checks cannot recognize earlier hunks changed by dependent patches.
# Only pristine/known intermediate files may be upgraded; other edits are kept.
python3 scripts/verify_patches.py --apply
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt
