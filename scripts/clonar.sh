#!/usr/bin/env bash
# Baixa um repositório do KDE para as builds, aguentando o servidor recusar (erro 403), como
# aconteceu em 22/12/2026.
#
#   scripts/clonar.sh krita DESTINO REF     o Krita, com o espelho oficial do GitHub de reserva
#   scripts/clonar.sh deps SISTEMA PASTA    os scripts e os pacotes de dependências (android ou windows): usa
#                                           a cópia do release "deps-kde" ou, sem ela, tenta o KDE por até 2 horas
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

if [ "${1:-}" = deps ]; then
    sistema=$2; pacotes=$3
    copia="${NANQUIM_DEPS_COPIA:-https://github.com/${GITHUB_REPOSITORY:-isaiasdaniel290308-bot/Nanquim}/releases/download/deps-kde}"
    pegar() { curl -fsSL --retry 5 --retry-delay 5 -o "$2" "$copia/$1"; }

    # 1. A nossa cópia, no release "deps-kde" (feita com scripts/baixar-deps-kde.ps1)
    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT
    if pegar kde-scripts.tar.gz "$tmp/s.tar.gz"; then
        set -e
        echo "## Dependências do KDE: usando a cópia do release deps-kde"
        tar -xzf "$tmp/s.tar.gz" -C "$tmp"
        rm -rf krita-deps-management
        mkdir -p krita-deps-management/ci-utilities "$pacotes"
        tar -xzf "$tmp/krita-deps-management.tar.gz" --strip-components=1 -C krita-deps-management
        tar -xzf "$tmp/krita-ci-utilities.tar.gz" --strip-components=1 -C krita-deps-management/ci-utilities
        v=1
        while pegar "kde-$sistema-$v.tar.gz" "$tmp/p.tar.gz"; do
            tar -xzf "$tmp/p.tar.gz" -C "$pacotes"
            rm -f "$tmp/p.tar.gz"
            v=$((v + 1))
        done
        # confere um por um: arquivo que faltou subir ou chegou estragado aparece aqui, e não no meio da build
        ruins=0; total=0
        while read -r s nome versao sha; do
            [ "$s" = "$sistema" ] || continue
            total=$((total + 1))
            arq="$pacotes/$nome-${versao%-*}.tar"
            if [ ! -f "$arq" ] || [ ! -f "${arq%.tar}.json" ]; then
                echo "## falta $nome"; ruins=$((ruins + 1))
            elif [ -n "$sha" ] && [ "$(sha256sum "$arq" | cut -d' ' -f1 | tr -d '\\')" != "$sha" ]; then
                echo "## $nome chegou diferente do original"; ruins=$((ruins + 1))
            fi
        done < <(tr -d '\r' < "$tmp/lista.txt")
        if [ "$ruins" -gt 0 ] || [ "$total" -eq 0 ]; then
            echo "::error::A cópia do release deps-kde está incompleta para $sistema ($ruins de $total com problema). Rode scripts/baixar-deps-kde.ps1 e envie os arquivos de novo."
            exit 1
        fi
        echo "## $total pacotes conferidos"
        if [ -n "${GITHUB_ENV:-}" ]; then echo "NANQUIM_DEPS_GUARDADAS=1" >> "$GITHUB_ENV"; fi
        exit 0
    fi

    # 2. Sem cópia: direto do KDE
    for tentativa in $(seq 1 40); do
        rm -rf krita-deps-management
        if git clone -q -b master --depth=1 https://invent.kde.org/packaging/krita-deps-management.git \
            && git clone -q -b master --depth=1 https://invent.kde.org/packaging/krita-ci-utilities.git krita-deps-management/ci-utilities; then
            exit 0
        fi
        echo "## Tentativa $tentativa: o servidor do KDE recusou. Nova tentativa em 3 minutos."
        sleep 180
    done
    echo "::error::O servidor do KDE não respondeu em 2 horas e não há cópia no release deps-kde."
    exit 1
fi

echo "uso: clonar.sh krita DESTINO REF | clonar.sh deps android|windows PASTA_DOS_PACOTES" >&2
exit 2
