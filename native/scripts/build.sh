#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
if [[ -n ${PSPDEV:-} ]]; then
    export PATH="$PSPDEV/bin:$PSPDEV/psp/bin:$PATH"
fi
command -v psp-config >/dev/null || { printf 'Set PSPDEV or add psp-config to PATH.\n' >&2; exit 1; }
export PSPDEV=${PSPDEV:-$(dirname "$(psp-config --psp-prefix)")}
mkdir -p "$root/out/psp"
variant=${1:-2000}
case "$variant" in
    classic|2000) ;;
    *) printf 'Usage: bash %s [classic|2000]\n' "$0" >&2; exit 2 ;;
esac
python3 "$root/scripts/prepare_fmopl.py"
build=$(mktemp -d "$root/out/psp/tyrian-$variant-XXXXXX")
if [[ $variant == 2000 ]]; then
    engine="$build"
    cp -R "$root/vendor/opentyrian2000/src" "$build/src"
    python3 "$root/games/tyrian2000/adapt_upstream.py" "$build"
    options=(NATIVE_TYRIAN_2000=1)
else
    engine="$root/vendor/opentyrian"
    options=()
fi
make -f "$root/games/tyrian/psp.mk" -C "$build" NATIVE_ROOT="$root" ENGINE="$engine" \
    NATIVE_TYRIAN_MUSIC=1 NATIVE_FMOPL=1 "${options[@]}" -j4
(cd "$build" && sha256sum EBOOT.PBP > SHA256SUMS)
printf 'BUILD_OUTPUT=%s\n' "$build"
