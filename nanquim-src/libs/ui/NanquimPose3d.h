/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_POSE_3D_H
#define NANQUIM_POSE_3D_H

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
#include "NanquimScene3d.h"

/**
 * Nanquim: Boneco de Pose e Proporção 3D Articulado para quadrinhos e mangá.
 *
 * Cinemática direta (FK) hierárquica leve em QPainter:
 *  - Caixa torácica + bloco pélvico chanfrados (mostra contrapposto e torção)
 *  - Cabeça com cruz de Loomis, membros afilados, mãos e pés em cunha
 *  - 11 juntas selecionáveis por toque direto no visor (arraste com a S Pen para posar!)
 *  - 8 poses prontas de ação/quadrinho + Espelhar Pose (⇄) + 4 biotipos em cabeças
 *  - Apoio automático no piso + círculo de centro de gravidade no chão (equilíbrio)
 *  - Exporta Rascunho Azul anatômico completo OU só Esqueleto Gestual (modo treino)
 */
namespace NanquimPose3d
{

using NanquimScene3d::Vec3;
using NanquimScene3d::dot3;
using NanquimScene3d::cross3;
using NanquimScene3d::norm3;
using NanquimScene3d::Camera;
using NanquimScene3d::ProjectedFrame;
using NanquimScene3d::makeFrame;

struct Mat3 {
    double m[3][3] = {{1,0,0},{0,1,0},{0,0,1}};

    Vec3 apply(const Vec3 &v) const
    {
        return {
            m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
            m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
            m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z
        };
    }

    Mat3 operator*(const Mat3 &o) const
    {
        Mat3 r;
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) {
                r.m[i][j] = m[i][0] * o.m[0][j] + m[i][1] * o.m[1][j] + m[i][2] * o.m[2][j];
            }
        }
        return r;
    }

    static Mat3 rotX(double deg)
    {
        const double a = qDegreesToRadians(deg), c = std::cos(a), s = std::sin(a);
        Mat3 r;
        r.m[1][1] = c; r.m[1][2] = -s;
        r.m[2][1] = s; r.m[2][2] =  c;
        return r;
    }

    static Mat3 rotY(double deg)
    {
        const double a = qDegreesToRadians(deg), c = std::cos(a), s = std::sin(a);
        Mat3 r;
        r.m[0][0] =  c; r.m[0][2] = s;
        r.m[2][0] = -s; r.m[2][2] = c;
        return r;
    }

    static Mat3 rotZ(double deg)
    {
        const double a = qDegreesToRadians(deg), c = std::cos(a), s = std::sin(a);
        Mat3 r;
        r.m[0][0] = c; r.m[0][1] = -s;
        r.m[1][0] = s; r.m[1][1] =  c;
        return r;
    }

    static Mat3 eulerYXZ(double yawY, double pitchX, double rollZ)
    {
        return rotY(yawY) * rotX(pitchX) * rotZ(rollZ);
    }
};

struct Transform3D {
    Vec3 pos = {0.0, 0.0, 0.0};
    Mat3 rot;

    Vec3 toWorld(const Vec3 &local) const
    {
        return pos + rot.apply(local);
    }

    Transform3D child(const Vec3 &localOffset, const Mat3 &localRot) const
    {
        return {toWorld(localOffset), rot * localRot};
    }
};

enum JointId {
    JointPelvis = 0,
    JointChest = 1,
    JointHead = 2,
    JointArmL = 3,
    JointForearmL = 4,
    JointArmR = 5,
    JointForearmR = 6,
    JointLegL = 7,
    JointShinL = 8,
    JointLegR = 9,
    JointShinR = 10,
    JointCount = 11
};

inline QString jointDisplayName(int id)
{
    switch (id) {
    case JointPelvis:   return QStringLiteral("Quadril (Raiz)");
    case JointChest:    return QStringLiteral("Peito / Coluna");
    case JointHead:     return QStringLiteral("Cabeça");
    case JointArmL:     return QStringLiteral("Ombro Esq.");
    case JointForearmL: return QStringLiteral("Cotovelo Esq.");
    case JointArmR:     return QStringLiteral("Ombro Dir.");
    case JointForearmR: return QStringLiteral("Cotovelo Dir.");
    case JointLegL:     return QStringLiteral("Coxa Esq.");
    case JointShinL:    return QStringLiteral("Joelho Esq.");
    case JointLegR:     return QStringLiteral("Coxa Dir.");
    case JointShinR:    return QStringLiteral("Joelho Dir.");
    default:            return QStringLiteral("Junta");
    }
}

struct JointEuler {
    double swing = 0.0; // Frente (+) / Trás (-)
    double side  = 0.0; // Inclinar / Abrir lateral
    double twist = 0.0; // Girar no próprio eixo
};

struct BodyProportions {
    QString name;
    double headH = 0.225;       // altura da cabeça (m) -> define a contagem de cabeças
    double torsoScaleW = 1.0;   // largura de ombros/peito
    double hipScaleW = 1.0;     // largura do quadril
    double limbScaleL = 1.0;    // comprimento de braços/pernas
    double bulk = 1.0;          // espessura muscular dos membros
};

