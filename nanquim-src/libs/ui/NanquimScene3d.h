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
    KindBox = 0,        // Caixa / bloco / móvel / parede
    KindWallOpen = 1,   // Parede com vão de porta ou janela marcada
    KindStairs = 2,     // Lance de escada 3D com degraus
    KindCylinder = 3,   // Coluna / poste / tronco (octógono 3D)
    KindRoof = 4,       // Telhado de duas águas (prisma triangular)
    KindHuman = 5,      // Manequim de escala humana (1,70 m)
    KindBuilding = 6,   // Prédio urbano com grade automática de janelas e cornija
    KindFireEscape = 7, // Escada de incêndio metálica estilo Nova York
    KindWaterTower = 8, // Caixa d'água cilíndrica sobre pés (rooftop NY)
    KindTaxi = 9,       // Carro / Táxi em blocos estilizados
    KindBillboard = 10  // Outdoor / placa luminosa de esquina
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
    double rollDeg = 0.0;      // ângulo holandês (-45..+45 graus)
    double dist = 7.2;         // distância até o alvo (metros)
    double focalMm = 28.0;     // lente equiv. 35mm (18=ultra, 24=mangá, 35=cinema, 50=natural)
    double fisheye = 0.0;      // 0.0 = retilíneo, 1.0 = olho de peixe 5 pontos de fuga
    Vec3 target = {0.0, 1.2, 0.0};

    void computeBasis(Vec3 &camPos, Vec3 &right, Vec3 &up, Vec3 &fwd) const
    {
        const double yaw = qDegreesToRadians(yawDeg);
        const double pitch = qDegreesToRadians(qBound(-84.0, pitchDeg, 84.0));
        const double cp = std::cos(pitch);
        const Vec3 offset(std::sin(yaw) * cp * dist,
                          std::sin(pitch) * dist,
                          std::cos(yaw) * cp * dist);
        camPos = target + offset;
        fwd = norm3(target - camPos);
        Vec3 worldUp(0.0, 1.0, 0.0);
        if (std::abs(dot3(fwd, worldUp)) > 0.995) {
            worldUp = Vec3(-std::sin(yaw), 0.0, -std::cos(yaw));
        }
        const Vec3 right0 = norm3(cross3(fwd, worldUp));
        const Vec3 up0 = norm3(cross3(right0, fwd));
        if (std::abs(rollDeg) > 0.05) {
            const double rr = qDegreesToRadians(qBound(-60.0, rollDeg, 60.0));
            const double cr = std::cos(rr);
            const double sr = std::sin(rr);
            right = norm3(right0 * cr + up0 * sr);
            up    = norm3(up0 * cr - right0 * sr);
        } else {
            right = right0;
            up = up0;
        }
    }
};

struct ProjectedFrame {
    Vec3 camPos, right, up, fwd;
    QRectF viewRect;
    double pxPerUnit = 300.0;
    double fisheye = 0.0;
    static constexpr double NEAR_Z = 0.14;

    Vec3 toCam(const Vec3 &world) const
    {
        const Vec3 v = world - camPos;
        return {dot3(v, right), dot3(v, up), dot3(v, fwd)};
    }

    QPointF camToScreen(const Vec3 &c) const
    {
        const double z = qMax(NEAR_Z, c.z);
        if (fisheye <= 0.005) {
            return QPointF(viewRect.center().x() + (c.x / z) * pxPerUnit,
                           viewRect.center().y() - (c.y / z) * pxPerUnit);
        }
        const double rXY = std::hypot(c.x, c.y);
        if (rXY < 1e-6) {
            return viewRect.center();
        }
        const double theta = std::atan2(rXY, z); // 0 .. pi/2
        const double rRect = qMin(rXY / z, 4.2);
        const double rFish = theta * 1.12;
        const double rOut = rRect * (1.0 - fisheye) + rFish * fisheye;
        const double s = (rOut / rXY) * pxPerUnit;
        return QPointF(viewRect.center().x() + c.x * s,
                       viewRect.center().y() - c.y * s);
    }

