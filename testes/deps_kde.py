#!/usr/bin/env python3
"""Ensaio da cópia das dependências do KDE, com um servidor de mentira (só no Windows).

Roda o scripts/baixar-deps-kde.ps1 como o usuário roda (irm | iex no Windows PowerShell), com tropeços de
rede no caminho, e depois o que as builds fazem com o resultado (scripts/clonar.sh e ci-build-kde.py).

    python testes/deps_kde.py [PASTA_DO_CI_UTILITIES]     # o Package.py de verdade do KDE, para conferir a leitura
"""
import hashlib
import http.server
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import threading
import urllib.parse

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PS1 = os.path.join(RAIZ, "scripts", "baixar-deps-kde.ps1")
BASH = r"C:\Program Files\Git\bin\bash.exe"


def tar(arquivos, gz=False):
    b = io.BytesIO()
    with tarfile.open(fileobj=b, mode="w:gz" if gz else "w") as t:
        for nome, dados in arquivos.items():
            i = tarfile.TarInfo(nome)
            i.size = len(dados)
            t.addfile(i, io.BytesIO(dados))
    return b.getvalue()


texto = open(PS1, encoding="utf-8").read()
listas = texto[texto.index("$comuns = "):texto.index("$curl = ")]
nomes = sorted({"ext_" + n for t in re.findall(r"""['"]((?:\$comuns )?[a-z0-9_ -]+)['"]""", listas)
                for n in t.replace("$comuns", "").split() if n not in ("android", "windows")})
assert len(nomes) > 80, nomes
projetos = {}
for projeto in ("teams/ci-artifacts/krita-android-arm64-v8a", "teams/ci-artifacts/krita-windows"):
    lista = []
    for i, nome in enumerate(nomes + ["ext_novo"]):
        for ramo, carimbo in (("master", 100), ("master", 200 + i), ("outro-ramo", 999)):
            deps = {"ext_novo": "master"} if nome == "ext_qt" else {}
            corpo = tar({f"{nome}.txt": os.urandom(3_000_000 if nome == "ext_qt" else 2000)})
            ficha = {"identifier": nome, "branch": ramo, "version": f"{ramo}-{carimbo}", "timestamp": carimbo,
                     "dependencies": deps, "runtime-dependencies": {}}
            lista.append({"id": len(lista) + 1, "name": nome, "version": f"{ramo}-{carimbo}", "corpo": corpo, "ficha": ficha})
    projetos[projeto] = lista
tropecos = {"500": 1, "corte": 1}
pasta = tempfile.mkdtemp()


class Servidor(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def responder(self, dados, tipo="application/octet-stream"):
        ini = int(re.match(r"bytes=(\d+)-", self.headers["Range"]).group(1)) if self.headers.get("Range") else 0
        self.send_response(206 if ini else 200)
        self.send_header("Content-Type", tipo)
        self.send_header("Content-Length", str(len(dados) - ini))
        if ini:
            self.send_header("Content-Range", f"bytes {ini}-{len(dados) - 1}/{len(dados)}")
        self.end_headers()
        parte = dados[ini:]
        if "ext_qt" in self.path and self.path.endswith(".tar") and tropecos["corte"]:
            tropecos["corte"] -= 1  # a conexão cai no meio do pacote grande
            self.wfile.write(parte[:1_000_000])
            self.wfile.flush()
            self.connection.close()
            return
        self.wfile.write(parte)

    def do_GET(self):
        caminho, _, busca = self.path.partition("?")
        busca = dict(urllib.parse.parse_qsl(busca))
        p = [urllib.parse.unquote(x) for x in caminho.strip("/").split("/")]
        if p[0] == "script.ps1":
            return self.responder(texto.encode(), "text/plain; charset=utf-8")
        if p[0] == "copia":
            arq = os.path.join(pasta, "para-enviar", p[1])
            return self.responder(open(arq, "rb").read()) if os.path.exists(arq) else self.send_error(404)
        if p[0] == "packaging":  # o endereço do site devolve uma página: tem de cair para a API
            return self.responder(b"<html>prove que voce e gente</html>", "text/html")
        if p[-1] == "archive.tar.gz":
            repo = p[3].split("/")[1]
            return self.responder(tar({f"{repo}-master-abc/requirements.txt": b"x\n", f"{repo}-master-abc/tools/a.py": b"#\n"}, True))
        lista = projetos.get(p[3], [])
        if p[-1] == "packages":
            n, tam = int(busca["page"]), int(busca["per_page"])
            return self.responder(json.dumps([{k: x[k] for k in ("id", "name", "version")} for x in lista[(n - 1) * tam:n * tam]]).encode())
        if p[-1] == "package_files":
            x = lista[int(p[5]) - 1]
            return self.responder(json.dumps([{"file_name": "metadata.json", "size": 1, "file_sha256": "0"},
                                              {"file_name": "archive.tar", "size": len(x["corpo"]), "file_sha256": hashlib.sha256(x["corpo"]).hexdigest()}]).encode())
        x = next(x for x in lista if x["name"] == p[6] and x["version"] == p[7])
        if p[-1] == "archive.tar" and p[6] == "ext_zug" and tropecos["500"]:
            tropecos["500"] -= 1
            return self.send_error(500)
        return self.responder(json.dumps(x["ficha"]).encode() if p[-1] == "metadata.json" else x["corpo"])


srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Servidor)
threading.Thread(target=srv.serve_forever, daemon=True).start()
base = f"http://127.0.0.1:{srv.server_port}"
amb = dict(os.environ, NANQUIM_DEPS_TESTE=base, NANQUIM_DEPS_PASTA=pasta, NANQUIM_DEPS_COPIA=base + "/copia", GITHUB_ENV="")


