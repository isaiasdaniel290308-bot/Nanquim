#!/usr/bin/env bash
# Confere a interface do Nanquim contra os cabeçalhos de verdade do Krita, sem compilar o app.
# Pega em segundos (depois da primeira vez) o erro que só apareceria no meio da build de 45 min.
#   testes/checar-krita.sh [pasta de trabalho]     (padrão: ~/.cache/nanquim-checagem)
# Precisa de g++ e dos pacotes de desenvolvimento do Qt 5, KDE Frameworks 5, lcms2, freetype,
# harfbuzz, fontconfig, eigen3 e boost (lista em docs/COMO-TRABALHAR-NO-NANQUIM.md).
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
CASA="${1:-$HOME/.cache/nanquim-checagem}"
K="$CASA/krita"
G="$CASA/gerados"
mkdir -p "$CASA/dep" "$G"
REF="$(tr -d '[:space:]' < "$RAIZ/KRITA_REF")"

# Krita com a fila de patches: refeito só quando KRITA_REF ou patches/ mudam
MARCA="$REF $(cat "$RAIZ"/patches/*.patch | sha256sum | cut -c1-16)"
if [ "$(cat "$CASA/marca" 2>/dev/null || true)" != "$MARCA" ]; then
    [ -d "$K/.git" ] || bash "$RAIZ/scripts/clonar.sh" krita "$K" "$REF"
    git -C "$K" am --abort 2>/dev/null || true
    git -C "$K" reset -q --hard "$REF"
    git -C "$K" clean -qfd
    git -C "$K" config user.name nanquim
    git -C "$K" config user.email nanquim@invalid
    for p in $(ls "$RAIZ"/patches/*.patch | LC_ALL=C sort -V); do git -C "$K" am -q --3way "$p"; done
    # cabeçalhos que o CMake geraria: aqui basta existirem
    grep -rhoE '[a-z0-9_]+_export\.h' "$K/libs" "$K/plugins" --include=*.h --include=*.cpp --include=*.cc | sort -u | while read -r h; do
        b="$(echo "${h%_export.h}" | tr '[:lower:]' '[:upper:]')"
        printf '#pragma once\n' > "$G/$h"
        for s in EXPORT NO_EXPORT DEPRECATED TEST_EXPORT EXPORT_INSTANCE EXPORT_TEMPLATE; do printf '#define %s_%s\n' "$b" "$s" >> "$G/$h"; done
    done
    find "$K" -name 'config*.h.cmake' -o -name 'config*.h.in' -o -name 'krita*version.h.cmake' -o -name 'KoConfig.h.cmake' | while read -r f; do
        o="$(basename "$f")"; o="${o%.cmake}"; o="${o%.in}"
        sed 's/^#cmakedefine01 \([A-Za-z_0-9]*\).*/#define \1 0/;s/^#cmakedefine .*//;s/@[A-Za-z_0-9]*@/0/g;s/\${[A-Za-z_0-9]*}/0/g' "$f" > "$G/$o"
    done
    echo "$MARCA" > "$CASA/marca"
fi
for d in lager zug immer; do
    [ -d "$CASA/dep/$d" ] || git clone -q --depth 1 "https://github.com/arximboldi/$d.git" "$CASA/dep/$d"
done
cp -a "$RAIZ/nanquim-src/." "$K/"

INC=(-I"$G" -I"$K" -I/usr/include/eigen3)
while read -r d; do INC+=(-I"$d"); done < <(find "$K/libs" "$K/plugins/tools/basictools" "$K/plugins/dockers" -type d -not -path '*/tests*' -not -path '*/qml*')
for d in lager zug immer; do INC+=(-I"$CASA/dep/$d"); done
for d in /usr/include/KF5 /usr/include/KF5/*/; do INC+=(-I"$d"); done
read -ra QT < <(pkg-config --cflags Qt5Widgets Qt5Svg Qt5Concurrent Qt5OpenGL Qt5Xml Qt5Network Qt5Sql Qt5Quick Qt5QuickWidgets Qt5PrintSupport lcms2 freetype2 harfbuzz fontconfig)
# As mesmas regras do CMakeLists do Krita: sem elas passa aqui um erro que só a build de verdade acusa
REGRAS=(-DQT_USE_QSTRINGBUILDER -DQT_NO_SIGNALS_SLOTS_KEYWORDS -DQT_NO_URL_CAST_FROM_STRING -DQT_STRICT_ITERATORS -DQT_DISABLE_DEPRECATED_BEFORE=0x050E00)
for r in "${REGRAS[@]}"; do grep -q "$(echo "${r#-D}" | cut -d= -f1)" "$K/CMakeLists.txt" || { echo "O CMakeLists do Krita não usa mais $r: atualize REGRAS"; exit 1; }; done
C="${CXX:-$(command -v clang++ || echo g++)}"
checar() { "$C" -std=c++17 -fPIC -fsyntax-only -w -fno-operator-names "${REGRAS[@]}" -DQT_NO_KEYWORDS '-DTRANSLATION_DOMAIN="krita"' "$@" "${INC[@]}" "${QT[@]}"; }
# com os nomes globais do Windows, para o choque de nomes aparecer aqui
checar -include "$RAIZ/testes/stub/nomes_windows.h" "$K/libs/ui/NanquimTabletUi.cpp"
checar "$K/libs/ui/NanquimSutImport.cpp"
checar -include "$RAIZ/testes/stub/nomes_windows.h" "$K/libs/ui/NanquimBalloon.cpp"
checar -include "$RAIZ/testes/stub/nomes_windows.h" "$K/libs/ui/NanquimFrameTool.cpp"
echo "OK: a interface compila contra os cabeçalhos do Krita"

# Os arquivos do Krita que os patches mudam. Só conta o erro em linha que veio de um patch: aqui faltam
# cabeçalhos que o CMake geraria, e um arquivo do Krita pode reclamar deles sem culpa nossa
ruim=0; pulados=""
for f in $(cat "$RAIZ"/patches/*.patch | sed -n 's|^+++ b/||p' | grep -E '\.(cpp|cc)$' | sort -u); do
    [ -f "$K/$f" ] || continue
    if ! checar -ferror-limit=0 -I"$(dirname "$K/$f")" "$K/$f" 2> "$G/erros.txt"; then
        nossas="$(git -C "$K" diff -U0 "$REF" HEAD -- "$f" | sed -nE 's/^@@ .*\+([0-9]+)(,([0-9]+))? @@.*/\1 \3/p')"
        achou="$(grep -E "^$K/$f:[0-9]+:.*error" "$G/erros.txt" | while IFS=: read -r _ n resto; do
            while read -r ini q; do [ -n "$ini" ] && [ "$n" -ge "$ini" ] && [ "$n" -lt $((ini + ${q:-1})) ] && echo "$f:$n:$resto"; done <<< "$nossas"
        done || true)"
        if [ -n "$achou" ]; then echo "$achou"; ruim=1; else pulados="$pulados $(basename "$f")"; fi
    fi
done
[ -z "$pulados" ] || echo "Aviso: não deu para conferir inteiro (faltam cabeçalhos gerados):$pulados"
[ "$ruim" = 0 ] || exit 1
echo "OK: os arquivos do Krita que os patches mudam"