inline BodyProportions bodyPreset(int id)
{
    BodyProportions b;
    if (id == 1) {
        b.name = QStringLiteral("Mangá Jovem (6,8 cab.)");
        b.headH = 0.248;
        b.torsoScaleW = 0.92;
        b.hipScaleW = 0.92;
        b.limbScaleL = 0.96;
        b.bulk = 0.88;
        return b;
    }
    if (id == 2) {
        b.name = QStringLiteral("Esguio (8 cab.)");
        b.headH = 0.212;
        b.torsoScaleW = 0.96;
        b.hipScaleW = 0.94;
        b.limbScaleL = 1.07;
        b.bulk = 0.90;
        return b;
    }
    if (id == 3) {
        b.name = QStringLiteral("Forte / Herói (8 cab.)");
        b.headH = 0.218;
        b.torsoScaleW = 1.28;
        b.hipScaleW = 1.06;
        b.limbScaleL = 1.03;
        b.bulk = 1.32;
        return b;
    }
    b.name = QStringLiteral("Padrão (7,5 cab.)");
    return b;
}

struct PoseState {
    JointEuler j[JointCount];
    bool airborne = false; // se true (ex.: pulo), eleva um pouco acima do chão
    double airLift = 0.32;

    void mirror()
    {
        auto flipSingle = [](JointEuler &e) {
            e.side = -e.side;
            e.twist = -e.twist;
        };
        flipSingle(j[JointPelvis]);
        flipSingle(j[JointChest]);
        flipSingle(j[JointHead]);

        auto swapPair = [](JointEuler &L, JointEuler &R) {
            const JointEuler tmpL = L;
            L = {R.swing, -R.side, -R.twist};
            R = {tmpL.swing, -tmpL.side, -tmpL.twist};
        };
        swapPair(j[JointArmL], j[JointArmR]);
        swapPair(j[JointForearmL], j[JointForearmR]);
        swapPair(j[JointLegL], j[JointLegR]);
        swapPair(j[JointShinL], j[JointShinR]);
    }
};