    bool clipCamSegment(const Vec3 &w0, const Vec3 &w1, Vec3 &aOut, Vec3 &bOut) const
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
        aOut = a;
        bOut = b;
        return true;
    }

    bool clipSegment(const Vec3 &w0, const Vec3 &w1, QPointF &s0, QPointF &s1) const
    {
        Vec3 a, b;
        if (!clipCamSegment(w0, w1, a, b)) return false;
        s0 = camToScreen(a);
        s1 = camToScreen(b);
        return true;
    }

    // Desenha um segmento 3D reto ou curvo (quando olho de peixe > 0)
    void drawWorldSegment(QPainter &g, const Vec3 &w0, const Vec3 &w1, int curveSteps = 8) const
    {
        Vec3 a, b;
        if (!clipCamSegment(w0, w1, a, b)) return;
        if (fisheye <= 0.02) {
            g.drawLine(camToScreen(a), camToScreen(b));
            return;
        }
        QPainterPath path;
        path.moveTo(camToScreen(a));
        for (int i = 1; i <= curveSteps; ++i) {
            const double t = double(i) / curveSteps;
            path.lineTo(camToScreen(a + (b - a) * t));
        }
        g.drawPath(path);
    }

    // Recorta um polígono convexo contra o plano próximo z = NEAR_Z (Sutherland-Hodgman)
    // Em modo olho de peixe, subdivide as arestas para curvar as faces e a oclusão suavemente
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
        double sumZ = 0.0;
        const int subdiv = (fisheye > 0.02) ? 5 : 1;
        outScreen.reserve(clipped.size() * subdiv);
        for (int i = 0; i < clipped.size(); ++i) {
            const Vec3 &p0 = clipped[i];
            const Vec3 &p1 = clipped[(i + 1) % clipped.size()];
            sumZ += p0.z;
            outScreen.push_back(camToScreen(p0));
            for (int s = 1; s < subdiv; ++s) {
                const double t = double(s) / subdiv;
                outScreen.push_back(camToScreen(p0 + (p1 - p0) * t));
            }
        }
        avgDepth = sumZ / clipped.size();
        return true;
    }

    // Ponto de fuga de uma direção 3D unitária (funciona também em Olho de Peixe!)
    bool vanishingPoint(const Vec3 &worldDir, QPointF &outPt) const
    {
        const double dx = dot3(worldDir, right);
        const double dy = dot3(worldDir, up);
        const double dz = dot3(worldDir, fwd);
        if (fisheye <= 0.005) {
            if (std::abs(dz) < 0.035) return false;
            outPt = QPointF(viewRect.center().x() + (dx / dz) * pxPerUnit,
                            viewRect.center().y() - (dy / dz) * pxPerUnit);
            return true;
        }
        // Em olho de peixe, só projeta a direção que aponta para frente da lente (dz >= 0)
        const double sign = (dz >= 0.0) ? 1.0 : -1.0;
        const Vec3 d(dx * sign, dy * sign, qMax(0.01, std::abs(dz)));
        outPt = camToScreen(d * 100.0);
        return true;
    }

    // Linha do horizonte (para modo retilíneo sem roll)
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
    pf.fisheye = qBound(0.0, cam.fisheye, 1.0);
    const double refSide = qMax(64.0, qMin(viewRect.width(), viewRect.height()));
    pf.pxPerUnit = refSide * (qBound(14.0, cam.focalMm, 90.0) / 26.0);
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
        return;
    }

    if (obj.kind == KindBuilding) {
        // Prédio urbano estilo NY: corpo principal + cornija no topo + grade automática de janelas nas 4 fachadas
        const double bodyH = qMax(1.0, obj.h - 0.30);
        const int fBase = appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, obj.w, bodyH, obj.d, faces, edges);
        // Cornija / platibanda clássica no topo
        appendBoxGeometry(obj, idx, 0.0, bodyH, 0.0, obj.w + 0.24, 0.30, obj.d + 0.24, faces, edges);

        const int floors = qBound(2, qRound(bodyH / 2.9), 12);
        const double floorH = bodyH / floors;
        const double hx = obj.w * 0.5;
        const double hz = obj.d * 0.5;

        auto addFacadeWindows = [&](int faceOffset, bool alongX, double fixedCoord, double span) {
            const int cols = qBound(2, qRound(span / 1.55), 8);
            const double cell = span / cols;
            const double winW = cell * 0.56;
            const double winH = floorH * 0.52;
            const double eps = 0.015 * ((fixedCoord >= 0.0) ? 1.0 : -1.0);
            auto pt = [&](double u, double y) -> Vec3 {
                return alongX ? localToWorld(obj, u, y, fixedCoord + eps)
                              : localToWorld(obj, fixedCoord + eps, y, u);
            };
            // Linhas sutis de andar
            for (int fl = 1; fl < floors; ++fl) {
                const double fy = fl * floorH;
                const Vec3 a = pt(-span * 0.5, fy);
                const Vec3 b = pt( span * 0.5, fy);
                faces[fBase + faceOffset].details.push_back({a, b, true});
                edges.push_back({a, b, idx, true});
            }
            // Janelas dos andares superiores (fl >= 1) e vitrine/entrada no térreo (fl == 0)
            for (int fl = 0; fl < floors; ++fl) {
                const double y0 = fl * floorH + (fl == 0 ? 0.05 : floorH * 0.26);
                const double y1 = fl * floorH + (fl == 0 ? floorH * 0.78 : floorH * 0.26 + winH);
                for (int c = 0; c < cols; ++c) {
                    const double uMid = -span * 0.5 + (c + 0.5) * cell;
                    const double hw = (fl == 0 ? cell * 0.36 : winW * 0.5);
                    const Vec3 p0 = pt(uMid - hw, y0);
                    const Vec3 p1 = pt(uMid + hw, y0);
                    const Vec3 p2 = pt(uMid + hw, y1);
                    const Vec3 p3 = pt(uMid - hw, y1);
                    auto &det = faces[fBase + faceOffset].details;
                    det.push_back({p0, p1, true});
                    det.push_back({p1, p2, true});
                    det.push_back({p2, p3, true});
                    det.push_back({p3, p0, true});
                    edges.push_back({p0, p1, idx, true});
                    edges.push_back({p1, p2, idx, true});
                    edges.push_back({p2, p3, idx, true});
                    edges.push_back({p3, p0, idx, true});
                }
            }
        };
        addFacadeWindows(0, true,   hz, obj.w); // frente (+Z)
        addFacadeWindows(1, true,  -hz, obj.w); // trás (-Z)
        addFacadeWindows(2, false, -hx, obj.d); // esquerda (-X)
        addFacadeWindows(3, false,  hx, obj.d); // direita (+X)
        return;
    }

    if (obj.kind == KindFireEscape) {
        // Escada de incêndio metálica de NY: sacadas empilhadas + guarda-corpo + escadas diagonais
        const int levels = qBound(2, qRound(obj.h / 2.8), 7);
        const double stepH = obj.h / levels;
        const double hx = obj.w * 0.5;
        const double hz = obj.d * 0.5;
        for (int lv = 0; lv < levels; ++lv) {
            const double yPlat = lv * stepH + 0.15;
            const int pf = appendBoxGeometry(obj, idx, 0.0, yPlat, 0.0, obj.w, 0.10, obj.d, faces, edges);
            // Guarda-corpo frontal e laterais como detalhes + arestas
            const double yRail = yPlat + 0.95;
            const Vec3 fl0 = localToWorld(obj, -hx, yPlat + 0.10,  hz);
            const Vec3 fr0 = localToWorld(obj,  hx, yPlat + 0.10,  hz);
            const Vec3 fl1 = localToWorld(obj, -hx, yRail,         hz);
            const Vec3 fr1 = localToWorld(obj,  hx, yRail,         hz);
            const Vec3 bl1 = localToWorld(obj, -hx, yRail,        -hz);
            const Vec3 br1 = localToWorld(obj,  hx, yRail,        -hz);
            auto addRail = [&](const Vec3 &a, const Vec3 &b, bool sub) {
                faces[pf].details.push_back({a, b, sub});
                edges.push_back({a, b, idx, sub});
            };
            addRail(fl0, fl1, false);
            addRail(fr0, fr1, false);
            addRail(fl1, fr1, false);
            addRail(fl1, bl1, true);
            addRail(fr1, br1, true);
            // Escada diagonal ligando este andar ao próximo (ziguezague)
            if (lv + 1 < levels) {
                const double xBot = (lv % 2 == 0) ? -hx * 0.65 :  hx * 0.65;
                const double xTop = (lv % 2 == 0) ?  hx * 0.65 : -hx * 0.65;
                const double yNext = (lv + 1) * stepH + 0.15;
                const Vec3 sA = localToWorld(obj, xBot, yPlat + 0.10, hz * 0.45);
                const Vec3 sB = localToWorld(obj, xTop, yNext,        hz * 0.45);
                const Vec3 sC = localToWorld(obj, xBot, yPlat + 0.10,-hz * 0.15);
                const Vec3 sD = localToWorld(obj, xTop, yNext,       -hz * 0.15);
                addRail(sA, sB, false);
                addRail(sC, sD, false);
                for (int r = 1; r <= 5; ++r) {
                    const double t = double(r) / 6.0;
                    addRail(sA + (sB - sA) * t, sC + (sD - sC) * t, true);
                }
            }
        }
        return;
    }

    if (obj.kind == KindWaterTower) {
        // Caixa d'água clássica de telhado de Nova York: 4 pernas + tanque octogonal + cone
        const double legH = obj.h * 0.42;
        const double tankH = obj.h * 0.38;
        const double coneH = obj.h * 0.20;
        const double legOffX = obj.w * 0.30;
        const double legOffZ = obj.d * 0.30;
        const double legW = qMax(0.12, qMin(obj.w, obj.d) * 0.09);
        appendBoxGeometry(obj, idx, -legOffX, 0.0, -legOffZ, legW, legH, legW, faces, edges);
        appendBoxGeometry(obj, idx,  legOffX, 0.0, -legOffZ, legW, legH, legW, faces, edges);
        appendBoxGeometry(obj, idx, -legOffX, 0.0,  legOffZ, legW, legH, legW, faces, edges);
        appendBoxGeometry(obj, idx,  legOffX, 0.0,  legOffZ, legW, legH, legW, faces, edges);
        appendBoxGeometry(obj, idx, 0.0, legH - 0.14, 0.0, obj.w * 0.96, 0.14, obj.d * 0.96, faces, edges);

        constexpr int N = 8;
        const double rx = obj.w * 0.46;
        const double rz = obj.d * 0.46;
        QVector<Vec3> bot(N), top(N);
        for (int i = 0; i < N; ++i) {
            const double a = (2.0 * M_PI * i) / N;
            bot[i] = localToWorld(obj, std::cos(a) * rx, legH,         std::sin(a) * rz);
            top[i] = localToWorld(obj, std::cos(a) * rx, legH + tankH, std::sin(a) * rz);
        }
        const Vec3 apex = localToWorld(obj, 0.0, legH + tankH + coneH, 0.0);
        for (int i = 0; i < N; ++i) {
            const int j = (i + 1) % N;
            // Lateral do tanque
            Face3D side;
            side.objIndex = idx;
            side.verts = {bot[i], bot[j], top[j], top[i]};
            side.normal = norm3(cross3(bot[j] - bot[i], top[i] - bot[i]));
            // 2 aros horizontais no tanque
            for (double f : {0.33, 0.67}) {
                const Vec3 h0 = bot[i] + (top[i] - bot[i]) * f;
                const Vec3 h1 = bot[j] + (top[j] - bot[j]) * f;
                side.details.push_back({h0, h1, true});
                edges.push_back({h0, h1, idx, true});
            }
            faces.push_back(side);
            edges.push_back({bot[i], bot[j], idx, false});
            edges.push_back({top[i], top[j], idx, false});
            edges.push_back({bot[i], top[i], idx, true});

            // Face triangular do telhado cônico
            Face3D cone;
            cone.objIndex = idx;
            cone.verts = {top[i], top[j], apex};
            cone.normal = norm3(cross3(top[j] - top[i], apex - top[i]));
            faces.push_back(cone);
            edges.push_back({top[i], apex, idx, i % 2 == 1});
        }
        return;
    }

    if (obj.kind == KindTaxi) {
        // Carro / Táxi em blocos limpos: carroceria + cabine + 4 rodas + placa TAXI no teto
        const double wheelH = obj.h * 0.24;
        const double bodyH  = obj.h * 0.36;
        const double cabH   = obj.h * 0.32;
        const double signH  = obj.h * 0.08;
        // 4 rodas
        const double wx = obj.w * 0.44;
        const double wz = obj.d * 0.31;
        const double ww = obj.w * 0.14;
        const double wd = obj.d * 0.18;
        appendBoxGeometry(obj, idx, -wx, 0.0, -wz, ww, wheelH * 1.3, wd, faces, edges);
        appendBoxGeometry(obj, idx,  wx, 0.0, -wz, ww, wheelH * 1.3, wd, faces, edges);
        appendBoxGeometry(obj, idx, -wx, 0.0,  wz, ww, wheelH * 1.3, wd, faces, edges);
        appendBoxGeometry(obj, idx,  wx, 0.0,  wz, ww, wheelH * 1.3, wd, faces, edges);
        // Carroceria
        appendBoxGeometry(obj, idx, 0.0, wheelH * 0.7, 0.0, obj.w, bodyH, obj.d, faces, edges);
        // Cabine
        appendBoxGeometry(obj, idx, 0.0, wheelH * 0.7 + bodyH, -obj.d * 0.05, obj.w * 0.86, cabH, obj.d * 0.54, faces, edges);
        // Placa TAXI no teto
        appendBoxGeometry(obj, idx, 0.0, wheelH * 0.7 + bodyH + cabH, -obj.d * 0.02, obj.w * 0.34, signH, obj.d * 0.10, faces, edges);
        return;
    }

    if (obj.kind == KindBillboard) {
        // Outdoor / placa de esquina: 2 pilares + painel grande com moldura
        const double legH = obj.h * 0.40;
        const double boardH = obj.h * 0.60;
        const double pOff = obj.w * 0.34;
        const double pW = qMax(0.14, obj.w * 0.05);
        appendBoxGeometry(obj, idx, -pOff, 0.0, 0.0, pW, legH, qMax(0.14, obj.d), faces, edges);
        appendBoxGeometry(obj, idx,  pOff, 0.0, 0.0, pW, legH, qMax(0.14, obj.d), faces, edges);
        const int bf = appendBoxGeometry(obj, idx, 0.0, legH, 0.0, obj.w, boardH, qMax(0.18, obj.d), faces, edges);
        // Moldura interna na face frontal (+Z)
        const double mx = obj.w * 0.44;
        const double my0 = legH + boardH * 0.10;
        const double my1 = legH + boardH * 0.90;
        const double mz = qMax(0.18, obj.d) * 0.5 + 0.015;
        const Vec3 m0 = localToWorld(obj, -mx, my0, mz);
        const Vec3 m1 = localToWorld(obj,  mx, my0, mz);
        const Vec3 m2 = localToWorld(obj,  mx, my1, mz);
        const Vec3 m3 = localToWorld(obj, -mx, my1, mz);
        auto &det = faces[bf].details;
        det.push_back({m0, m1, true}); det.push_back({m1, m2, true});
        det.push_back({m2, m3, true}); det.push_back({m3, m0, true});
        edges.push_back({m0, m1, idx, true}); edges.push_back({m1, m2, idx, true});
        edges.push_back({m2, m3, idx, true}); edges.push_back({m3, m0, idx, true});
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
    if (!opt.draftStamp && hasHoriz && pf.fisheye <= 0.02 && std::abs(cam.rollDeg) <= 0.5) {
        const double clampedHy = qBound(stage.top(), hy, stage.bottom());
        g.fillRect(QRectF(stage.left(), stage.top(), stage.width(), clampedHy - stage.top()),
                   QColor(0xe8, 0xee, 0xf7));
    }

    // 2. Grade métrica de piso (expande até ±18m em cenários urbanos amplos e curva em Olho de Peixe!)
    if (opt.showGrid) {
        const int R = (cam.dist > 13.0) ? 18 : 12;
        const int step = (R > 12) ? 2 : 1;
        for (int i = -R; i <= R; i += step) {
            const bool major = (i == 0) || (i % 6 == 0) || (step == 1 && i % 5 == 0);
            g.setPen(QPen(i == 0 ? gridAxis : gridCol,
                          (major ? 1.5 : 0.9) * strokeScale,
                          Qt::SolidLine, Qt::RoundCap));
            pf.drawWorldSegment(g, Vec3(i, 0.0, -R), Vec3(i, 0.0, R), 10);
            pf.drawWorldSegment(g, Vec3(-R, 0.0, i), Vec3(R, 0.0, i), 10);
        }
    }

    // 3. Linha do horizonte (reta, inclinada no ângulo holandês, ou curva em Olho de Peixe 5 PF) + Pontos de Fuga
    if (opt.showHorizon) {
        QPen hp(horizCol, 1.6 * strokeScale, Qt::DashLine);
        g.setPen(hp);
        if (pf.fisheye > 0.02 || std::abs(cam.rollDeg) > 0.5) {
            // Amostra o horizonte real no plano horizontal (Y = 0) em frente à câmera
            Vec3 horizFwd(pf.fwd.x, 0.0, pf.fwd.z);
            if (horizFwd.x * horizFwd.x + horizFwd.z * horizFwd.z > 1e-4) {
                horizFwd = norm3(horizFwd);
                const Vec3 horizRight = norm3(cross3(horizFwd, Vec3(0.0, 1.0, 0.0)));
                QPainterPath hPath;
                bool started = false;
                constexpr int N = 48;
                for (int i = 0; i <= N; ++i) {
                    const double ang = -1.48 + (2.96 * i) / N; // ~ -85°..+85°
                    const Vec3 dir = horizFwd * std::cos(ang) + horizRight * std::sin(ang);
                    const Vec3 c = {dot3(dir, pf.right), dot3(dir, pf.up), dot3(dir, pf.fwd)};
                    if (c.z <= 0.04) {
                        started = false;
                        continue;
                    }
                    const QPointF pt = pf.camToScreen(c * 100.0);
                    if (!started) { hPath.moveTo(pt); started = true; }
                    else hPath.lineTo(pt);
                }
                g.drawPath(hPath);
            }
            // Guia de 5 Pontos de Fuga (círculo da lente + meridianos curvos) quando Olho de Peixe > 10%
            if (pf.fisheye > 0.10) {
                QColor f5Col(horizCol);
                f5Col.setAlpha(opt.draftStamp ? 95 : 80);
                g.setPen(QPen(f5Col, 1.1 * strokeScale, Qt::DotLine));
                const double rCircle = (M_PI * 0.5 * 1.12 * pf.fisheye + 1.8 * (1.0 - pf.fisheye)) * pf.pxPerUnit * 0.58;
                g.setBrush(Qt::NoBrush);
                g.drawEllipse(stage.center(), rCircle, rCircle);
                if (opt.guidesOnly) {
                    // Arcos meridianos verticais e horizontais clássicos de 5 PF para treino à mão livre
                    for (int m = -3; m <= 3; ++m) {
                        if (m == 0) continue;
                        const double off = m * 0.34;
                        QPainterPath pv, ph;
                        for (int s = 0; s <= 24; ++s) {
                            const double a = -1.35 + (2.70 * s) / 24.0;
                            const Vec3 cv(std::sin(off) * std::cos(a), std::sin(a), std::cos(off) * std::cos(a));
                            const Vec3 ch(std::sin(a), std::sin(off) * std::cos(a), std::cos(off) * std::cos(a));
                            const QPointF p1 = pf.camToScreen(cv * 50.0);
                            const QPointF p2 = pf.camToScreen(ch * 50.0);
                            if (s == 0) { pv.moveTo(p1); ph.moveTo(p2); }
                            else { pv.lineTo(p1); ph.lineTo(p2); }
                        }
                        g.drawPath(pv);
                        g.drawPath(ph);
                    }
                }
            }
        } else if (hasHoriz) {
            g.drawLine(QPointF(stage.left(), hy), QPointF(stage.right(), hy));
        }

        const Vec3 axes[3] = {{1.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, {0.0, 1.0, 0.0}};
        const char *labels[3] = {"PF1", "PF2", "PF3"};
        for (int k = 0; k < 3; ++k) {
            QPointF vp;
            if (!pf.vanishingPoint(axes[k], vp)) continue;
            if (opt.guidesOnly && k < 2 && pf.fisheye <= 0.10) {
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
                const ObjectKind okind = (df.objIndex >= 0 && df.objIndex < objects.size())
                    ? objects[df.objIndex].kind : KindBox;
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
                    if (okind == KindHuman) {
                        fill = QColor(qRound(196 + df.shade * 36), qRound(216 + df.shade * 30), qRound(242 + df.shade * 12));
                    } else if (okind == KindTaxi) {
                        fill = QColor(qRound(226 + df.shade * 26), qRound(206 + df.shade * 28), qRound(124 + df.shade * 32));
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

                // Detalhes arquitetônicos pertencentes a esta face (janelas, escadas de incêndio, portas)
                const QVector<DetailSeg> &dets = allFaces[df.faceIndex].details;
                for (const DetailSeg &ds : dets) {
                    g.setPen(QPen(isSel ? selCol : (ds.subtle ? blueSub : blueMain),
                                  (ds.subtle ? 1.0 : 1.45) * strokeScale,
                                  Qt::SolidLine, Qt::RoundCap));
                    pf.drawWorldSegment(g, ds.a, ds.b, 6);
                }
            }
        } else {
            // Modo Raio-X (construção transparente: mostra todas as arestas de construção)
            for (const Edge3D &ed : allEdges) {
                const bool isSel = (!opt.draftStamp && ed.objIndex == opt.selectedIndex);
                g.setPen(QPen(isSel ? selCol : (ed.subtle ? blueSub : blueMain),
                              (isSel ? 2.2 : (ed.subtle ? 0.95 : 1.45)) * strokeScale,
                              Qt::SolidLine, Qt::RoundCap));
                pf.drawWorldSegment(g, ed.a, ed.b, 6);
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

// Gera as 10 cenas base de quadrinho (0..4 clássicas + 5..9 Nova York / cidade)
inline void loadPreset(int presetId, QVector<SceneObject> &objs, Camera &cam)
{
    objs.clear();
    cam.rollDeg = 0.0;
    cam.fisheye = 0.0;

    if (presetId == 5) {
        // 5: Avenida de Nova York (arranha-céus, postes, táxis, outdoor e escala 1,70m)
        cam.yawDeg = 12.0; cam.pitchDeg = -10.0; cam.dist = 14.5; cam.focalMm = 22.0;
        cam.target = {0.0, 3.2, -2.0};
        objs.push_back({KindBox,        QStringLiteral("Calçada esq."),  -6.2, 0.0,  -4.0, 3.2,  0.18, 28.0, 0.0});
        objs.push_back({KindBox,        QStringLiteral("Calçada dir."),   6.2, 0.0,  -4.0, 3.2,  0.18, 28.0, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Prédio esq. 1"), -9.6, 0.18,  4.2, 5.4, 15.5,  7.2, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Prédio esq. 2"), -9.8, 0.18, -4.6, 5.8, 22.0,  7.8, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre fundo E"), -9.4, 0.18,-13.8, 5.6, 28.0,  7.6, 0.0});
        objs.push_back({KindFireEscape, QStringLiteral("Esc. incêndio"),-6.5, 1.2,   4.0, 2.2, 11.5,  0.9, 90.0});
        objs.push_back({KindBuilding,   QStringLiteral("Prédio dir. 1"),  9.6, 0.18,  3.8, 5.4, 17.5,  7.4, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Prédio dir. 2"),  9.8, 0.18, -5.2, 5.8, 24.5,  8.0, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre fundo D"),  9.4, 0.18,-14.4, 5.6, 26.0,  7.6, 0.0});
        objs.push_back({KindBillboard,  QStringLiteral("Outdoor NY"),     6.4, 4.2,   2.2, 3.8,  2.8,  0.24,-90.0});
        objs.push_back({KindCylinder,   QStringLiteral("Poste esq."),    -4.8, 0.18,  3.2, 0.22, 5.2,  0.22, 0.0});
        objs.push_back({KindCylinder,   QStringLiteral("Poste dir."),     4.8, 0.18, -3.0, 0.22, 5.2,  0.22, 0.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi frente"),   -1.8, 0.0,   2.8, 1.85, 1.50, 4.4,  2.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi fundo"),     1.9, 0.0,  -4.8, 1.85, 1.50, 4.4, 180.0});
        objs.push_back({KindHuman,      QStringLiteral("Escala 1,70m"),  -5.3, 0.18,  5.2, 0.45, 1.70, 0.28, 15.0});
        return;
    }
    if (presetId == 6) {
        // 6: Beco de Nova York (estreito, escadas de incêndio frente a frente, profundidade forte)
        cam.yawDeg = 5.0; cam.pitchDeg = -8.0; cam.dist = 10.5; cam.focalMm = 20.0; cam.fisheye = 0.15;
        cam.target = {0.0, 2.2, -3.0};
        objs.push_back({KindBuilding,   QStringLiteral("Prédio beco E"), -5.2, 0.0,  -2.0, 5.2, 16.5, 14.0, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Prédio beco D"),  5.2, 0.0,  -2.0, 5.2, 18.0, 14.0, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Prédio fundo"),   0.0, 0.0, -13.5,11.0, 21.0,  5.0, 0.0});
        objs.push_back({KindFireEscape, QStringLiteral("Esc. inc. esq."),-2.15,1.6,  -0.6, 2.8, 12.0,  0.9, 90.0});
        objs.push_back({KindFireEscape, QStringLiteral("Esc. inc. dir."), 2.15,1.6,  -4.8, 2.8, 12.0,  0.9,-90.0});
        objs.push_back({KindBox,        QStringLiteral("Caçamba lixo"),  -1.8, 0.0,   1.6, 1.4,  1.25, 2.2,  4.0});
        objs.push_back({KindBox,        QStringLiteral("Caixas"),         1.9, 0.0,  -1.8, 1.0,  0.85, 1.0, 18.0});
        objs.push_back({KindCylinder,   QStringLiteral("Poste beco"),     2.2, 0.0,   3.0, 0.20, 4.6,  0.20, 0.0});
        objs.push_back({KindHuman,      QStringLiteral("Escala 1,70m"),   0.3, 0.0,   0.8, 0.45, 1.70, 0.28, -8.0});
        return;
    }
    if (presetId == 7) {
        // 7: Rooftop / Cobertura de NY (parapeito, caixa d'água, acesso e skyline ao fundo)
        cam.yawDeg = 28.0; cam.pitchDeg = 6.0; cam.dist = 11.5; cam.focalMm = 22.0;
        cam.target = {0.0, 2.0, -1.0};
        objs.push_back({KindBox,        QStringLiteral("Parapeito F"),    0.0, 0.0,  -5.4,11.2,  1.05, 0.35, 0.0});
        objs.push_back({KindBox,        QStringLiteral("Parapeito E"),   -5.4, 0.0,   0.0, 0.35, 1.05,11.0,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Parapeito D"),    5.4, 0.0,   0.0, 0.35, 1.05,11.0,  0.0});
        objs.push_back({KindWaterTower, QStringLiteral("Caixa d'água"),  -3.0, 0.0,  -2.2, 2.6,  5.6,  2.6,  0.0});
        objs.push_back({KindWallOpen,   QStringLiteral("Acesso laje"),    3.2, 0.0,   2.2, 3.2,  2.8,  2.6,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Ar-condic."),     3.4, 0.0,  -2.6, 1.6,  1.2,  1.2,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre fundo 1"), -9.5,-8.0, -13.5, 6.2, 22.0,  6.2, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre fundo 2"), -1.5,-8.0, -16.0, 6.8, 28.0,  6.8, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre fundo 3"),  7.8,-8.0, -14.5, 6.0, 24.0,  6.0, 0.0});
        objs.push_back({KindHuman,      QStringLiteral("Escala 1,70m"),   0.6, 0.0,  -3.6, 0.45, 1.70, 0.28, 180.0});
        return;
    }
    if (presetId == 8) {
        // 8: Cruzamento / Esquina de NY (2-3 pontos de fuga, outdoors e táxis)
        cam.yawDeg = 42.0; cam.pitchDeg = -11.0; cam.dist = 16.5; cam.focalMm = 22.0;
        cam.target = {0.0, 3.0, 0.0};
        objs.push_back({KindBuilding,   QStringLiteral("Esquina NO"),    -9.2, 0.0,  -9.2, 7.6, 22.0,  7.6, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Esquina NE"),     9.2, 0.0,  -9.2, 7.6, 18.0,  7.6, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Esquina SO"),    -9.2, 0.0,   9.2, 7.6, 15.0,  7.6, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Esquina SE"),     9.2, 0.0,   9.2, 7.6, 20.0,  7.6, 0.0});
        objs.push_back({KindBillboard,  QStringLiteral("Outdoor esq."),  -5.6, 4.5,  -5.6, 4.4,  3.2,  0.25, 45.0});
        objs.push_back({KindBillboard,  QStringLiteral("Outdoor dir."),   5.6, 3.8,  -5.6, 4.2,  3.0,  0.25,-45.0});
        objs.push_back({KindCylinder,   QStringLiteral("Semáforo 1"),    -5.0, 0.0,  -5.0, 0.24, 5.4,  0.24, 0.0});
        objs.push_back({KindCylinder,   QStringLiteral("Semáforo 2"),     5.0, 0.0,   5.0, 0.24, 5.4,  0.24, 0.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi Av. 1"),    -1.6, 0.0,   1.8, 1.85, 1.50, 4.4,  0.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi Av. 2"),     2.2, 0.0,  -1.8, 1.85, 1.50, 4.4, 90.0});
        objs.push_back({KindHuman,      QStringLiteral("Escala 1,70m"),  -4.4, 0.0,   4.4, 0.45, 1.70, 0.28, 45.0});
        return;
    }
    if (presetId == 9) {
        // 9: Voo / Queda entre Prédios (Olho de Peixe extremo + ângulo holandês estilo capa de HQ!)
        cam.yawDeg = 18.0; cam.pitchDeg = 64.0; cam.rollDeg = -14.0; cam.dist = 24.0; cam.focalMm = 18.0; cam.fisheye = 0.80;
        cam.target = {0.0, 4.5, 0.0};
        objs.push_back({KindBuilding,   QStringLiteral("Torre NO"),      -8.2, 0.0,  -7.8, 6.6, 28.0,  6.6, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre NE"),       8.2, 0.0,  -7.8, 6.6, 32.0,  6.6, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre SO"),      -8.2, 0.0,   7.8, 6.6, 26.0,  6.6, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre SE"),       8.2, 0.0,   7.8, 6.6, 30.0,  6.6, 0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre Norte"),    0.0, 0.0, -14.0, 7.2, 24.0,  6.2, 0.0});
        objs.push_back({KindWaterTower, QStringLiteral("Cx. d'água"),    -8.0,28.0,  -7.6, 2.8,  5.6,  2.8, 0.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi rua 1"),    -1.6, 0.0,  -1.2, 1.85, 1.50, 4.4,  0.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi rua 2"),     1.8, 0.0,   2.4, 1.85, 1.50, 4.4, 180.0});
        objs.push_back({KindHuman,      QStringLiteral("Herói (escala)"), 0.0,15.5,   0.0, 0.45, 1.70, 0.28, 25.0});
        return;
    }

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
        // 1: Rua / Beco urbano simples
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
        loadPreset(5, objects, camera); // Abre direto na Avenida de Nova York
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
        Vec3 dir;
        if (pf.fisheye > 0.02) {
            const double rOut = std::hypot(nx, ny);
            if (rOut < 1e-6) {
                dir = pf.fwd;
            } else {
                double lo = 0.0, hi = 1.48;
                for (int it = 0; it < 10; ++it) {
                    const double mid = 0.5 * (lo + hi);
                    const double fMid = qMin(std::tan(mid), 4.2) * (1.0 - pf.fisheye) + (mid * 1.12) * pf.fisheye;
                    if (fMid < rOut) lo = mid; else hi = mid;
                }
                const double th = 0.5 * (lo + hi);
                const double st = std::sin(th) / rOut;
                dir = norm3(pf.fwd * std::cos(th) + pf.right * (nx * st) + pf.up * (ny * st));
            }
        } else {
            dir = norm3(pf.fwd + pf.right * nx + pf.up * ny);
        }
        if (std::abs(dir.y) < 1e-4) return false;
        const double t = (planeY - pf.camPos.y) / dir.y;
        if (t <= 0.1 || t > 120.0) return false;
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
                        camera.dist = qBound(1.4, camera.dist * (m_lastTouchSpan / span), 48.0);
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
                objects[selectedIndex].x = qBound(-24.0, floorHit.x + m_grabOffset.x, 24.0);
                objects[selectedIndex].z = qBound(-24.0, floorHit.z + m_grabOffset.z, 24.0);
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
            camera.pitchDeg = qBound(-82.0, camera.pitchDeg + d.y() * 0.32, 82.0);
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
        camera.dist = qBound(1.4, camera.dist * step, 48.0);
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
        QString badge = QStringLiteral("%1 mm · Incl. %2° · Dist %3 m")
            .arg(qRound(camera.focalMm))
            .arg(qRound(camera.pitchDeg))
            .arg(camera.dist, 0, 'f', 1);
        if (camera.fisheye > 0.02) {
            badge += QStringLiteral(" · Peixe %1%").arg(qRound(camera.fisheye * 100.0));
        }
        if (std::abs(camera.rollDeg) > 0.5) {
            badge += QStringLiteral(" · Giro %1°").arg(qRound(camera.rollDeg));
        }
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
