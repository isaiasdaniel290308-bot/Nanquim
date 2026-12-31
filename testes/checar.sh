#!/usr/bin/env bash
# Checagem rápida do Nanquim (~2 min), sem o Krita: compila os arquivos próprios que só
# dependem do Qt e roda os testes da Cena 3D, do Estúdio 3D e do medidor de fluidez.
# Uso: testes/checar.sh   (precisa de g++ e do Qt 5 de desenvolvimento: qtbase5-dev, libqt5svg5-dev)
set -euo pipefail
cd "$(dirname "$0")/.."

QT_FLAGS="$(pkg-config --cflags --libs Qt5Widgets Qt5Svg Qt5Test Qt5Concurrent)"
CXX="${CXX:-g++}"
# as regras do CMakeLists do Krita (ver testes/checar-krita.sh)
COMUM=(-std=c++17 -fPIC -DQT_USE_QSTRINGBUILDER -DQT_STRICT_ITERATORS -DQT_NO_URL_CAST_FROM_STRING -O2 -Wall -Wextra -Wno-unused-parameter -Itestes/stub -Inanquim-src/libs/ui)
SAIDA="$(mktemp -d)"
trap 'rm -rf "$SAIDA"' EXIT
export QT_QPA_PLATFORM=offscreen

echo "== Símbolos dos textos da interface"
python3 testes/simbolos.py

echo "== Cor de destaque segue os Ajustes"
python3 testes/destaque.py

echo "== Estilos passam pela paleta do tema"
python3 testes/cores.py

echo "== Escala visual (cantos, fontes e pesos)"
python3 testes/escala.py

echo "== Compilando os cabeçalhos que só dependem do Qt"
for h in NanquimTheme.h NanquimScene3dGeometry.h NanquimWallPainter.h NanquimSceneParts.h NanquimGroupPainter.h NanquimSceneVehicles.h NanquimSceneStreet.h NanquimSceneInterior.h NanquimScenePresets.h NanquimCityBuildings.h NanquimScene3d.h NanquimModel3d.h NanquimSlider.h NanquimSubView.h NanquimWheel.h NanquimTabletUi.h NanquimSutImport.h NanquimAnimMeter.h NanquimWindowFit.h NanquimPageLight.h NanquimFileThumb.h NanquimTextPanel.h NanquimVideoInfo.h NanquimCores.h NanquimBalloonShapes.h NanquimFrameGeometry.h NanquimLineGeometry.h NanquimTimelapseFile.h; do
    printf '#include <QApplication>\n#include "%s"\nint main() { return 0; }\n' "$h" > "$SAIDA/h.cpp"
    # shellcheck disable=SC2086
    $CXX "${COMUM[@]}" -fsyntax-only "$SAIDA/h.cpp" $QT_FLAGS
    echo "   ok  $h"
done

for t in cena3d previa estudio3d medidor janelas aliviar miniatura texto video nucleos balao requadros traco timelapse; do
    echo "== Compilando testes/$t.cpp"
    # shellcheck disable=SC2086
    $CXX "${COMUM[@]}" "testes/$t.cpp" -o "$SAIDA/$t" $QT_FLAGS
done

echo "== Estúdio 3D"
"$SAIDA/estudio3d" assets/modelos-3d
echo "== Cena 3D"
"$SAIDA/cena3d"
echo "== Prévia da Cena 3D (leve enquanto muda, completa quando para)"
"$SAIDA/previa" 2>/dev/null
"$SAIDA/medidor"
echo "== Janelas dentro da tela"
"$SAIDA/janelas" 2>/dev/null
echo "== Aliviar página"
"$SAIDA/aliviar"
echo "== Miniatura de PSD e TIFF"
"$SAIDA/miniatura"
echo "== Painel de texto"
"$SAIDA/texto" 2>/dev/null
echo "== Placa de vídeo"
"$SAIDA/video"
echo "== Núcleos do processador"
"$SAIDA/nucleos"
echo "== Balão e requadros"
"$SAIDA/balao"
"$SAIDA/requadros"
echo "== Geometria da camada de traço"
"$SAIDA/traco"
echo "== Time-lapse"
"$SAIDA/timelapse" 2>/dev/null