inline PoseState posePreset(int id)
{
    PoseState p;
    if (id == 0) {
        // 0: Contrapposto (em pé relaxado — quadril e ombros em oposição clássica)
        p.j[JointPelvis]   = {  0.0,  -6.0, -10.0};
        p.j[JointChest]    = { -4.0,   7.0,  14.0};
        p.j[JointHead]     = { -4.0,  -4.0, -12.0};
        p.j[JointArmL]     = { -8.0,  10.0,   0.0};
        p.j[JointForearmL] = { 18.0,   0.0,   0.0};
        p.j[JointArmR]     = { 14.0, -14.0, -12.0};
        p.j[JointForearmR] = { 34.0,   0.0,   0.0};
        p.j[JointLegL]     = {  4.0,  -3.0,   0.0};
        p.j[JointShinL]    = {  4.0,   0.0,   0.0};
        p.j[JointLegR]     = { 18.0,  -8.0, -10.0};
        p.j[JointShinR]    = { 24.0,   0.0,   0.0};
        return p;
    }
    if (id == 1) {
        // 1: Corrida / Ação dinâmica
        p.j[JointPelvis]   = { 24.0,   0.0, -18.0};
        p.j[JointChest]    = { 22.0,   0.0,  28.0};
        p.j[JointHead]     = {-28.0,   0.0,  -8.0};
        p.j[JointArmL]     = { 58.0,  18.0, -15.0};
        p.j[JointForearmL] = { 88.0,   0.0,   0.0};
        p.j[JointArmR]     = {-52.0, -18.0,  10.0};
        p.j[JointForearmR] = { 76.0,   0.0,   0.0};
        p.j[JointLegL]     = {-42.0,   5.0,   0.0};
        p.j[JointShinL]    = { 54.0,   0.0,   0.0};
        p.j[JointLegR]     = { 68.0,  -5.0,   0.0};
        p.j[JointShinR]    = { 72.0,   0.0,   0.0};
        return p;
    }
    if (id == 2) {
        // 2: Soco em escorço (punho direito direto para a frente!)
        p.j[JointPelvis]   = { 12.0,   0.0, -32.0};
        p.j[JointChest]    = { 16.0,  -6.0,  48.0};
        p.j[JointHead]     = {-14.0,   4.0, -18.0};
        p.j[JointArmR]     = { 92.0,  -6.0, -25.0};
        p.j[JointForearmR] = {  8.0,   0.0,   0.0};
        p.j[JointArmL]     = {-38.0,  26.0,  20.0};
        p.j[JointForearmL] = {105.0,   0.0,   0.0};
        p.j[JointLegR]     = { 44.0, -12.0,  10.0};
        p.j[JointShinR]    = { 42.0,   0.0,   0.0};
        p.j[JointLegL]     = {-34.0,  14.0, -12.0};
        p.j[JointShinL]    = { 18.0,   0.0,   0.0};
        return p;
    }
    if (id == 3) {
        // 3: Pulo / No ar
        p.airborne = true;
        p.airLift = 0.36;
        p.j[JointPelvis]   = {-10.0,   4.0,  14.0};
        p.j[JointChest]    = { 18.0,  -6.0, -18.0};
        p.j[JointHead]     = {-12.0,   0.0,  10.0};
        p.j[JointArmL]     = {132.0,  32.0,   0.0};
        p.j[JointForearmL] = { 28.0,   0.0,   0.0};
        p.j[JointArmR]     = { 45.0, -34.0,   0.0};
        p.j[JointForearmR] = { 75.0,   0.0,   0.0};
        p.j[JointLegL]     = { 86.0,  10.0,   0.0};
        p.j[JointShinL]    = {102.0,   0.0,   0.0};
        p.j[JointLegR]     = { 32.0, -10.0,   0.0};
        p.j[JointShinR]    = { 68.0,   0.0,   0.0};
        return p;
    }
    if (id == 4) {
        // 4: Sentado (banco / cadeira)
        p.j[JointPelvis]   = { -6.0,   0.0,   0.0};
        p.j[JointChest]    = { 14.0,   0.0,   6.0};
        p.j[JointHead]     = { -6.0,  -4.0,  -8.0};
        p.j[JointArmL]     = { 32.0,   8.0,  15.0};
        p.j[JointForearmL] = { 62.0,   0.0,   0.0};
        p.j[JointArmR]     = { 28.0,  -8.0, -15.0};
        p.j[JointForearmR] = { 68.0,   0.0,   0.0};
        p.j[JointLegL]     = { 88.0,  10.0,   0.0};
        p.j[JointShinL]    = { 86.0,   0.0,   0.0};
        p.j[JointLegR]     = { 88.0, -12.0,   0.0};
        p.j[JointShinR]    = { 92.0,   0.0,   0.0};
        return p;
    }
    if (id == 5) {
        // 5: Pouso de herói / Agachado dramático
        p.j[JointPelvis]   = { 26.0,   0.0, -14.0};
        p.j[JointChest]    = { 34.0,   0.0,  22.0};
        p.j[JointHead]     = {-42.0,   0.0, -10.0};
        p.j[JointArmR]     = { 54.0,  -6.0,   0.0};
        p.j[JointForearmR] = { 12.0,   0.0,   0.0};
        p.j[JointArmL]     = {-44.0,  36.0,   0.0};
        p.j[JointForearmL] = { 32.0,   0.0,   0.0};
        p.j[JointLegL]     = {108.0,  18.0,   0.0};
        p.j[JointShinL]    = {112.0,   0.0,   0.0};
        p.j[JointLegR]     = { 42.0, -14.0,   0.0};
        p.j[JointShinR]    = {108.0,   0.0,   0.0};
        return p;
    }
    if (id == 6) {
        // 6: Guarda de luta
        p.j[JointPelvis]   = {  6.0,   0.0, -28.0};
        p.j[JointChest]    = { 12.0,  -4.0,  14.0};
        p.j[JointHead]     = { -8.0,   4.0,  16.0};
        p.j[JointArmL]     = { 56.0,  16.0, -24.0};
        p.j[JointForearmL] = {112.0,   0.0,   0.0};
        p.j[JointArmR]     = { 46.0, -18.0,  24.0};
        p.j[JointForearmR] = {118.0,   0.0,   0.0};
        p.j[JointLegL]     = { 28.0,  12.0,   0.0};
        p.j[JointShinL]    = { 26.0,   0.0,   0.0};
        p.j[JointLegR]     = {-22.0, -12.0,   0.0};
        p.j[JointShinR]    = { 24.0,   0.0,   0.0};
        return p;
    }
    // 7: Neutro (A-Pose de estudo de proporção)
    p.j[JointArmL]     = { 0.0,  18.0, 0.0};
    p.j[JointForearmL] = { 8.0,   0.0, 0.0};
    p.j[JointArmR]     = { 0.0, -18.0, 0.0};
    p.j[JointForearmR] = { 8.0,   0.0, 0.0};
    p.j[JointLegL]     = { 0.0,   4.0, 0.0};
    p.j[JointLegR]     = { 0.0,  -4.0, 0.0};
    return p;
}

struct MeshQuad {
    QVector<Vec3> verts;
    Vec3 normal;
    bool highlight = false;
};

struct BoneLine {
    Vec3 a, b;
    bool primary = true;
};

