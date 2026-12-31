#!/usr/bin/env bash
# Compila e roda testes/krita/linhas.cpp contra uma cópia local do Krita com o Nanquim já compilada.
#   testes/krita/linhas.sh [peso]
# NANQUIM_LOCAL: pasta com src/ (código), b/ (ninja) e i/ (instalado). PINCEIS: pasta com arquivos .kpp.
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/../.." && pwd)"
BASE="${NANQUIM_LOCAL:?defina NANQUIM_LOCAL}"
export PINCEIS="${PINCEIS:?defina PINCEIS}"
SAIDA="$(mktemp -d)"
trap 'rm -rf "$SAIDA" "$BASE/i/bin/linhas"' EXIT
# os mesmos parâmetros com que o ninja compila NanquimLines.cpp
CMD="$(cd "$BASE/b" && ninja -t commands kritaui | awk '/NanquimLines.cpp.o/ && !ja { print; ja = 1 }' | sed 's/ -o .*//; s/-Dkritaui_EXPORTS//; s/ -fsyntax-only//')"
(cd "$BASE/b" && eval "$CMD -I$BASE/src/libs/ui/tool -O1 -o $SAIDA/linhas.o -c $RAIZ/testes/krita/linhas.cpp")
LIBS="$(find "$BASE/i/lib" -maxdepth 2 -name 'libkrita*.so.20')"
# shellcheck disable=SC2086
g++ -o "$BASE/i/bin/linhas" "$SAIDA/linhas.o" -L"$BASE/i/lib" -Wl,--allow-shlib-undefined $LIBS \
    -lQt5Widgets -lQt5Gui -lQt5Core -lQt5Xml -lQt5Concurrent -lKF5I18n
ARQ="$(ls -d "$BASE"/i/lib/*-linux-gnu 2>/dev/null | head -1 || true)"
LD_LIBRARY_PATH="$BASE/i/lib:$ARQ" QT_QPA_PLATFORM=offscreen "$BASE/i/bin/linhas" "$@" 2> "${ERROS:-/dev/null}"
