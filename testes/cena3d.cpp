/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
// Teste da Cena 3D (NanquimScene3d.h), sem o Krita.
//
// 1. Faces que somem: para cada tipo de objeto (e variante), desenha de ~170 ângulos com um
//    z-buffer exato e conta os pixels em que a face mais próxima seria descartada pelo culling
//    do motor (normal invertida ou peça aberta). Tem que ser ~0.
// 2. Presets: o mesmo teste em todos os presets de cenário, de vários ângulos.
// 3. Fumaça: paintScene() em todos os presets (prévia e rascunho) sem travar, com o tempo médio.
//
// Sai com código 1 se algum limite for passado.
#include <QApplication>
#include <QImage>
#include <QPainter>
#include <chrono>
#include <cstdio>
#include "NanquimScene3d.h"

using namespace NanquimScene3d;

static const char *kKindName[] = {"Caixa", "Parede c/ vão", "Escada", "Cilindro", "Telhado", "Humano", "Prédio",
                                  "Rampa", "Arco", "Cúpula", "Veículo", "Escada de incêndio", "Caixa d'água",
                                  "Outdoor", "Poste", "Faixa", "Móvel", "Árvore", "Poste de fiação", "Viaduto"};

struct ZBuf {
    int W, H;
    std::vector<double> z;
    std::vector<int> id;
};

// Rasteriza a face com profundidade exata (plano da face no espaço da câmera)
static void raster(const ProjectedFrame &pf, const Face3D &f, int id, ZBuf &b)
{
    QPolygonF sp;
    double avg = 0.0;
    if (!pf.clipPolygon(f.verts, sp, avg)) return;
    Vec3 nn(0, 0, 0);
    const Vec3 c0 = pf.toCam(f.verts[0]);
    for (int i = 0; i < f.verts.size(); ++i) nn = nn + cross3(pf.toCam(f.verts[i]), pf.toCam(f.verts[(i + 1) % f.verts.size()]));
    const double pc = dot3(nn, c0);
    const QRectF br = sp.boundingRect();
    const double cx = pf.viewRect.center().x(), cy = pf.viewRect.center().y();
    std::vector<double> xs;
    for (int y = qMax(0, int(br.top())); y <= qMin(b.H - 1, int(br.bottom()) + 1); ++y) {
        const double yc = y + 0.5;
        xs.clear();
        for (int i = 0; i < sp.size(); ++i) {
            const QPointF a = sp[i], c = sp[(i + 1) % sp.size()];
            if ((a.y() <= yc && c.y() > yc) || (c.y() <= yc && a.y() > yc)) xs.push_back(a.x() + (yc - a.y()) * (c.x() - a.x()) / (c.y() - a.y()));
        }
        std::sort(xs.begin(), xs.end());
        for (size_t k = 0; k + 1 < xs.size(); k += 2) {
            for (int x = qMax(0, int(std::ceil(xs[k] - 0.5))); x <= qMin(b.W - 1, int(std::floor(xs[k + 1] - 0.5))); ++x) {
                const Vec3 d((x + 0.5 - cx) / pf.pxPerUnit, -(yc - cy) / pf.pxPerUnit, 1.0);
                const double den = dot3(nn, d);
                if (std::abs(den) < 1e-12) continue;
                const double t = pc / den;
                if (t < ProjectedFrame::NEAR_Z) continue;
                const int p = y * b.W + x;
                if (t < b.z[p] - 1e-6) { b.z[p] = t; b.id[p] = id; }
            }
        }
    }
}

// Pixels cuja face mais próxima o motor descartaria (dot(normal, câmera - vértice) <= 0)
static void holes(const Camera &cam, const QVector<Face3D> &F, long &pix, long &hole, int W = 160, int H = 160)
{
    const ProjectedFrame pf = makeFrame(cam, QRectF(0, 0, W, H));
    ZBuf all{W, H, std::vector<double>(W * H, 1e30), std::vector<int>(W * H, -1)};
    for (int i = 0; i < F.size(); ++i) raster(pf, F[i], i, all);
    for (int p = 0; p < W * H; ++p) {
        if (all.id[p] < 0) continue;
        ++pix;
        const Face3D &f = F[all.id[p]];
        if (dot3(f.normal, pf.camPos - f.verts[0]) <= 0.0) ++hole;
    }
}

