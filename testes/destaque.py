#!/usr/bin/env python3
"""Trava a cor de destaque escrita à mão.

O destaque do Nanquim segue a cor escolhida em Ajustes. Por isso nenhum arquivo da
interface, fora o NanquimTheme.h, pode escrever o verdete como QColor, e toda folha
de estilo que usa o verdete em hexadecimal tem de passar por recolorStyle().

Uma linha que precisa da cor fixa de propósito leva o comentário "cor fixa".
"""
import pathlib
import re
import sys

PASTA = pathlib.Path(__file__).resolve().parent.parent / "nanquim-src" / "libs" / "ui"
ISENTOS = {"NanquimTheme.h"}

# Família do verdete: destaque, escuro, claro, tons de seleção e texto sobre seleção
FAMILIA = {
    (0x3E, 0x8E, 0x7E), (0x2F, 0x75, 0x68), (0x6F, 0xBF, 0xAD), (0x2A, 0x3D, 0x38),
    (0x2F, 0x4A, 0x43), (0xCD, 0xE9, 0xE1), (0x25, 0x3D, 0x37), (0x5A, 0xA8, 0x98),
    (0x37, 0x7F, 0x71),
}
HEX = {"#%02x%02x%02x" % c for c in FAMILIA}
NUM = r"(0x[0-9a-fA-F]{1,2}|\d{1,3})"
QCOLOR = re.compile(r"QColor\(\s*%s\s*,\s*%s\s*,\s*%s\s*[,)]" % (NUM, NUM, NUM))
QCOLOR_HEX = re.compile(r'QColor\(\s*(?:QStringLiteral\()?"(#[0-9a-fA-F]{6})"')

# O Estúdio 3D (NanquimModel3d.h) roda sem o tema; ele tem a própria accentColor(),
# e só a cor inicial dela pode estar escrita.
INICIAL_3D = "static QColor c(0x3e, 0x8e, 0x7e);"

erros = []
for arq in sorted(PASTA.glob("*.h")) + sorted(PASTA.glob("*.cpp")):
    if arq.name in ISENTOS:
        continue
    for n, linha in enumerate(arq.read_text(encoding="utf-8").splitlines(), 1):
        if "cor fixa" in linha or INICIAL_3D in linha:
            continue
        for m in QCOLOR.finditer(linha):
            rgb = tuple(int(x, 0) for x in m.groups())
            if rgb in FAMILIA:
                erros.append(f"{arq.name}:{n}: destaque escrito como QColor{rgb}")
        for m in QCOLOR_HEX.finditer(linha):
            if m.group(1).lower() in HEX:
                erros.append(f"{arq.name}:{n}: destaque escrito como QColor(\"{m.group(1)}\")")
        if "setStyleSheet" in linha and "recolorStyle" not in linha:
            achados = [h for h in HEX if h in linha.lower()]
            if achados:
                erros.append(f"{arq.name}:{n}: folha de estilo com {achados[0]} sem recolorStyle()")

if erros:
    print("Cor de destaque escrita à mão (use NanquimTheme::palette() ou recolorStyle):")
    for e in erros:
        print("   " + e)
    sys.exit(1)
print("   ok  nenhum destaque escrito à mão")