// Segmento 3D afilado com normais 100% voltadas para fora em qualquer rotação
inline void appendTaperedSegment(const Transform3D &xf,
                                 double yA, double yB,
                                 double wxA, double wzA,
                                 double wxB, double wzB,
                                 bool highlight,
                                 QVector<MeshQuad> &faces,
                                 double &minWorldY)
{
    const bool aIsBot = (yA <= yB);
    const double yBot = aIsBot ? yA : yB;
    const double yTop = aIsBot ? yB : yA;
    const double bx = (aIsBot ? wxA : wxB) * 0.5;
    const double bz = (aIsBot ? wzA : wzB) * 0.5;
    const double tx = (aIsBot ? wxB : wxA) * 0.5;
    const double tz = (aIsBot ? wzB : wzA) * 0.5;

    const Vec3 p[8] = {
        xf.toWorld({-bx, yBot, -bz}),
        xf.toWorld({ bx, yBot, -bz}),
        xf.toWorld({ tx, yTop, -tz}),
        xf.toWorld({-tx, yTop, -tz}),
        xf.toWorld({-bx, yBot,  bz}),
        xf.toWorld({ bx, yBot,  bz}),
        xf.toWorld({ tx, yTop,  tz}),
        xf.toWorld({-tx, yTop,  tz})
    };
    for (int i = 0; i < 8; ++i) {
        if (p[i].y < minWorldY) minWorldY = p[i].y;
    }

    const int q[6][4] = {
        {4, 5, 6, 7},
        {1, 0, 3, 2},
        {0, 4, 7, 3},
        {5, 1, 2, 6},
        {7, 6, 2, 3},
        {0, 1, 5, 4}
    };
    for (int f = 0; f < 6; ++f) {
        MeshQuad mq;
        mq.verts = {p[q[f][0]], p[q[f][1]], p[q[f][2]], p[q[f][3]]};
        mq.normal = norm3(cross3(mq.verts[1] - mq.verts[0], mq.verts[2] - mq.verts[0]));
        mq.highlight = highlight;
        faces.push_back(mq);
    }
}

struct BuiltSkeleton {
    QVector<MeshQuad> faces;
    QVector<BoneLine> bones;
    Vec3 jointWorld[JointCount];
    Vec3 pelvisGroundProj = {0.0, 0.0, 0.0};
};

