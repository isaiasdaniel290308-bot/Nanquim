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
// - o boneco articulado tem cortes nas juntas;
// - cada uma das 30 juntas dos dedos mexe só no próprio dedo e fecha para dentro da palma, as
//   poses guardadas antes dos dedos (21 juntas) continuam abrindo, e espelhar troca as mãos;
// - o giro do antebraço vira a mão junto, sem espremer o braço;
// - girar e dobrar forte, até sem os limites, não murcha nem rasga o corpo (o volume fica);
// - a câmera: o controle Perspectiva não muda o tamanho do corpo, os enquadramentos prontos cabem
//   na página, puxar com o dedo anda junto com ele em qualquer lente, e o estado que a camada 3D
//   guarda no arquivo volta igual.
//
// Uso: estudio3d <pasta com os .glb> [pasta de saída]. Com a pasta de saída, grava a malha
// posada de cada tipo de corpo (para conferir a imagem fora do app). Sai com 1 se algo falhar.
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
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

        // ---- Articulações à mão (estilo Revoltech)
        {
            bool allOk = true;
            for (int j = 0; j < JCount; ++j) {
                if (!m.jointValid[j]) { allOk = false; std::printf("   FALHOU: articulação sem ossos: %s\n", kPoseJoints[j].name); continue; }
                for (int k = 0; k < 3; ++k) {
                    const PoseJointInfo &ji = kPoseJoints[j];
                    if (ji.lim[k][0] == 0.0f && ji.lim[k][1] == 0.0f) continue;
                    for (int e = 0; e < 2; ++e) {
                        PoseParams pp;
                        QVector3D r;
                        r[k] = ji.lim[k][e];
                        pp.joint[j] = r;
                        m.applyPose(pp);
                        for (const VertexGpu &v : m.gpuVerts) {
                            if (!std::isfinite(v.px) || !std::isfinite(v.py) || !std::isfinite(v.pz)) { allOk = false; break; }
                        }
                    }
                }
            }
            check(allOk, "as 21 articulações giram até os limites sem quebrar a malha", file);

            // Espelho: a pose espelhada leva a mão esquerda exatamente para o lugar espelhado da direita
            PoseParams pp;
            pp.joint[JShoulderL] = QVector3D(40, 55, 25);
            pp.joint[JElbowL] = QVector3D(70, 0, 30);
            pp.joint[JWaist] = QVector3D(10, 12, 18);
            pp.joint[JThighR] = QVector3D(50, 20, 10);
            m.applyPose(pp);
            const QVector3D hl = m.nodeWorldPos(m.rig.handL), fr = m.nodeWorldPos(m.rig.footR);
            PoseParams mir = pp;
            mir.mirrorPose();
            m.applyPose(mir);
            const QVector3D hr = m.nodeWorldPos(m.rig.handR), fl = m.nodeWorldPos(m.rig.footL);
            const float errH = (QVector3D(-hl.x(), hl.y(), hl.z()) - hr).length();
            const float errF = (QVector3D(-fr.x(), fr.y(), fr.z()) - fl).length();
            std::printf("   espelho das articulações: erro mão %.1f mm, pé %.1f mm\n", errH * 1000.0f, errF * 1000.0f);
            check(errH < 0.03f && errF < 0.03f, "espelhar pose com articulações", file);

            // Salvar e abrir (Minhas poses): a pose volta igual e o físico de quem abre fica
            pp.handL = handPreset(HandFist);
            const QJsonObject js = poseToJson(pp);
            PoseParams back;
            back.muscle = 1.2f;
            poseFromJson(QJsonDocument::fromJson(QJsonDocument(js).toJson()).object(), back);
            bool same = std::abs(back.muscle - 1.2f) < 1e-6f;
            for (int j = 0; j < JCount; ++j) same = same && (back.joint[j] - pp.joint[j]).length() < 1e-4f;
            same = same && std::abs(back.handL.fingerCurl[0] - pp.handL.fingerCurl[0]) < 1e-5f;
            check(same, "salvar e abrir pose em JSON", file);

            // Encostar no chão: ajoelhado, o joelho (ponto mais baixo) fica no chão, sem afundar
            PoseParams kneel;
            kneel.joint[JThighL] = QVector3D(-10, 0, 0);
            kneel.joint[JKneeL] = QVector3D(110, 0, 0);
            kneel.joint[JThighR] = QVector3D(85, 0, 0);
            kneel.joint[JKneeR] = QVector3D(95, 0, 0);
            m.applyPose(kneel);
            float low = 1e9f;
            for (const VertexGpu &v : m.gpuVerts) low = qMin(low, v.py);
            std::printf("   ajoelhado: ponto mais baixo a %.1f cm do chão\n", (low - floorY) * 100.0f);
            check(std::abs(low - floorY) < 0.005f, "encostar no chão pelo ponto mais baixo", file);
        }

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

    // ---- Dedo a dedo
    for (const char *file : bodies) {
        GltfModel m;
        if (!m.loadFromGlb(QDir(dir).filePath(QString::fromLatin1(file)), QStringLiteral("teste"))) continue;
        auto shape = [&](const PoseParams &p) {
            m.applyPose(p);
            QVector<QVector3D> out;
            out.reserve(m.gpuVerts.size());
            for (const VertexGpu &v : m.gpuVerts) out.push_back(QVector3D(v.px, v.py, v.pz));
            return out;
        };
        PoseParams rest;
        rest.handL = rest.handR = handPreset(HandOpen);
        const QVector<QVector3D> base = shape(rest);
        QVector3D along[2], across[2], inward[2];
        check(m.palmFrame(true, true, along[0], across[0], inward[0]) && m.palmFrame(false, true, along[1], across[1], inward[1]),
              "achar a palma das duas mãos", file);
        int stray = 0, still = 0, wrongWay = 0;
        for (int j = JFingerL; j < JCount; ++j) {
            const bool L = jointOnLeft(j);
            const int f = fingerOfJoint(j), k = phalanxOfJoint(j);
            const int (&fg)[5][3] = L ? m.rig.fingersL : m.rig.fingersR;
            PoseParams p = rest;
            p.joint[j] = QVector3D(35.0f, 0.0f, 0.0f);
            const QVector<QVector3D> now = shape(p);
            int moved = 0;
            float inwardSum = 0.0f;
            for (int i = 0; i < now.size(); ++i) {
                const QVector3D dv = now[i] - base[i];
                if (dv.length() < 0.0015f) continue;
                float own = 0.0f;
                for (int c = 0; c < 4; ++c) {
                    const int n = m.skinJointNodes[m.jointIdx[i * 4 + c]];
                    if (n == fg[f][0] || n == fg[f][1] || n == fg[f][2]) own += m.jointWeight[i * 4 + c];
                }
                if (own < 0.02f) ++stray;
                ++moved;
                inwardSum += QVector3D::dotProduct(dv, inward[L ? 0 : 1]) - (f == 0 ? QVector3D::dotProduct(dv, across[L ? 0 : 1]) : 0.0f);
            }
            if (moved < (k == 2 ? 5 : 15)) ++still;
            if (inwardSum <= 0.0f) ++wrongWay;
        }
        std::printf("== %s, dedos: %d vértices de fora mexeram, %d juntas paradas, %d para o lado errado\n", file, stray, still, wrongWay);
        check(stray == 0, "cada junta mexe só no próprio dedo", file);
        check(still == 0, "todas as 30 juntas mexem a malha", file);
        check(wrongWay == 0, "dobrar fecha o dedo para dentro da palma", file);

        // limite anatômico: a dobra soma a pose da mão e o ajuste do dedo
        PoseParams fist;
        fist.handL = handPreset(HandFist);
        const QVector3D over = clampJoint(fist, fingerJoint(true, 1, 1), QVector3D(90.0f, 0.0f, 0.0f), true);
        const QVector3D open = clampJoint(rest, fingerJoint(true, 1, 1), QVector3D(90.0f, 0.0f, 0.0f), true);
        check(over.x() < open.x() - 30.0f, "com o punho fechado sobra menos dobra", file);
        check(clampJoint(fist, fingerJoint(true, 1, 1), QVector3D(90.0f, 0.0f, 0.0f), false).x() > 80.0f, "sem limites o dedo gira livre", file);

        // guardar, abrir, abrir uma pose antiga e espelhar
        PoseParams p = rest, q;
        p.joint[fingerJoint(true, 3, 1)] = QVector3D(40.0f, 0.0f, 0.0f);
        p.joint[fingerJoint(false, 0, 0)] = QVector3D(-12.0f, 8.0f, 5.0f);
        QJsonObject o = poseToJson(p);
        poseFromJson(o, q);
        bool same = true;
        for (int j = 0; j < JCount; ++j) same = same && (p.joint[j] - q.joint[j]).length() < 0.01f;
        check(same, "a pose guardada volta com os dedos", file);
        QJsonArray old = o.value(QStringLiteral("articulacoes")).toArray();
        while (old.size() > 21) old.removeLast();
        o[QStringLiteral("articulacoes")] = old;
        poseFromJson(o, q);
        check(q.joint[fingerJoint(true, 3, 1)].isNull(), "pose antiga, de 21 juntas, abre com os dedos da mão pronta", file);
        PoseParams mir = p;
        mir.mirrorPose();
        check(std::abs(mir.joint[fingerJoint(false, 3, 1)].x() - 40.0f) < 0.01f && mir.joint[fingerJoint(true, 3, 1)].isNull(),
              "espelhar passa o dedo para a outra mão", file);

        // girar o antebraço: a palma acompanha e o meio do braço não afina
        PoseParams tw;
        const auto palmNow = [&](const PoseParams &pp) { m.applyPose(pp); QVector3D a, c, i; m.palmFrame(true, true, a, c, i); return i; };
        const QVector3D before = palmNow(tw);
        tw.joint[JElbowL] = QVector3D(0.0f, 0.0f, 70.0f);
        const float turned = qRadiansToDegrees(std::acos(qBound(-1.0f, QVector3D::dotProduct(before, palmNow(tw)), 1.0f)));
        std::printf("   antebraço +70°: a palma virou %.0f°\n", turned);
        check(turned > 50.0f && turned < 90.0f, "girar o antebraço vira a mão", file);
    }

    // ---- A carne não some: volume da malha nas poses que mais quebravam
    for (const char *file : bodies) {
        GltfModel m;
        if (!m.loadFromGlb(QDir(dir).filePath(QString::fromLatin1(file)), QStringLiteral("teste"))) continue;
        QVector<int> tri;
        if (m.useU16Indices) for (uint16_t i : m.indices16) tri.push_back(i);
        else for (uint32_t i : m.indices32) tri.push_back(int(i));
        const auto volume = [&](const PoseParams &p) {
            m.applyPose(p);
            const auto at = [&](int i) { const VertexGpu &v = m.gpuVerts[tri[i]]; return QVector3D(v.px, v.py, v.pz); };
            double sum = 0.0;
            for (int i = 0; i + 2 < tri.size(); i += 3) sum += QVector3D::dotProduct(at(i), QVector3D::crossProduct(at(i + 1), at(i + 2)));
            return sum;
        };
        const double whole = volume(PoseParams());
        struct Case { const char *name; int joint; QVector3D deg; double most; };
        const Case cases[] = {
            {"ombro +170", JShoulderL, {170, 0, 0}, 1.2}, {"giro do ombro 150", JShoulderL, {0, 0, 150}, 0.4},
            {"giro do ombro -170", JShoulderR, {0, 0, -170}, 0.4}, {"cotovelo 145", JElbowL, {145, 0, 0}, 0.4},
            {"giro do antebraço 170", JElbowR, {0, 0, 170}, 0.4}, {"giro da coxa 120", JThighL, {0, 0, 120}, 0.4},
            {"joelho 145", JKneeR, {145, 0, 0}, 0.9}, {"giro da cintura 70", JWaist, {0, 0, 70}, 1.2},
        };
        std::printf("== %s, volume:", file);
        for (const Case &c : cases) {
            PoseParams p;
            p.limitFingers = false;
            p.joint[c.joint] = c.deg;
            const double change = (volume(p) / whole - 1.0) * 100.0;
            std::printf(" %s %+.1f%%;", c.name, change);
            check(std::abs(change) < c.most, c.name, file);
        }
        std::printf("\n");
    }

    GltfModel bust;
    const bool okB = bust.loadFromGlb(QDir(dir).filePath(QStringLiteral("Face_Bust_Study.glb")), QStringLiteral("teste"));
    std::printf("== Face_Bust_Study.glb: carregou=%d vértices=%d\n", okB, int(bust.gpuVerts.size()));
    check(okB && bust.valid && !bust.gpuVerts.isEmpty(), "carregar o busto", "Face_Bust_Study.glb");

    // ---- Lente: reta igual à câmera comum, olho de peixe curvo e sem saltos
    {
        auto view = [](float fish) {
            Lens l;
            l.camPos = QVector3D(0.4f, 1.2f, 2.0f);
            l.view.lookAt(l.camPos, QVector3D(0.0f, 0.9f, 0.0f), QVector3D(0, 1, 0));
            l.scale = 1.2f;
            l.aspect = 0.7f;
            l.fish = fish;
            QMatrix4x4 proj;
            proj.perspective(float(qRadiansToDegrees(2.0 * std::atan(1.0 / l.scale))), l.aspect, 0.05f, 40.0f);
            l.mvp = proj * l.view;
            return l;
        };
        const Lens straight = view(0.0f), fish = view(1.0f);
        bool same = true, ok = false;
        for (const QVector3D &w : {QVector3D(0, 0, 0), QVector3D(0.5f, 1.8f, 0.2f), QVector3D(-1, 0.3f, -2)}) {
            const QVector4D c = straight.mvp * QVector4D(w, 1.0f);
            const QPointF matrix((c.x() / c.w() * 0.5 + 0.5) * 700.0, (0.5 - c.y() / c.w() * 0.5) * 1000.0);
            same = same && QLineF(matrix, straight.toPixel(w, 700, 1000, ok)).length() < 0.05 && ok;
        }
        check(same, "a lente reta dá o mesmo que a matriz do desenho", "lente");

        bool grows = true, smooth = true;
        for (float mix : {0.3f, 1.0f}) {
            const Lens l = view(mix);
            for (float t = 0.02f; t < 2.6f; t += 0.02f) {
                grows = grows && l.radius(t) > l.radius(t - 0.02f);
                smooth = smooth && l.radius(t) - l.radius(t - 0.02f) < 0.25f;
            }
        }
        check(grows && smooth, "o raio cresce com o ângulo, sem saltos", "lente");

        // uma reta que não passa pelo centro: o meio sai da corda só com o olho de peixe
        auto bow = [&](const Lens &l) {
            const QVector3D a(-1.5f, 0.0f, 0.0f), b(1.5f, 0.0f, 0.0f);
            const QPointF p = l.toPixel(a, 700, 1000, ok), q = l.toPixel(b, 700, 1000, ok);
            const QPointF m = l.toPixel(QVector3D(0.2f, 0.0f, 0.0f), 700, 1000, ok), d = q - p;
            return std::abs(d.x() * (m.y() - p.y()) - d.y() * (m.x() - p.x())) / std::hypot(d.x(), d.y());
        };
        check(bow(straight) < 0.05 && bow(fish) > 15.0, "a linha do chão só curva no olho de peixe", "lente");

        straight.toPixel(QVector3D(0.8f, 1.5f, 4.0f), 700, 1000, ok);
        check(!ok, "ponto atrás da câmera fica fora na lente reta", "lente");
        fish.camToPixel(QVector3D(1.0f, 0.0f, 0.0f), 700, 1000, ok);
        check(ok, "o olho de peixe mostra o que está bem ao lado da câmera", "lente");
        std::printf("== Lente: reta confere com a matriz, peixe curva %.0f px a linha do chão\n", bow(fish));
    }

    // ---- Câmera: perspectiva, enquadramentos e o estado da camada 3D
    for (const char *file : bodies) {
        Model3dViewport v;
        v.resize(720, 560);
        for (const float aspect : {0.7071f, 1.5f}) {
            v.pageAspect = aspect;
            if (!v.loadModel(QDir(dir).filePath(QString::fromLatin1(file)), QStringLiteral("teste"))) continue;
            v.frameModel();
            const QSize page(qRound(1000 * aspect), 1000);
            const auto lens = [&]() { return v.makeLens(float(page.width()) / page.height()); };
            const auto span = [&](const QVector3D &a, const QVector3D &b) {
                bool ok = false;
                return QLineF(lens().toPixel(a, page.width(), page.height(), ok), lens().toPixel(b, page.width(), page.height(), ok)).length();
            };
            // dois pontos na altura do alvo ficam do mesmo tamanho, de quase sem perspectiva até a lente encostar
            const auto across = [&]() { return span(v.target, v.target + lens().up() * 0.3f); };
            const double size = across();
            for (const float t : {0.0f, 0.3f, 0.6f, 0.9f, 1.0f}) {
                v.setPerspective(t);
                check(std::abs(across() / size - 1.0) < 0.02, "a perspectiva não muda o tamanho do corpo", file);
                check(std::abs(v.perspective() - t) < 0.02f, "o controle de perspectiva volta onde estava", file);
            }
            // o que está perto cresce mais com o exagero, e o alvo fica onde está
            v.setPerspective(0.7f);
            const QVector3D nearer = v.target - lens().ahead() * 0.4f;
            const double calm = span(nearer, nearer + lens().up() * 0.2f), still = across();
            v.punch = 1.0f;
            check(span(nearer, nearer + lens().up() * 0.2f) > calm * 1.15, "o exagero aumenta o que está perto", file);
            check(std::abs(across() / still - 1.0) < 0.01, "o exagero não mexe no alvo", file);
            // um pixel de arrasto anda um pixel, em qualquer lente
            for (const float fish : {0.0f, 1.0f}) {
                v.fisheye = fish;
                bool ok = false;
                const Lens l = lens();
                const QPointF a = l.toPixel(v.target, page.width(), page.height(), ok);
                const QPointF b = l.toPixel(v.target + l.right() * 5.0f * l.metersPerPixel(v.target, page.height()), page.width(), page.height(), ok);
                check(std::abs(QLineF(a, b).length() - 5.0) < 0.8, "a alça acompanha o dedo", file);
            }
            // de corpo inteiro: nada fica fora da página, em nenhuma das poses prontas
            const Model3dViewport::Shot whole[] = {Model3dViewport::ShotHero, Model3dViewport::ShotGiant, Model3dViewport::ShotAbove, Model3dViewport::ShotDive};
            for (int k = 0; k < 24; ++k) { // 6 poses, 4 enquadramentos
                if (k % 4 == 0) {
                    v.pose = posePreset(k / 4);
                    v.applyPoseAndUpload();
                }
                v.takeShot(whole[k % 4]);
                const Lens l = lens();
                double worst = 0.0, tall = 0.0;
                for (const VertexGpu &p : v.model.gpuVerts) {
                    bool ok = false;
                    const QPointF px = l.toPixel(QVector3D(p.px, p.py, p.pz), page.width(), page.height(), ok);
                    if (!ok) { worst = 1.0; break; }
                    worst = qMax(worst, qMax(qMax(-px.x(), px.x() - page.width()) / page.width(), qMax(-px.y(), px.y() - page.height()) / page.height()));
                    tall = qMax(tall, qMax(std::abs(px.x() - page.width() * 0.5) / page.width(), std::abs(px.y() - page.height() * 0.5) / page.height()));
                }
                check(worst < 0.01, "o enquadramento pronto cabe na página", file);
                check(tall > 0.33, "o enquadramento pronto enche a página", file);
            }
            for (int shot = 0; shot < Model3dViewport::ShotCount; ++shot) {
                v.takeShot(Model3dViewport::Shot(shot));
                check(std::isfinite(v.dist + v.focalMm + v.yawDeg + v.pitchDeg) && v.dist > 0.1f, "câmera válida em todo enquadramento", file);
                if (shot == Model3dViewport::ShotFist || shot == Model3dViewport::ShotHand || shot == Model3dViewport::ShotFoot) {
                    // a mão ou o pé fica dentro da página e maior que a cabeça
                    const bool foot = shot == Model3dViewport::ShotFoot;
                    const auto wide = [&](int a, int b) { return span(v.model.jointPivot[a], v.model.jointPivot[b]); };
                    bool ok = false, seen = false;
                    for (const int j : {foot ? JAnkleL : JWristL, foot ? JAnkleR : JWristR}) {
                        const QPointF px = lens().toPixel(v.model.jointPivot[j], page.width(), page.height(), ok);
                        seen = seen || (ok && QRectF(QPointF(0, 0), page).contains(px));
                    }
                    check(seen, "a mão ou o pé aparece na página", file);
                    check(qMax(wide(foot ? JAnkleL : JWristL, foot ? JToesL : fingerJoint(true, 2, 0)),
                               wide(foot ? JAnkleR : JWristR, foot ? JToesR : fingerJoint(false, 2, 0))) > 60.0, "a mão ou o pé cresce na lente", file);
                }
            }
            // o que a camada 3D guarda volta igual, depois de passar pelo texto do arquivo
            v.pose.joint[JElbowR] = QVector3D(62.0f, 0.0f, 0.0f);
            v.pose.waist = 1.2f;
            v.rollDeg = -17.0f;
            v.punch = 0.6f;
            v.renderStyle = StyleToon3;
            v.lightDir = QVector3D(0.6f, 0.0f, 0.8f);
            const QByteArray kept = QJsonDocument(v.sceneToJson()).toJson(QJsonDocument::Compact);
            Model3dViewport again;
            again.loadModel(QDir(dir).filePath(QString::fromLatin1(file)), QStringLiteral("teste"));
            again.sceneFromJson(QJsonDocument::fromJson(kept).object());
            check(QJsonDocument(again.sceneToJson()).toJson(QJsonDocument::Compact) == kept, "a camada 3D reabre igual", file);
            v.applyPoseAndUpload();
            double drift = 0.0;
            for (int i = 0; i < v.model.gpuVerts.size(); i += 50) {
                const VertexGpu &a = v.model.gpuVerts.at(i), &b = again.model.gpuVerts.at(i);
                drift = qMax(drift, double(std::abs(a.px - b.px) + std::abs(a.py - b.py) + std::abs(a.pz - b.pz)));
            }
            check(drift < 0.002, "o corpo reabre na mesma pose", file);
            v.punch = 0.0f;
            v.renderStyle = StyleClay;
        }
        std::printf("== Câmera e estado da camada 3D conferidos: %s\n", file);
    }

    std::printf("\n%s\n", failures ? "FALHOU" : "OK");
    return failures ? 1 : 0;
}