// Presets com conteúdo próprio (ids desconhecidos caem no cenário padrão e são pulados)
static QVector<int> presetIds()
{
    auto signature = [](int id) {
        QVector<SceneObject> objs;
        Camera c;
        loadPreset(id, objs, c);
        QString sig;
        for (const SceneObject &o : objs) sig += o.name + QLatin1Char('|');
        return sig;
    };
    const QString fallback = signature(9999);
    QVector<int> ids;
    for (int p = 0; p <= 40; ++p) {
        if (p == 0 || signature(p) != fallback) ids << p;
    }
    return ids;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    int failures = 0;
    const QVector<int> presets = presetIds();

    // ---- 1. Objetos isolados
    std::printf("== 1. Faces que somem, por objeto (limite 0,1%%) ==\n");
    for (int lvl = 0; lvl < 2; ++lvl) {
    sceneDetailLevel() = lvl;
    std::printf("-- detalhe %s\n", lvl ? "Detalhado" : "Normal");
    for (int k = 0; k <= 19; ++k) {
        if (lvl == 1 && k != KindBuilding) continue;
        const int nv = (k == KindBuilding) ? 12 : (k == KindWallOpen || k == KindVehicle) ? 4 : (k == KindHuman) ? 6
                     : (k == KindFurniture) ? 5 : (k == KindTree) ? 3 : 1;
        for (int var = 0; var < nv; ++var) {
            const int roofs = (k == KindBuilding) ? 6 : 1;
            for (int rf = 0; rf < roofs; ++rf) {
                SceneObject o = makeObj(ObjectKind(k), QStringLiteral("t"), 0, 0, 0, 2, 3, 2, 0);
                o.variant = var;
                if (k == KindBuilding) { o.w = 6; o.h = 20; o.d = 8; o.subParam = 6; o.extraFlag = rf; }
                if (k == KindHuman) { o.w = 0.5; o.h = 1.75; o.d = 0.3; }
                if (k == KindVehicle) { o.w = 2; o.h = 1.5; o.d = 4.5; }
                if (k == KindWaterTower) { o.w = 2.4; o.h = 5; o.d = 2.4; }
                if (k == KindBillboard) { o.w = 4; o.h = 3; o.d = 0.24; }
                if (k == KindViaduct) { o.w = 4; o.h = 6; o.d = 12; }
                QVector<Face3D> F;
                QVector<Edge3D> E;
                buildObjectGeometry(o, 0, F, E);
                const double R = std::max({o.w, o.h, o.d}) * 1.6 + 1.5;
                long pix = 0, hole = 0;
                for (int yaw = 0; yaw < 360; yaw += 30) {
                    for (int pitch = -60; pitch <= 75; pitch += 15) {
                        Camera cam;
                        cam.yawDeg = yaw;
                        cam.pitchDeg = pitch;
                        cam.dist = R;
                        cam.focalMm = 28;
                        cam.target = Vec3(0, o.h * 0.5, 0);
                        holes(cam, F, pix, hole);
                    }
                }
                const double pct = 100.0 * hole / qMax(1L, pix);
                const bool bad = pct > 0.1;
                if (bad || var == 0) {
                    std::printf("  %-20s var %d cob %d  faces %4d  somem %6.3f%% %s\n", kKindName[k], var, rf, int(F.size()), pct, bad ? "<-- FALHOU" : "");
                }
                failures += bad;
            }
        }
    }

    }
    sceneDetailLevel() = 0;

    // ---- 2. Presets
    std::printf("\n== 2. Faces que somem, por preset (limite 0,05%%) ==\n");
    for (int p : presets) {
        QVector<SceneObject> objs;
        Camera c0;
        loadPreset(p, objs, c0);
        if (objs.isEmpty()) continue;
        QVector<Face3D> F;
        QVector<Edge3D> E;
        for (int i = 0; i < objs.size(); ++i) buildObjectGeometry(objs[i], i, F, E);
        // caixas de cada objeto (câmera dentro de um objeto não conta)
        std::vector<std::array<double, 6>> bb(objs.size(), {1e9, 1e9, 1e9, -1e9, -1e9, -1e9});
        for (const Face3D &f : F) for (const Vec3 &q : f.verts) {
            auto &b = bb[f.objIndex];
            b[0] = qMin(b[0], q.x); b[1] = qMin(b[1], q.y); b[2] = qMin(b[2], q.z);
            b[3] = qMax(b[3], q.x); b[4] = qMax(b[4], q.y); b[5] = qMax(b[5], q.z);
        }
        long pix = 0, hole = 0;
        for (int yaw = 0; yaw < 360; yaw += 45) {
            for (double pitch : {3.0, 25.0}) {
                Camera cam = c0;
                cam.yawDeg = c0.yawDeg + yaw;
                cam.pitchDeg = pitch;
                cam.firstPerson = false;
                cam.fisheye = 0;
                cam.rollDeg = 0;
                const ProjectedFrame pf = makeFrame(cam, QRectF(0, 0, 200, 150));
                bool inside = pf.camPos.y < 0.05;
                for (const auto &b : bb) {
                    if (pf.camPos.x > b[0] - 0.2 && pf.camPos.x < b[3] + 0.2 && pf.camPos.y > b[1] - 0.2 && pf.camPos.y < b[4] + 0.2
                        && pf.camPos.z > b[2] - 0.2 && pf.camPos.z < b[5] + 0.2) inside = true;
                }
                if (!inside) holes(cam, F, pix, hole, 200, 150);
            }
        }
        const double pct = 100.0 * hole / qMax(1L, pix);
        const bool bad = pct > 0.05;
        std::printf("  preset %2d  objetos %3d  faces %5d  somem %6.3f%% %s\n", p, int(objs.size()), int(F.size()), pct, bad ? "<-- FALHOU" : "");
        failures += bad;
    }

    // ---- 2b. Subir ou descer um objeto leva junto TODA a geometria (faces, arestas e detalhes).
    // Os prédios do skyline do Rooftop/Terraço têm base a -10 m; as janelas deles flutuavam
    // 10 m acima do telhado porque a fachada usava altura do mundo no lugar da altura local.
    std::printf("\n== 2b. Geometria acompanha a altura do objeto (base a -10 m) ==\n");
    {
        int wrong = 0;
        for (int lvl = 0; lvl < 2; ++lvl) {
        sceneDetailLevel() = lvl;
        for (int kind = 0; kind <= 19; ++kind) {
            for (int var = 0; var < (kind == KindBuilding ? 12 : 8); ++var) {
                for (int extra = 0; extra < 6; ++extra) {
                    const SceneObject o = makeObj(ObjectKind(kind), QStringLiteral("t"), 1.0, 0.0, 2.0, 4.0, 12.0, 5.0, 25.0, var, 4, extra);
                    SceneObject o2 = o;
                    o2.y = -10.0;
                    SceneGeometryCache a, b;
                    a.ensureBuilt(QVector<SceneObject>{o});
                    b.ensureBuilt(QVector<SceneObject>{o2});
                    double worst = 0.0;
                    auto off = [](const Vec3 &p, const Vec3 &q) {
                        return std::abs(q.x - p.x) + std::abs(q.y - p.y + 10.0) + std::abs(q.z - p.z);
                    };
                    if (a.faces.size() != b.faces.size() || a.edges.size() != b.edges.size()) {
                        worst = 99.0;
                    } else {
                        for (int i = 0; i < a.faces.size(); ++i) {
                            for (int k = 0; k < a.faces[i].verts.size(); ++k)
                                worst = qMax(worst, off(a.faces[i].verts[k], b.faces[i].verts[k]));
                            for (int k = 0; k < a.faces[i].details.size(); ++k) {
                                worst = qMax(worst, off(a.faces[i].details[k].a, b.faces[i].details[k].a));
                                worst = qMax(worst, off(a.faces[i].details[k].b, b.faces[i].details[k].b));
                            }
                        }
                        for (int i = 0; i < a.edges.size(); ++i) worst = qMax(worst, off(a.edges[i].a, b.edges[i].a));
                    }
                    if (worst > 1e-6) {
                        if (wrong < 8) std::printf("  FALHOU tipo %d, variante %d, extra %d: erro de %.2f m\n", kind, var, extra, worst);
                        ++wrong;
                    }
                }
            }
        }
        }
        sceneDetailLevel() = 0;
        std::printf("  %d combinações de tipo/variante fora do lugar\n", wrong);
        if (wrong) ++failures;
    }

    // ---- 3. Fumaça do paintScene
    std::printf("\n== 3. paintScene em todos os presets (prévia e rascunho) ==\n");
    QImage img(1000, 750, QImage::Format_ARGB32_Premultiplied);
    for (int lvl = 0; lvl < 2; ++lvl) {
    sceneDetailLevel() = lvl;
    double total = 0.0;
    int frames = 0;
    for (int p : presets) {
        QVector<SceneObject> objs;
        Camera cam;
        loadPreset(p, objs, cam);
        if (objs.isEmpty()) continue;
        SceneGeometryCache cache;
        cache.ensureBuilt(objs);
        for (int mode = 0; mode < 2; ++mode) {
            for (int yaw = 0; yaw < 360; yaw += 90) {
                Camera cc = cam;
                cc.yawDeg += yaw;
                RenderOptions o;
                o.geomCache = &cache;
                o.draftStamp = (mode == 1);
                img.fill(Qt::transparent);
                QPainter g(&img);
                const auto t0 = std::chrono::steady_clock::now();
                paintScene(g, QRectF(0, 0, img.width(), img.height()), cc, objs, o);
                g.end();
                total += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
                ++frames;
            }
        }
    }
    std::printf("  %s: %d quadros, média %.1f ms (máquina do CI, só referência)\n", lvl ? "Detalhado" : "Normal", frames, total / qMax(1, frames));
    }
    sceneDetailLevel() = 0;

    std::printf("\n%s\n", failures ? "FALHOU" : "OK");
    return failures ? 1 : 0;
}