def programa():
    subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", f"irm {base}/script.ps1 | iex"], env=amb, check=True)


programa()
assert not any(tropecos.values()), f"os tropeços não aconteceram: {tropecos}"
print("== De novo: nada para baixar")
programa()
os.remove(os.path.join(pasta, "windows", "ext_qt-master.tar"))
print("== De novo, com um pacote apagado")
programa()
print(os.listdir(os.path.join(pasta, "para-enviar")))

for sistema, projeto in (("android", "teams/ci-artifacts/krita-android-arm64-v8a"), ("windows", "teams/ci-artifacts/krita-windows")):
    os.chdir(tempfile.mkdtemp())
    cache = os.path.join(os.getcwd(), "cache")
    subprocess.run([BASH, os.path.join(RAIZ, "scripts", "clonar.sh").replace("\\", "/"), "deps", sistema, cache.replace("\\", "/")], env=amb, check=True)
    assert os.path.exists("krita-deps-management/requirements.txt") and os.path.exists("krita-deps-management/ci-utilities/tools/a.py")
    fichas = [json.load(open(os.path.join(cache, f))) for f in os.listdir(cache) if f.endswith(".json")]
    assert len(fichas) == {"android": 62, "windows": 84}[sistema], f"{sistema}: {len(fichas)} pacotes"  # os das builds boas + ext_novo
    assert all(f["branch"] == "master" and f["timestamp"] >= 200 for f in fichas), "pegou versão velha ou de outro ramo"
    for f in fichas:
        x = next(x for x in projetos[projeto] if x["name"] == f["identifier"] and x["version"] == f["version"])
        assert open(os.path.join(cache, f"{f['identifier']}-master.tar"), "rb").read() == x["corpo"], f["identifier"]
    print(f"== {sistema}: {len(fichas)} pacotes iguais aos do servidor")
    if len(sys.argv) > 1:
        ciu = shutil.copytree(sys.argv[1], os.path.join(os.getcwd(), "ciu"))
        with open(os.path.join(ciu, "run.py"), "w", encoding="utf-8") as r:
            r.write("import os\nfrom components import Package\n"
                    f"r = Package.Registry({cache!r}, 'https://invent.kde.org/', None, {projeto!r})\n"
                    "d = r.retrieveDependencies({'ext_qt': 'master', 'ext_zug': 'master'})\n"
                    "assert {x[1]['identifier'] for x in d} == {'ext_qt', 'ext_zug', 'ext_novo'} and all('FromCache' in str(x[2]) for x in d), d\n"
                    "print('== Package.py do KDE leu a cópia')\n")
        subprocess.run([sys.executable, os.path.join(RAIZ, "scripts", "ci-build-kde.py"), os.path.join(ciu, "run.py")],
                       env=dict(amb, NANQUIM_DEPS_GUARDADAS="1"), check=True)

print("== Cópia incompleta tem de parar a build")
os.remove(os.path.join(pasta, "para-enviar", "kde-windows-1.tar.gz"))
os.chdir(tempfile.mkdtemp())
r = subprocess.run([BASH, os.path.join(RAIZ, "scripts", "clonar.sh").replace("\\", "/"), "deps", "windows", "cache"], env=amb)
assert r.returncode == 1
print("OK")
