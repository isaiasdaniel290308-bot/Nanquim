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
#include <QLinearGradient>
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
    KindBox = 0,        // Caixa / bloco / calçada / parede
    KindWallOpen = 1,   // Parede com vão de porta e janela com caixilho
    KindStairs = 2,     // Lance de escada 3D com degraus e guarda-corpo
    KindCylinder = 3,   // Coluna / poste simples / tubulação (octógono 3D)
    KindRoof = 4,       // Telhado de duas águas (prisma triangular)
    KindHuman = 5,      // Manequim anatômico de escala humana (1,70 m)
    KindBuilding = 6,   // Edifício de NY (vitrine térrea, pilastras, janelas c/ peitoril, cornija e recuo Art Déco)
    KindFireEscape = 7, // Escada de incêndio metálica de NY (grades, mãos-francesas e escada retrátil)
    KindWaterTower = 8, // Caixa d'água de madeira de NY (treliça em X, aros metálicos, cone e escada)
    KindTaxi = 9,       // Táxi de NY detalhado (capô, para-brisa inclinado, faróis, portas e letreiro)
    KindBillboard = 10, // Outdoor urbano com treliça, passarela de manutenção e refletores superiores
    KindStreetLamp = 11,// Poste / Semáforo em balanço estilo Nova York com placas de rua
    KindCrosswalk = 12  // Asfalto urbano com faixa de pedestres, linhas de faixa e bueiro de NY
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

enum FaceTone {
    ToneNeutral = 0,     // Concreto / alvenaria clara padrão
    ToneBrickWarm = 1,   // Tijolo / Brownstone clássico de Nova York
    ToneLimestone = 2,   // Calcário / Art Déco Midtown
    ToneSteelDark = 3,   // Ferro / aço escuro (escadas de incêndio, postes, rodas, treliças)
    ToneWoodCedar = 4,   // Madeira de cedro envelhecida (caixas d'água de NY)
    ToneTaxiYellow = 5,  // Amarelo clássico de Táxi de NY
    ToneTaxiGlass = 6,   // Vidro / para-brisa azul-ardósia
    ToneAsphalt = 7,     // Asfalto urbano escuro
    ToneSidewalk = 8,    // Calçada de cimento com juntas
    ToneBillboard = 9,   // Painel luminoso / outdoor claro
    ToneHuman = 10       // Manequim azul-referência de escala 1,70 m
};

struct DetailSeg {
    Vec3 a, b;
    bool subtle = false;
    bool bright = false; // true = faixa branca sobre asfalto na prévia interativa
};

