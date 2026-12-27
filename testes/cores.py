#!/usr/bin/env python3
"""Acha estilo com a paleta antiga (#2e2d29, #eeeae0...) que não passa por recolorStyle.

Essas cores são só marcadores: sem o tradutor, a peça aparece marrom no meio do tema."""
import glob, os, re, sys

MARCAS = re.compile(r'#(24231f|2e2d29|34332e|3a3934|4a4842|524f48|5a574f|eeeae0|a8a398|292824|2a2925|3d3c37|6b675d)\b|\bNQ_RELEVO'
                    r'|rgba\((46, ?45, ?41|36, ?35, ?31|29, ?28, ?25),', re.I)
raiz = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'nanquim-src', 'libs', 'ui')
erros = []
for nome in sorted(glob.glob(os.path.join(raiz, '*.h')) + glob.glob(os.path.join(raiz, '*.cpp'))):
    texto = open(nome, encoding='utf-8').read()
    for m in re.finditer(r'setStyleSheet\(', texto):
        fim, fundo, aspas = m.end(), 1, False
        while fundo and fim < len(texto):
            c = texto[fim]
            if c == '"' and texto[fim - 1] != '\\':
                aspas = not aspas
            elif not aspas:
                fundo += (c == '(') - (c == ')')
            fim += 1
        estilo = texto[m.end():fim - 1]
        if MARCAS.search(estilo) and 'recolorStyle' not in estilo:
            erros.append('%s:%d' % (os.path.basename(nome), texto.count('\n', 0, m.start()) + 1))
if erros:
    print('cores: estilo sem NanquimTheme::recolorStyle em ' + ', '.join(erros))
    sys.exit(1)
print('cores: todo estilo passa pela paleta do tema')
