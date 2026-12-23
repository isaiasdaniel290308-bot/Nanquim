#!/usr/bin/env python3
"""Roda o run-ci-build.py do KDE aguentando o servidor de pacotes recusar.

    python scripts/ci-build-kde.py CAMINHO/run-ci-build.py [opções dele]

Com o servidor no ar, nada muda. Se ele recusar e houver pacotes guardados em
KDECI_CACHE_PATH (cache das builds anteriores), a build segue só com eles.
"""
import glob
import os
import runpy
import sys

import gitlab

GUARDADOS = glob.glob(os.path.join(os.environ["KDECI_CACHE_PATH"], "*.json"))
GitlabReal = gitlab.Gitlab


def tentar(acao, reserva):
    try:
        return acao()
    except Exception as erro:  # noqa: BLE001 - qualquer recusa serve
        if not GUARDADOS:
            raise
        print(f"## Servidor do KDE recusou ({erro}). Usando {len(GUARDADOS)} pacotes guardados.", flush=True)
        return reserva


class Projeto:
    """O projeto de pacotes; o que não é a lista passa direto para o verdadeiro."""

    def __init__(self, real):
        self._real = real
        self.packages = self

    def list(self, **opcoes):
        if self._real is None:
            return []
        return tentar(lambda: [p for p in self._real.packages.list(**opcoes)], [])

    def __getattr__(self, nome):
        return getattr(self._real, nome)


class Gitlab:
    def __init__(self, *args, **opcoes):
        self._real = GitlabReal(*args, **opcoes)
        self.projects = self

    def get(self, nome):
        return Projeto(tentar(lambda: self._real.projects.get(nome), None))


gitlab.Gitlab = Gitlab
script = os.path.abspath(sys.argv[1])
sys.argv = sys.argv[1:]
sys.path.insert(0, os.path.dirname(script))
runpy.run_path(script, run_name="__main__")