inline BuiltSkeleton buildMannequin(const BodyProportions &bp, const PoseState &ps, int selectedJoint)
{
    BuiltSkeleton out;
    double minY = 1e9;

    const double uArmL = 0.30 * bp.limbScaleL;
    const double fArmL = 0.26 * bp.limbScaleL;
    const double thighL = 0.43 * bp.limbScaleL;
    const double shinL  = 0.42 * bp.limbScaleL;
    const double pelvH  = 0.19;
    const double chestH = 0.31;
    const double shoulderHalf = 0.195 * bp.torsoScaleW;
    const double hipHalf      = 0.105 * bp.hipScaleW;
    const double bk = bp.bulk;

    // Monta inicialmente com pelve em Y = 0.92 e depois pousa exatamente em Y = 0
    Transform3D pelvisXf;
    pelvisXf.pos = Vec3(0.0, 0.92, 0.0);
    // Para tronco/cabeça (+Y): rotX(+swing) inclina para a frente (+Z)!
    pelvisXf.rot = Mat3::eulerYXZ(ps.j[JointPelvis].twist, ps.j[JointPelvis].swing, -ps.j[JointPelvis].side);
    out.jointWorld[JointPelvis] = pelvisXf.pos;

    // Bloco pélvico chanfrado
    appendTaperedSegment(pelvisXf, -0.06, pelvH - 0.05,
                         0.22 * bp.hipScaleW, 0.15 * bk,
                         0.28 * bp.hipScaleW, 0.18 * bk,
                         selectedJoint == JointPelvis, out.faces, minY);

    // Coluna -> Caixa torácica
    const Transform3D spineBase = pelvisXf.child(
        Vec3(0.0, pelvH - 0.02, 0.0),
        Mat3::eulerYXZ(ps.j[JointChest].twist, ps.j[JointChest].swing, -ps.j[JointChest].side));
    out.jointWorld[JointChest] = spineBase.toWorld(Vec3(0.0, 0.06, 0.0));

    // Abdômen + Caixa torácica chanfrada
    appendTaperedSegment(spineBase, 0.0, 0.10,
                         0.21 * bp.hipScaleW, 0.14 * bk,
                         0.25 * bp.torsoScaleW, 0.17 * bk,
                         selectedJoint == JointChest, out.faces, minY);
    appendTaperedSegment(spineBase, 0.10, 0.10 + chestH,
                         0.26 * bp.torsoScaleW, 0.18 * bk,
                         0.35 * bp.torsoScaleW, 0.22 * bk,
                         selectedJoint == JointChest, out.faces, minY);

    // Linha do esterno (frente do peito) e eixo dos ombros/quadril para leitura gestual
    out.bones.push_back({pelvisXf.toWorld({-hipHalf, 0.02, 0.0}), pelvisXf.toWorld({hipHalf, 0.02, 0.0}), true});
    out.bones.push_back({pelvisXf.pos, spineBase.toWorld({0.0, 0.10 + chestH, 0.0}), true});
    out.bones.push_back({spineBase.toWorld({0.0, 0.10, 0.11 * bk}),
                         spineBase.toWorld({0.0, 0.10 + chestH, 0.115 * bk}), false});

    // Pescoço + Cabeça com cruz facial de Loomis
    const Transform3D headBase = spineBase.child(
        Vec3(0.0, 0.12 + chestH, -0.01),
        Mat3::eulerYXZ(ps.j[JointHead].twist, ps.j[JointHead].swing, -ps.j[JointHead].side));
    out.jointWorld[JointHead] = headBase.toWorld(Vec3(0.0, 0.08 + bp.headH * 0.45, 0.0));

    appendTaperedSegment(headBase, -0.02, 0.07, 0.10, 0.10, 0.09, 0.09, false, out.faces, minY);
    appendTaperedSegment(headBase, 0.06, 0.06 + bp.headH,
                         0.145 * (bp.headH / 0.225), 0.17 * (bp.headH / 0.225),
                         0.175 * (bp.headH / 0.225), 0.20 * (bp.headH / 0.225),
                         selectedJoint == JointHead, out.faces, minY);
    // Cruz do rosto na frente da cabeça (+Z) para mostrar para onde o personagem olha!
    const double hz = 0.102 * (bp.headH / 0.225);
    const double hyMid = 0.06 + bp.headH * 0.48;
    out.bones.push_back({headBase.toWorld({-0.075, hyMid, hz}), headBase.toWorld({0.075, hyMid, hz}), false});
    out.bones.push_back({headBase.toWorld({0.0, 0.07, hz}), headBase.toWorld({0.0, 0.05 + bp.headH, hz}), false});

    // Eixo dos ombros
    const Vec3 shL = spineBase.toWorld({ shoulderHalf, 0.08 + chestH, 0.0});
    const Vec3 shR = spineBase.toWorld({-shoulderHalf, 0.08 + chestH, 0.0});
    out.bones.push_back({shL, shR, true});

    // Braços (crescem em -Y: rotX(-swing) leva o braço para a frente +Z!)
    auto buildArm = [&](int sideSign, JointId jArm, JointId jFore) {
        const JointEuler &ea = ps.j[jArm];
        const JointEuler &ef = ps.j[jFore];
        const Transform3D armXf = spineBase.child(
            Vec3(sideSign * shoulderHalf, 0.08 + chestH, 0.0),
            Mat3::rotY(ea.twist) * Mat3::rotX(-ea.swing) * Mat3::rotZ(ea.side));
        out.jointWorld[jArm] = armXf.pos;

        appendTaperedSegment(armXf, -uArmL, 0.02,
                             0.075 * bk, 0.075 * bk, 0.098 * bk, 0.098 * bk,
                             selectedJoint == jArm, out.faces, minY);

        const Transform3D foreXf = armXf.child(
            Vec3(0.0, -uArmL, 0.0),
            Mat3::rotX(-qBound(0.0, ef.swing, 155.0)) * Mat3::rotY(ef.twist));
        out.jointWorld[jFore] = foreXf.pos;

        appendTaperedSegment(foreXf, -fArmL, 0.0,
                             0.058 * bk, 0.058 * bk, 0.076 * bk, 0.076 * bk,
                             selectedJoint == jFore, out.faces, minY);
        // Mão em cunha
        appendTaperedSegment(foreXf, -fArmL - 0.14, -fArmL,
                             0.038 * bk, 0.072 * bk, 0.048 * bk, 0.062 * bk,
                             selectedJoint == jFore, out.faces, minY);

        out.bones.push_back({armXf.pos, foreXf.pos, true});
        out.bones.push_back({foreXf.pos, foreXf.toWorld({0.0, -fArmL - 0.12, 0.0}), true});
    };
    buildArm(+1, JointArmL, JointForearmL);
    buildArm(-1, JointArmR, JointForearmR);

    // Pernas (crescem em -Y: rotX(-swing) chuta/anda para a frente +Z; joelho dobra para trás rotX(+bend)!)
    auto buildLeg = [&](int sideSign, JointId jLeg, JointId jShin) {
        const JointEuler &el = ps.j[jLeg];
        const JointEuler &es = ps.j[jShin];
        const Transform3D legXf = pelvisXf.child(
            Vec3(sideSign * hipHalf, -0.02, 0.0),
            Mat3::rotY(el.twist) * Mat3::rotX(-el.swing) * Mat3::rotZ(el.side));
        out.jointWorld[jLeg] = legXf.pos;

        appendTaperedSegment(legXf, -thighL, 0.02,
                             0.105 * bk, 0.108 * bk, 0.142 * bk, 0.145 * bk,
                             selectedJoint == jLeg, out.faces, minY);

        const Transform3D shinXf = legXf.child(
            Vec3(0.0, -thighL, 0.0),
            Mat3::rotX(qBound(0.0, es.swing, 155.0)));
        out.jointWorld[jShin] = shinXf.pos;

        appendTaperedSegment(shinXf, -shinL, 0.0,
                             0.074 * bk, 0.078 * bk, 0.102 * bk, 0.106 * bk,
                             selectedJoint == jShin, out.faces, minY);

        // Pé em cunha (projetado para +Z)
        const Transform3D footXf = shinXf.child(Vec3(0.0, -shinL, 0.055), Mat3());
        appendTaperedSegment(footXf, -0.065, 0.0,
                             0.092 * bk, 0.22, 0.082 * bk, 0.13,
                             selectedJoint == jShin, out.faces, minY);

        out.bones.push_back({legXf.pos, shinXf.pos, true});
        out.bones.push_back({shinXf.pos, shinXf.toWorld({0.0, -shinL - 0.04, 0.06}), true});
    };
    buildLeg(+1, JointLegL, JointShinL);
    buildLeg(-1, JointLegR, JointShinR);

    // Pousa o ponto mais baixo exatamente no piso Y = 0 (ou eleva em pose de pulo)
    const double dy = (ps.airborne ? ps.airLift : 0.0) - minY;
    for (MeshQuad &mq : out.faces) {
        for (Vec3 &v : mq.verts) v.y += dy;
    }
    for (BoneLine &bl : out.bones) {
        bl.a.y += dy;
        bl.b.y += dy;
    }
    for (int i = 0; i < JointCount; ++i) {
        out.jointWorld[i].y += dy;
    }
    out.pelvisGroundProj = Vec3(out.jointWorld[JointPelvis].x, 0.0, out.jointWorld[JointPelvis].z);
    return out;
}

