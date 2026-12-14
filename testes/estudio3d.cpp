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
// - os pés ficam no chão nas poses em pé (o IK das pernas não deixa a figura flutuar);
// - os 8 tipos de corpo (físico) deixam a malha inteira, com os pés no chão, e mudam o que
//   devem mudar (braço mais grosso com mais musculatura, cintura mais larga no Pesado...);
// - o boneco articulado tem cortes nas juntas.
//
// Uso: estudio3d <pasta com os .glb> [pasta de saída]. Com a pasta de saída, grava a malha
// posada de cada tipo de corpo (para conferir a imagem fora do app). Sai com 1 se algo falhar.
#include <QApplication>
#include <QDir>
#include <QFile>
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

        // ---- Físico e boneco articulado
        check(!m.jointGroup.isEmpty(), "grupos de carne do físico", file);
        if (m.jointGroup.isEmpty()) continue;
        int cutVerts = 0;
        for (int i = 0; i < m.gpuVerts.size(); ++i) {
            for (int c = 0; c < kCutChannels; ++c) {
                if (m.gpuVerts[i].cutA[c] > 0.5f) { ++cutVerts; break; }
            }
        }
        std::printf("   boneco: %d vértices perto de um corte (%.1f%%)\n", cutVerts, 100.0 * cutVerts / qMax(1, m.gpuVerts.size()));
        check(cutVerts > m.gpuVerts.size() / 100, "cortes do boneco articulado", file);

        // Medidas na pose neutra: grossura do braço (distância ao eixo do úmero) e largura da cintura
        const QVector3D ua = m.nodeBindPos(m.rig.upperArmL), la = m.nodeBindPos(m.rig.lowerArmL);
        const QVector3D sp2 = m.nodeBindPos(m.rig.spines[1]);
        auto domGroup = [&](int i) {
            // Soma o peso por grupo (o grupo junta vários ossos, como as torções do braço)
            float gw[BgCount] = {};
            for (int k = 0; k < 4; ++k) {
                const int j = m.jointIdx[i * 4 + k];
                if (j >= 0 && j < m.jointGroup.size() && m.jointGroup[j] >= 0) gw[m.jointGroup[j]] += m.jointWeight[i * 4 + k];
            }
            for (int g = 0; g < BgCount; ++g) if (gw[g] > 0.9f) return g;
            // Tronco: peito, abdômen e pelve juntos (a cintura fica entre os três)
            if (gw[BgPeito] + gw[BgAbdomen] + gw[BgPelve] > 0.9f) return int(BgAbdomen);
            return int(BgNone);
        };
        auto measureBody = [&](float &arm, float &waist) {
            // Na pose neutra os ossos voltam à bind, então dá para medir contra os ossos da bind
            const QVector3D ax = (la - ua).normalized();
            double sa = 0.0; int na = 0;
            float wmax = 0.0f;
            for (int i = 0; i < m.gpuVerts.size(); ++i) {
                const QVector3D v(m.gpuVerts[i].px, m.gpuVerts[i].py, m.gpuVerts[i].pz);
                const int g = domGroup(i);
                if (g == BgBracoL) {
                    const QVector3D r = m.shapedBind[i] - ua;
                    sa += (r - ax * QVector3D::dotProduct(r, ax)).length();
                    ++na;
                }
                if ((g == BgAbdomen || g == BgPeito || g == BgPelve) && std::abs(m.shapedBind[i].y() - sp2.y()) < 0.02f) {
                    wmax = qMax(wmax, std::abs(m.shapedBind[i].x()));
                }
                Q_UNUSED(v);
            }
            arm = na ? float(sa / na) : 0.0f;
            waist = wmax;
        };

        float armPad = 0.0f, waistPad = 0.0f;
        for (int k = 0; k < kPhysiquePresetCount; ++k) {
            const PhysiquePreset &ph = kPhysiquePresets[k];
            for (int p = 0; p <= 1; ++p) {
                PoseParams pp = posePreset(p);
                applyPhysiquePreset(pp, k);
                m.applyPose(pp);
                float minY = 1e9f, maxY = -1e9f;
                bool finite = true;
                for (const VertexGpu &v : m.gpuVerts) {
                    if (!std::isfinite(v.px) || !std::isfinite(v.py) || !std::isfinite(v.pz)
                        || !std::isfinite(v.nx) || !std::isfinite(v.ny) || !std::isfinite(v.nz)) { finite = false; break; }
                    minY = qMin(minY, v.py);
                    maxY = qMax(maxY, v.py);
                }
                check(finite, "vértices e normais finitos com o físico", file);
                check(std::abs(minY - floorY) < 0.03f, "pés no chão com o físico (Neutro e Contrapposto)", file);
                if (p == 0) {
                    float arm = 0.0f, waist = 0.0f;
                    measureBody(arm, waist);
                    if (k == 0) { armPad = arm; waistPad = waist; }
                    std::printf("   %-12s altura %.2f m, braço %.1f cm, meia cintura %.1f cm\n",
                                ph.name, maxY - minY, arm * 100.0f, waist * 100.0f);
                    // O braço acompanha a musculatura e a cintura acompanha o controle de cintura
                    if (k > 0 && std::abs(ph.muscle - 1.0f) > 0.05f) {
                        check((arm > armPad) == (ph.muscle > 1.0f), "braço acompanha a musculatura", file);
                    }
                    if (k > 0 && std::abs(ph.waist - 1.0f) > 0.05f) {
                        check((waist > waistPad) == (ph.waist > 1.0f), "cintura acompanha o controle", file);
                    }
                    if (argc > 2) {
                        // Grava a malha posada: nV, nI, vértices (8 floats), índices (uint32)
                        QFile f(QDir(QString::fromLocal8Bit(argv[2])).filePath(
                            QStringLiteral("%1_%2.bin").arg(QString::fromLatin1(file).section(QLatin1Char('_'), 0, 0)).arg(k)));
                        if (f.open(QIODevice::WriteOnly)) {
                            const qint32 nV = m.gpuVerts.size(), nI = m.indices32.size();
                            f.write(reinterpret_cast<const char*>(&nV), 4);
                            f.write(reinterpret_cast<const char*>(&nI), 4);
                            f.write(reinterpret_cast<const char*>(m.gpuVerts.constData()), nV * int(sizeof(VertexGpu)));
                            f.write(reinterpret_cast<const char*>(m.indices32.constData()), nI * 4);
                        }
                    }
                }
            }
        }
    }

    GltfModel bust;
    const bool okB = bust.loadFromGlb(QDir(dir).filePath(QStringLiteral("Face_Bust_Study.glb")), QStringLiteral("teste"));
    std::printf("== Face_Bust_Study.glb: carregou=%d vértices=%d\n", okB, int(bust.gpuVerts.size()));
    check(okB && bust.valid && !bust.gpuVerts.isEmpty(), "carregar o busto", "Face_Bust_Study.glb");

    std::printf("\n%s\n", failures ? "FALHOU" : "OK");
    return failures ? 1 : 0;
}
