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
#include <QMutex>
#include <QPainter>
#include <chrono>
#include <cstdio>
#include "NanquimScene3d.h"

using namespace NanquimScene3d;

static const char *kKindName[] = {"Caixa", "Parede c/ vão", "Escada", "Cilindro", "Telhado", "Humano", "Prédio",
                                  "Rampa", "Arco", "Cúpula", "Veículo", "Escada de incêndio", "Caixa d'água",
                                  "Outdoor", "Poste", "Piso de rua", "Móvel", "Árvore", "Poste de fiação", "Viaduto", "Peça de rua"};

// Quantas variantes cada tipo tem
static int variants(int kind)
{
    switch (kind) {
    case KindBuilding: return CITY_BUILDING_STYLES;
    case KindVehicle: return VEHICLE_TYPES;
    case KindFurniture: return FURNITURE_TYPES;
    case KindTree: return TREE_TYPES;
    case KindProp: return PROP_TYPES;
    case KindBox: return 8;
    case KindHuman: return 6;
    case KindWallOpen: return 5;
    case KindStreetLamp: case KindCrosswalk: return 4;
    case KindStairs: case KindCylinder: return 3;
    default: return 1;
    }
}

struct ZBuf {
    int W, H;
    std::vector<double> z;
    std::vector<int> id;
    std::vector<char> front;
    std::vector<double> z2; // face virada para a câmera mais próxima
};

// Rasteriza a face com profundidade exata (plano da face no espaço da câmera)
static void raster(const ProjectedFrame &pf, const Face3D &f, int id, ZBuf &b)
{
    const char front = dot3(f.normal, pf.camPos - f.verts[0]) > 0.0;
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
                if (front) b.z2[p] = qMin(b.z2[p], t);
                if (t < b.z[p] - 1e-6) { b.z[p] = t; b.id[p] = id; b.front[p] = front; }
                else if (front && !b.front[p] && t < b.z[p] + 1e-6 + t * 1e-5) { b.id[p] = id; b.front[p] = 1; } // frente e verso no mesmo lugar
            }
        }
    }
}

