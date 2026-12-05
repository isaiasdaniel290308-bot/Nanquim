/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_SCENE_3D_H
#define NANQUIM_SCENE_3D_H

#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QTouchEvent>
#include <QImage>
#include <QLineF>
#include <QFontMetrics>
#include <QPolygonF>
#include <QVector>
#include <QString>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <functional>
#include "NanquimTheme.h"

/**
 * Nanquim: Construtor 3D leve de Cenários e Perspectiva para quadrinhos.
 *
 * Motor 3D próprio em QPainter (zero peso no OpenGL do Krita):
 *  - Câmera real em milímetros (24mm Mangá dramático, 35mm Cinema, 50mm Natural)
 *  - Recorte no plano próximo (near-plane clipping) para nunca distorcer linhas atrás da lente
 *  - Remoção real de linhas ocultas (hidden-line occlusion) mantendo fundo 100% transparente
 *    ao exportar para camada de Rascunho Azul
 *  - Linha do horizonte + até 3 Pontos de Fuga (PF1, PF2, PF3) ao vivo para estudo
 *  - Boneco de escala humana (1,70 m, olhos a 1,60 m) para acertar portas, móveis e prédios
 */
namespace NanquimScene3d
{

struct Vec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    Vec3() = default;
    Vec3(double ax, double ay, double az) : x(ax), y(ay), z(az) {}

