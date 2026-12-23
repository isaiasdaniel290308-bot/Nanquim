#!/usr/bin/env python3
"""Roda o run-ci-build.py do KDE com a nossa cópia dos pacotes, sem falar com o servidor deles.

    python scripts/ci-build-kde.py CAMINHO/run-ci-build.py [opções dele]

NANQUIM_DEPS_GUARDADAS=1 (posto por scripts/clonar.sh quando a cópia do release "deps-kde" existe)
faz a build usar só o que está em KDECI_CACHE_PATH. Sem ela, nada muda: vem tudo do KDE.
"""
import os
import runpy
import sys

import gitlab


class SemServidor:
    """O que o script do KDE pede ao GitLab: um projeto com a lista de pacotes, aqui vazia.

    Com a lista vazia ele procura só entre os pacotes guardados."""

    def __init__(self, *args, **opcoes):
        self.projects = self.packages = self

    def get(self, nome):
        return self

    def list(self, **opcoes):
        return []


if os.environ.get("NANQUIM_DEPS_GUARDADAS") == "1":
    print("## Pacotes do KDE: usando a copia do release deps-kde", flush=True)
    gitlab.Gitlab = SemServidor
    os.environ["KDECI_ALLOW_PACKAGE_OVERRIDE_BY_CACHE"] = "1"  # opção do próprio script do KDE
script = os.path.abspath(sys.argv[1])
sys.argv = sys.argv[1:]
sys.path.insert(0, os.path.dirname(script))
runpy.run_path(script, run_name="__main__")