struct PoseRenderOptions {
    bool showGrid = true;
    bool skeletonOnly = false;
    bool draftStamp = false;
    int selectedJoint = JointArmR;
    double frameAspect = 0.72;
};

inline void paintPose(QPainter &g, const QRectF &bounds,
                      const Camera &cam, const BodyProportions &bp, const PoseState &ps,
                      const PoseRenderOptions &opt,
                      QPointF outJointScreen[JointCount] = nullptr)
{
    g.save();
    g.setRenderHint(QPainter::Antialiasing, true);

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
        g.fillRect(stage, QColor(0xf5, 0xf1, 0xe8));
    }

    g.save();
    g.setClipRect(stage);

    const ProjectedFrame pf = makeFrame(cam, stage);
    const double strokeScale = opt.draftStamp ? qMax(1.0, qMin(stage.width(), stage.height()) / 900.0) : 1.0;

    const QColor blueMain = opt.draftStamp ? QColor(0x24, 0x72, 0xd6, 240) : QColor(0x25, 0x2f, 0x3d, 235);
    const QColor blueSub  = opt.draftStamp ? QColor(0x52, 0x98, 0xea, 165) : QColor(0x4b, 0x7c, 0xc8, 175);
    const QColor gridCol  = opt.draftStamp ? QColor(0x5c, 0xa0, 0xf0, 95)  : QColor(0x88, 0xa8, 0xd4, 110);
    const QColor selCol   = NanquimTheme::palette().accent;

    // 1. Grade compacta de piso (-3 m a +3 m, 0,5 m por divisão) + linha do horizonte
    if (opt.showGrid) {
        double hy = 0.0;
        if (pf.horizonY(hy)) {
            if (!opt.draftStamp) {
                const double ch = qBound(stage.top(), hy, stage.bottom());
                g.fillRect(QRectF(stage.left(), stage.top(), stage.width(), ch - stage.top()),
                           QColor(0xe8, 0xee, 0xf7));
            }
            g.setPen(QPen(opt.draftStamp ? QColor(0x19, 0x67, 0xd2, 165) : QColor(0xd9, 0x48, 0x5f, 175),
                          1.3 * strokeScale, Qt::DashLine));
            g.drawLine(QPointF(stage.left(), hy), QPointF(stage.right(), hy));
        }

        for (int i = -6; i <= 6; ++i) {
            const double v = i * 0.5;
            g.setPen(QPen(gridCol, ((i % 2 == 0) ? 1.2 : 0.75) * strokeScale));
            QPointF a, b;
            if (pf.clipSegment(Vec3(v, 0.0, -3.0), Vec3(v, 0.0, 3.0), a, b)) g.drawLine(a, b);
            if (pf.clipSegment(Vec3(-3.0, 0.0, v), Vec3(3.0, 0.0, v), a, b)) g.drawLine(a, b);
        }
    }

    const BuiltSkeleton sk = buildMannequin(bp, ps, opt.selectedJoint);

    // 2. Círculo de centro de gravidade / prumo no chão (mostra equilíbrio da pose!)
    {
        QPolygonF shadowPoly;
        for (int i = 0; i < 20; ++i) {
            const double a = (2.0 * M_PI * i) / 20;
            const Vec3 wp(sk.pelvisGroundProj.x + std::cos(a) * 0.24, 0.002,
                          sk.pelvisGroundProj.z + std::sin(a) * 0.24);
            const Vec3 cp = pf.toCam(wp);
            if (cp.z >= ProjectedFrame::NEAR_Z) shadowPoly.push_back(pf.camToScreen(cp));
        }
        if (shadowPoly.size() >= 6) {
            g.setPen(QPen(blueSub, 1.1 * strokeScale, Qt::DotLine));
            g.setBrush(opt.draftStamp ? Qt::NoBrush : QBrush(QColor(0x28, 0x34, 0x46, 36)));
            g.drawPolygon(shadowPoly);
        }
        QPointF pTop, pBot;
        if (pf.clipSegment(sk.jointWorld[JointPelvis], sk.pelvisGroundProj, pTop, pBot)) {
            g.setPen(QPen(blueSub, 1.0 * strokeScale, Qt::DotLine));
            g.drawLine(pTop, pBot);
        }
    }

    // 3. Volumes 3D anatômicos ordenados (quando não está em "Só esqueleto")
    if (!opt.skeletonOnly) {
        struct DrawF {
            QPolygonF poly;
            double depth = 0.0;
            double shade = 0.7;
            bool highlight = false;
        };
        QVector<DrawF> dlist;
        dlist.reserve(sk.faces.size());
        const Vec3 sun = norm3(Vec3(0.42, 0.80, 0.42));
        for (const MeshQuad &mq : sk.faces) {
            if (dot3(mq.normal, pf.camPos - mq.verts[0]) <= 0.0) continue;
            QPolygonF sp;
            double avgZ = 0.0;
            if (!pf.clipPolygon(mq.verts, sp, avgZ)) continue;
            const double nl = qBound(0.0, dot3(mq.normal, sun) * 0.5 + 0.5, 1.0);
            dlist.push_back({sp, avgZ, nl, mq.highlight});
        }
        std::sort(dlist.begin(), dlist.end(), [](const DrawF &a, const DrawF &b) {
            return a.depth > b.depth;
        });

        for (const DrawF &df : dlist) {
            if (opt.draftStamp) {
                g.setCompositionMode(QPainter::CompositionMode_Source);
                g.setPen(Qt::NoPen);
                g.setBrush(QColor(0, 0, 0, 0));
                g.drawPolygon(df.poly);
                g.setCompositionMode(QPainter::CompositionMode_SourceOver);
            } else {
                const int lum = qRound(198 + df.shade * 46);
                QColor fill(lum, lum - 4, lum - 10);
                if (df.highlight) fill = NanquimTheme::mixColor(fill, selCol, 0.28);
                g.setPen(Qt::NoPen);
                g.setBrush(fill);
                g.drawPolygon(df.poly);
            }
            const bool hl = (!opt.draftStamp && df.highlight);
            g.setPen(QPen(hl ? selCol : blueMain, (hl ? 2.2 : 1.55) * strokeScale,
                          Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            g.setBrush(Qt::NoBrush);
            g.drawPolygon(df.poly);
        }
    }

    // 4. Eixos gestuais / esqueleto + marcadores de juntas interativas
    for (const BoneLine &bl : sk.bones) {
        if (!opt.skeletonOnly && bl.primary) continue; // no modo sólido mostra só a cruz facial/esterno
        QPointF s0, s1;
        if (!pf.clipSegment(bl.a, bl.b, s0, s1)) continue;
        g.setPen(QPen(bl.primary ? blueMain : blueSub,
                      (bl.primary ? 2.2 : 1.35) * strokeScale,
                      Qt::SolidLine, Qt::RoundCap));
        g.drawLine(s0, s1);
    }

    for (int i = 0; i < JointCount; ++i) {
        const Vec3 cp = pf.toCam(sk.jointWorld[i]);
        if (cp.z < ProjectedFrame::NEAR_Z) {
            if (outJointScreen) outJointScreen[i] = QPointF(-9999, -9999);
            continue;
        }
        const QPointF sp = pf.camToScreen(cp);
        if (outJointScreen) outJointScreen[i] = sp;

        if (opt.skeletonOnly) {
            g.setPen(QPen(blueMain, 1.8 * strokeScale));
            g.setBrush(opt.draftStamp ? QColor(255, 255, 255, 0) : QColor(255, 255, 255, 220));
            g.drawEllipse(sp, 5.0 * strokeScale, 5.0 * strokeScale);
        }
        if (!opt.draftStamp) {
            const bool sel = (i == opt.selectedJoint);
            g.setPen(QPen(Qt::white, sel ? 2.4 : 1.5));
            g.setBrush(sel ? selCol : QColor(0x2e, 0x35, 0x42, 195));
            const double r = sel ? 8.0 : 5.2;
            g.drawEllipse(sp, r, r);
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

class Pose3dViewport : public QWidget
{
public:
    enum DragMode { DragJointOrOrbit = 0, DragOrbitOnly = 1, DragPanCamera = 2 };

    explicit Pose3dViewport(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumSize(460, 380);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setAttribute(Qt::WA_AcceptTouchEvents, true);
        setFocusPolicy(Qt::StrongFocus);
        camera.yawDeg = 24.0;
        camera.pitchDeg = 8.0;
        camera.dist = 3.5;
        camera.focalMm = 35.0;
        camera.target = Vec3(0.0, 0.92, 0.0);
        proportions = bodyPreset(0);
        pose = posePreset(0);
        for (int i = 0; i < JointCount; ++i) m_jointScreen[i] = QPointF(-9999, -9999);
    }

    Camera camera;
    BodyProportions proportions;
    PoseState pose;
    int selectedJoint = JointArmR;
    DragMode dragMode = DragJointOrOrbit;
    bool showGrid = true;
    bool skeletonOnly = false;
    double frameAspect = 0.72;

    std::function<void()> onPoseChanged;

    QImage renderStamp(const QSize &targetSize, bool forceSkeletonOnly) const
    {
        QImage img(targetSize, QImage::Format_ARGB32);
        if (img.isNull() || targetSize.width() < 4 || targetSize.height() < 4) return img;
        img.fill(Qt::transparent);
        QPainter g(&img);
        PoseRenderOptions opt;
        opt.showGrid = showGrid;
        opt.skeletonOnly = forceSkeletonOnly || skeletonOnly;
        opt.draftStamp = true;
        opt.selectedJoint = -1;
        paintPose(g, QRectF(0, 0, targetSize.width(), targetSize.height()), camera, proportions, pose, opt, nullptr);
        return img;
    }

protected:
    int hitTestJoint(const QPointF &pt) const
    {
        int best = -1;
        double bestDist = 26.0; // raio generoso para toque / S Pen
        for (int i = 0; i < JointCount; ++i) {
            const double d = QLineF(pt, m_jointScreen[i]).length();
            if (d < bestDist) {
                bestDist = d;
                best = i;
            }
        }
        return best;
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
                    m_posingJoint = false;
                    m_lastTouchCenter = c0;
                    m_lastTouchSpan = qMax(12.0, span);
                } else {
                    const QPointF delta = c0 - m_lastTouchCenter;
                    m_lastTouchCenter = c0;
                    if (span > 12.0 && m_lastTouchSpan > 12.0) {
                        camera.dist = qBound(1.3, camera.dist * (m_lastTouchSpan / span), 12.0);
                        m_lastTouchSpan = span;
                    }
                    Vec3 cp, r, u, f;
                    camera.computeBasis(cp, r, u, f);
                    const double panScale = camera.dist * 0.0022;
                    camera.target = camera.target - r * (delta.x() * panScale) + u * (delta.y() * panScale);
                    update();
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
        m_posingJoint = false;
        if (dragMode == DragJointOrOrbit && e->button() == Qt::LeftButton) {
            const int hit = hitTestJoint(e->pos());
            if (hit >= 0) {
                selectedJoint = hit;
                m_posingJoint = true;
                update();
                if (onPoseChanged) onPoseChanged();
            }
        }
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!m_dragging || m_twoFinger) return;
        const QPointF d = e->pos() - m_lastPos;
        m_lastPos = e->pos();

        if (m_posingJoint && selectedJoint >= 0 && selectedJoint < JointCount) {
            JointEuler &je = pose.j[selectedJoint];
            const bool hingeOnly = (selectedJoint == JointForearmL || selectedJoint == JointForearmR
                                    || selectedJoint == JointShinL || selectedJoint == JointShinR);
            if (hingeOnly) {
                je.swing = qBound(0.0, je.swing - d.y() * 0.55 + d.x() * 0.35, 155.0);
            } else {
                je.swing = qBound(-140.0, je.swing - d.y() * 0.50, 165.0);
                if (selectedJoint == JointChest || selectedJoint == JointHead || selectedJoint == JointPelvis) {
                    je.twist = qBound(-85.0, je.twist + d.x() * 0.50, 85.0);
                } else {
                    je.side = qBound(-135.0, je.side + d.x() * 0.50, 135.0);
                }
            }
            update();
            if (onPoseChanged) onPoseChanged();
            return;
        }

        if (dragMode == DragPanCamera || (e->buttons() & Qt::RightButton) || (e->buttons() & Qt::MiddleButton)) {
            Vec3 cp, r, u, f;
            camera.computeBasis(cp, r, u, f);
            const double panScale = camera.dist * 0.0022;
            camera.target = camera.target - r * (d.x() * panScale) + u * (d.y() * panScale);
        } else {
            camera.yawDeg -= d.x() * 0.42;
            camera.pitchDeg = qBound(-75.0, camera.pitchDeg + d.y() * 0.34, 75.0);
        }
        update();
    }

    void mouseReleaseEvent(QMouseEvent *) override
    {
        m_dragging = false;
        m_posingJoint = false;
    }

    void wheelEvent(QWheelEvent *e) override
    {
        const double step = e->angleDelta().y() > 0 ? 0.89 : 1.12;
        camera.dist = qBound(1.3, camera.dist * step, 12.0);
        update();
        e->accept();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        PoseRenderOptions opt;
        opt.showGrid = showGrid;
        opt.skeletonOnly = skeletonOnly;
        opt.selectedJoint = selectedJoint;
        opt.frameAspect = frameAspect;
        paintPose(g, rect().adjusted(2, 2, -2, -2), camera, proportions, pose, opt, m_jointScreen);

        g.setRenderHint(QPainter::Antialiasing, true);
        const QString badge = QStringLiteral("%1 · Junta: %2 · Lente %3 mm")
            .arg(proportions.name, jointDisplayName(selectedJoint))
            .arg(qRound(camera.focalMm));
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
    QPointF m_jointScreen[JointCount];
    QPointF m_lastPos;
    bool m_dragging = false;
    bool m_posingJoint = false;
    bool m_twoFinger = false;
    QPointF m_lastTouchCenter;
    double m_lastTouchSpan = 0.0;
};

} // namespace NanquimPose3d

#endif
