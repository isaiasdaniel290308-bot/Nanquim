#!/usr/bin/env bash
# Baixa um repositório do KDE para as builds, aguentando o servidor recusar (erro 403), como
# aconteceu em 22/12/2026.
#
#   scripts/clonar.sh krita DESTINO REF     o Krita, com o espelho oficial do GitHub de reserva
#   scripts/clonar.sh espera URL DESTINO    só existe no servidor do KDE: tenta por até 2 horas
set -uo pipefail

if [ "${1:-}" = krita ]; then
    dest=$2; ref=$3
    for url in https://invent.kde.org/graphics/krita.git https://github.com/KDE/krita.git; do
        rm -rf "$dest"
        echo "## Baixando o Krita de $url"
        git clone --filter=blob:none --no-checkout "$url" "$dest" || continue
        # o espelho não mostra a linha 5.3 nos ramos, mas entrega o commit pedido pelo número
        if git -C "$dest" checkout -q "$ref" 2>/dev/null || git -C "$dest" checkout -q "origin/$ref" 2>/dev/null \
            || { git -C "$dest" fetch -q --filter=blob:none origin "$ref" && git -C "$dest" checkout -q FETCH_HEAD; }; then
            git -C "$dest" log -1 --format='Base: %h %s (%ad)' --date=short
            exit 0
        fi
        echo "## $ref não está em $url"
    done
    echo "::error::Não consegui baixar o Krita ($ref) nem do KDE nem do espelho no GitHub."
    exit 1
fi

if [ "${1:-}" = espera ]; then
    url=$2; dest=$3
    for tentativa in $(seq 1 40); do
        rm -rf "$dest"
        git clone "$url" "$dest" -b master --depth=1 && exit 0
        echo "## Tentativa $tentativa: $url recusou. Nova tentativa em 3 minutos."
        sleep 180
    done
    echo "::error::$url não respondeu em 2 horas."
    exit 1
fi

echo "uso: clonar.sh krita DESTINO REF | clonar.sh espera URL DESTINO" >&2
exit 2
