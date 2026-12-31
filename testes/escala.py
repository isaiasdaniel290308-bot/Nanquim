#!/usr/bin/env python3
"""Trava a escala visual da interface (cantos, fontes e pesos), sem deixar crescer.

A escala está em NanquimTheme::Ui: cantos 6, 10 e 14 (raios de 0 a 5 px são traços
e miniaturas, ficam livres; metade da altura é pílula); fontes 11, 12, 14, 16 e 20 (22 px ou mais só em tela
de abertura); pesos 400, 600 e 700; durações só pelas constantes Motion.

Os arquivos ainda não migrados têm valores fora da escala. A contagem de cada um está
em testes/escala-base.json: ela só pode DIMINUIR. Quando uma área é migrada, rode
    python3 testes/escala.py --atualizar
para gravar a contagem menor. Valor novo fora da escala faz a checagem falhar.
"""
import json
import pathlib
import re
import sys

RAIZ = pathlib.Path(__file__).resolve().parent.parent
PASTA = RAIZ / "nanquim-src" / "libs" / "ui"
BASE = pathlib.Path(__file__).resolve().parent / "escala-base.json"

RAIO = re.compile(r"border-(?:\w+-\w+-)?radius:\s*(\d+)px")
FONTE = re.compile(r"(?:font-size:\s*|setPixelSize\()(\d+)(?:px|\))")
PESO = re.compile(r"font-weight:\s*(\d+)")
LADO = re.compile(r"(?:min-height|height|width):\s*(\d+)px")
# o mesmo canto, pintado à mão
PINTADO = re.compile(r"(?:draw|add)RoundedRect\(.*?, (\d+)(?:\.0)?, \1(?:\.0)?\)")
PESO_QT = re.compile(r"QFont::(?:ExtraBold|Medium|Light|Thin|ExtraLight)\b")
# duração escrita à mão: use NanquimTheme::Ui::MotionPress, MotionFast, MotionMedium ou MotionSlow
TEMPO = re.compile(r"setDuration\((?:\w+ \? )?\d{2,}|runOverlay\([^;]*?, (?:\w+ \? \d+ : )?\d{2,}, ")


def fora(texto):
    n = 0
    for linha in texto.split("\n"):
        # círculo e pílula: o raio é metade do lado (a borda entra na conta). Quando o lado vem do
        # código, a linha leva o comentário "pílula".
        lados = [int(v) for v in LADO.findall(linha)]
        for v in map(int, RAIO.findall(linha)):
            redondo = "// pílula" in linha or any(abs(lado / 2 - v) <= 2 for lado in lados)
            if v > 5 and v not in (6, 10, 14, 13) and not redondo:  # 13: por dentro da borda de 1 px de um 14
                n += 1
        for v in map(int, PINTADO.findall(linha)):
            if v > 5 and v not in (6, 10, 14, 13) and "// pílula" not in linha:
                n += 1
        n += len(TEMPO.findall(linha)) + len(PESO_QT.findall(linha))
    for v in map(int, FONTE.findall(texto)):
        if v < 22 and v not in (11, 12, 14, 16, 20):
            n += 1
    for v in map(int, PESO.findall(texto)):
        if v not in (400, 600, 700):
            n += 1
    return n


def contar():
    return {
        f.name: fora(f.read_text(encoding="utf-8", errors="replace"))
        for f in sorted(list(PASTA.glob("Nanquim*.h")) + list(PASTA.glob("Nanquim*.cpp")))
    }


def main():
    atual = contar()
    if "--atualizar" in sys.argv:
        BASE.write_text(json.dumps({k: v for k, v in atual.items() if v}, indent=1, ensure_ascii=False) + "\n")
        print("base gravada:", sum(atual.values()), "valores fora da escala")
        return 0
    base = json.loads(BASE.read_text()) if BASE.exists() else {}
    erros = [f"{k}: {v} fora da escala (base {base.get(k, 0)})" for k, v in atual.items() if v > base.get(k, 0)]
    if erros:
        print("Valor novo fora da escala visual (cantos 6/10/14, fontes 11/12/14/16/20, pesos 400/600/700, durações Motion):")
        print("\n".join("  " + e for e in erros))
        return 1
    print("   ok  escala visual: %d fora da escala (base %d)" % (sum(atual.values()), sum(base.values())))
    return 0


sys.exit(main())
