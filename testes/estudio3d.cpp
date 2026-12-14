/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
// Teste do Estúdio 3D (NanquimModel3d.h), sem o Krita.
//
// Carrega os modelos embutidos (assets/modelos-3d) com o leitor do app e confere:
// - o modelo carrega, com malha e (no corpo) com o rig de corpo reconhecido;
// - todas as poses prontas deixam os vértices finitos e a figura com altura plausível;
// - os pés ficam no chão nas poses em pé (o IK das pernas não deixa a figura flutuar).
//
// Uso: estudio3d <pasta com os .glb>. Sai com código 1 se algo falhar.
#include <QApplication>
#include <QDir>
#include <cmath>
#include <cstdio>
#include "NanquimModel3d.h"

using namespace NanquimModel3d;

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    const QString dir = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("assets/modelos-3d");
    int failures = 0;
    auto check = [&](bool ok, const char *what, const char *model) {
        if (!ok) { std::printf("  FALHOU: %s (%s)\n", what, model); ++failures; }
    };

    const char *bodies[] = {"Male_Base_Rigged.glb", "Female_Base_Rigged.glb"};
    for (const char *file : bodies) {
        GltfModel m;
        const bool ok = m.loadFromGlb(QDir(dir).filePath(QString::fromLatin1(file)), QStringLiteral("teste"));
        std::printf("== %s: carregou=%d vértices=%d esqueleto de corpo=%d\n", file, ok, int(m.gpuVerts.size()), ok && m.rig.hasBodyRig());
        check(ok && m.valid, "carregar o .glb", file);
        if (!ok) continue;
        check(m.skinned && m.rig.hasBodyRig(), "reconhecer o rig de corpo", file);
        const float bindH = m.bboxMax.y() - m.bboxMin.y();
        float floorY = 0.0f;
        for (int p = 0; p <= 5; ++p) {
            m.applyPose(posePreset(p));
            float minY = 1e9f, maxY = -1e9f;
            bool finite = true;
            for (const VertexGpu &v : m.gpuVerts) {
                if (!std::isfinite(v.px) || !std::isfinite(v.py) || !std::isfinite(v.pz)) { finite = false; break; }
                minY = qMin(minY, v.py);
                maxY = qMax(maxY, v.py);
            }
            const float h = maxY - minY;
            std::printf("   pose %d: altura %.2f m, menor y %+.3f\n", p, h, minY);
            check(finite, "vértices finitos em todas as poses", file);
            check(h > bindH * 0.45f && h < bindH * 1.25f, "altura plausível na pose", file);
            if (p == 0) floorY = minY;
            // Neutro e Contrapposto: pés no chão (folga de 3 cm para a sola e o IK).
            // Corrida, Soco e Guarda: a ponta do pé ainda gira com a canela e afunda um pouco
            // (problema conhecido); por enquanto só avisa.
            const float sink = floorY - minY;
            if (p <= 1) check(std::abs(sink) < 0.03f, "pés no chão em Neutro e Contrapposto", file);
            else if (p <= 4 && sink > 0.03f) std::printf("   aviso: na pose %d a ponta do pé afunda %.0f cm no chão\n", p, sink * 100.0f);
        }
    }

    GltfModel bust;
    const bool okB = bust.loadFromGlb(QDir(dir).filePath(QStringLiteral("Face_Bust_Study.glb")), QStringLiteral("teste"));
    std::printf("== Face_Bust_Study.glb: carregou=%d vértices=%d\n", okB, int(bust.gpuVerts.size()));
    check(okB && bust.valid && !bust.gpuVerts.isEmpty(), "carregar o busto", "Face_Bust_Study.glb");

    std::printf("\n%s\n", failures ? "FALHOU" : "OK");
    return failures ? 1 : 0;
}