// Pixels cuja face mais próxima o motor descartaria (dot(normal, câmera - vértice) <= 0)
static void holes(const Camera &cam, const QVector<Face3D> &faces, const QVector<SceneGroup> &groups, long &pix, long &hole, double slack, int W = 160, int H = 160)
{
    // tubos e folhas tapam como as faces: cada um entra como um quadro virado para a câmera
    QVector<Face3D> F = faces;
    const Vec3 eye = makeFrame(cam, QRectF(0, 0, W, H)).camPos;
    auto card = [&](const Vec3 &a, const Vec3 &b, double ra, double rb) {
        Vec3 along = b - a;
        if (dot3(along, along) < 1e-9) along = Vec3(0, 1e-3, 0);
        const Vec3 w = norm3(cross3(along, eye - a));
        Face3D f;
        f.verts = {a + w * ra, b + w * rb, b - w * rb, a - w * ra};
        f.normal = norm3(cross3(f.verts[1] - f.verts[0], f.verts[3] - f.verts[0]));
        if (dot3(f.normal, eye - a) < 0.0) f.normal = f.normal * -1.0;
        F.push_back(f);
    };
    for (const SceneGroup &g : groups) {
        for (const Limb &l : g.limbs) card(l.a, l.b, l.ra, l.rb);
        for (const Puff &p : g.puffs) card(p.c - Vec3(0, p.r * 0.8, 0), p.c + Vec3(0, p.r * 0.8, 0), p.r * 0.8, p.r * 0.8);
    }
    const ProjectedFrame pf = makeFrame(cam, QRectF(0, 0, W, H));
    ZBuf all{W, H, std::vector<double>(W * H, 1e30), std::vector<int>(W * H, -1), std::vector<char>(W * H, 0), std::vector<double>(W * H, 1e30)};
    for (int i = 0; i < F.size(); ++i) {
        if (!F[i].linesOnly) raster(pf, F[i], i, all); // grade e corrimão não tapam nada
    }
    for (int p = 0; p < W * H; ++p) {
        if (all.id[p] < 0) continue;
        ++pix;
        const Face3D &f = F[all.id[p]];
        // peça fina ou face um pouco empenada: a de trás aparece no lugar e ninguém nota
        if (dot3(f.normal, pf.camPos - f.verts[0]) <= 0.0 && all.z2[p] > all.z[p] + slack) ++hole;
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
    std::printf("== 1. Faces que somem, por objeto (limite 0,1%%; peças de cantos moles 0,45%%) ==\n");
    for (int lvl = 0; lvl < 2; ++lvl) {
    sceneDetailLevel() = lvl;
    std::printf("-- detalhe %s\n", lvl ? "Detalhado" : "Normal");
    for (int k = 0; k < SCENE_KINDS; ++k) {
        const int nv = variants(k);
        for (int var = 0; var < nv; ++var) {
            const int roofs = (k == KindBuilding) ? 6 : 1;
            for (int rf = 0; rf < roofs; ++rf) {
                SceneObject o = makeObj(ObjectKind(k), QStringLiteral("t"), 0, 0, 0, 2, 3, 2, 0);
                o.variant = var;
                if (k == KindBuilding) { o.w = 6; o.h = 20; o.d = 8; o.subParam = 6; o.extraFlag = rf; }
                if (k == KindHuman) { o.w = 0.5; o.h = 1.75; o.d = 0.3; }
                if (const ObjectSpec *spec = specOf(o.kind, var)) { o.w = spec->w; o.h = spec->h; o.d = spec->d; }
                if (k == KindWaterTower) { o.w = 2.4; o.h = 5; o.d = 2.4; }
                if (k == KindBillboard) { o.w = 4; o.h = 3; o.d = 0.24; }
                if (k == KindViaduct) { o.w = 4; o.h = 6; o.d = 12; }
                QVector<Face3D> F;
                QVector<Edge3D> E;
                QVector<SceneGroup> G;
                buildObjectGeometry(o, 0, F, E, &G);
                const double R = std::max({o.w, o.h, o.d}) * 1.6 + 1.5;
                long pix = 0, hole = 0;
                for (int yaw = 0; yaw < 360; yaw += 30) {
                    for (int pitch = -60; pitch <= 75; pitch += 15) {
                        if (k == KindCrosswalk && pitch < 0) continue; // pintura no chão: só se vê de cima
                        Camera cam;
                        cam.yawDeg = yaw;
                        cam.pitchDeg = pitch;
                        cam.dist = R;
                        cam.focalMm = 28;
                        cam.target = Vec3(0, o.h * 0.5, 0);
                        holes(cam, F, G, pix, hole, k == KindBuilding ? 0.0 : 0.08);
                    }
                }
                const double pct = 100.0 * hole / qMax(1L, pix);
                // peças de cantos moles têm quadros um pouco empenados, e o teste usa o plano de um canto só
                const bool bad = pct > (k == KindBuilding || G.isEmpty() ? 0.1 : 0.45);
                if (bad || var == 0) {
                    std::printf("  %-20s var %2d cob %d  faces %4d  somem %6.3f%% %s\n", kKindName[k], var, rf, int(F.size()), pct, bad ? "<-- FALHOU" : "");
                }
                failures += bad;
            }
        }
    }

    }
    sceneDetailLevel() = 0;

    // ---- 1b. Fachadas: toda janela cabe na parede, nenhuma encavala na outra e nenhum número estraga,
    // em prédio estreito, largo, baixo ou alto (as cenas antigas têm prédios de 3,6 m de frente)
    std::printf("\n== 1b. Janelas dentro da parede e sem encavalar ==\n");
    {
        int outside = 0, overlap = 0, broken = 0, crossing = 0, total = 0;
        for (int lvl = 0; lvl < 2; ++lvl) {
            sceneDetailLevel() = lvl;
            for (int st = 0; st < CITY_BUILDING_STYLES; ++st) {
                int badHere = 0;
                for (const auto &size : {QPointF(3.6, 4.2), QPointF(5.6, 7.2), QPointF(8, 14), QPointF(17, 13), QPointF(24, 22), QPointF(40, 40)}) {
                    for (int fl : {1, 2, 3, 6, 13, 35}) {
                        for (int look = 0; look < 6; ++look) {
                            SceneObject o = makeObj(KindBuilding, QStringLiteral("t"), 0, 0, 0, size.x(), qMin(110.0, fl * citySpec(st).storey), size.y(), 0, st, fl, look);
                            o.look = look * 37;
                            QVector<Face3D> F;
                            QVector<Edge3D> E;
                            buildObjectGeometry(o, 0, F, E);
                            for (const Face3D &fc : F) {
                                for (const Vec3 &v : fc.verts) if (!std::isfinite(v.x + v.y + v.z)) ++broken;
                                // faixa comprida e saliente que atravessa um corte da parede taparia o que está na frente
                                for (const Relief &q : fc.reliefs) {
                                    if (q.kind != ReBox || q.depth < 0.04 || q.u1 - q.u0 < 4.0) continue;
                                    for (float c : fc.cutsU) if (c > q.u0 + 0.5 && c < q.u1 - 0.5) { ++crossing; ++badHere; break; }
                                }
                                for (int i = 0; i < fc.openings.size(); ++i) {
                                    const Opening &a = fc.openings[i];
                                    ++total;
                                    if (!std::isfinite(a.u0 + a.u1 + a.v0 + a.v1)) ++broken;
                                    if (a.u0 < -0.02 || a.u1 > fc.ww + 0.02 || a.v0 < -0.02 || a.v1 > fc.wh + 0.02) { ++outside; ++badHere; }
                                    for (int j = i + 1; j < fc.openings.size(); ++j) {
                                        const Opening &b = fc.openings[j];
                                        if (qMin(a.u1, b.u1) - qMax(a.u0, b.u0) > 0.03 && qMin(a.v1, b.v1) - qMax(a.v0, b.v0) > 0.03) { ++overlap; ++badHere; }
                                    }
                                }
                            }
                        }
                    }
                }
                if (badHere) std::printf("  tipo %2d (%s), %s: %d problemas\n", st, citySpec(st).name, lvl ? "Detalhado" : "Normal", badHere);
            }
        }
        sceneDetailLevel() = 0;
        std::printf("  %d aberturas: %d fora da parede, %d encavaladas, %d com número inválido; %d faixas sem emenda\n", total, outside, overlap, broken, crossing);
        if (outside || overlap || broken || crossing) ++failures;
    }

    // ---- 1c. O sorteio muda o prédio, a cena salva guarda o sorteio e a cena antiga ganha um por prédio
    std::printf("\n== 1c. Variação dos prédios ==\n");
    {
        auto print = [](int st, int look) {
            SceneObject o = city(st, 0, 0, 0, citySpec(st).floors, citySpec(st).roof, look, citySpec(st).w, citySpec(st).d);
            QVector<Face3D> F;
            QVector<Edge3D> E;
            buildObjectGeometry(o, 0, F, E);
            QString sig;
            for (const Face3D &fc : F) {
                sig += QString::number(fc.tone) + QLatin1Char(',') + QString::number(fc.reliefs.size()) + QLatin1Char(';');
                for (const Opening &q : fc.openings) sig += QString::number(q.kind * 100 + q.blind);
            }
            return sig;
        };
        int same = 0;
        for (int st = 0; st < CITY_BUILDING_STYLES; ++st) {
            if (st == 11) continue; // a garagem é igual em toda parte
            if (print(st, 1) == print(st, 2) && print(st, 2) == print(st, 3)) { ++same; std::printf("  FALHOU tipo %d não varia\n", st); }
        }
        QVector<SceneObject> objs, back;
        Camera cam, cam2;
        loadPreset(9, objs, cam);
        QJsonObject js = serializeScene(cam, objs);
        const bool kept = deserializeScene(js, cam2, back) && back.size() == objs.size() && SceneGeometryCache::computeSignature(back) == SceneGeometryCache::computeSignature(objs);
        QJsonArray arr = js[QStringLiteral("objects")].toArray();
        for (int i = 0; i < arr.size(); ++i) {
            QJsonObject o = arr[i].toObject();
            o.remove(QStringLiteral("lk"));
            arr[i] = o;
        }
        js[QStringLiteral("objects")] = arr;
        const bool old = deserializeScene(js, cam2, back) && back.size() > 2 && back[0].look != back[1].look;
        const QVector<SceneObject> block = cityBlock(0, 0, 2);
        double gap = 0.0, right = -1e9;
        for (const SceneObject &o : block) {
            if (o.kind != KindBuilding) continue;
            if (right > -1e8) gap = qMax(gap, std::abs(o.x - o.w / 2 - right));
            right = o.x + o.w / 2;
        }
        std::printf("  tipos que não variam: %d; cena salva guarda: %s; cena antiga varia: %s; folga no quarteirão: %.3f m\n",
                    same, kept ? "sim" : "NÃO", old ? "sim" : "NÃO", gap);
        if (same || !kept || !old || gap > 0.01) ++failures;
    }

    // ---- 2. Presets
    std::printf("\n== 2. Faces que somem, por preset (limite 0,05%%) ==\n");
    for (int p : presets) {
        QVector<SceneObject> objs;
        Camera c0;
        loadPreset(p, objs, c0);
        if (objs.isEmpty()) continue;
        QVector<Face3D> F;
        QVector<Edge3D> E;
        QVector<SceneGroup> G;
        for (int i = 0; i < objs.size(); ++i) buildObjectGeometry(objs[i], i, F, E, &G);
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
                if (!inside) holes(cam, F, G, pix, hole, 0.08, 200, 150);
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
        for (int kind = 0; kind < SCENE_KINDS; ++kind) {
            for (int var = 0; var < variants(kind); ++var) {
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
                        for (int i = 0; i < a.faces.size(); ++i) for (int k = 0; k < a.faces[i].decals.size(); ++k)
                            worst = qMax(worst, off(a.faces[i].decals[k].p[0], b.faces[i].decals[k].p[0]));
                        for (int i = 0; i < a.groups.size(); ++i) {
                            worst = qMax(worst, off(a.groups[i].o, b.groups[i].o));
                            for (int k = 0; k < a.groups[i].limbs.size(); ++k) worst = qMax(worst, off(a.groups[i].limbs[k].a, b.groups[i].limbs[k].a));
                            for (int k = 0; k < a.groups[i].puffs.size(); ++k) worst = qMax(worst, off(a.groups[i].puffs[k].c, b.groups[i].puffs[k].c));
                        }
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

    // ---- 2c. Objetos montados em peças: contas fechadas, números válidos e tamanho perto do pedido
    std::printf("\n== 2c. Peças: contagem, números e tamanho ==\n");
    {
        int wrong = 0, total = 0;
        for (int lvl = 0; lvl < 2; ++lvl) for (int kind = 0; kind < SCENE_KINDS; ++kind) for (int var = 0; var < variants(kind); ++var) for (int look = 0; look < 7; ++look) for (double k : {0.5, 1.0, 2.2}) {
            if (kind == KindBuilding || kind == KindHuman) continue;
            sceneDetailLevel() = lvl;
            SceneObject o = makeObj(ObjectKind(kind), QStringLiteral("t"), 0, 0, 0, 3, 3, 3, 0, var);
            if (const ObjectSpec *s = specOf(o.kind, var)) { o.w = s->w; o.h = s->h; o.d = s->d; }
            o.w *= k;
            o.h *= k;
            o.d *= k;
            if (kind == KindCrosswalk) o.h = 0.05; // piso tem altura própria
            if (kind == KindViaduct) { o.w = 7.6 * k; o.h = qMax(3.2, 6.2 * k); o.d = 14 * k; } // tem altura mínima, para passar gente
            o.look = look;
            SceneGeometryCache c;
            c.ensureBuilt({o});
            ++total;
            QString why;
            Vec3 lo(1e9, 1e9, 1e9), hi(-1e9, -1e9, -1e9);
            auto see = [&](const Vec3 &p, double r) {
                if (!std::isfinite(p.x + p.y + p.z + r)) why = QStringLiteral("número inválido");
                lo = {qMin(lo.x, p.x - r), qMin(lo.y, p.y - r), qMin(lo.z, p.z - r)};
                hi = {qMax(hi.x, p.x + r), qMax(hi.y, p.y + r), qMax(hi.z, p.z + r)};
            };
            QVector<int> used(c.faces.size(), 0);
            for (int gi = 0; gi < c.groups.size(); ++gi) {
                const SceneGroup &g = c.groups[gi];
                int limbs = 0, puffs = 0;
                for (const ScenePart &p : g.parts) {
                    limbs += p.limbs;
                    puffs += p.puffs;
                    if (p.count + p.limbs + p.puffs == 0) why = QStringLiteral("peça vazia");
                    if (p.lo.x > p.hi.x || p.lo.y > p.hi.y || p.lo.z > p.hi.z) why = QStringLiteral("peça sem caixa");
                    for (int q = 0; q < p.count; ++q) {
                        const int fi = g.firstFace + p.first + q;
                        if (fi < 0 || fi >= c.faces.size() || c.faces[fi].group != gi) why = QStringLiteral("face fora do grupo");
                        else ++used[fi];
                    }
                }
                if (limbs != g.limbs.size() || puffs != g.puffs.size()) why = QStringLiteral("tubo ou folha sem peça");
                for (const Limb &l : g.limbs) { see(l.a, l.ra); see(l.b, l.rb); }
                for (const Puff &p : g.puffs) see(p.c, p.r);
            }
            // nas peças convexas, toda face olha para longe do meio da peça
            for (const SceneGroup &g : c.groups) for (const ScenePart &p : g.parts) {
                if (!p.convex || p.count < 4) continue;
                Vec3 mid(0, 0, 0);
                int n = 0;
                for (int q = 0; q < p.count; ++q) if (!c.faces[g.firstFace + p.first + q].linesOnly) for (const Vec3 &v : c.faces[g.firstFace + p.first + q].verts) { mid = mid + v; ++n; }
                if (!n) continue;
                mid = mid * (1.0 / n);
                double in = 0.0, all = 0.0, out = 0.0;
                const Vec3 size = p.hi - p.lo;
                for (int q = 0; q < p.count; ++q) {
                    const Face3D &f = c.faces[g.firstFace + p.first + q];
                    if (f.linesOnly) continue;
                    Vec3 a(0, 0, 0);
                    for (int j = 0; j < f.verts.size(); ++j) a = a + cross3(f.verts[j] - f.verts[0], f.verts[(j + 1) % f.verts.size()] - f.verts[0]);
                    const double area = std::sqrt(dot3(a, a)) * 0.5;
                    all += area;
                    if (dot3(f.normal, f.verts[0] - mid) < -1e-6) in += area;
                    for (int r = 0; r < p.count; ++r) for (const Vec3 &v : c.faces[g.firstFace + p.first + r].verts) out = qMax(out, dot3(f.normal, v - f.verts[0]));
                }
                // o contorno e a sombra dela são os da forma convexa: se não for, o traço passa longe da peça
                if (out > 0.02 * k + 0.12 * std::sqrt(dot3(size, size))) why = QStringLiteral("peça %1 marcada como convexa, mas passa %2 m do plano (tamanho %3 x %4 x %5)").arg(int(&p - g.parts.constData())).arg(out).arg(size.x).arg(size.y).arg(size.z);
                if (in > all * 0.35) why = QStringLiteral("peça convexa com faces viradas para dentro");
            }
            for (int i = 0; i < c.faces.size(); ++i) {
                if (c.faces[i].group >= 0 && used[i] != 1) why = QStringLiteral("face em nenhuma peça ou em duas");
                if (c.faces[i].verts.size() < 3) why = QStringLiteral("face sem área");
                for (const Vec3 &p : c.faces[i].verts) see(p, 0.0);
            }
            // folga para o que sobra de propósito: puxador, beiral, saco de lixo ao lado da caçamba
            const double slack = 0.95 + 0.35 * k;
            if (why.isEmpty() && (hi.x - lo.x > o.w + 2 * slack || hi.z - lo.z > o.d + 2 * slack + (kind == KindBillboard ? 0.7 * o.h : 0.0) || hi.y > o.h + slack + (kind == KindStairs || kind == KindFireEscape ? 1.2 : 0.0) + (kind == KindViaduct ? 1.0 : 0.0) || hi.y < o.h * 0.55))
                why = QStringLiteral("tamanho %1 x %2 x %3 para %4 x %5 x %6").arg(hi.x - lo.x).arg(hi.y).arg(hi.z - lo.z).arg(o.w).arg(o.h).arg(o.d);
            if (!why.isEmpty()) {
                ++wrong;
                static int last = -1; // uma linha por tipo e variante
                if (last != kind * 100 + var) std::printf("  FALHOU %s, variante %d, sorteio %d, escala %.1f, nível %d: %s\n", kKindName[kind], var, look, k, lvl, qPrintable(why));
                last = kind * 100 + var;
            }
        }
        sceneDetailLevel() = 0;
        std::printf("  %d objetos, %d com problema\n", total, wrong);
        if (wrong) ++failures;
    }

    // ---- 2d. A geometria guardada por objeto dá o mesmo que montar tudo de novo, depois de mexer, apagar e trocar a ordem
    std::printf("\n== 2d. Geometria guardada por objeto ==\n");
    {
        int wrong = 0;
        auto same = [](const SceneGeometryCache &a, const SceneGeometryCache &b) {
            if (a.faces.size() != b.faces.size() || a.edges.size() != b.edges.size() || a.groups.size() != b.groups.size()) return false;
            for (int i = 0; i < a.faces.size(); ++i) {
                const Vec3 d = a.faces[i].verts[0] - b.faces[i].verts[0];
                if (a.faces[i].objIndex != b.faces[i].objIndex || a.faces[i].group != b.faces[i].group || dot3(d, d) > 1e-12) return false;
            }
            for (int i = 0; i < a.groups.size(); ++i) if (a.groups[i].firstFace != b.groups[i].firstFace || a.groups[i].objIndex != b.groups[i].objIndex) return false;
            return true;
        };
        for (int p : {0, 9, 16}) {
            QVector<SceneObject> objs;
            Camera cam;
            loadPreset(p, objs, cam);
            SceneGeometryCache kept;
            kept.ensureBuilt(objs);
            auto check = [&](const char *what) {
                SceneGeometryCache fresh;
                kept.ensureBuilt(objs);
                fresh.ensureBuilt(objs);
                if (!same(kept, fresh)) { ++wrong; std::printf("  FALHOU preset %d ao %s\n", p, what); }
            };
            objs[3].x += 1.0;
            check("mover");
            objs.removeAt(1);
            check("apagar");
            std::swap(objs[0], objs[objs.size() - 1]);
            check("trocar a ordem");
            objs.push_back(objs[2]);
            check("duplicar");
            sceneDetailLevel() = 1;
            check("mudar o detalhe");
            sceneDetailLevel() = 0;
            check("voltar o detalhe");
        }
        std::printf("  %d diferenças\n", wrong);
        if (wrong) ++failures;
    }

    // ---- 2e. As fichas do painel: cada uma leva ao seu tipo e volta marcada, também depois de salvar
    std::printf("\n== 2e. Fichas de tipo ==\n");
    {
        int wrong = 0;
        for (int kind = 0; kind < SCENE_KINDS; ++kind) {
            if (kind == KindBuilding || kind == KindHuman) continue;
            for (int id = 0; id <= variants(kind); ++id) {
                const bool special = id == variants(kind);
                if (special && kind != KindVehicle && kind != KindCrosswalk) continue;
                if (kind == KindStreetLamp && id == 0) continue; // só existe em cena antiga
                const int chip = special ? CHIP_SPECIAL : id;
                SceneObject o = makeObj(ObjectKind(kind), QStringLiteral("t"), 0, 0, 0, 2, 2, 2);
                applyVariant(o, chip);
                Camera cam;
                QVector<SceneObject> back;
                const bool ok = deserializeScene(serializeScene(cam, {o}), cam, back) && back.size() == 1 && back[0].kind == o.kind
                    && std::abs(back[0].h - o.h) < 1e-6 && std::abs(back[0].d - o.d) < 1e-6 && variantChip(back[0]) == chip;
                if (!ok || variantChip(o) != chip) { ++wrong; std::printf("  FALHOU %s, ficha %d\n", kKindName[kind], chip); }
            }
        }
        std::printf("  %d fichas erradas\n", wrong);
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

    std::printf("\n== 4. A cena na página: em faixas igual a inteira, sem céu, em cinza, e a cena guardada volta igual ==\n");
    for (int preset : {9, 5, 12, 14}) {
        Scene3dViewport vp;
        loadPreset(preset, vp.objects, vp.camera);
        vp.look = LookGray;
        vp.sunAzimuthDeg = 120.0;
        const QSize page(900, 1270);
        const PageShot shot = vp.pageShot(false);
        QImage whole(page, QImage::Format_ARGB32_Premultiplied);
        whole.fill(Qt::transparent);
        {
            QPainter g(&whole);
            RenderOptions o = shot.options;
            o.geomCache = &shot.geometry;
            paintScene(g, QRectF(QPointF(0, 0), QSizeF(page)), shot.camera, shot.objects, o);
        }
        toGray(whole);
        // A borda suave das linhas finas muda uns tons conforme o corte. Emenda de verdade é outra coisa:
        // um ponto que troca de vez, ou a diferença junta numa linha só. O número de faixas é fixo aqui
        // para o resultado não depender da máquina.
        int farthest = 0, worstRow = 0, colored = 0, solid = 0;
        for (int parts : {2, 4, 8}) {
            QImage bands(page, QImage::Format_ARGB32);
            bands.fill(QColor(255, 0, 255));
            QMutex lock;
            shot.render(page, 37, [&](const QPoint &at, const QImage &part) {
                QMutexLocker only(&lock);
                for (int y = 0; y < part.height(); ++y) std::memcpy(bands.scanLine(at.y() + y), part.constScanLine(y), size_t(part.width()) * 4);
            }, parts);
            const QImage joined = bands.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            solid = 0;
            for (int y = 0; y < page.height(); ++y) {
                const QRgb *a = reinterpret_cast<const QRgb*>(whole.constScanLine(y)), *b = reinterpret_cast<const QRgb*>(joined.constScanLine(y));
                int row = 0;
                for (int x = 0; x < page.width(); ++x) {
                    const int apart = qMax(qAbs(qRed(a[x]) - qRed(b[x])), qAbs(qAlpha(a[x]) - qAlpha(b[x])));
                    farthest = qMax(farthest, apart);
                    if (apart > 6) ++row;
                    if (qRed(b[x]) != qGreen(b[x]) || qGreen(b[x]) != qBlue(b[x])) ++colored;
                    if (qAlpha(b[x]) > 250) ++solid;
                }
                worstRow = qMax(worstRow, row);
            }
        }
        const int all = page.width() * page.height();
        Scene3dViewport back;
        const bool same = back.fromJson(QJsonDocument::fromJson(QJsonDocument(vp.toJson()).toJson()).object()) && back.toJson() == vp.toJson();
        const bool ok = farthest < 120 && worstRow < page.width() / 15 && colored == 0 && solid > all / 10 && solid < all && same;
        std::printf("  preset %d: diferença de até %d tons, %d pontos na pior linha, %d com cor, %d%% coberto, cena %s%s\n", preset, farthest, worstRow, colored, int(100.0 * solid / all),
                    same ? "volta igual" : "MUDOU", ok ? "" : "  <-- FALHA");
        if (!ok) ++failures;
    }

    std::printf("\n%s\n", failures ? "FALHOU" : "OK");
    return failures ? 1 : 0;
}