struct Face3D {
    QVector<Vec3> verts;
    Vec3 normal;
    int objIndex = -1;
    FaceTone tone = ToneNeutral;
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
                             QVector<Face3D> &faces, QVector<Edge3D> &edges,
                             FaceTone tone = ToneNeutral)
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
        fc.tone = tone;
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
    auto addDet = [&](int faceIdx, const Vec3 &a, const Vec3 &b, bool subtle, bool bright = false) {
        if (faceIdx >= 0 && faceIdx < faces.size()) {
            faces[faceIdx].details.push_back({a, b, subtle, bright});
        }
        edges.push_back({a, b, idx, subtle});
    };

    if (obj.kind == KindBox) {
        // Lajes rasas (calçadas / plataformas <= 0,28 m) ganham juntas de placas de concreto estilo Manhattan!
        const bool isSidewalk = (obj.h <= 0.28 && (obj.w >= 1.8 || obj.d >= 1.8));
        const int fb = appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, obj.w, obj.h, obj.d,
                                         faces, edges, isSidewalk ? ToneSidewalk : ToneNeutral);
        if (isSidewalk) {
            const double hx = obj.w * 0.5;
            const double hz = obj.d * 0.5;
            const double ty = obj.h + 0.004;
            const int nz = qBound(1, qRound(obj.d / 1.8), 18);
            for (int i = 1; i < nz; ++i) {
                const double zz = -hz + (obj.d * i) / nz;
                addDet(fb + 4, localToWorld(obj, -hx, ty, zz), localToWorld(obj, hx, ty, zz), true);
            }
            if (obj.w >= 2.6) {
                addDet(fb + 4, localToWorld(obj, 0.0, ty, -hz), localToWorld(obj, 0.0, ty, hz), true);
            }
        }
        return;
    }

    if (obj.kind == KindWallOpen) {
        const int baseFace = appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, obj.w, obj.h, obj.d, faces, edges, ToneLimestone);
        const double zs[2] = {obj.d * 0.5 + 0.006, -obj.d * 0.5 - 0.006};
        for (int side = 0; side < 2; ++side) {
            const double zz = zs[side];
            const int fi = baseFace + side;
            const double dw = qMin(obj.w * 0.34, 1.00);
            const double dh = qMin(obj.h * 0.82, 2.15);
            const double dx = -obj.w * 0.22;
            const Vec3 d0 = localToWorld(obj, dx - dw * 0.5, 0.0, zz);
            const Vec3 d1 = localToWorld(obj, dx - dw * 0.5, dh,  zz);
            const Vec3 d2 = localToWorld(obj, dx + dw * 0.5, dh,  zz);
            const Vec3 d3 = localToWorld(obj, dx + dw * 0.5, 0.0, zz);
            // Batente externo + folha interna + bandeira superior
            addDet(fi, d0, d1, false);
            addDet(fi, d1, d2, false);
            addDet(fi, d2, d3, false);
            addDet(fi, localToWorld(obj, dx - dw * 0.5, dh * 0.84, zz),
                       localToWorld(obj, dx + dw * 0.5, dh * 0.84, zz), true);

            if (obj.w >= 2.2) {
                const double ww = qMin(obj.w * 0.34, 1.35);
                const double wh = qMin(obj.h * 0.44, 1.20);
                const double wy = qMin(obj.h - wh - 0.22, 0.95);
                const double wx = obj.w * 0.22;
                const Vec3 w0 = localToWorld(obj, wx - ww * 0.5, wy,      zz);
                const Vec3 w1 = localToWorld(obj, wx + ww * 0.5, wy,      zz);
                const Vec3 w2 = localToWorld(obj, wx + ww * 0.5, wy + wh, zz);
                const Vec3 w3 = localToWorld(obj, wx - ww * 0.5, wy + wh, zz);
                addDet(fi, w0, w1, false);
                addDet(fi, w1, w2, false);
                addDet(fi, w2, w3, false);
                addDet(fi, w3, w0, false);
                // Caixilho em cruz + peitoril saliente
                addDet(fi, localToWorld(obj, wx, wy, zz), localToWorld(obj, wx, wy + wh, zz), true);
                addDet(fi, localToWorld(obj, wx - ww * 0.5, wy + wh * 0.52, zz),
                           localToWorld(obj, wx + ww * 0.5, wy + wh * 0.52, zz), true);
                addDet(fi, localToWorld(obj, wx - ww * 0.56, wy - 0.06, zz),
                           localToWorld(obj, wx + ww * 0.56, wy - 0.06, zz), false);
            }
        }
        return;
    }

    if (obj.kind == KindStairs) {
        const int steps = qBound(4, qRound(obj.h / 0.20), 14);
        const double stepH = obj.h / steps;
        const double stepD = obj.d / steps;
        int lastFace = -1;
        for (int s = 0; s < steps; ++s) {
            const double curH = stepH * (s + 1);
            const double cz = -obj.d * 0.5 + stepD * (s + 0.5);
            lastFace = appendBoxGeometry(obj, idx, 0.0, 0.0, cz, obj.w, curH, stepD, faces, edges, ToneLimestone);
        }
        // Corrimãos laterais inclinados acompanhando a subida da escada
        if (lastFace >= 0) {
            const double hx = obj.w * 0.48;
            const double hz = obj.d * 0.5;
            for (double sx : {-hx, hx}) {
                const Vec3 pB0 = localToWorld(obj, sx, stepH,        -hz + stepD * 0.5);
                const Vec3 pB1 = localToWorld(obj, sx, stepH + 0.90, -hz + stepD * 0.5);
                const Vec3 pT0 = localToWorld(obj, sx, obj.h,         hz - stepD * 0.5);
                const Vec3 pT1 = localToWorld(obj, sx, obj.h + 0.90,  hz - stepD * 0.5);
                const Vec3 pM0 = (pB0 + pT0) * 0.5;
                const Vec3 pM1 = (pB1 + pT1) * 0.5;
                edges.push_back({pB0, pB1, idx, false});
                edges.push_back({pT0, pT1, idx, false});
                edges.push_back({pM0, pM1, idx, true});
                edges.push_back({pB1, pT1, idx, false});
                faces[lastFace + (sx < 0 ? 2 : 3)].details.push_back({pB1, pT1, false, false});
                faces[lastFace + (sx < 0 ? 2 : 3)].details.push_back({pB0, pB1, false, false});
                faces[lastFace + (sx < 0 ? 2 : 3)].details.push_back({pT0, pT1, false, false});
            }
        }
        return;
    }

    if (obj.kind == KindCylinder) {
        constexpr int N = 10;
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
        topFace.tone = ToneSteelDark;
        for (int i = N - 1; i >= 0; --i) topFace.verts.push_back(top[i]);
        topFace.normal = {0.0, 1.0, 0.0};
        faces.push_back(topFace);

        for (int i = 0; i < N; ++i) {
            const int j = (i + 1) % N;
            Face3D side;
            side.objIndex = idx;
            side.tone = ToneSteelDark;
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
            fc.tone = ToneBrickWarm;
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
        // Manequim de proporção 1,70 m com ombros, quadril, braços e cruz facial a 1,57 m (altura dos olhos)
        const double sc = obj.h / 1.70;
        appendBoxGeometry(obj, idx, -0.095 * sc, 0.0,       0.0, 0.13 * sc, 0.86 * sc, 0.15 * sc, faces, edges, ToneHuman);
        appendBoxGeometry(obj, idx,  0.095 * sc, 0.0,       0.0, 0.13 * sc, 0.86 * sc, 0.15 * sc, faces, edges, ToneHuman);
        appendBoxGeometry(obj, idx,  0.0,        0.84 * sc, 0.0, 0.30 * sc, 0.20 * sc, 0.19 * sc, faces, edges, ToneHuman); // quadril
        appendBoxGeometry(obj, idx,  0.0,        1.04 * sc, 0.0, 0.38 * sc, 0.38 * sc, 0.21 * sc, faces, edges, ToneHuman); // tórax
        appendBoxGeometry(obj, idx, -0.24 * sc,  0.84 * sc, 0.0, 0.10 * sc, 0.56 * sc, 0.12 * sc, faces, edges, ToneHuman); // braço E
        appendBoxGeometry(obj, idx,  0.24 * sc,  0.84 * sc, 0.0, 0.10 * sc, 0.56 * sc, 0.12 * sc, faces, edges, ToneHuman); // braço D
        const int headFace = appendBoxGeometry(obj, idx, 0.0, 1.45 * sc, 0.0, 0.20 * sc, 0.25 * sc, 0.21 * sc, faces, edges, ToneHuman);
        const double ez = 0.108 * sc;
        const double ey = 1.57 * sc;
        addDet(headFace, localToWorld(obj, -0.09 * sc, ey, ez), localToWorld(obj, 0.09 * sc, ey, ez), false);
        addDet(headFace, localToWorld(obj, 0.0, 1.46 * sc, ez), localToWorld(obj, 0.0, 1.69 * sc, ez), true);
        return;
    }

    if (obj.kind == KindBuilding) {
        // Edifício de Nova York: alterna entre Brownstone/Tijolo e Art Déco/Calcário conforme dimensões,
        // com embasamento comercial (vitrine + marquise), pilastras, janelas com peitoril/caixilho,
        // cornija clássica com platibanda e, em torres altas (>= 17 m), recuo Art Déco + casa de máquinas + antena!
        const bool isArtDeco = (qRound(obj.w * 3.0 + obj.d * 2.0 + obj.h) % 2 == 0) || (obj.h >= 21.0);
        const FaceTone wallTone = isArtDeco ? ToneLimestone : ToneBrickWarm;

        const bool hasSetback = (obj.h >= 17.5 && obj.w >= 4.2 && obj.d >= 4.2);
        const double mainH = hasSetback ? obj.h * 0.78 : qMax(1.2, obj.h - 0.34);
        const int fBase = appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, obj.w, mainH, obj.d, faces, edges, wallTone);

        // Embasamento / marquise acima do térreo comercial
        const bool hasStorefront = (mainH >= 7.0);
        const double lobbyH = hasStorefront ? qMin(3.7, mainH * 0.28) : 0.0;
        if (hasStorefront) {
            appendBoxGeometry(obj, idx, 0.0, lobbyH - 0.16, 0.0, obj.w + 0.20, 0.22, obj.d + 0.20, faces, edges, ToneLimestone);
        }

        // Cornija saliente + parapeito de cobertura do corpo principal
        appendBoxGeometry(obj, idx, 0.0, mainH, 0.0, obj.w + 0.30, 0.32, obj.d + 0.30, faces, edges, ToneLimestone);
        if (!hasSetback && obj.w > 2.2 && obj.d > 2.2) {
            // Mureta de platibanda no perímetro do telhado
            const double pw = 0.22, ph = 0.48;
            appendBoxGeometry(obj, idx, 0.0, mainH + 0.32,  obj.d * 0.5 - pw * 0.5, obj.w, ph, pw, faces, edges, wallTone);
            appendBoxGeometry(obj, idx, 0.0, mainH + 0.32, -obj.d * 0.5 + pw * 0.5, obj.w, ph, pw, faces, edges, wallTone);
            appendBoxGeometry(obj, idx, -obj.w * 0.5 + pw * 0.5, mainH + 0.32, 0.0, pw, ph, obj.d - 2 * pw, faces, edges, wallTone);
            appendBoxGeometry(obj, idx,  obj.w * 0.5 - pw * 0.5, mainH + 0.32, 0.0, pw, ph, obj.d - 2 * pw, faces, edges, wallTone);
            // Pequena casa de máquinas / saída de escada no topo
            if (obj.h >= 11.0 && obj.w >= 4.5 && obj.d >= 4.5) {
                appendBoxGeometry(obj, idx, obj.w * 0.16, mainH + 0.32, -obj.d * 0.14,
                                  obj.w * 0.32, 1.85, obj.d * 0.30, faces, edges, ToneNeutral);
            }
        }

        // Recuo superior Art Déco (setback) + coroa + mastro em arranha-céus altos
        int fCrown = -1;
        double crownY = mainH + 0.32;
        double crownH = 0.0;
        const double cw = obj.w * 0.72;
        const double cd = obj.d * 0.72;
        if (hasSetback) {
            crownH = obj.h - crownY;
            fCrown = appendBoxGeometry(obj, idx, 0.0, crownY, 0.0, cw, crownH, cd, faces, edges, wallTone);
            appendBoxGeometry(obj, idx, 0.0, crownY + crownH, 0.0, cw + 0.22, 0.26, cd + 0.22, faces, edges, ToneLimestone);
            // Segundo recuo / casa de máquinas + antena de arranha-céu
            if (obj.h >= 23.0) {
                const double topY = crownY + crownH + 0.26;
                appendBoxGeometry(obj, idx, 0.0, topY, 0.0, cw * 0.52, 2.2, cd * 0.52, faces, edges, ToneLimestone);
                if (obj.h >= 27.0) {
                    appendBoxGeometry(obj, idx, 0.0, topY + 2.2, 0.0, 0.18, 4.4, 0.18, faces, edges, ToneSteelDark);
                }
            }
        }

        // Detalhamento arquitetônico das 4 fachadas (pilastras, vitrines térreas, janelas com peitoril e caixilho)
        const double upperH = mainH - lobbyH;
        const int upperFloors = qBound(1, qRound(upperH / 2.95), 11);
        const double floorH = upperH / upperFloors;
        const bool drawSashes = (upperFloors <= 8); // caixilho interno nos prédios médios; linhas limpas nas torres gigantes

        auto decorateFacade = [&](int faceIdx, bool alongX, double fixedCoord, double span,
                                  double yStart, int nFloors, double flH, bool withLobby) {
            const int cols = qBound(2, qRound(span / 1.55), 7);
            const double margin = qMin(0.38, span * 0.07);
            const double innerSpan = qMax(0.6, span - 2.0 * margin);
            const double cell = innerSpan / cols;
            const double winW = cell * 0.58;
            const double winH = flH * 0.56;
            const double eps = 0.016 * ((fixedCoord >= 0.0) ? 1.0 : -1.0);
            auto pt = [&](double u, double y) -> Vec3 {
                return alongX ? localToWorld(obj, u, y, fixedCoord + eps)
                              : localToWorld(obj, fixedCoord + eps, y, u);
            };

            // Pilastras verticais nas bordas da fachada (ritmo clássico de NY)
            addDet(faceIdx, pt(-span * 0.5 + margin, 0.0), pt(-span * 0.5 + margin, yStart + nFloors * flH), true);
            addDet(faceIdx, pt( span * 0.5 - margin, 0.0), pt( span * 0.5 - margin, yStart + nFloors * flH), true);

            // Térreo comercial: porta dupla central com bandeira + vitrines laterais
            if (withLobby && lobbyH >= 2.4) {
                const double doorH = lobbyH * 0.74;
                const double transH = lobbyH * 0.88;
                for (int c = 0; c < cols; ++c) {
                    const double uMid = -innerSpan * 0.5 + (c + 0.5) * cell;
                    const bool isDoor = (c == cols / 2);
                    const double hw = cell * (isDoor ? 0.34 : 0.40);
                    const double yBot = isDoor ? 0.02 : 0.48;
                    const Vec3 p0 = pt(uMid - hw, yBot);
                    const Vec3 p1 = pt(uMid + hw, yBot);
                    const Vec3 p2 = pt(uMid + hw, transH);
                    const Vec3 p3 = pt(uMid - hw, transH);
                    addDet(faceIdx, p0, p1, false);
                    addDet(faceIdx, p1, p2, false);
                    addDet(faceIdx, p2, p3, false);
                    addDet(faceIdx, p3, p0, false);
                    // Bandeira horizontal acima da porta/vitrine
                    addDet(faceIdx, pt(uMid - hw, doorH), pt(uMid + hw, doorH), true);
                    if (isDoor) {
                        addDet(faceIdx, pt(uMid, 0.02), pt(uMid, doorH), true);
                    }
                }
            }

            // Andares superiores
            for (int fl = 0; fl < nFloors; ++fl) {
                const double fy = yStart + fl * flH;
                if (fl > 0) {
                    // Friso sutil entre pavimentos
                    addDet(faceIdx, pt(-innerSpan * 0.5, fy), pt(innerSpan * 0.5, fy), true);
                }
                const double y0 = fy + flH * 0.22;
                const double y1 = y0 + winH;
                for (int c = 0; c < cols; ++c) {
                    const double uMid = -innerSpan * 0.5 + (c + 0.5) * cell;
                    const double hw = winW * 0.5;
                    const Vec3 p0 = pt(uMid - hw, y0);
                    const Vec3 p1 = pt(uMid + hw, y0);
                    const Vec3 p2 = pt(uMid + hw, y1);
                    const Vec3 p3 = pt(uMid - hw, y1);
                    addDet(faceIdx, p0, p1, true);
                    addDet(faceIdx, p1, p2, true);
                    addDet(faceIdx, p2, p3, true);
                    addDet(faceIdx, p3, p0, true);
                    // Peitoril marcado na base da janela + travessa guilhotina estilo NY
                    if (drawSashes) {
                        addDet(faceIdx, pt(uMid - hw * 1.14, y0 - 0.05), pt(uMid + hw * 1.14, y0 - 0.05), false);
                        addDet(faceIdx, pt(uMid - hw, y0 + winH * 0.52), pt(uMid + hw, y0 + winH * 0.52), true);
                    }
                }
            }
        };

        const double hx = obj.w * 0.5;
        const double hz = obj.d * 0.5;
        decorateFacade(fBase + 0, true,   hz, obj.w, lobbyH, upperFloors, floorH, hasStorefront);
        decorateFacade(fBase + 1, true,  -hz, obj.w, lobbyH, upperFloors, floorH, hasStorefront);
        decorateFacade(fBase + 2, false, -hx, obj.d, lobbyH, upperFloors, floorH, hasStorefront);
        decorateFacade(fBase + 3, false,  hx, obj.d, lobbyH, upperFloors, floorH, hasStorefront);

        if (hasSetback && fCrown >= 0 && crownH >= 2.4) {
            const int cFloors = qBound(1, qRound(crownH / 2.9), 4);
            const double cFlH = crownH / cFloors;
            decorateFacade(fCrown + 0, true,   cd * 0.5, cw, crownY, cFloors, cFlH, false);
            decorateFacade(fCrown + 1, true,  -cd * 0.5, cw, crownY, cFloors, cFlH, false);
            decorateFacade(fCrown + 2, false, -cw * 0.5, cd, crownY, cFloors, cFlH, false);
            decorateFacade(fCrown + 3, false,  cw * 0.5, cd, crownY, cFloors, cFlH, false);
        }
        return;
    }

    if (obj.kind == KindFireEscape) {
        // Escada de incêndio metálica clássica de NY:
        // sacadas de ferro com mãos-francesas triangulares na parede (-Z), balaústres verticais na grade,
        // lances diagonais com corrimão e degraus, e a icônica escada vertical retrátil no 1º nível!
        const int levels = qBound(2, qRound(obj.h / 2.85), 7);
        const double stepH = obj.h / levels;
        const double hx = obj.w * 0.5;
        const double hz = obj.d * 0.5;
        for (int lv = 0; lv < levels; ++lv) {
            const double yPlat = lv * stepH + 0.15;
            const int pf = appendBoxGeometry(obj, idx, 0.0, yPlat, 0.0, obj.w, 0.09, obj.d, faces, edges, ToneSteelDark);
            const double yTopPlat = yPlat + 0.09;
            const double yRail = yPlat + 0.96;

            auto addRail = [&](const Vec3 &a, const Vec3 &b, bool sub) {
                addDet(pf, a, b, sub);
            };

            // Mãos-francesas triangulares apoiando a sacada na parede (-hz)
            for (double bx : {-hx * 0.88, hx * 0.88}) {
                addRail(localToWorld(obj, bx, yPlat, hz * 0.85),
                        localToWorld(obj, bx, yPlat - 0.62, -hz), false);
            }

            // Guarda-corpo frontal + travessa intermediária + balaústres verticais
            const Vec3 fl0 = localToWorld(obj, -hx, yTopPlat,  hz);
            const Vec3 fr0 = localToWorld(obj,  hx, yTopPlat,  hz);
            const Vec3 fl1 = localToWorld(obj, -hx, yRail,     hz);
            const Vec3 fr1 = localToWorld(obj,  hx, yRail,     hz);
            const Vec3 bl0 = localToWorld(obj, -hx, yTopPlat, -hz);
            const Vec3 br0 = localToWorld(obj,  hx, yTopPlat, -hz);
            const Vec3 bl1 = localToWorld(obj, -hx, yRail,    -hz);
            const Vec3 br1 = localToWorld(obj,  hx, yRail,    -hz);
            addRail(fl0, fl1, false);
            addRail(fr0, fr1, false);
            addRail(fl1, fr1, false);
            addRail(localToWorld(obj, -hx, yRail - 0.14, hz), localToWorld(obj, hx, yRail - 0.14, hz), true);
            addRail(fl1, bl1, false);
            addRail(fr1, br1, false);
            addRail(bl0, bl1, true);
            addRail(br0, br1, true);

            const int nPickets = qBound(4, qRound(obj.w / 0.34), 10);
            for (int p = 1; p < nPickets; ++p) {
                const double px = -hx + (obj.w * p) / nPickets;
                addRail(localToWorld(obj, px, yTopPlat, hz), localToWorld(obj, px, yRail - 0.14, hz), true);
            }
            // Balaústres laterais
            for (double sz : {-hz * 0.33, hz * 0.33}) {
                addRail(localToWorld(obj, -hx, yTopPlat, sz), localToWorld(obj, -hx, yRail, sz), true);
                addRail(localToWorld(obj,  hx, yTopPlat, sz), localToWorld(obj,  hx, yRail, sz), true);
            }

            // Escada diagonal em ziguezague com degraus e corrimão
            if (lv + 1 < levels) {
                const double xBot = (lv % 2 == 0) ? -hx * 0.68 :  hx * 0.68;
                const double xTop = (lv % 2 == 0) ?  hx * 0.68 : -hx * 0.68;
                const double yNext = (lv + 1) * stepH + 0.15;
                const Vec3 sA = localToWorld(obj, xBot, yTopPlat, hz * 0.50);
                const Vec3 sB = localToWorld(obj, xTop, yNext,    hz * 0.50);
                const Vec3 sC = localToWorld(obj, xBot, yTopPlat,-hz * 0.12);
                const Vec3 sD = localToWorld(obj, xTop, yNext,   -hz * 0.12);
                addRail(sA, sB, false);
                addRail(sC, sD, false);
                // Corrimão elevado da escada
                const Vec3 hA = localToWorld(obj, xBot, yTopPlat + 0.78, hz * 0.50);
                const Vec3 hB = localToWorld(obj, xTop, yNext + 0.78,    hz * 0.50);
                addRail(hA, hB, true);
                addRail(sA, hA, true);
                for (int r = 1; r <= 7; ++r) {
                    const double t = double(r) / 8.0;
                    addRail(sA + (sB - sA) * t, sC + (sD - sC) * t, true);
                }
            }

            // Escada retrátil vertical na sacada inferior (detalhe super icônico de NY!)
            if (lv == 0) {
                const double lx0 = hx * 0.52, lx1 = hx * 0.80;
                const double lz = hz + 0.06;
                const double lyBot = -1.15;
                const double lyTop = yRail + 0.55;
                addRail(localToWorld(obj, lx0, lyBot, lz), localToWorld(obj, lx0, lyTop, lz), false);
                addRail(localToWorld(obj, lx1, lyBot, lz), localToWorld(obj, lx1, lyTop, lz), false);
                for (int r = 0; r <= 7; ++r) {
                    const double ry = lyBot + (lyTop - lyBot) * (double(r) / 7.0);
                    addRail(localToWorld(obj, lx0, ry, lz), localToWorld(obj, lx1, ry, lz), true);
                }
            }
        }
        return;
    }

    if (obj.kind == KindWaterTower) {
        // Caixa d'água clássica de telhado de Nova York:
        // 4 pés metálicos com treliça em X + tubulação central + plataforma + tanque de madeira 12 lados com 3 aros + cone + ponteira + escada
        const double legH = obj.h * 0.42;
        const double tankH = obj.h * 0.37;
        const double coneH = obj.h * 0.21;
        const double legOffX = obj.w * 0.31;
        const double legOffZ = obj.d * 0.31;
        const double legW = qMax(0.11, qMin(obj.w, obj.d) * 0.08);
        const int fL0 = appendBoxGeometry(obj, idx, -legOffX, 0.0, -legOffZ, legW, legH, legW, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx,  legOffX, 0.0, -legOffZ, legW, legH, legW, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx, -legOffX, 0.0,  legOffZ, legW, legH, legW, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx,  legOffX, 0.0,  legOffZ, legW, legH, legW, faces, edges, ToneSteelDark);
        // Tubulação central de descida d'água
        appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, legW * 1.4, legH, legW * 1.4, faces, edges, ToneSteelDark);
        // Plataforma de apoio sob o tanque
        const int fDeck = appendBoxGeometry(obj, idx, 0.0, legH - 0.14, 0.0, obj.w * 0.98, 0.14, obj.d * 0.98, faces, edges, ToneSteelDark);

        // Treliças metálicas em X nos 4 lados da torre (dão visual autêntico de rooftop de NY!)
        auto addXBrace = [&](double x0, double z0, double x1, double z1, int attachFace) {
            const double ym = legH * 0.50;
            const double yt = legH - 0.14;
            addDet(attachFace, localToWorld(obj, x0, 0.05, z0), localToWorld(obj, x1, ym,   z1), false);
            addDet(attachFace, localToWorld(obj, x1, 0.05, z1), localToWorld(obj, x0, ym,   z0), false);
            addDet(attachFace, localToWorld(obj, x0, ym,   z0), localToWorld(obj, x1, ym,   z1), true);
            addDet(attachFace, localToWorld(obj, x0, ym,   z0), localToWorld(obj, x1, yt,   z1), false);
            addDet(attachFace, localToWorld(obj, x1, ym,   z1), localToWorld(obj, x0, yt,   z0), false);
        };
        addXBrace(-legOffX,  legOffZ,  legOffX,  legOffZ, fDeck + 0);
        addXBrace(-legOffX, -legOffZ,  legOffX, -legOffZ, fDeck + 1);
        addXBrace(-legOffX, -legOffZ, -legOffX,  legOffZ, fDeck + 2);
        addXBrace( legOffX, -legOffZ,  legOffX,  legOffZ, fDeck + 3);
        Q_UNUSED(fL0);

        constexpr int N = 12;
        const double rx = obj.w * 0.45;
        const double rz = obj.d * 0.45;
        const double crx = obj.w * 0.50;
        const double crz = obj.d * 0.50;
        QVector<Vec3> bot(N), top(N), eave(N);
        for (int i = 0; i < N; ++i) {
            const double a = (2.0 * M_PI * i) / N;
            bot[i]  = localToWorld(obj, std::cos(a) * rx,  legH,         std::sin(a) * rz);
            top[i]  = localToWorld(obj, std::cos(a) * rx,  legH + tankH, std::sin(a) * rz);
            eave[i] = localToWorld(obj, std::cos(a) * crx, legH + tankH, std::sin(a) * crz);
        }
        const Vec3 apex = localToWorld(obj, 0.0, legH + tankH + coneH, 0.0);
        const Vec3 finial = localToWorld(obj, 0.0, legH + tankH + coneH + 0.45, 0.0);
        edges.push_back({apex, finial, idx, false});

        for (int i = 0; i < N; ++i) {
            const int j = (i + 1) % N;
            Face3D side;
            side.objIndex = idx;
            side.tone = ToneWoodCedar;
            side.verts = {bot[i], bot[j], top[j], top[i]};
            side.normal = norm3(cross3(bot[j] - bot[i], top[i] - bot[i]));
            // 3 cintas / aros de aço horizontais + junta de tábua vertical
            for (double f : {0.20, 0.50, 0.80}) {
                const Vec3 h0 = bot[i] + (top[i] - bot[i]) * f;
                const Vec3 h1 = bot[j] + (top[j] - bot[j]) * f;
                side.details.push_back({h0, h1, false, false});
                edges.push_back({h0, h1, idx, false});
            }
            const Vec3 midB = (bot[i] + bot[j]) * 0.5;
            const Vec3 midT = (top[i] + top[j]) * 0.5;
            side.details.push_back({midB, midT, true, false});
            if (i == 3) {
                // Escada marinheiro lateral de manutenção
                const Vec3 l0 = bot[i] + (bot[j] - bot[i]) * 0.22;
                const Vec3 l1 = bot[i] + (bot[j] - bot[i]) * 0.78;
                const Vec3 u0 = top[i] + (top[j] - top[i]) * 0.22;
                const Vec3 u1 = top[i] + (top[j] - top[i]) * 0.78;
                side.details.push_back({l0, u0, false, false});
                side.details.push_back({l1, u1, false, false});
                for (int r = 1; r <= 5; ++r) {
                    const double t = double(r) / 6.0;
                    side.details.push_back({l0 + (u0 - l0) * t, l1 + (u1 - l1) * t, true, false});
                }
            }
            faces.push_back(side);
            edges.push_back({bot[i], bot[j], idx, false});
            edges.push_back({top[i], top[j], idx, false});
            edges.push_back({bot[i], top[i], idx, true});

            // Telhado cônico com leve beiral
            Face3D cone;
            cone.objIndex = idx;
            cone.tone = ToneSteelDark;
            cone.verts = {eave[i], eave[j], apex};
            cone.normal = norm3(cross3(eave[j] - eave[i], apex - eave[i]));
            if (i == 0) cone.details.push_back({apex, finial, false, false});
            faces.push_back(cone);
            edges.push_back({eave[i], eave[j], idx, false});
            edges.push_back({eave[i], apex, idx, i % 2 == 1});
        }
        return;
    }

    if (obj.kind == KindTaxi) {
        // Táxi Amarelo de Nova York esculpido:
        // 4 rodas escuras + para-choques + carroceria + cabine trapezoidal (para-brisa e vigia inclinados!)
        // + faróis, grade frontal, lanternas, divisão de portas/janelas e luminoso TAXI no teto!
        const double w = obj.w;
        const double h = obj.h;
        const double d = obj.d;
        const double yClear = h * 0.16;
        const double yBelt  = h * 0.54;
        const double yRoof  = h * 0.89;

        // 4 rodas
        const double wx = w * 0.43;
        const double wz = d * 0.30;
        const double ww = w * 0.15;
        const double wd = d * 0.17;
        const double wh = h * 0.34;
        appendBoxGeometry(obj, idx, -wx, 0.0, -wz, ww, wh, wd, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx,  wx, 0.0, -wz, ww, wh, wd, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx, -wx, 0.0,  wz, ww, wh, wd, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx,  wx, 0.0,  wz, ww, wh, wd, faces, edges, ToneSteelDark);

        // Para-choques dianteiro (+Z) e traseiro (-Z)
        appendBoxGeometry(obj, idx, 0.0, yClear * 0.85,  d * 0.49, w * 0.96, h * 0.13, d * 0.06, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx, 0.0, yClear * 0.85, -d * 0.49, w * 0.96, h * 0.13, d * 0.06, faces, edges, ToneSteelDark);

        // Carroceria inferior principal
        const int fBody = appendBoxGeometry(obj, idx, 0.0, yClear, 0.0, w, yBelt - yClear, d, faces, edges, ToneTaxiYellow);

        // Faróis, grade frontal (+0) e lanternas traseiras (+1) + linha das portas (+2, +3)
        const double fz = d * 0.5 + 0.008;
        auto addRectDet = [&](int fi, const Vec3 &p0, const Vec3 &p1, const Vec3 &p2, const Vec3 &p3, bool sub, bool br = false) {
            addDet(fi, p0, p1, sub, br); addDet(fi, p1, p2, sub, br);
            addDet(fi, p2, p3, sub, br); addDet(fi, p3, p0, sub, br);
        };
        // Grade + 2 faróis dianteiros
        const double hlY0 = yClear + (yBelt - yClear) * 0.44;
        const double hlY1 = yClear + (yBelt - yClear) * 0.78;
        addRectDet(fBody + 0,
                   localToWorld(obj, -w * 0.22, hlY0 - 0.03, fz), localToWorld(obj,  w * 0.22, hlY0 - 0.03, fz),
                   localToWorld(obj,  w * 0.22, hlY1,        fz), localToWorld(obj, -w * 0.22, hlY1,        fz), false);
        for (double sx : {-1.0, 1.0}) {
            const double xA = sx * w * 0.27, xB = sx * w * 0.44;
            addRectDet(fBody + 0,
                       localToWorld(obj, xA, hlY0, fz), localToWorld(obj, xB, hlY0, fz),
                       localToWorld(obj, xB, hlY1, fz), localToWorld(obj, xA, hlY1, fz), false, true);
            addRectDet(fBody + 1,
                       localToWorld(obj, xA, hlY0, -fz), localToWorld(obj, xB, hlY0, -fz),
                       localToWorld(obj, xB, hlY1, -fz), localToWorld(obj, xA, hlY1, -fz), false);
        }
        // Vincos das portas nas laterais (+2 esq, +3 dir)
        for (int s = 0; s < 2; ++s) {
            const double lx = (s == 0 ? -1.0 : 1.0) * (w * 0.5 + 0.008);
            const int fi = fBody + 2 + s;
            addDet(fi, localToWorld(obj, lx, yClear + 0.04,  d * 0.18), localToWorld(obj, lx, yBelt,  d * 0.18), true);
            addDet(fi, localToWorld(obj, lx, yClear + 0.04, -d * 0.04), localToWorld(obj, lx, yBelt, -d * 0.04), true);
            addDet(fi, localToWorld(obj, lx, yClear + 0.04, -d * 0.24), localToWorld(obj, lx, yBelt, -d * 0.24), true);
            // Faixa quadriculada sutil de táxi NY na cintura da porta
            addDet(fi, localToWorld(obj, lx, yBelt - 0.08, -d * 0.28), localToWorld(obj, lx, yBelt - 0.08, d * 0.22), true);
        }

        // Cabine trapezoidal realista (para-brisa inclinado + teto + vigia traseira inclinada!)
        const double bX = w * 0.45, tX = w * 0.39;
        const Vec3 cb0 = localToWorld(obj, -bX, yBelt, -d * 0.30);
        const Vec3 cb1 = localToWorld(obj,  bX, yBelt, -d * 0.30);
        const Vec3 cb4 = localToWorld(obj, -bX, yBelt,  d * 0.22);
        const Vec3 cb5 = localToWorld(obj,  bX, yBelt,  d * 0.22);
        const Vec3 ct3 = localToWorld(obj, -tX, yRoof, -d * 0.19);
        const Vec3 ct2 = localToWorld(obj,  tX, yRoof, -d * 0.19);
        const Vec3 ct7 = localToWorld(obj, -tX, yRoof,  d * 0.07);
        const Vec3 ct6 = localToWorld(obj,  tX, yRoof,  d * 0.07);

        auto pushCabFace = [&](const QVector<Vec3> &v, FaceTone tn) -> int {
            Face3D fc;
            fc.objIndex = idx;
            fc.tone = tn;
            fc.verts = v;
            fc.normal = norm3(cross3(v[1] - v[0], v[2] - v[0]));
            const int out = faces.size();
            faces.push_back(fc);
            return out;
        };
        pushCabFace({cb4, cb5, ct6, ct7}, ToneTaxiGlass);  // para-brisa dianteiro
        pushCabFace({cb1, cb0, ct3, ct2}, ToneTaxiGlass);  // vigia traseira
        const int fCabL = pushCabFace({cb0, cb4, ct7, ct3}, ToneTaxiGlass); // janelas esquerda
        const int fCabR = pushCabFace({cb5, cb1, ct2, ct6}, ToneTaxiGlass); // janelas direita
        pushCabFace({ct7, ct6, ct2, ct3}, ToneTaxiYellow); // teto
        // Coluna B central separando janela dianteira e traseira
        addDet(fCabL, (cb0 + cb4) * 0.5, (ct3 + ct7) * 0.5, false);
        addDet(fCabR, (cb1 + cb5) * 0.5, (ct2 + ct6) * 0.5, false);

        const Vec3 cabEdges[12][2] = {
            {cb0,cb1},{cb1,cb5},{cb5,cb4},{cb4,cb0},
            {ct3,ct2},{ct2,ct6},{ct6,ct7},{ct7,ct3},
            {cb0,ct3},{cb1,ct2},{cb4,ct7},{cb5,ct6}
        };
        for (int i = 0; i < 12; ++i) edges.push_back({cabEdges[i][0], cabEdges[i][1], idx, false});

        // Luminoso "TAXI" clássico no teto
        appendBoxGeometry(obj, idx, 0.0, yRoof, -d * 0.04, w * 0.34, h * 0.10, d * 0.11, faces, edges, ToneBillboard);
        return;
    }

    if (obj.kind == KindBillboard) {
        // Outdoor de Nova York: 2 colunas treliçadas com X-bracing + passarela metálica com guarda-corpo
        // + painel luminoso com moldura dupla e guia gráfica + 3 refletores superiores em balanço!
        const double legH = obj.h * 0.38;
        const double boardH = obj.h * 0.62;
        const double pOff = obj.w * 0.34;
        const double pW = qMax(0.14, obj.w * 0.05);
        const double bD = qMax(0.22, obj.d);
        appendBoxGeometry(obj, idx, -pOff, 0.0, 0.0, pW, legH, bD, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx,  pOff, 0.0, 0.0, pW, legH, bD, faces, edges, ToneSteelDark);
        const int bf = appendBoxGeometry(obj, idx, 0.0, legH, 0.0, obj.w, boardH, bD, faces, edges, ToneBillboard);

        // Treliça em X sob o painel
        addDet(bf, localToWorld(obj, -pOff, 0.08, 0.0), localToWorld(obj,  pOff, legH, 0.0), false);
        addDet(bf, localToWorld(obj,  pOff, 0.08, 0.0), localToWorld(obj, -pOff, legH, 0.0), false);
        addDet(bf, localToWorld(obj, -pOff, legH * 0.52, 0.0), localToWorld(obj, pOff, legH * 0.52, 0.0), true);

        // Passarela frontal de manutenção + guarda-corpo
        const double cwZ = bD * 0.5 + 0.24;
        appendBoxGeometry(obj, idx, 0.0, legH - 0.08, cwZ, obj.w * 0.94, 0.07, 0.42, faces, edges, ToneSteelDark);
        const double rZ = cwZ + 0.19;
        const double rY0 = legH - 0.01;
        const double rY1 = legH + 0.42;
        addDet(bf, localToWorld(obj, -obj.w * 0.46, rY1, rZ), localToWorld(obj, obj.w * 0.46, rY1, rZ), true);
        for (double rx : {-0.46, -0.15, 0.15, 0.46}) {
            addDet(bf, localToWorld(obj, obj.w * rx, rY0, rZ), localToWorld(obj, obj.w * rx, rY1, rZ), true);
        }

        // Moldura interna + caixa de manchete para guiar letreiros de quadrinho
        const double mx = obj.w * 0.45;
        const double my0 = legH + boardH * 0.10;
        const double my1 = legH + boardH * 0.90;
        const double mz = bD * 0.5 + 0.016;
        const Vec3 m0 = localToWorld(obj, -mx, my0, mz);
        const Vec3 m1 = localToWorld(obj,  mx, my0, mz);
        const Vec3 m2 = localToWorld(obj,  mx, my1, mz);
        const Vec3 m3 = localToWorld(obj, -mx, my1, mz);
        addDet(bf, m0, m1, false); addDet(bf, m1, m2, false);
        addDet(bf, m2, m3, false); addDet(bf, m3, m0, false);
        const double hyLine = legH + boardH * 0.66;
        addDet(bf, localToWorld(obj, -mx * 0.88, hyLine, mz), localToWorld(obj, mx * 0.88, hyLine, mz), true);

        // 3 hastes de refletores superiores projetados para frente
        const double topY = legH + boardH;
        for (double lx : {-0.30, 0.0, 0.30}) {
            const double px = obj.w * lx;
            const Vec3 a0 = localToWorld(obj, px, topY, 0.0);
            const Vec3 a1 = localToWorld(obj, px, topY + 0.30, 0.0);
            const Vec3 a2 = localToWorld(obj, px, topY + 0.24, bD * 0.5 + 0.55);
            addDet(bf, a0, a1, false);
            addDet(bf, a1, a2, false);
            appendBoxGeometry(obj, idx, px, topY + 0.14, bD * 0.5 + 0.55, 0.28, 0.14, 0.22, faces, edges, ToneSteelDark);
        }
        return;
    }

    if (obj.kind == KindStreetLamp) {
        // Poste urbano de Nova York: pedestal oitavado + coluna + braço em balanço (+X) + luminária
        // Quando obj.w >= 1.8 m, vira Semáforo de Esquina de NY com placas de rua cruzadas e caixa de 3 luzes!
        const double poleW = qBound(0.14, qMin(obj.w, obj.d) * 0.18, 0.26);
        const double baseH = qMin(0.85, obj.h * 0.16);
        appendBoxGeometry(obj, idx, 0.0, 0.0,   0.0, poleW * 1.85, baseH, poleW * 1.85, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx, 0.0, baseH, 0.0, poleW, obj.h - baseH, poleW, faces, edges, ToneSteelDark);

        const double armSpan = qMax(0.95, obj.w);
        const double armY = obj.h - 0.18;
        appendBoxGeometry(obj, idx, armSpan * 0.5, armY, 0.0, armSpan, 0.10, 0.10, faces, edges, ToneSteelDark);
        // Tirante diagonal sob o braço
        edges.push_back({localToWorld(obj, 0.0, armY - 0.65, 0.0),
                         localToWorld(obj, armSpan * 0.45, armY, 0.0), idx, true});
        // Luminária na ponta
        appendBoxGeometry(obj, idx, armSpan - 0.16, armY - 0.12, 0.0, 0.42, 0.14, 0.24, faces, edges, ToneBillboard);

        if (obj.w >= 1.8) {
            // Placas de nome de rua de NY no poste ("W 42 ST" / "BROADWAY")
            const double signY = obj.h * 0.64;
            appendBoxGeometry(obj, idx, 0.36, signY,        0.0,  0.76, 0.18, 0.05, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx, 0.0,  signY + 0.22, 0.36, 0.05, 0.18, 0.76, faces, edges, ToneSteelDark);
            // Caixa de semáforo pendurada no braço com 3 lentes marcadas
            const double tlX = armSpan * 0.74;
            const double tlH = 0.88;
            const int fTl = appendBoxGeometry(obj, idx, tlX, armY - tlH - 0.08, 0.0, 0.30, tlH, 0.28, faces, edges, ToneTaxiYellow);
            for (int l = 0; l < 3; ++l) {
                const double ly = armY - tlH + 0.12 + l * 0.26;
                for (int s : {0, 1}) {
                    const double zz = (s == 0 ? 1.0 : -1.0) * 0.146;
                    addDet(fTl + s, localToWorld(obj, tlX - 0.08, ly,        zz), localToWorld(obj, tlX + 0.08, ly,        zz), false);
                    addDet(fTl + s, localToWorld(obj, tlX + 0.08, ly,        zz), localToWorld(obj, tlX + 0.08, ly + 0.14, zz), false);
                    addDet(fTl + s, localToWorld(obj, tlX + 0.08, ly + 0.14, zz), localToWorld(obj, tlX - 0.08, ly + 0.14, zz), false);
                    addDet(fTl + s, localToWorld(obj, tlX - 0.08, ly + 0.14, zz), localToWorld(obj, tlX - 0.08, ly,        zz), false);
                }
            }
        }
        return;
    }

    if (obj.kind == KindCrosswalk) {
        // Trecho de via / faixa de pedestres de NY:
        // Se obj.d <= 5.5 m -> Faixa de pedestres completa (barras zebra + linha de retenção)!
        // Se obj.d >  5.5 m -> Avenida completa em asfalto com faixas tracejadas, eixo duplo central e bueiro de NY!
        const double slabH = qMax(0.03, qMin(obj.h, 0.08));
        const int fRoad = appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, obj.w, slabH, obj.d, faces, edges, ToneAsphalt);
        const int topFi = fRoad + 4; // face superior (+Y)
        const double ty = slabH + 0.005;
        const double hx = obj.w * 0.5;
        const double hz = obj.d * 0.5;

        if (obj.d <= 5.5) {
            // Faixa de pedestres estilo Continental NYC (barras largas paralelas ao fluxo)
            const int nBars = qBound(4, qRound(obj.w / 1.05), 14);
            const double pitch = (obj.w * 0.88) / nBars;
            const double barHW = pitch * 0.27;
            const double z0 = -hz * 0.72;
            const double z1 =  hz * 0.72;
            for (int b = 0; b < nBars; ++b) {
                const double cx = -obj.w * 0.44 + (b + 0.5) * pitch;
                const Vec3 p0 = localToWorld(obj, cx - barHW, ty, z0);
                const Vec3 p1 = localToWorld(obj, cx + barHW, ty, z0);
                const Vec3 p2 = localToWorld(obj, cx + barHW, ty, z1);
                const Vec3 p3 = localToWorld(obj, cx - barHW, ty, z1);
                addDet(topFi, p0, p1, false, true);
                addDet(topFi, p1, p2, false, true);
                addDet(topFi, p2, p3, false, true);
                addDet(topFi, p3, p0, false, true);
            }
            // Linha transversal de retenção dos carros
            addDet(topFi, localToWorld(obj, -hx * 0.92, ty, hz * 0.92),
                          localToWorld(obj,  hx * 0.92, ty, hz * 0.92), false, true);
        } else {
            // Pista longa de asfalto: faixa dupla central contínua + faixas tracejadas laterais + tampa de bueiro
            for (double cx : {-0.10, 0.10}) {
                addDet(topFi, localToWorld(obj, cx, ty, -hz * 0.95),
                              localToWorld(obj, cx, ty,  hz * 0.95), true, true);
            }
            if (obj.w >= 7.5) {
                const int dashes = qBound(3, qRound(obj.d / 3.4), 16);
                const double seg = obj.d / dashes;
                for (double lx : {-obj.w * 0.25, obj.w * 0.25}) {
                    for (int s = 0; s < dashes; ++s) {
                        const double za = -hz + s * seg + seg * 0.18;
                        const double zb = -hz + s * seg + seg * 0.68;
                        addDet(topFi, localToWorld(obj, lx, ty, za), localToWorld(obj, lx, ty, zb), true, true);
                    }
                }
            }
            // Tampa de bueiro octogonal clássica de Manhattan no meio da pista
            constexpr int M = 8;
            const double mr = 0.46;
            for (int i = 0; i < M; ++i) {
                const double a0 = (2.0 * M_PI * i) / M;
                const double a1 = (2.0 * M_PI * ((i + 1) % M)) / M;
                addDet(topFi,
                       localToWorld(obj, 0.75 + std::cos(a0) * mr, ty, 1.2 + std::sin(a0) * mr),
                       localToWorld(obj, 0.75 + std::cos(a1) * mr, ty, 1.2 + std::sin(a1) * mr),
                       true, false);
            }
        }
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

    const QColor skyHaze(0xe5, 0xed, 0xf7);
    if (!opt.draftStamp) {
        g.fillRect(bounds, QColor(0x16, 0x17, 0x1b));
        // Fundo atmosférico suave de papel/céu urbano
        QLinearGradient bgGrad(stage.topLeft(), stage.bottomLeft());
        bgGrad.setColorAt(0.0, QColor(0xd7, 0xe4, 0xf5));
        bgGrad.setColorAt(0.52, QColor(0xf4, 0xf1, 0xe8));
        bgGrad.setColorAt(1.0, QColor(0xe7, 0xe2, 0xd7));
        g.fillRect(stage, bgGrad);
    }

    g.save();
    g.setClipRect(stage);

    const ProjectedFrame pf = makeFrame(cam, stage);
    const double strokeScale = opt.draftStamp ? qMax(1.0, qMin(stage.width(), stage.height()) / 900.0) : 1.0;

    const QColor blueMain = opt.draftStamp ? QColor(0x22, 0x70, 0xd6, 240) : QColor(0x21, 0x2a, 0x36, 238);
    const QColor blueSub  = opt.draftStamp ? QColor(0x4e, 0x95, 0xe8, 155) : QColor(0x4b, 0x5b, 0x70, 138);
    const QColor gridCol  = opt.draftStamp ? QColor(0x5c, 0xa0, 0xf0, 98)  : QColor(0x7c, 0x9c, 0xc8, 105);
    const QColor gridAxis = opt.draftStamp ? QColor(0x2e, 0x7c, 0xde, 170) : QColor(0x3b, 0x7d, 0xd8, 165);
    const QColor horizCol = opt.draftStamp ? QColor(0x19, 0x67, 0xd2, 210) : QColor(0xd9, 0x48, 0x5f, 215);
    const QColor selCol   = NanquimTheme::palette().accent;

    // 1. Céu com gradiente atmosférico realista acima da linha do horizonte (na prévia interativa)
    double hy = 0.0;
    const bool hasHoriz = pf.horizonY(hy);
    if (!opt.draftStamp && hasHoriz && pf.fisheye <= 0.02 && std::abs(cam.rollDeg) <= 0.5) {
        const double clampedHy = qBound(stage.top(), hy, stage.bottom());
        if (clampedHy > stage.top() + 1.0) {
            QLinearGradient skyG(stage.left(), stage.top(), stage.left(), clampedHy);
            skyG.setColorAt(0.0, QColor(0xc6, 0xd9, 0xf2));
            skyG.setColorAt(0.72, QColor(0xe3, 0xec, 0xf8));
            skyG.setColorAt(1.0, QColor(0xf6, 0xf2, 0xe9));
            g.fillRect(QRectF(stage.left(), stage.top(), stage.width(), clampedHy - stage.top()), skyG);
        }
        if (clampedHy < stage.bottom() - 1.0) {
            QLinearGradient gndG(stage.left(), clampedHy, stage.left(), stage.bottom());
            gndG.setColorAt(0.0, QColor(0xee, 0xea, 0xe0));
            gndG.setColorAt(1.0, QColor(0xe1, 0xdc, 0xd0));
            g.fillRect(QRectF(stage.left(), clampedHy, stage.width(), stage.bottom() - clampedHy), gndG);
        }
    }

    // 2. Grade métrica de piso (expande até ±20m em cenários urbanos amplos e curva em Olho de Peixe!)
    if (opt.showGrid) {
        const int R = (cam.dist > 13.0) ? 20 : 12;
        const int step = (R > 12) ? 2 : 1;
        for (int i = -R; i <= R; i += step) {
            const bool major = (i == 0) || (i % 6 == 0) || (step == 1 && i % 5 == 0);
            g.setPen(QPen(i == 0 ? gridAxis : gridCol,
                          (major ? 1.45 : 0.85) * strokeScale,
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
            Vec3 horizFwd(pf.fwd.x, 0.0, pf.fwd.z);
            if (horizFwd.x * horizFwd.x + horizFwd.z * horizFwd.z > 1e-4) {
                horizFwd = norm3(horizFwd);
                const Vec3 horizRight = norm3(cross3(horizFwd, Vec3(0.0, 1.0, 0.0)));
                QPainterPath hPath;
                bool started = false;
                constexpr int N = 48;
                for (int i = 0; i <= N; ++i) {
                    const double ang = -1.48 + (2.96 * i) / N;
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
            if (pf.fisheye > 0.10) {
                QColor f5Col(horizCol);
                f5Col.setAlpha(opt.draftStamp ? 95 : 80);
                g.setPen(QPen(f5Col, 1.1 * strokeScale, Qt::DotLine));
                const double rCircle = (M_PI * 0.5 * 1.12 * pf.fisheye + 1.8 * (1.0 - pf.fisheye)) * pf.pxPerUnit * 0.58;
                g.setBrush(Qt::NoBrush);
                g.drawEllipse(stage.center(), rCircle, rCircle);
                if (opt.guidesOnly) {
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

    // 4. Sólidos 3D ordenados de trás para frente + hierarquia de traço por profundidade + materiais arquitetônicos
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

        const Vec3 sunDir = norm3(Vec3(0.46, 0.78, 0.42));
        for (int fi = 0; fi < allFaces.size(); ++fi) {
            const Face3D &fc = allFaces[fi];
            const Vec3 toCamVec = pf.camPos - fc.verts[0];
            if (dot3(fc.normal, toCamVec) <= 0.0) continue;
            QPolygonF sp;
            double avgZ = 0.0;
            if (!pf.clipPolygon(fc.verts, sp, avgZ)) continue;
            const double nl = qBound(0.0, dot3(fc.normal, sunDir) * 0.54 + 0.46, 1.0);
            drawFaces.push_back({sp, avgZ, nl, fc.objIndex, fi});
        }

        std::sort(drawFaces.begin(), drawFaces.end(), [](const DrawFace &a, const DrawFace &b) {
            return a.depth > b.depth; // mais longe primeiro (algoritmo do pintor)
        });

        auto materialColor = [](FaceTone tn, double sh) -> QColor {
            auto c = [](double v) { return qBound(0, qRound(v), 255); };
            switch (tn) {
            case ToneBrickWarm:  return QColor(c(176 + sh * 48), c(154 + sh * 44), c(139 + sh * 38));
            case ToneLimestone:  return QColor(c(198 + sh * 46), c(193 + sh * 44), c(182 + sh * 40));
            case ToneSteelDark:  return QColor(c( 82 + sh * 46), c( 88 + sh * 48), c( 98 + sh * 50));
            case ToneWoodCedar:  return QColor(c(156 + sh * 52), c(126 + sh * 46), c( 96 + sh * 38));
            case ToneTaxiYellow: return QColor(c(224 + sh * 30), c(182 + sh * 42), c( 48 + sh * 40));
            case ToneTaxiGlass:  return QColor(c(112 + sh * 54), c(138 + sh * 58), c(166 + sh * 56));
            case ToneAsphalt:    return QColor(c( 96 + sh * 34), c(100 + sh * 34), c(108 + sh * 36));
            case ToneSidewalk:   return QColor(c(196 + sh * 38), c(194 + sh * 38), c(188 + sh * 36));
            case ToneBillboard:  return QColor(c(232 + sh * 22), c(236 + sh * 18), c(242 + sh * 13));
            case ToneHuman:      return QColor(c(184 + sh * 42), c(212 + sh * 34), c(242 + sh * 13));
            case ToneNeutral:
            default:             return QColor(c(198 + sh * 44), c(195 + sh * 44), c(188 + sh * 42));
            }
        };

        if (opt.occludeHidden) {
            for (const DrawFace &df : drawFaces) {
                const bool isSel = (!opt.draftStamp && df.objIndex == opt.selectedIndex);
                const Face3D &srcFace = allFaces[df.faceIndex];
                // Hierarquia de peso de linha por profundidade (1º plano encorpado -> skyline ao fundo delicado!)
                const double depthW = qBound(0.56, 1.16 - df.depth * 0.015, 1.10);
                const double fogT   = qBound(0.0, (df.depth - 11.0) / 40.0, 0.48);

                if (opt.draftStamp) {
                    // Apaga linhas de fundo atrás deste sólido mantendo a camada 100% transparente!
                    g.setCompositionMode(QPainter::CompositionMode_Source);
                    g.setPen(Qt::NoPen);
                    g.setBrush(QColor(0, 0, 0, 0));
                    g.drawPolygon(df.screenPoly);
                    g.setCompositionMode(QPainter::CompositionMode_SourceOver);
                } else {
                    QColor fill = materialColor(srcFace.tone, df.shade);
                    if (fogT > 0.01) {
                        fill = NanquimTheme::mixColor(fill, skyHaze, fogT);
                    }
                    if (isSel) {
                        fill = NanquimTheme::mixColor(fill, selCol, 0.28);
                    }
                    g.setPen(Qt::NoPen);
                    g.setBrush(fill);
                    g.drawPolygon(df.screenPoly);
                }

                // Contorno limpo da face visível com peso proporcional à distância
                QColor edgeC = isSel ? selCol : blueMain;
                if (!isSel && fogT > 0.05) {
                    edgeC.setAlpha(qRound(edgeC.alpha() * (1.0 - fogT * 0.42)));
                }
                const double penW = (isSel ? 2.35 : 1.72 * depthW) * strokeScale;
                g.setPen(QPen(edgeC, penW, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                g.setBrush(Qt::NoBrush);
                g.drawPolygon(df.screenPoly);

                // Detalhes arquitetônicos pertencentes a esta face (janelas, faixas zebra, escadas de incêndio)
                const QVector<DetailSeg> &dets = srcFace.details;
                for (const DetailSeg &ds : dets) {
                    // Em torres muito distantes (> 34m), suaviza detalhes secundários para não empastar o traço
                    if (ds.subtle && df.depth > 38.0) continue;
                    QColor dc;
                    if (isSel) {
                        dc = selCol;
                    } else if (!opt.draftStamp && ds.bright) {
                        dc = QColor(0xf4, 0xf2, 0xea, 225); // faixas de pedestres e faróis claros na prévia!
                    } else {
                        dc = ds.subtle ? blueSub : blueMain;
                        if (fogT > 0.05) dc.setAlpha(qRound(dc.alpha() * (1.0 - fogT * 0.48)));
                    }
                    const double dw = (ds.subtle ? 0.96 : 1.42) * depthW * strokeScale;
                    g.setPen(QPen(dc, dw, Qt::SolidLine, Qt::RoundCap));
                    pf.drawWorldSegment(g, ds.a, ds.b, 6);
                }
            }
        } else {
            // Modo Raio-X (construção transparente: mostra todas as arestas de construção)
            for (const Edge3D &ed : allEdges) {
                const bool isSel = (!opt.draftStamp && ed.objIndex == opt.selectedIndex);
                g.setPen(QPen(isSel ? selCol : (ed.subtle ? blueSub : blueMain),
                              (isSel ? 2.2 : (ed.subtle ? 0.92 : 1.45)) * strokeScale,
                              Qt::SolidLine, Qt::RoundCap));
                pf.drawWorldSegment(g, ed.a, ed.b, 6);
            }
        }
    }

    g.restore(); // clip stage

    if (!opt.draftStamp) {
        g.setPen(QPen(QColor(0x18, 0x19, 0x1d, 195), 2.0));
        g.setBrush(Qt::NoBrush);
        g.drawRect(stage);
    }

    g.restore();
}

// Gera as 10 cenas base de quadrinho (0..4 clássicas + 5..9 Nova York / cidade ricas em detalhes)
inline void loadPreset(int presetId, QVector<SceneObject> &objs, Camera &cam)
{
    objs.clear();
    cam.rollDeg = 0.0;
    cam.fisheye = 0.0;

    if (presetId == 5) {
        // 5: Avenida de Nova York (Midtown Canyon: asfalto, faixa zebra, semáforo NY, postes, táxis, escadas de incêndio e skyline)
        cam.yawDeg = 14.0; cam.pitchDeg = -11.0; cam.dist = 14.2; cam.focalMm = 22.0;
        cam.target = {0.0, 3.1, -1.8};
        // Leito da avenida + faixa de pedestres em primeiro plano + calçadas de placas
        objs.push_back({KindCrosswalk,  QStringLiteral("Pista Avenida"),   0.0, 0.0,  -5.5, 9.2,  0.04, 24.0,  0.0});
        objs.push_back({KindCrosswalk,  QStringLiteral("Faixa pedestre"),  0.0, 0.02,  5.6, 9.0,  0.05,  3.2,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Calçada esq."),   -6.4, 0.0,  -4.0, 3.6,  0.18, 30.0,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Calçada dir."),    6.4, 0.0,  -4.0, 3.6,  0.18, 30.0,  0.0});
        // Quarteirão Esquerdo (Brownstone + Art Déco + Torre ao fundo + Escada de incêndio + Caixa d'água)
        objs.push_back({KindBuilding,   QStringLiteral("Brownstone E1"),  -10.2,0.18,  4.4, 5.6, 15.2,  7.2,  0.0});
        objs.push_back({KindFireEscape, QStringLiteral("Esc. incêndio E"), -7.0,1.5,   4.2, 2.4, 11.4,  0.9, 90.0});
        objs.push_back({KindBuilding,   QStringLiteral("Edifício ArtDéco"),-10.4,0.18,-4.6, 6.0, 23.5,  8.0,  0.0});
        objs.push_back({KindWaterTower, QStringLiteral("Cx. d'água E"),   -10.0,15.5,  4.0, 2.4,  5.0,  2.4,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Arranha-céu FE"), -10.2,0.18,-14.6, 6.2, 31.0,  8.4,  0.0});
        // Quarteirão Direito (Lojas + Outdoor luminoso + Arranha-céus escalonados)
        objs.push_back({KindBuilding,   QStringLiteral("Edifício D1"),     10.2,0.18,  4.0, 5.6, 17.0,  7.4,  0.0});
        objs.push_back({KindBillboard,  QStringLiteral("Outdoor Midtown"),  6.8,4.0,   3.0, 4.0,  3.0,  0.24,-90.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre Midtown D"), 10.4,0.18, -5.2, 6.0, 26.5,  8.2,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Arranha-céu FD"),  10.0,0.18,-15.0, 6.2, 29.0,  8.0,  0.0});
        // Semáforo NY, postes em balanço, banca de jornal, 3 táxis e 2 pedestres 1,70 m
        objs.push_back({KindStreetLamp, QStringLiteral("Semáforo NY"),     -4.9,0.18,  3.8, 2.8,  5.6,  0.24,  0.0});
        objs.push_back({KindStreetLamp, QStringLiteral("Poste dir. 1"),     4.9,0.18, -1.6, 1.2,  5.2,  0.22,180.0});
        objs.push_back({KindStreetLamp, QStringLiteral("Poste esq. 2"),    -4.9,0.18, -8.2, 1.2,  5.2,  0.22,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Banca jornal"),    -5.5,0.18,  6.8, 1.5,  2.2,  2.4,  0.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi 1º plano"),   -1.9,0.04,  1.6, 1.85, 1.52, 4.4,  2.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi pista D"),     2.0,0.04, -3.4, 1.85, 1.52, 4.4,180.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi fundo"),      -1.8,0.04, -9.2, 1.85, 1.52, 4.4,  0.0});
        objs.push_back({KindHuman,      QStringLiteral("Pedestre faixa"),  -1.2,0.05,  5.5, 0.45, 1.70, 0.28, 82.0});
        objs.push_back({KindHuman,      QStringLiteral("Escala calçada"),   5.3,0.18,  4.8, 0.45, 1.70, 0.28,-20.0});
        return;
    }
    if (presetId == 6) {
        // 6: Beco de Nova York (Hell's Kitchen: escadas de incêndio cruzadas, passarela/tubulação aérea, caixa d'água no topo, caçambas e poste)
        cam.yawDeg = 5.0; cam.pitchDeg = -9.0; cam.dist = 10.2; cam.focalMm = 20.0; cam.fisheye = 0.16;
        cam.target = {0.0, 2.35, -3.0};
        objs.push_back({KindCrosswalk,  QStringLiteral("Asfalto beco"),     0.0, 0.0,  -3.0, 4.8,  0.04, 18.0,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Guia esq."),       -2.5, 0.0,  -3.0, 0.5,  0.14, 18.0,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Guia dir."),        2.5, 0.0,  -3.0, 0.5,  0.14, 18.0,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Cortiço esq."),    -5.4, 0.0,  -2.2, 5.4, 17.0, 15.0,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Prédio dir."),      5.4, 0.0,  -2.2, 5.4, 18.8, 15.0,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre avenida"),    0.0, 0.0, -14.2,12.0, 25.0,  6.0,  0.0});
        objs.push_back({KindFireEscape, QStringLiteral("Esc. inc. esq. 1"),-2.22,2.2,   0.4, 3.0, 12.2,  0.92, 90.0});
        objs.push_back({KindFireEscape, QStringLiteral("Esc. inc. dir. 1"), 2.22,2.4,  -3.8, 3.0, 12.6,  0.92,-90.0});
        objs.push_back({KindFireEscape, QStringLiteral("Esc. inc. esq. 2"),-2.22,2.2,  -7.2, 2.8, 12.2,  0.92, 90.0});
        objs.push_back({KindWaterTower, QStringLiteral("Cx. d'água topo"),  4.6,18.8,  -5.0, 2.5,  5.2,  2.5,  0.0});
        // Tubulação / viga aérea cruzando o beco no alto
        objs.push_back({KindBox,        QStringLiteral("Duto aéreo"),       0.0, 8.6,  -5.5, 5.4,  0.42, 0.48,  0.0});
        // Caçamba de lixo com tampa, caixas empilhadas, poste e personagem
        objs.push_back({KindBox,        QStringLiteral("Caçamba lixo"),    -1.65,0.04,  1.5, 1.35, 1.22, 2.25,  3.0});
        objs.push_back({KindRoof,       QStringLiteral("Tampa caçamba"),   -1.65,1.26,  1.5, 1.40, 0.22, 2.28,  3.0});
        objs.push_back({KindBox,        QStringLiteral("Caixote G"),        1.75,0.04, -1.2, 0.95, 0.85, 0.95, 14.0});
        objs.push_back({KindBox,        QStringLiteral("Caixote P"),        1.70,0.89, -1.2, 0.65, 0.58, 0.65, -8.0});
        objs.push_back({KindStreetLamp, QStringLiteral("Luminária beco"),   2.25,0.14,  2.8, 1.0,  4.5,  0.20,180.0});
        objs.push_back({KindHuman,      QStringLiteral("Escala 1,70m"),     0.25,0.04,  0.6, 0.45, 1.70, 0.28, -8.0});
        return;
    }
    if (presetId == 7) {
        // 7: Rooftop / Cobertura de NY (laje técnica, muretas com pingadeira, caixa d'água em treliça, guarita, HVAC, outdoor e skyline em camadas!)
        cam.yawDeg = 28.0; cam.pitchDeg = 6.0; cam.dist = 11.8; cam.focalMm = 22.0;
        cam.target = {0.0, 2.1, -1.2};
        // Laje da cobertura + parapeitos perimetrais com pingadeira de pedra
        objs.push_back({KindBox,        QStringLiteral("Piso cobertura"),   0.0,-0.16,  0.0,11.4,  0.16,11.4,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Parapeito Norte"),  0.0, 0.0,  -5.5,11.4,  0.98, 0.36,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Pingadeira N"),     0.0, 0.98, -5.5,11.5,  0.10, 0.46,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Parapeito Oeste"), -5.5, 0.0,   0.0, 0.36, 0.98,11.0,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Pingadeira O"),    -5.5, 0.98,  0.0, 0.46, 0.10,11.1,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Parapeito Leste"),  5.5, 0.0,   0.0, 0.36, 0.98,11.0,  0.0});
        // Caixa d'água clássica + guarita da escada + HVAC/dutos + outdoor de telhado
        objs.push_back({KindWaterTower, QStringLiteral("Caixa d'água NY"), -3.1, 0.0,  -2.4, 2.7,  5.8,  2.7, 15.0});
        objs.push_back({KindWallOpen,   QStringLiteral("Guarita escada"),   3.1, 0.0,   2.0, 3.2,  2.85, 2.6, -90.0});
        objs.push_back({KindBox,        QStringLiteral("Laje guarita"),     3.1, 2.85,  2.0, 3.4,  0.16, 2.8,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Ar-condic. 1"),     3.2, 0.0,  -2.4, 1.65, 1.18, 1.25,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Ar-condic. 2"),     1.2, 0.0,  -2.6, 1.15, 0.95, 1.05,  0.0});
        objs.push_back({KindCylinder,   QStringLiteral("Chaminé ventil."), -0.6, 0.0,   2.8, 0.42, 1.95, 0.42,  0.0});
        objs.push_back({KindBillboard,  QStringLiteral("Outdoor telhado"),  3.2, 0.0,  -4.9, 4.2,  3.6,  0.24, -12.0});
        // Skyline profundo de Manhattan ao redor (5 torres em alturas e distâncias variadas!)
        objs.push_back({KindBuilding,   QStringLiteral("Torre Oeste"),    -12.5,-10.0, -9.5, 6.2, 23.0,  6.4,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Arranha-céu NO"),  -6.8,-10.0,-16.5, 6.8, 31.5,  6.8,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Empire Tower"),     0.8,-10.0,-18.5, 7.4, 36.0,  7.4,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre NE"),         9.2,-10.0,-15.5, 6.4, 27.5,  6.4,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Prédio Leste"),    12.8,-10.0, -5.5, 6.0, 19.5,  6.8,  0.0});
        // Personagem empoleirado na mureta olhando a cidade!
        objs.push_back({KindHuman,      QStringLiteral("Vigilante 1,70m"), -0.8, 1.08, -5.45,0.45, 1.70, 0.28,180.0});
        return;
    }
    if (presetId == 8) {
        // 8: Cruzamento / Esquina de NY (Times Square / Broadway: 4 faixas de pedestre, 4 quarteirões, outdoors empilhados, semáforos e tráfego de táxis)
        cam.yawDeg = 40.0; cam.pitchDeg = -12.0; cam.dist = 16.8; cam.focalMm = 21.0;
        cam.target = {0.0, 3.3, 0.0};
        // Cruzamento asfaltado + 4 faixas de pedestres estilo NYC
        objs.push_back({KindCrosswalk,  QStringLiteral("Av. Norte-Sul"),    0.0, 0.0,   0.0, 9.6,  0.03, 28.0,  0.0});
        objs.push_back({KindCrosswalk,  QStringLiteral("Rua Leste-Oeste"),  0.0, 0.01,  0.0, 9.6,  0.03, 28.0, 90.0});
        objs.push_back({KindCrosswalk,  QStringLiteral("Faixa Norte"),      0.0, 0.03, -6.2, 9.0,  0.04,  3.0,  0.0});
        objs.push_back({KindCrosswalk,  QStringLiteral("Faixa Sul"),        0.0, 0.03,  6.2, 9.0,  0.04,  3.0,180.0});
        objs.push_back({KindCrosswalk,  QStringLiteral("Faixa Oeste"),     -6.2, 0.03,  0.0, 9.0,  0.04,  3.0, 90.0});
        objs.push_back({KindCrosswalk,  QStringLiteral("Faixa Leste"),      6.2, 0.03,  0.0, 9.0,  0.04,  3.0,-90.0});
        // 4 calçadas de esquina + 4 edifícios de esquina
        objs.push_back({KindBox,        QStringLiteral("Calçada NO"),      -9.8, 0.0,  -9.8,10.0,  0.18, 10.0,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Calçada NE"),       9.8, 0.0,  -9.8,10.0,  0.18, 10.0,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Calçada SO"),      -9.8, 0.0,   9.8,10.0,  0.18, 10.0,  0.0});
        objs.push_back({KindBox,        QStringLiteral("Calçada SE"),       9.8, 0.0,   9.8,10.0,  0.18, 10.0,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre Esquina NO"),-10.2,0.18,-10.2, 8.2, 26.5,  8.2,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Edifício NE"),      10.2,0.18,-10.2, 8.0, 20.5,  8.0,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Edifício SO"),     -10.2,0.18, 10.2, 8.0, 16.5,  8.0,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre SE"),         10.2,0.18, 10.2, 8.2, 23.0,  8.2,  0.0});
        // Outdoors luminosos empilhados tipo Broadway/Times Square + semáforos em balanço
        objs.push_back({KindBillboard,  QStringLiteral("Outdoor Broadway"),-5.8, 4.2,  -5.8, 4.8,  3.6,  0.26, 45.0});
        objs.push_back({KindBillboard,  QStringLiteral("Painel Topo NO"),  -5.8, 8.4,  -5.8, 4.4,  3.2,  0.26, 45.0});
        objs.push_back({KindBillboard,  QStringLiteral("Outdoor Leste"),    5.9, 4.0,  -5.9, 4.6,  3.2,  0.26,-45.0});
        objs.push_back({KindStreetLamp, QStringLiteral("Semáforo NO"),     -5.1, 0.18, -5.1, 3.0,  5.6,  0.24,  0.0});
        objs.push_back({KindStreetLamp, QStringLiteral("Semáforo SE"),      5.1, 0.18,  5.1, 3.0,  5.6,  0.24,180.0});
        objs.push_back({KindStreetLamp, QStringLiteral("Semáforo NE"),      5.1, 0.18, -5.1, 2.8,  5.6,  0.24,-90.0});
        // Táxis cruzando + pedestres
        objs.push_back({KindTaxi,       QStringLiteral("Táxi Av. 1"),      -1.8, 0.04,  1.6, 1.85, 1.52, 4.4,  0.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi Rua 2"),       1.4, 0.04, -2.1, 1.85, 1.52, 4.4, 90.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi espera"),     -2.0, 0.04, -9.2, 1.85, 1.52, 4.4,  0.0});
        objs.push_back({KindHuman,      QStringLiteral("Pedestre 1"),      -5.3, 0.18,  5.3, 0.45, 1.70, 0.28, 45.0});
        objs.push_back({KindHuman,      QStringLiteral("Pedestre 2"),       1.8, 0.04,  6.1, 0.45, 1.70, 0.28,-90.0});
        return;
    }
    if (presetId == 9) {
        // 9: Voo / Queda entre Prédios (Capa de HQ: Olho de Peixe 80% + Ângulo Holandês olhando o cânion de arranha-céus e o cruzamento lá embaixo!)
        cam.yawDeg = 18.0; cam.pitchDeg = 66.0; cam.rollDeg = -14.0; cam.dist = 25.0; cam.focalMm = 18.0; cam.fisheye = 0.82;
        cam.target = {0.0, 5.0, 0.0};
        // Cruzamento completo lá no fundo do cânion (30 m abaixo!)
        objs.push_back({KindCrosswalk,  QStringLiteral("Avenida fundo"),    0.0, 0.0,   0.0, 9.2,  0.04, 28.0,  0.0});
        objs.push_back({KindCrosswalk,  QStringLiteral("Faixa Norte"),      0.0, 0.03, -5.6, 8.8,  0.05,  3.0,  0.0});
        objs.push_back({KindCrosswalk,  QStringLiteral("Faixa Sul"),        0.0, 0.03,  5.6, 8.8,  0.05,  3.0,  0.0});
        // 6 Arranha-céus cercando a câmera para curvar as verticais nos 4 cantos da lente Olho de Peixe!
        objs.push_back({KindBuilding,   QStringLiteral("Torre NO"),        -8.6, 0.0,  -8.0, 6.8, 29.0,  6.8,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre NE"),         8.6, 0.0,  -8.0, 6.8, 33.5,  6.8,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre SO"),        -8.6, 0.0,   8.0, 6.8, 27.0,  6.8,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Torre SE"),         8.6, 0.0,   8.0, 6.8, 31.0,  6.8,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Arranha-céu N"),    0.0, 0.0, -15.2, 7.6, 26.0,  6.4,  0.0});
        objs.push_back({KindBuilding,   QStringLiteral("Arranha-céu S"),    0.0, 0.0,  15.2, 7.6, 24.5,  6.4,  0.0});
        // Detalhes de topo perto da câmera + táxis minúsculos lá na rua + herói em pleno ar!
        objs.push_back({KindWaterTower, QStringLiteral("Cx. d'água NO"),   -8.2,29.0,  -7.6, 2.8,  5.6,  2.8,  0.0});
        objs.push_back({KindBillboard,  QStringLiteral("Outdoor topo"),     8.0,31.0,   5.2, 4.4,  3.2,  0.25,-35.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi rua 1"),      -1.7, 0.04, -1.0, 1.85, 1.52, 4.4,  0.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi rua 2"),       1.9, 0.04,  2.8, 1.85, 1.52, 4.4,180.0});
        objs.push_back({KindTaxi,       QStringLiteral("Táxi rua 3"),      -1.8, 0.04, -8.5, 1.85, 1.52, 4.4,  4.0});
        objs.push_back({KindHuman,      QStringLiteral("Herói no ar"),      0.2,17.0,   0.2, 0.45, 1.70, 0.28, 25.0});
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
