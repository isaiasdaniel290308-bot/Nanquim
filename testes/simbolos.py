#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Nanquim
# SPDX-License-Identifier: GPL-3.0-or-later
"""Símbolos nos textos da interface que a fonte do app (Satoshi, reserva Montserrat) não desenha.

No Android o símbolo que falta vira um quadradinho (▯): foi o que aconteceu com ▾ ("Mais ▾")
e ↻ (alça de girar da Cena 3D). Este teste olha os textos entre aspas de nanquim-src/libs/ui e
falha se aparecer um caractere fora da lista conferida na Montserrat. Para um símbolo novo:
confira na fonte (fontTools) e acrescente em PERMITIDOS, ou desenhe o ícone com QPainter.
"""
import glob
import os
import re
import sys

# Conferidos na Montserrat-Regular (fontTools), além de todo o latim até U+024F
PERMITIDOS = set("‐‑‒–—―‘’‚“”„†‡•…‰′″‹›€−←↑→↓↔↕⅓°·×")
# Textos que não são mostrados (identificadores internos do Krita)
IGNORAR = ("My Favorites",)

raiz = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "nanquim-src", "libs", "ui")
literal = re.compile(r'"((?:[^"\\]|\\.)*)"')
erros = []
for caminho in sorted(glob.glob(os.path.join(raiz, "*.h")) + glob.glob(os.path.join(raiz, "*.cpp"))):
    with open(caminho, encoding="utf-8") as f:
        for n, linha in enumerate(f, 1):
            if linha.lstrip().startswith(("*", "/*")):
                continue  # comentário de bloco
            codigo = linha.split("//")[0] if "http" not in linha else linha
            if any(x in codigo for x in IGNORAR):
                continue
            for m in literal.finditer(codigo):
                for ch in m.group(1):
                    if ord(ch) > 0x24F and ch not in PERMITIDOS:
                        erros.append("%s:%d  %s (U+%04X)" % (os.path.basename(caminho), n, ch, ord(ch)))

if erros:
    print("FALHOU: símbolos que a fonte do app não desenha (viram ▯ no Android):")
    for e in erros:
        print("  " + e)
    sys.exit(1)
print("OK: nenhum símbolo fora da fonte nos textos da interface")