    Vec3 operator+(const Vec3 &o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3 &o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
};

inline double dot3(const Vec3 &a, const Vec3 &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 cross3(const Vec3 &a, const Vec3 &b)
{
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

inline Vec3 norm3(const Vec3 &v)
{
    const double len = std::sqrt(dot3(v, v));
    if (len < 1e-9) return {0.0, 0.0, 1.0};
    return {v.x / len, v.y / len, v.z / len};
}

enum ObjectKind {
    KindBox = 0,       // Caixa / prédio / móvel / parede
    KindWallOpen = 1,  // Parede com vão de porta ou janela marcada
    KindStairs = 2,    // Lance de escada 3D com degraus
    KindCylinder = 3,  // Coluna / poste / tronco (octógono 3D)
    KindRoof = 4,      // Telhado de duas águas (prisma triangular)
    KindHuman = 5      // Manequim de escala humana (1,70 m)
};

struct SceneObject {
    ObjectKind kind = KindBox;
    QString name;
    double x = 0.0;      // centro X no piso (metros)
    double y = 0.0;      // base Y (metros; 0 = apoiado no chão)
    double z = 0.0;      // centro Z no piso (metros)
    double w = 1.0;      // largura (metros)
    double h = 1.0;      // altura (metros)
    double d = 1.0;      // profundidade (metros)
    double rotY = 0.0;   // rotação horizontal em graus
};

struct Camera {
    double yawDeg = 34.0;      // giro horizontal
    double pitchDeg = 16.0;    // inclinação vertical (+ olha de cima / plongée; - contra-plongée)
    double dist = 7.2;         // distância até o alvo (metros)
    double focalMm = 28.0;     // lente equiv. 35mm (24=mangá amplo, 35=cinema, 50=natural)
    Vec3 target = {0.0, 1.2, 0.0};

    void computeBasis(Vec3 &camPos, Vec3 &right, Vec3 &up, Vec3 &fwd) const
    {
        const double yaw = qDegreesToRadians(yawDeg);
        const double pitch = qDegreesToRadians(qBound(-82.0, pitchDeg, 82.0));
        const double cp = std::cos(pitch);
        const Vec3 offset(std::sin(yaw) * cp * dist,
                          std::sin(pitch) * dist,
                          std::cos(yaw) * cp * dist);
        camPos = target + offset;
        fwd = norm3(target - camPos);
        right = norm3(cross3(fwd, Vec3(0.0, 1.0, 0.0)));
        up = norm3(cross3(right, fwd));
    }
};

struct ProjectedFrame {
    Vec3 camPos, right, up, fwd;
    QRectF viewRect;
    double pxPerUnit = 300.0;
    static constexpr double NEAR_Z = 0.14;

    Vec3 toCam(const Vec3 &world) const
    {
        const Vec3 v = world - camPos;
        return {dot3(v, right), dot3(v, up), dot3(v, fwd)};
    }

    QPointF camToScreen(const Vec3 &c) const
    {
        const double z = qMax(NEAR_Z, c.z);
        return QPointF(viewRect.center().x() + (c.x / z) * pxPerUnit,
                       viewRect.center().y() - (c.y / z) * pxPerUnit);
    }

    bool clipSegment(const Vec3 &w0, const Vec3 &w1, QPointF &s0, QPointF &s1) const
    {
        Vec3 a = toCam(w0);
        Vec3 b = toCam(w1);
        if (a.z < NEAR_Z && b.z < NEAR_Z) return false;
        if (a.z < NEAR_Z) {
            const double t = (NEAR_Z - a.z) / (b.z - a.z);
            a = a + (b - a) * t;
        } else if (b.z < NEAR_Z) {
            const double t = (NEAR_Z - b.z) / (a.z - b.z);
            b = b + (a - b) * t;
        }
        s0 = camToScreen(a);
        s1 = camToScreen(b);
        return true;
    }

    // Recorta um polígono convexo contra o plano próximo z = NEAR_Z (Sutherland-Hodgman)
    bool clipPolygon(const QVector<Vec3> &worldPoly, QPolygonF &outScreen, double &avgDepth) const
    {
        if (worldPoly.size() < 3) return false;
        QVector<Vec3> camPoly;
        camPoly.reserve(worldPoly.size() + 2);
        for (const Vec3 &w : worldPoly) camPoly.push_back(toCam(w));

        QVector<Vec3> clipped;
        clipped.reserve(camPoly.size() + 2);
        for (int i = 0; i < camPoly.size(); ++i) {
            const Vec3 &cur = camPoly[i];
            const Vec3 &prev = camPoly[(i + camPoly.size() - 1) % camPoly.size()];
            const bool curIn = cur.z >= NEAR_Z;
            const bool prevIn = prev.z >= NEAR_Z;
            if (curIn != prevIn) {
                const double t = (NEAR_Z - prev.z) / (cur.z - prev.z);
                clipped.push_back(prev + (cur - prev) * t);
            }
            if (curIn) clipped.push_back(cur);
        }
        if (clipped.size() < 3) return false;

        outScreen.clear();
        outScreen.reserve(clipped.size());
        double sumZ = 0.0;
        for (const Vec3 &c : clipped) {
            outScreen.push_back(camToScreen(c));
            sumZ += c.z;
        }
        avgDepth = sumZ / clipped.size();
        return true;
    }

    // Ponto de fuga de uma direção 3D unitária
    bool vanishingPoint(const Vec3 &worldDir, QPointF &outPt) const
    {
        const double dx = dot3(worldDir, right);
        const double dy = dot3(worldDir, up);
        const double dz = dot3(worldDir, fwd);
        if (std::abs(dz) < 0.035) return false;
        outPt = QPointF(viewRect.center().x() + (dx / dz) * pxPerUnit,
                        viewRect.center().y() - (dy / dz) * pxPerUnit);
        return true;
    }

    // Linha do horizonte (altura Y na tela onde raios horizontais convergem)
    bool horizonY(double &outY) const
    {
        if (std::abs(up.y) < 0.04) return false;
        outY = viewRect.center().y() + (fwd.y / up.y) * pxPerUnit;
        return true;
    }
};

inline ProjectedFrame makeFrame(const Camera &cam, const QRectF &viewRect)
{
    ProjectedFrame pf;
    cam.computeBasis(pf.camPos, pf.right, pf.up, pf.fwd);
    pf.viewRect = viewRect;
    const double refSide = qMax(64.0, qMin(viewRect.width(), viewRect.height()));
    pf.pxPerUnit = refSide * (qBound(16.0, cam.focalMm, 90.0) / 26.0);
    return pf;
}

inline Vec3 localToWorld(const SceneObject &obj, double lx, double ly, double lz)
{
    const double rad = qDegreesToRadians(obj.rotY);
    const double c = std::cos(rad);
    const double s = std::sin(rad);
    return {
        obj.x + lx * c + lz * s,
        obj.y + ly,
        obj.z - lx * s + lz * c
    };
}

struct DetailSeg {
    Vec3 a, b;
    bool subtle = false;
};

struct Face3D {
    QVector<Vec3> verts;
    Vec3 normal;
    int objIndex = -1;
    QVector<DetailSeg> details;
};

struct Edge3D {
    Vec3 a, b;
    int objIndex = -1;
    bool subtle = false;
};

inline int appendBoxGeometry(const SceneObject &obj, int idx,
                             double cx, double baseY, double cz,
                             double w, double h, double d,
                             QVector<Face3D> &faces, QVector<Edge3D> &edges)
{
    const int firstFace = faces.size();
    const double hx = w * 0.5;
    const double hz = d * 0.5;
    Vec3 p[8] = {
        localToWorld(obj, cx - hx, baseY,     cz - hz), // 0: trás-esq-baixo
        localToWorld(obj, cx + hx, baseY,     cz - hz), // 1: trás-dir-baixo
        localToWorld(obj, cx + hx, baseY + h, cz - hz), // 2: trás-dir-alto
        localToWorld(obj, cx - hx, baseY + h, cz - hz), // 3: trás-esq-alto
        localToWorld(obj, cx - hx, baseY,     cz + hz), // 4: frente-esq-baixo
        localToWorld(obj, cx + hx, baseY,     cz + hz), // 5: frente-dir-baixo
        localToWorld(obj, cx + hx, baseY + h, cz + hz), // 6: frente-dir-alto
        localToWorld(obj, cx - hx, baseY + h, cz + hz), // 7: frente-esq-alto
    };

    const int q[6][4] = {
        {4, 5, 6, 7}, // +0: frente (+Z)
        {1, 0, 3, 2}, // +1: trás (-Z)
        {0, 4, 7, 3}, // +2: esquerda (-X)
        {5, 1, 2, 6}, // +3: direita (+X)
        {7, 6, 2, 3}, // +4: topo (+Y)
        {0, 1, 5, 4}  // +5: base (-Y)
    };
    for (int f = 0; f < 6; ++f) {
        Face3D fc;
        fc.objIndex = idx;
        fc.verts = {p[q[f][0]], p[q[f][1]], p[q[f][2]], p[q[f][3]]};
        fc.normal = norm3(cross3(fc.verts[1] - fc.verts[0], fc.verts[2] - fc.verts[0]));
        faces.push_back(fc);
    }

    const int e[12][2] = {
        {0,1},{1,2},{2,3},{3,0},
        {4,5},{5,6},{6,7},{7,4},
        {0,4},{1,5},{2,6},{3,7}
    };
    for (int i = 0; i < 12; ++i) {
        edges.push_back({p[e[i][0]], p[e[i][1]], idx, false});
    }
    return firstFace;
}

inline void buildObjectGeometry(const SceneObject &obj, int idx,
                                QVector<Face3D> &faces, QVector<Edge3D> &edges)
{
    if (obj.kind == KindBox) {
        appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, obj.w, obj.h, obj.d, faces, edges);
        return;
    }

    if (obj.kind == KindWallOpen) {
        const int baseFace = appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, obj.w, obj.h, obj.d, faces, edges);
        // Marca porta e janela diretamente nas faces frontal (+0) e traseira (+1) para respeitar oclusão!
        const double zs[2] = {obj.d * 0.5, -obj.d * 0.5};
        for (int side = 0; side < 2; ++side) {
            const double zz = zs[side];
            QVector<DetailSeg> &det = faces[baseFace + side].details;
            const double dw = qMin(obj.w * 0.34, 0.95);
            const double dh = qMin(obj.h * 0.82, 2.10);
            const double dx = -obj.w * 0.22;
            const Vec3 d0 = localToWorld(obj, dx - dw * 0.5, 0.0, zz);
            const Vec3 d1 = localToWorld(obj, dx - dw * 0.5, dh,  zz);
            const Vec3 d2 = localToWorld(obj, dx + dw * 0.5, dh,  zz);
            const Vec3 d3 = localToWorld(obj, dx + dw * 0.5, 0.0, zz);
            det.push_back({d0, d1, false});
            det.push_back({d1, d2, false});
            det.push_back({d2, d3, false});
            edges.push_back({d0, d1, idx, false});
            edges.push_back({d1, d2, idx, false});
            edges.push_back({d2, d3, idx, false});

            if (obj.w >= 2.2) {
                const double ww = qMin(obj.w * 0.32, 1.30);
                const double wh = qMin(obj.h * 0.42, 1.15);
                const double wy = qMin(obj.h - wh - 0.2, 0.95);
                const double wx = obj.w * 0.22;
                const Vec3 w0 = localToWorld(obj, wx - ww * 0.5, wy,      zz);
                const Vec3 w1 = localToWorld(obj, wx + ww * 0.5, wy,      zz);
                const Vec3 w2 = localToWorld(obj, wx + ww * 0.5, wy + wh, zz);
                const Vec3 w3 = localToWorld(obj, wx - ww * 0.5, wy + wh, zz);
                const Vec3 mv0 = localToWorld(obj, wx, wy, zz);
                const Vec3 mv1 = localToWorld(obj, wx, wy + wh, zz);
                const Vec3 mh0 = localToWorld(obj, wx - ww * 0.5, wy + wh * 0.5, zz);
                const Vec3 mh1 = localToWorld(obj, wx + ww * 0.5, wy + wh * 0.5, zz);
                det.push_back({w0, w1, false});
                det.push_back({w1, w2, false});
                det.push_back({w2, w3, false});
                det.push_back({w3, w0, false});
                det.push_back({mv0, mv1, true});
                det.push_back({mh0, mh1, true});
                edges.push_back({w0, w1, idx, false});
                edges.push_back({w1, w2, idx, false});
                edges.push_back({w2, w3, idx, false});
                edges.push_back({w3, w0, idx, false});
                edges.push_back({mv0, mv1, idx, true});
                edges.push_back({mh0, mh1, idx, true});
            }
        }
        return;
    }

    if (obj.kind == KindStairs) {
        const int steps = qBound(4, qRound(obj.h / 0.22), 12);
        const double stepH = obj.h / steps;
        const double stepD = obj.d / steps;
        for (int s = 0; s < steps; ++s) {
            const double curH = stepH * (s + 1);
            const double cz = -obj.d * 0.5 + stepD * (s + 0.5);
            appendBoxGeometry(obj, idx, 0.0, 0.0, cz, obj.w, curH, stepD, faces, edges);
        }
        return;
    }

    if (obj.kind == KindCylinder) {
        constexpr int N = 8;
        const double rx = obj.w * 0.5;
        const double rz = obj.d * 0.5;
        QVector<Vec3> bot(N), top(N);
        for (int i = 0; i < N; ++i) {
            const double a = (2.0 * M_PI * i) / N;
            bot[i] = localToWorld(obj, std::cos(a) * rx, 0.0,   std::sin(a) * rz);
            top[i] = localToWorld(obj, std::cos(a) * rx, obj.h, std::sin(a) * rz);
        }
        Face3D topFace;
        topFace.objIndex = idx;
        for (int i = N - 1; i >= 0; --i) topFace.verts.push_back(top[i]);
        topFace.normal = {0.0, 1.0, 0.0};
        faces.push_back(topFace);

        for (int i = 0; i < N; ++i) {
            const int j = (i + 1) % N;
            Face3D side;
            side.objIndex = idx;
            side.verts = {bot[i], bot[j], top[j], top[i]};
            side.normal = norm3(cross3(bot[j] - bot[i], top[i] - bot[i]));
            faces.push_back(side);

            edges.push_back({bot[i], bot[j], idx, false});
            edges.push_back({top[i], top[j], idx, false});
            edges.push_back({bot[i], top[i], idx, i % 2 == 1});
        }
        return;
    }

    if (obj.kind == KindRoof) {
        const double hx = obj.w * 0.5;
        const double hz = obj.d * 0.5;
        const Vec3 b0 = localToWorld(obj, -hx, 0.0,   -hz);
        const Vec3 b1 = localToWorld(obj,  hx, 0.0,   -hz);
        const Vec3 b2 = localToWorld(obj,  hx, 0.0,    hz);
        const Vec3 b3 = localToWorld(obj, -hx, 0.0,    hz);
        const Vec3 r0 = localToWorld(obj, 0.0, obj.h, -hz);
        const Vec3 r1 = localToWorld(obj, 0.0, obj.h,  hz);

        auto pushFace = [&](const QVector<Vec3> &v) {
            Face3D fc;
            fc.objIndex = idx;
            fc.verts = v;
            fc.normal = norm3(cross3(v[1] - v[0], v[2] - v[0]));
            faces.push_back(fc);
        };
        pushFace({b3, b2, r1});
        pushFace({b1, b0, r0});
        pushFace({b0, b3, r1, r0});
        pushFace({b2, b1, r0, r1});
        pushFace({b0, b1, b2, b3});

        edges.push_back({b0, b1, idx, false});
        edges.push_back({b1, b2, idx, false});
        edges.push_back({b2, b3, idx, false});
        edges.push_back({b3, b0, idx, false});
        edges.push_back({r0, r1, idx, false});
        edges.push_back({b0, r0, idx, false});
        edges.push_back({b1, r0, idx, false});
        edges.push_back({b3, r1, idx, false});
        edges.push_back({b2, r1, idx, false});
        return;
    }

    if (obj.kind == KindHuman) {
        // Manequim de proporção 1,70 m (escalável por obj.h):
        // pernas (0..0.86), tronco (0.86..1.42), cabeça (1.45..1.70), linha dos olhos (1.57 m)
        const double sc = obj.h / 1.70;
        appendBoxGeometry(obj, idx, -0.10 * sc, 0.0,       0.0, 0.14 * sc, 0.86 * sc, 0.16 * sc, faces, edges);
        appendBoxGeometry(obj, idx,  0.10 * sc, 0.0,       0.0, 0.14 * sc, 0.86 * sc, 0.16 * sc, faces, edges);
        appendBoxGeometry(obj, idx,  0.0,       0.86 * sc, 0.0, 0.42 * sc, 0.56 * sc, 0.22 * sc, faces, edges);
        const int headFace = appendBoxGeometry(obj, idx, 0.0, 1.45 * sc, 0.0, 0.21 * sc, 0.25 * sc, 0.21 * sc, faces, edges);
        // Cruz de centro do rosto / altura dos olhos (1,57 m) na face frontal da cabeça
        const double ez = 0.105 * sc;
        const double ey = 1.57 * sc;
        const Vec3 eh0 = localToWorld(obj, -0.09 * sc, ey, ez);
        const Vec3 eh1 = localToWorld(obj,  0.09 * sc, ey, ez);
        const Vec3 ev0 = localToWorld(obj, 0.0, 1.46 * sc, ez);
        const Vec3 ev1 = localToWorld(obj, 0.0, 1.69 * sc, ez);
        faces[headFace].details.push_back({eh0, eh1, false});
        faces[headFace].details.push_back({ev0, ev1, true});
        edges.push_back({eh0, eh1, idx, false});
        edges.push_back({ev0, ev1, idx, true});
    }
}

struct RenderOptions {
    bool showGrid = true;
    bool showHorizon = true;
    bool occludeHidden = true;
    bool guidesOnly = false;
    bool draftStamp = false;   // true = saída transparente em Azul Rascunho para camada do Krita
    int selectedIndex = -1;
    double frameAspect = 0.0;  // proporção real da página/seleção (ex.: 0.707 p/ página B4/A4)
};

inline void paintScene(QPainter &g, const QRectF &bounds,
                       const Camera &cam, const QVector<SceneObject> &objects,
                       const RenderOptions &opt)
{
    g.save();
    g.setRenderHint(QPainter::Antialiasing, true);

    // Enquadra respeitando a proporção real da página ou do requadro selecionado
    QRectF stage = bounds;
    if (!opt.draftStamp && opt.frameAspect > 0.05) {
        const double boxAspect = bounds.width() / qMax(1.0, bounds.height());
        if (boxAspect > opt.frameAspect) {
            const double w = bounds.height() * opt.frameAspect;
            stage = QRectF(bounds.center().x() - w * 0.5, bounds.top(), w, bounds.height());
        } else {
            const double h = bounds.width() / opt.frameAspect;
            stage = QRectF(bounds.left(), bounds.center().y() - h * 0.5, bounds.width(), h);
        }
    }

    if (!opt.draftStamp) {
        g.fillRect(bounds, QColor(0x18, 0x19, 0x1d));
        // Papel claro na proporção exata da página/requadro
        g.fillRect(stage, QColor(0xf5, 0xf1, 0xe8));
    }

    g.save();
    g.setClipRect(stage);

    const ProjectedFrame pf = makeFrame(cam, stage);
    const double strokeScale = opt.draftStamp ? qMax(1.0, qMin(stage.width(), stage.height()) / 900.0) : 1.0;

    const QColor blueMain = opt.draftStamp ? QColor(0x28, 0x76, 0xd8, 235) : QColor(0x26, 0x30, 0x3d, 235);
    const QColor blueSub  = opt.draftStamp ? QColor(0x52, 0x98, 0xea, 150) : QColor(0x52, 0x62, 0x78, 125);
    const QColor gridCol  = opt.draftStamp ? QColor(0x5c, 0xa0, 0xf0, 105) : QColor(0x88, 0xa8, 0xd4, 115);
    const QColor gridAxis = opt.draftStamp ? QColor(0x2e, 0x7c, 0xde, 175) : QColor(0x3b, 0x7d, 0xd8, 170);
    const QColor horizCol = opt.draftStamp ? QColor(0x19, 0x67, 0xd2, 210) : QColor(0xd9, 0x48, 0x5f, 215);
    const QColor selCol   = NanquimTheme::palette().accent;

    // 1. Céu sutil acima do horizonte (apenas na prévia interativa)
    double hy = 0.0;
    const bool hasHoriz = pf.horizonY(hy);
    if (!opt.draftStamp && hasHoriz) {
        const double clampedHy = qBound(stage.top(), hy, stage.bottom());
        g.fillRect(QRectF(stage.left(), stage.top(), stage.width(), clampedHy - stage.top()),
                   QColor(0xe8, 0xee, 0xf7));
    }

    // 2. Grade métrica de piso (1 metro por quadrado, -12m a +12m)
    if (opt.showGrid) {
        constexpr int R = 12;
        for (int i = -R; i <= R; ++i) {
            const bool major = (i == 0) || (i % 5 == 0);
            g.setPen(QPen(i == 0 ? gridAxis : gridCol,
                          (major ? 1.5 : 0.9) * strokeScale,
                          Qt::SolidLine, Qt::RoundCap));
            QPointF a, b;
            if (pf.clipSegment(Vec3(i, 0.0, -R), Vec3(i, 0.0, R), a, b)) g.drawLine(a, b);
            if (pf.clipSegment(Vec3(-R, 0.0, i), Vec3(R, 0.0, i), a, b)) g.drawLine(a, b);
        }
    }

    // 3. Linha do horizonte + Pontos de Fuga (PF1, PF2, PF3) + leque guia
    if (opt.showHorizon && hasHoriz) {
        QPen hp(horizCol, 1.6 * strokeScale, Qt::DashLine);
        g.setPen(hp);
        g.drawLine(QPointF(stage.left(), hy), QPointF(stage.right(), hy));

        const Vec3 axes[3] = {{1.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, {0.0, 1.0, 0.0}};
        const char *labels[3] = {"PF1", "PF2", "PF3"};
        for (int k = 0; k < 3; ++k) {
            QPointF vp;
            if (!pf.vanishingPoint(axes[k], vp)) continue;
            if (opt.guidesOnly && k < 2) {
                QColor rayCol(horizCol);
                rayCol.setAlpha(opt.draftStamp ? 80 : 65);
                g.setPen(QPen(rayCol, 0.9 * strokeScale, Qt::DotLine));
                for (int r = -5; r <= 5; ++r) {
                    if (r == 0) continue;
                    const double ang = r * 0.16;
                    const QPointF farPt(vp.x() + std::cos(ang) * stage.width() * 1.8,
                                        vp.y() + std::sin(ang) * stage.height() * 1.8);
                    const QPointF farPt2(vp.x() - std::cos(ang) * stage.width() * 1.8,
                                         vp.y() + std::sin(ang) * stage.height() * 1.8);
                    g.drawLine(vp, farPt);
                    g.drawLine(vp, farPt2);
                }
            }
            if (stage.adjusted(-40, -40, 40, 40).contains(vp)) {
                g.setPen(QPen(horizCol, 2.0 * strokeScale));
                g.setBrush(QColor(255, 255, 255, 210));
                const double rad = 5.5 * strokeScale;
                g.drawEllipse(vp, rad, rad);
                if (!opt.draftStamp) {
                    QFont f = g.font();
                    f.setPixelSize(11);
                    f.setWeight(QFont::Bold);
                    g.setFont(f);
                    g.drawText(vp + QPointF(8, -6), QLatin1String(labels[k]));
                }
            }
        }
    }

    // 4. Sólidos 3D ordenados de trás para frente + remoção limpa de linhas ocultas
    if (!opt.guidesOnly && !objects.isEmpty()) {
        QVector<Face3D> allFaces;
        QVector<Edge3D> allEdges;
        for (int i = 0; i < objects.size(); ++i) {
            buildObjectGeometry(objects[i], i, allFaces, allEdges);
        }

        struct DrawFace {
            QPolygonF screenPoly;
            double depth = 0.0;
            double shade = 0.8;
            int objIndex = -1;
            int faceIndex = -1;
        };
        QVector<DrawFace> drawFaces;
        drawFaces.reserve(allFaces.size());

        const Vec3 sunDir = norm3(Vec3(0.45, 0.82, 0.35));
        for (int fi = 0; fi < allFaces.size(); ++fi) {
            const Face3D &fc = allFaces[fi];
            const Vec3 toCamVec = pf.camPos - fc.verts[0];
            if (dot3(fc.normal, toCamVec) <= 0.0) continue;
            QPolygonF sp;
            double avgZ = 0.0;
            if (!pf.clipPolygon(fc.verts, sp, avgZ)) continue;
            const double nl = qBound(0.0, dot3(fc.normal, sunDir) * 0.5 + 0.5, 1.0);
            drawFaces.push_back({sp, avgZ, nl, fc.objIndex, fi});
        }

        std::sort(drawFaces.begin(), drawFaces.end(), [](const DrawFace &a, const DrawFace &b) {
            return a.depth > b.depth; // mais longe primeiro (algoritmo do pintor)
        });

        if (opt.occludeHidden) {
            for (const DrawFace &df : drawFaces) {
                const bool isSel = (!opt.draftStamp && df.objIndex == opt.selectedIndex);
                const bool isHuman = (df.objIndex >= 0 && df.objIndex < objects.size()
                                      && objects[df.objIndex].kind == KindHuman);
                if (opt.draftStamp) {
                    // Apaga linhas de fundo atrás deste sólido mantendo a camada 100% transparente!
                    g.setCompositionMode(QPainter::CompositionMode_Source);
                    g.setPen(Qt::NoPen);
                    g.setBrush(QColor(0, 0, 0, 0));
                    g.drawPolygon(df.screenPoly);
                    g.setCompositionMode(QPainter::CompositionMode_SourceOver);
                } else {
                    int baseLum = qRound(202 + df.shade * 44);
                    QColor fill(baseLum, baseLum - 3, baseLum - 9);
                    if (isHuman) {
                        fill = QColor(qRound(196 + df.shade * 36), qRound(216 + df.shade * 30), qRound(242 + df.shade * 12));
                    }
                    if (isSel) {
                        fill = NanquimTheme::mixColor(fill, selCol, 0.25);
                    }
                    g.setPen(Qt::NoPen);
                    g.setBrush(fill);
                    g.drawPolygon(df.screenPoly);
                }

                // Contorno limpo da face visível
                const QColor edgeC = isSel ? selCol : blueMain;
                const double penW = (isSel ? 2.3 : 1.65) * strokeScale;
                g.setPen(QPen(edgeC, penW, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                g.setBrush(Qt::NoBrush);
                g.drawPolygon(df.screenPoly);

                // Detalhes arquitetônicos pertencentes a esta face (portas, janelas, linha dos olhos)
                // desenhados na profundidade exata da face, então móveis/personagens na frente os ocluem!
                const QVector<DetailSeg> &dets = allFaces[df.faceIndex].details;
                for (const DetailSeg &ds : dets) {
                    QPointF s0, s1;
                    if (!pf.clipSegment(ds.a, ds.b, s0, s1)) continue;
                    g.setPen(QPen(isSel ? selCol : (ds.subtle ? blueSub : blueMain),
                                  (ds.subtle ? 1.0 : 1.45) * strokeScale,
                                  Qt::SolidLine, Qt::RoundCap));
                    g.drawLine(s0, s1);
                }
            }
        } else {
            // Modo Raio-X (construção transparente: mostra todas as arestas de construção)
            for (const Edge3D &ed : allEdges) {
                QPointF s0, s1;
                if (!pf.clipSegment(ed.a, ed.b, s0, s1)) continue;
                const bool isSel = (!opt.draftStamp && ed.objIndex == opt.selectedIndex);
                g.setPen(QPen(isSel ? selCol : (ed.subtle ? blueSub : blueMain),
                              (isSel ? 2.2 : (ed.subtle ? 0.95 : 1.45)) * strokeScale,
                              Qt::SolidLine, Qt::RoundCap));
                g.drawLine(s0, s1);
            }
        }
    }

    g.restore(); // clip stage

    if (!opt.draftStamp) {
        g.setPen(QPen(QColor(0x18, 0x19, 0x1d, 190), 2.0));
        g.setBrush(Qt::NoBrush);
        g.drawRect(stage);
    }

    g.restore();
}

// Gera as 5 cenas base de quadrinho
inline void loadPreset(int presetId, QVector<SceneObject> &objs, Camera &cam)
{
    objs.clear();
    if (presetId == 0) {
        // 0: Quarto / Sala de mangá
        cam.yawDeg = 36.0; cam.pitchDeg = 18.0; cam.dist = 6.6; cam.focalMm = 26.0;
        cam.target = {0.0, 1.15, 0.0};
        objs.push_back({KindWallOpen, QStringLiteral("Parede fundo"),  0.0,  0.0, -2.5, 5.0, 2.7, 0.18, 0.0});
        objs.push_back({KindWallOpen, QStringLiteral("Parede esq."),  -2.5,  0.0,  0.0, 5.0, 2.7, 0.18, 90.0});
        objs.push_back({KindBox,      QStringLiteral("Cama"),         -1.35, 0.0, -1.1, 1.9, 0.52, 1.05, 0.0});
        objs.push_back({KindBox,      QStringLiteral("Cabeceira"),    -2.22, 0.0, -1.1, 0.14, 0.95, 1.05, 0.0});
        objs.push_back({KindBox,      QStringLiteral("Mesa"),          1.25, 0.0, -1.9, 1.35, 0.76, 0.68, 0.0});
        objs.push_back({KindBox,      QStringLiteral("Cadeira"),       1.25, 0.0, -1.1, 0.48, 0.85, 0.48, 0.0});
        objs.push_back({KindBox,      QStringLiteral("Estante"),      -2.05, 0.0,  1.2, 0.45, 1.85, 1.10, 0.0});
        objs.push_back({KindHuman,    QStringLiteral("Escala 1,70m"),  0.15, 0.0,  0.35, 0.45, 1.70, 0.28, -18.0});
        return;
    }
    if (presetId == 1) {
        // 1: Rua / Beco urbano
        cam.yawDeg = 20.0; cam.pitchDeg = 8.0; cam.dist = 9.2; cam.focalMm = 24.0;
        cam.target = {0.0, 1.60, -1.0};
        objs.push_back({KindBox,      QStringLiteral("Calçada esq."), -3.2, 0.0, -1.5, 2.4, 0.16, 12.0, 0.0});
        objs.push_back({KindBox,      QStringLiteral("Calçada dir."),  3.2, 0.0, -1.5, 2.4, 0.16, 12.0, 0.0});
        objs.push_back({KindWallOpen, QStringLiteral("Loja esq."),    -3.6, 0.16, 0.8, 1.8, 3.6, 3.8, 90.0});
        objs.push_back({KindBox,      QStringLiteral("Prédio esq."),  -3.8, 0.16,-3.8, 2.2, 6.8, 4.2, 0.0});
        objs.push_back({KindWallOpen, QStringLiteral("Casa dir."),     3.6, 0.16, 0.4, 2.0, 3.3, 3.6, -90.0});
        objs.push_back({KindRoof,     QStringLiteral("Telhado dir."),  3.6, 3.46, 0.4, 2.2, 1.1, 3.8, 0.0});
        objs.push_back({KindBox,      QStringLiteral("Prédio fundo"),  3.9, 0.16,-4.2, 2.4, 5.6, 4.0, 0.0});
        objs.push_back({KindCylinder, QStringLiteral("Poste"),        -2.1, 0.16, 1.2, 0.22, 4.2, 0.22, 0.0});
        objs.push_back({KindHuman,    QStringLiteral("Escala 1,70m"), -0.5, 0.0,  1.6, 0.45, 1.70, 0.28, 10.0});
        return;
    }
    if (presetId == 2) {
        // 2: Corredor / Escola (1 ponto de fuga clássico)
        cam.yawDeg = 4.0; cam.pitchDeg = 4.0; cam.dist = 6.4; cam.focalMm = 26.0;
        cam.target = {0.0, 1.50, -1.5};
        objs.push_back({KindWallOpen, QStringLiteral("Parede salas"), -1.7, 0.0, -2.0, 8.5, 2.9, 0.18, 90.0});
        objs.push_back({KindWallOpen, QStringLiteral("Janelas dir."),  1.7, 0.0, -2.0, 8.5, 2.9, 0.18, -90.0});
        objs.push_back({KindBox,      QStringLiteral("Armários"),     -1.42,0.0,  0.4, 0.42, 1.80, 2.4, 0.0});
        objs.push_back({KindHuman,    QStringLiteral("Escala 1,70m"),  0.25,0.0,  0.5, 0.45, 1.70, 0.28, 0.0});
        return;
    }
    if (presetId == 3) {
        // 3: Escadaria / Terraço
        cam.yawDeg = -28.0; cam.pitchDeg = 14.0; cam.dist = 8.0; cam.focalMm = 25.0;
        cam.target = {0.0, 1.45, 0.0};
        objs.push_back({KindStairs,   QStringLiteral("Escadaria"),     0.0, 0.0,  0.4, 2.4, 2.2, 3.4, 0.0});
        objs.push_back({KindBox,      QStringLiteral("Patamar"),       0.0, 0.0, -2.5, 4.2, 2.2, 2.4, 0.0});
        objs.push_back({KindBox,      QStringLiteral("Mureta esq."),  -1.3, 0.0,  0.4, 0.22, 2.8, 3.4, 0.0});
        objs.push_back({KindBox,      QStringLiteral("Mureta dir."),   1.3, 0.0,  0.4, 0.22, 2.8, 3.4, 0.0});
        objs.push_back({KindCylinder, QStringLiteral("Poste topo"),   -1.6, 2.2, -1.5, 0.20, 2.8, 0.20, 0.0});
        objs.push_back({KindHuman,    QStringLiteral("Escala 1,70m"),  0.0, 2.2, -1.6, 0.45, 1.70, 0.28, 0.0});
        return;
    }
    // 4: Grade limpa de treino
    cam.yawDeg = 32.0; cam.pitchDeg = 15.0; cam.dist = 6.2; cam.focalMm = 28.0;
    cam.target = {0.0, 1.1, 0.0};
    objs.push_back({KindBox,   QStringLiteral("Bloco 1m"),    -0.9, 0.0, 0.0, 1.0, 1.0, 1.0, 0.0});
    objs.push_back({KindHuman, QStringLiteral("Escala 1,70m"), 0.8, 0.0, 0.0, 0.45, 1.70, 0.28, 0.0});
}

// Widget interativo do visor 3D (toque/S Pen: girar câmera, mover câmera, selecionar e arrastar blocos no chão)
class Scene3dViewport : public QWidget
{
public:
    enum DragTool { ToolOrbit = 0, ToolPan = 1, ToolMoveBlock = 2 };

    explicit Scene3dViewport(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumSize(460, 380);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setAttribute(Qt::WA_AcceptTouchEvents, true);
        setFocusPolicy(Qt::StrongFocus);
        loadPreset(0, objects, camera);
        selectedIndex = objects.isEmpty() ? -1 : 0;
    }

    Camera camera;
    QVector<SceneObject> objects;
    int selectedIndex = -1;
    DragTool tool = ToolOrbit;
    bool showGrid = true;
    bool showHorizon = true;
    bool occludeHidden = true;
    double frameAspect = 0.72;

    std::function<void()> onSelectionChanged;
    std::function<void()> onCameraChanged;

    QImage renderStamp(const QSize &targetSize, bool guidesOnly) const
    {
        QImage img(targetSize, QImage::Format_ARGB32);
        if (img.isNull() || targetSize.width() < 4 || targetSize.height() < 4) return img;
        img.fill(Qt::transparent);
        QPainter g(&img);
        RenderOptions ro;
        ro.showGrid = showGrid;
        ro.showHorizon = showHorizon;
        ro.occludeHidden = occludeHidden;
        ro.guidesOnly = guidesOnly;
        ro.draftStamp = true;
        ro.selectedIndex = -1;
        paintScene(g, QRectF(0, 0, targetSize.width(), targetSize.height()), camera, objects, ro);
        return img;
    }

protected:
    QRectF activeStageRect() const
    {
        const QRectF b = rect().adjusted(8, 8, -8, -8);
        if (frameAspect <= 0.05) return b;
        const double boxAspect = b.width() / qMax(1.0, b.height());
        if (boxAspect > frameAspect) {
            const double w = b.height() * frameAspect;
            return QRectF(b.center().x() - w * 0.5, b.top(), w, b.height());
        }
        const double h = b.width() / frameAspect;
        return QRectF(b.left(), b.center().y() - h * 0.5, b.width(), h);
    }

    int hitTestObject(const QPointF &pt) const
    {
        const ProjectedFrame pf = makeFrame(camera, activeStageRect());
        int bestIdx = -1;
        double bestDepth = 1e18;
        for (int i = 0; i < objects.size(); ++i) {
            QVector<Face3D> faces;
            QVector<Edge3D> edges;
            buildObjectGeometry(objects[i], i, faces, edges);
            for (const Face3D &fc : faces) {
                if (dot3(fc.normal, pf.camPos - fc.verts[0]) <= 0.0) continue;
                QPolygonF sp;
                double avgZ = 0.0;
                if (pf.clipPolygon(fc.verts, sp, avgZ) && sp.containsPoint(pt, Qt::OddEvenFill)) {
                    if (avgZ < bestDepth) {
                        bestDepth = avgZ;
                        bestIdx = i;
                    }
                }
            }
        }
        return bestIdx;
    }

    bool screenRayFloor(const QPointF &pt, double planeY, Vec3 &hitOut) const
    {
        const ProjectedFrame pf = makeFrame(camera, activeStageRect());
        const double nx = (pt.x() - pf.viewRect.center().x()) / pf.pxPerUnit;
        const double ny = -(pt.y() - pf.viewRect.center().y()) / pf.pxPerUnit;
        const Vec3 dir = norm3(pf.fwd + pf.right * nx + pf.up * ny);
        if (std::abs(dir.y) < 1e-4) return false;
        const double t = (planeY - pf.camPos.y) / dir.y;
        if (t <= 0.1 || t > 80.0) return false;
        hitOut = pf.camPos + dir * t;
        return true;
    }

    bool event(QEvent *e) override
    {
        if (e->type() == QEvent::TouchBegin || e->type() == QEvent::TouchUpdate || e->type() == QEvent::TouchEnd) {
            QTouchEvent *te = static_cast<QTouchEvent*>(e);
            const auto pts = te->touchPoints();
            if (pts.size() >= 2) {
                const QPointF c0 = (pts[0].pos() + pts[1].pos()) * 0.5;
                const double span = QLineF(pts[0].pos(), pts[1].pos()).length();
                if (!m_twoFinger) {
                    m_twoFinger = true;
                    m_dragging = false;
                    m_lastTouchCenter = c0;
                    m_lastTouchSpan = qMax(12.0, span);
                } else {
                    const QPointF delta = c0 - m_lastTouchCenter;
                    m_lastTouchCenter = c0;
                    if (span > 12.0 && m_lastTouchSpan > 12.0) {
                        camera.dist = qBound(1.4, camera.dist * (m_lastTouchSpan / span), 28.0);
                        m_lastTouchSpan = span;
                    }
                    Vec3 cp, r, u, f;
                    camera.computeBasis(cp, r, u, f);
                    const double panScale = camera.dist * 0.0024;
                    camera.target = camera.target - r * (delta.x() * panScale) + u * (delta.y() * panScale);
                    update();
                    if (onCameraChanged) onCameraChanged();
                }
                if (e->type() == QEvent::TouchEnd) m_twoFinger = false;
                e->accept();
                return true;
            }
            if (e->type() == QEvent::TouchEnd) m_twoFinger = false;
        }
        return QWidget::event(e);
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (m_twoFinger) return;
        m_lastPos = e->pos();
        m_dragging = true;
        const int hit = hitTestObject(e->pos());
        if (tool == ToolMoveBlock || (hit >= 0 && e->button() == Qt::LeftButton && tool == ToolOrbit && hit == selectedIndex)) {
            if (hit >= 0 && hit != selectedIndex) {
                selectedIndex = hit;
                if (onSelectionChanged) onSelectionChanged();
            }
            if (selectedIndex >= 0 && selectedIndex < objects.size()) {
                Vec3 floorHit;
                if (screenRayFloor(e->pos(), objects[selectedIndex].y, floorHit)) {
                    m_movingBlock = (tool == ToolMoveBlock);
                    m_grabOffset = Vec3(objects[selectedIndex].x - floorHit.x, 0.0, objects[selectedIndex].z - floorHit.z);
                }
            }
        } else if (hit >= 0 && e->button() == Qt::LeftButton) {
            selectedIndex = hit;
            if (onSelectionChanged) onSelectionChanged();
        }
        if (tool != ToolMoveBlock) m_movingBlock = false;
        update();
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!m_dragging || m_twoFinger) return;
        const QPointF d = e->pos() - m_lastPos;
        m_lastPos = e->pos();

        if (m_movingBlock && selectedIndex >= 0 && selectedIndex < objects.size()) {
            Vec3 floorHit;
            if (screenRayFloor(e->pos(), objects[selectedIndex].y, floorHit)) {
                objects[selectedIndex].x = qBound(-12.0, floorHit.x + m_grabOffset.x, 12.0);
                objects[selectedIndex].z = qBound(-12.0, floorHit.z + m_grabOffset.z, 12.0);
                update();
            }
            return;
        }

        if (tool == ToolPan || (e->buttons() & Qt::RightButton) || (e->buttons() & Qt::MiddleButton)) {
            Vec3 cp, r, u, f;
            camera.computeBasis(cp, r, u, f);
            const double panScale = camera.dist * 0.0024;
            camera.target = camera.target - r * (d.x() * panScale) + u * (d.y() * panScale);
        } else {
            camera.yawDeg -= d.x() * 0.38;
            camera.pitchDeg = qBound(-78.0, camera.pitchDeg + d.y() * 0.32, 78.0);
        }
        update();
        if (onCameraChanged) onCameraChanged();
    }

    void mouseReleaseEvent(QMouseEvent *) override
    {
        m_dragging = false;
        m_movingBlock = false;
    }

    void wheelEvent(QWheelEvent *e) override
    {
        const double step = e->angleDelta().y() > 0 ? 0.88 : 1.14;
        camera.dist = qBound(1.4, camera.dist * step, 28.0);
        update();
        if (onCameraChanged) onCameraChanged();
        e->accept();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        RenderOptions ro;
        ro.showGrid = showGrid;
        ro.showHorizon = showHorizon;
        ro.occludeHidden = occludeHidden;
        ro.selectedIndex = selectedIndex;
        ro.frameAspect = frameAspect;
        paintScene(g, rect().adjusted(2, 2, -2, -2), camera, objects, ro);

        // Legenda discreta no canto do visor
        g.setRenderHint(QPainter::Antialiasing, true);
        const QString badge = QStringLiteral("%1 mm · Altura %2° · Dist %3 m")
            .arg(qRound(camera.focalMm))
            .arg(qRound(camera.pitchDeg))
            .arg(camera.dist, 0, 'f', 1);
        QFont f = font();
        f.setPixelSize(12);
        f.setWeight(QFont::DemiBold);
        g.setFont(f);
        const int tw = QFontMetrics(f).horizontalAdvance(badge) + 20;
        const QRectF pill(14, height() - 38, tw, 26);
        g.setPen(QPen(NanquimTheme::palette().line, 1.0));
        QColor bg(NanquimTheme::palette().surface);
        bg.setAlpha(225);
        g.setBrush(bg);
        g.drawRoundedRect(pill, 8, 8);
        g.setPen(QColor(0xee, 0xea, 0xe0));
        g.drawText(pill, Qt::AlignCenter, badge);
    }

private:
    QPointF m_lastPos;
    bool m_dragging = false;
    bool m_movingBlock = false;
    bool m_twoFinger = false;
    QPointF m_lastTouchCenter;
    double m_lastTouchSpan = 0.0;
    Vec3 m_grabOffset;
};

} // namespace NanquimScene3d

#endif
