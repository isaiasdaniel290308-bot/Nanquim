/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_HEAD_3D_H
#define NANQUIM_HEAD_3D_H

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
 * Nanquim: Cabeça 3D (Método Loomis / Mangá) + Pescoço, Busto e Luz Direcional.
 *
 * Feita para ajudar a desenhar rostos em qualquer ângulo (plongée, contra-plongée,
 * 3/4, inclinação lateral e torção sobre o ombro) e treinar construção anatômica:
 *  - Esfera craniana com têmporas fatiadas (círculo lateral + cruz de Loomis)
 *  - Planos da face, arco da sobrancelha, pirâmide do nariz, maxilar, queixo e orelhas
 *  - 4 proporções (Clássico/Seinen, Mangá Shonen, Delicado/Shojo, Forte/HQ)
 *  - Luz direcional interativa (mostra onde caem as sombras sob nariz, órbitas e queixo)
 *  - Exporta Rascunho Azul completo OU apenas Esfera + Cruz de Loomis (modo treino)
 */
namespace NanquimHead3d
{

using NanquimScene3d::Vec3;
using NanquimScene3d::dot3;
using NanquimScene3d::cross3;
using NanquimScene3d::norm3;
using NanquimScene3d::Camera;
using NanquimScene3d::ProjectedFrame;
using NanquimScene3d::makeFrame;

struct Proportions {
    QString name;
    double skullWidth = 0.96;   // largura transversal do crânio
    double skullDepth = 1.06;   // profundidade ântero-posterior do crânio
    double sliceX = 0.76;       // corte plano das têmporas (Loomis)
    double jawCornerW = 0.56;   // largura no ângulo da mandíbula (gônio)
    double jawCornerY = -0.78;  // altura do ângulo da mandíbula
    double chinW = 0.19;        // largura da ponta do queixo
    double chinY = -1.24;       // altura do queixo
    double chinZ = 0.78;        // projeção frontal do queixo
    double eyeY = -0.26;        // linha dos olhos
    double eyeSize = 1.0;       // escala vertical da guia dos olhos
    double noseY = -0.62;       // base do nariz (alinha com a base da orelha)
    double noseTipZ = 1.12;     // projeção do nariz
    double mouthY = -0.88;      // linha da boca
    double neckRadius = 0.34;   // grossura do pescoço
    double shoulderW = 1.95;    // largura do busto/ombros
};

inline Proportions presetProportions(int id)
{
    Proportions p;
    if (id == 1) {
        // 1: Mangá Jovem / Shonen
        p.name = QStringLiteral("Mangá Shonen");
        p.skullWidth = 0.98;
        p.sliceX = 0.77;
        p.jawCornerW = 0.50;
        p.jawCornerY = -0.74;
        p.chinW = 0.13;
        p.chinY = -1.16;
        p.chinZ = 0.76;
        p.eyeY = -0.31;
        p.eyeSize = 1.35;
        p.noseY = -0.60;
        p.noseTipZ = 1.07;
        p.mouthY = -0.84;
        p.neckRadius = 0.30;
        p.shoulderW = 1.82;
        return p;
    }
    if (id == 2) {
        // 2: Delicado / Shojo
        p.name = QStringLiteral("Delicado");
        p.skullWidth = 0.95;
        p.sliceX = 0.75;
        p.jawCornerW = 0.45;
        p.jawCornerY = -0.72;
        p.chinW = 0.10;
        p.chinY = -1.10;
        p.chinZ = 0.74;
        p.eyeY = -0.33;
        p.eyeSize = 1.50;
        p.noseY = -0.58;
        p.noseTipZ = 1.04;
        p.mouthY = -0.80;
        p.neckRadius = 0.26;
        p.shoulderW = 1.58;
        return p;
    }
    if (id == 3) {
        // 3: Forte / HQ / Vilão
        p.name = QStringLiteral("Forte / HQ");
        p.skullWidth = 0.98;
        p.sliceX = 0.78;
        p.jawCornerW = 0.68;
        p.jawCornerY = -0.84;
        p.chinW = 0.28;
        p.chinY = -1.30;
        p.chinZ = 0.84;
        p.eyeY = -0.22;
        p.eyeSize = 0.85;
        p.noseY = -0.64;
        p.noseTipZ = 1.16;
        p.mouthY = -0.92;
        p.neckRadius = 0.43;
        p.shoulderW = 2.35;
        return p;
    }
    // 0: Clássico / Seinen (proporção Loomis equilibrada)
    p.name = QStringLiteral("Clássico Loomis");
    return p;
}

struct Pose {
    double headYawDeg = -26.0;   // giro esquerda/direita da cabeça
    double headPitchDeg = -8.0;  // + olha para baixo, - ergue o queixo
    double headRollDeg = 0.0;    // inclinação lateral (tilt)
    double bustYawDeg = -8.0;    // giro independente dos ombros
    double lightYawDeg = 38.0;   // direção horizontal da luz
    double lightPitchDeg = 32.0; // altura da luz (+ luz de cima, - luz dramática de baixo)
};

// Rotaciona ponto da cabeça em torno do pivô cervical (atlas/axis) para nunca soltar do pescoço
inline Vec3 transformHeadPoint(const Vec3 &localPt, const Pose &pose)
{
    const Vec3 pivot(0.0, -0.74, -0.12);
    Vec3 v = localPt - pivot;

    // 1. Roll (inclinação lateral em torno de Z)
    {
        const double r = qDegreesToRadians(pose.headRollDeg);
        const double c = std::cos(r), s = std::sin(r);
        v = Vec3(v.x * c - v.y * s, v.x * s + v.y * c, v.z);
    }
    // 2. Pitch (queixo cima/baixo em torno de X)
    {
        const double p = qDegreesToRadians(pose.headPitchDeg);
        const double c = std::cos(p), s = std::sin(p);
        v = Vec3(v.x, v.y * c - v.z * s, v.y * s + v.z * c);
    }
    // 3. Yaw (giro horizontal em torno de Y)
    {
        const double y = qDegreesToRadians(pose.headYawDeg);
        const double c = std::cos(y), s = std::sin(y);
        v = Vec3(v.x * c + v.z * s, v.y, -v.x * s + v.z * c);
    }
    return pivot + v;
}

inline Vec3 transformBustPoint(const Vec3 &localPt, const Pose &pose)
{
    const double y = qDegreesToRadians(pose.bustYawDeg);
    const double c = std::cos(y), s = std::sin(y);
    return Vec3(localPt.x * c + localPt.z * s, localPt.y, -localPt.x * s + localPt.z * c);
}

struct MeshFace {
    QVector<Vec3> verts;
    Vec3 normal;
    bool structuralEdge = false; // se true, desenha aresta firme entre planos anatômicos
    bool isBust = false;
};

struct GuidePolyline {
    QVector<Vec3> pts;
    bool primary = true;   // linha principal (centro, sobrancelha, têmpora) vs secundária (olhos, boca)
    bool requireFront = true;
};

inline Vec3 craniumPoint(double latRad, double lonRad, const Proportions &pr)
{
    const double cl = std::cos(latRad);
    const double rawX = cl * std::sin(lonRad) * pr.skullWidth;
    const double x = qBound(-pr.sliceX, rawX, pr.sliceX);
    const double y = std::sin(latRad);
    const double z = cl * std::cos(lonRad) * pr.skullDepth;
    return Vec3(x, y, z);
}

inline void buildHeadModel(const Proportions &pr, const Pose &pose,
                           bool showBust, bool loomisOnly,
                           QVector<MeshFace> &faces,
                           QVector<GuidePolyline> &guides)
{
    faces.clear();
    guides.clear();

    auto addHeadFace = [&](const QVector<Vec3> &localVerts, bool structural, bool bust = false) {
        if (localVerts.size() < 3) return;
        MeshFace mf;
        mf.structuralEdge = structural;
        mf.isBust = bust;
        mf.verts.reserve(localVerts.size());
        for (const Vec3 &lv : localVerts) {
            mf.verts.push_back(bust ? transformBustPoint(lv, pose) : transformHeadPoint(lv, pose));
        }
        mf.normal = norm3(cross3(mf.verts[1] - mf.verts[0], mf.verts[2] - mf.verts[0]));
        faces.push_back(mf);
    };

    // 1. Esfera craniana com laterais fatiadas (método Loomis)
    constexpr int NLAT = 12;
    constexpr int NLON = 24;
    for (int i = 0; i < NLAT; ++i) {
        const double lat0 = qDegreesToRadians(-68.0 + (158.0 * i) / NLAT);
        const double lat1 = qDegreesToRadians(-68.0 + (158.0 * (i + 1)) / NLAT);
        for (int j = 0; j < NLON; ++j) {
            const double lon0 = (2.0 * M_PI * j) / NLON;
            const double lon1 = (2.0 * M_PI * (j + 1)) / NLON;
            const Vec3 p00 = craniumPoint(lat0, lon0, pr);
            const Vec3 p10 = craniumPoint(lat0, lon1, pr);
            const Vec3 p11 = craniumPoint(lat1, lon1, pr);
            const Vec3 p01 = craniumPoint(lat1, lon0, pr);
            if (i == NLAT - 1) {
                addHeadFace({p00, p10, p01}, false);
            } else {
                addHeadFace({p00, p10, p11, p01}, false);
            }
        }
    }

    // 2. Pescoço cilíndrico + Busto / Ombros (ajuda a encaixar a cabeça no corpo)
    if (showBust) {
        constexpr int NN = 12;
        const double nrTop = pr.neckRadius * 0.92;
        const double nrBot = pr.neckRadius * 1.08;
        for (int i = 0; i < NN; ++i) {
            const double a0 = (2.0 * M_PI * i) / NN;
            const double a1 = (2.0 * M_PI * (i + 1)) / NN;
            const Vec3 top0 = transformHeadPoint(Vec3(std::sin(a0) * nrTop, -0.68, -0.16 + std::cos(a0) * nrTop), pose);
            const Vec3 top1 = transformHeadPoint(Vec3(std::sin(a1) * nrTop, -0.68, -0.16 + std::cos(a1) * nrTop), pose);
            const Vec3 bot0 = transformBustPoint(Vec3(std::sin(a0) * nrBot, -1.42, -0.10 + std::cos(a0) * nrBot), pose);
            const Vec3 bot1 = transformBustPoint(Vec3(std::sin(a1) * nrBot, -1.42, -0.10 + std::cos(a1) * nrBot), pose);
            MeshFace mf;
            mf.verts = {bot0, bot1, top1, top0};
            mf.normal = norm3(cross3(mf.verts[1] - mf.verts[0], mf.verts[2] - mf.verts[0]));
            mf.structuralEdge = false;
            mf.isBust = true;
            faces.push_back(mf);
        }

        if (!loomisOnly) {
            // Caixa anatômica de trapézio / clavícula / ombros
            const double sw = pr.shoulderW * 0.5;
            const double nw = pr.neckRadius * 1.15;
            const Vec3 cFrontL(-nw, -1.42,  0.22), cFrontR(nw, -1.42,  0.22);
            const Vec3 cBackL (-nw, -1.36, -0.38), cBackR (nw, -1.36, -0.38);
            const Vec3 sFrontL(-sw, -1.62,  0.26), sFrontR(sw, -1.62,  0.26);
            const Vec3 sBackL (-sw, -1.58, -0.38), sBackR (sw, -1.58, -0.38);
            const Vec3 bFrontL(-sw * 0.92, -2.25,  0.32), bFrontR(sw * 0.92, -2.25,  0.32);
            const Vec3 bBackL (-sw * 0.92, -2.25, -0.36), bBackR (sw * 0.92, -2.25, -0.36);

            // Trapézios / topo dos ombros / peito e costas (quads 100% convexos)
            addHeadFace({cFrontL, cFrontR, cBackR, cBackL}, true, true);
            addHeadFace({sFrontL, cFrontL, cBackL, sBackL}, true, true);
            addHeadFace({cFrontR, sFrontR, sBackR, cBackR}, true, true);
            addHeadFace({sFrontL, sFrontR, cFrontR, cFrontL}, false, true);
            addHeadFace({bFrontL, bFrontR, sFrontR, sFrontL}, true, true);
            addHeadFace({sBackR,  sBackL,  cBackL,  cBackR},  false, true);
            addHeadFace({bBackR,  bBackL,  sBackL,  sBackR},  true, true);
            addHeadFace({bBackL,  bFrontL, sFrontL, sBackL}, true, true);
            addHeadFace({bFrontR, bBackR,  sBackR,  sFrontR}, true, true);

            // Guia das clavículas + fúrcula esternal (saboneteira)
            GuidePolyline clav;
            clav.primary = false;
            clav.pts = {
                transformBustPoint(Vec3(-sw * 0.88, -1.58, 0.27), pose),
                transformBustPoint(Vec3(0.0,        -1.52, 0.30), pose),
                transformBustPoint(Vec3( sw * 0.88, -1.58, 0.27), pose)
            };
            guides.push_back(clav);
        }
    }

    // 3. Planos da face, mandíbula, queixo, nariz e orelhas (quando não está em "Só esfera Loomis")
    if (!loomisOnly) {
        const double tx = pr.sliceX;
        const double cw = pr.sliceX * 0.88;
        const double jw = pr.jawCornerW;
        const double chW = pr.chinW;

        const Vec3 browC(0.0,  0.03, pr.skullDepth * 0.98);
        const Vec3 browL(-cw * 0.72, 0.02, pr.skullDepth * 0.76);
        const Vec3 browR( cw * 0.72, 0.02, pr.skullDepth * 0.76);
        const Vec3 tempL(-tx,  0.0,  0.22);
        const Vec3 tempR( tx,  0.0,  0.22);

        const Vec3 cheekL(-cw, -0.36, 0.64);
        const Vec3 cheekR( cw, -0.36, 0.64);
        const Vec3 noseBaseL(-0.20, pr.noseY, 0.86);
        const Vec3 noseBaseR( 0.20, pr.noseY, 0.86);
        const Vec3 mouthC(0.0, pr.mouthY, 0.88);

        const Vec3 jawL(-jw, pr.jawCornerY, 0.05);
        const Vec3 jawR( jw, pr.jawCornerY, 0.05);
        const Vec3 jawRearL(-tx, -0.38, -0.05);
        const Vec3 jawRearR( tx, -0.38, -0.05);

        const Vec3 chinTopL(-chW, pr.mouthY - 0.06, pr.chinZ + 0.04);
        const Vec3 chinTopR( chW, pr.mouthY - 0.06, pr.chinZ + 0.04);
        const Vec3 chinBotL(-chW, pr.chinY, pr.chinZ);
        const Vec3 chinBotR( chW, pr.chinY, pr.chinZ);
        const Vec3 throat(0.0, pr.chinY + 0.08, -0.10);

        // Planos frontais da face (órbitas / maçãs do rosto / maxila / queixo — todos convexos)
        addHeadFace({cheekL, noseBaseL, browC, browL}, true);
        addHeadFace({noseBaseR, cheekR, browR, browC}, true);
        addHeadFace({tempL, cheekL, browL}, true);
        addHeadFace({cheekR, tempR, browR}, true);
        addHeadFace({noseBaseL, mouthC, noseBaseR, browC}, false);
        addHeadFace({cheekL, chinTopL, mouthC, noseBaseL}, true);
        addHeadFace({mouthC, chinTopR, cheekR, noseBaseR}, true);
        addHeadFace({chinTopL, chinTopR, mouthC}, false);
        addHeadFace({chinTopL, chinBotL, chinBotR, chinTopR}, true);

        // Planos laterais da bochecha e mandíbula
        addHeadFace({jawRearL, jawL, cheekL, tempL}, true);
        addHeadFace({tempR, cheekR, jawR, jawRearR}, true);
        addHeadFace({jawL, chinBotL, chinTopL, cheekL}, true);
        addHeadFace({cheekR, chinTopR, chinBotR, jawR}, true);

        // Plano inferior embaixo do queixo (normal voltada para baixo -Y: sombra perfeita!)
        addHeadFace({throat, chinBotR, chinBotL}, true);
        addHeadFace({throat, chinBotL, jawL}, true);
        addHeadFace({throat, jawR, chinBotR}, true);

        // Pirâmide 3D do nariz (dorso + base inferior voltada para baixo -Y)
        const Vec3 glabella(0.0, 0.02, pr.skullDepth * 0.99);
        const Vec3 noseTip(0.0, pr.noseY + 0.07, pr.noseTipZ);
        const Vec3 alarL(-0.15, pr.noseY, 0.87);
        const Vec3 alarR( 0.15, pr.noseY, 0.87);
        addHeadFace({alarL, noseTip, glabella}, true);
        addHeadFace({noseTip, alarR, glabella}, true);
        addHeadFace({alarL, alarR, noseTip}, true);

        // Orelhas simplificadas em cunha C (entre linha da sobrancelha y=0 e base do nariz)
        for (int sgn : {-1, 1}) {
            const double ex = sgn * (tx + 0.01);
            const double exOut = sgn * (tx + 0.09);
            const Vec3 eTop(ex,    0.02,          -0.04);
            const Vec3 eBack(exOut,-0.16,         -0.30);
            const Vec3 eMid(exOut, pr.noseY * 0.72,-0.26);
            const Vec3 eBot(ex,    pr.noseY,      -0.06);
            if (sgn < 0) {
                addHeadFace({eTop, eBack, eMid, eBot}, true);
                addHeadFace({eBack, eTop, eBot, eMid}, true);
            } else {
                addHeadFace({eBot, eMid, eBack, eTop}, true);
                addHeadFace({eMid, eBot, eTop, eBack}, true);
            }
        }
    }

    // 4. Curvas-guia clássicas de Loomis (envuelvem o volume 3D)
    // 4a. Círculo das têmporas + cruz lateral esquerda e direita
    const double rSide = std::sqrt(qMax(0.04, 1.0 - (pr.sliceX / pr.skullWidth) * (pr.sliceX / pr.skullWidth)));
    for (int sgn : {-1, 1}) {
        const double sx = sgn * (pr.sliceX + 0.005);
        GuidePolyline ring;
        ring.primary = true;
        for (int k = 0; k <= 28; ++k) {
            const double a = (2.0 * M_PI * k) / 28;
            ring.pts.push_back(transformHeadPoint(
                Vec3(sx, std::sin(a) * rSide, std::cos(a) * rSide * pr.skullDepth), pose));
        }
        guides.push_back(ring);

        GuidePolyline hCross, vCross;
        hCross.primary = true;
        vCross.primary = true;
        hCross.pts = {
            transformHeadPoint(Vec3(sx, 0.0, -rSide * pr.skullDepth), pose),
            transformHeadPoint(Vec3(sx, 0.0,  rSide * pr.skullDepth), pose)
        };
        vCross.pts = {
            transformHeadPoint(Vec3(sx, -rSide, 0.0), pose),
            transformHeadPoint(Vec3(sx,  rSide, 0.0), pose)
        };
        guides.push_back(hCross);
        guides.push_back(vCross);
    }

    // 4b. Linha central vertical (do topo do crânio até o queixo)
    {
        GuidePolyline centerLine;
        centerLine.primary = true;
        for (int k = 0; k <= 16; ++k) {
            const double deg = 85.0 - (85.0 * k) / 16.0;
            const double rad = qDegreesToRadians(deg);
            centerLine.pts.push_back(transformHeadPoint(
                Vec3(0.0, std::sin(rad), std::cos(rad) * pr.skullDepth + 0.006), pose));
        }
        if (!loomisOnly) {
            centerLine.pts.push_back(transformHeadPoint(Vec3(0.0, pr.noseY + 0.07, pr.noseTipZ + 0.006), pose));
            centerLine.pts.push_back(transformHeadPoint(Vec3(0.0, pr.noseY - 0.02, 0.88), pose));
            centerLine.pts.push_back(transformHeadPoint(Vec3(0.0, pr.mouthY, 0.87), pose));
            centerLine.pts.push_back(transformHeadPoint(Vec3(0.0, pr.chinY, pr.chinZ + 0.006), pose));
        } else {
            for (int k = 1; k <= 8; ++k) {
                const double deg = -(68.0 * k) / 8.0;
                const double rad = qDegreesToRadians(deg);
                centerLine.pts.push_back(transformHeadPoint(
                    Vec3(0.0, std::sin(rad), std::cos(rad) * pr.skullDepth + 0.006), pose));
            }
        }
        guides.push_back(centerLine);
    }

    // 4c. Linha da sobrancelha (equador frontal entre as duas têmporas)
    {
        GuidePolyline browArc;
        browArc.primary = true;
        for (int k = -10; k <= 10; ++k) {
            const double lon = qDegreesToRadians(k * 6.5);
            Vec3 p = craniumPoint(0.0, lon, pr);
            p.z += 0.006;
            browArc.pts.push_back(transformHeadPoint(p, pose));
        }
        guides.push_back(browArc);
    }

    // 4d. Guias de olhos (com fenda amendoada para sentir o escorço 3/4) e boca
    if (!loomisOnly) {
        GuidePolyline eyeLine;
        eyeLine.primary = false;
        const double zEye = 0.79;
        eyeLine.pts = {
            transformHeadPoint(Vec3(-pr.sliceX * 0.85, pr.eyeY, 0.56), pose),
            transformHeadPoint(Vec3(-0.34,             pr.eyeY, zEye), pose),
            transformHeadPoint(Vec3( 0.0,              pr.eyeY, zEye + 0.06), pose),
            transformHeadPoint(Vec3( 0.34,             pr.eyeY, zEye), pose),
            transformHeadPoint(Vec3( pr.sliceX * 0.85, pr.eyeY, 0.56), pose)
        };
        guides.push_back(eyeLine);

        // Par de arcos dos olhos (mostra claramente como o olho de trás encurta no 3/4!)
        const double eh = 0.065 * pr.eyeSize;
        for (int sgn : {-1, 1}) {
            const double cx = sgn * 0.33;
            GuidePolyline eyeBox;
            eyeBox.primary = true;
            eyeBox.pts = {
                transformHeadPoint(Vec3(cx - sgn * 0.14, pr.eyeY - eh * 0.2, zEye + 0.02), pose),
                transformHeadPoint(Vec3(cx,              pr.eyeY + eh,       zEye + 0.03), pose),
                transformHeadPoint(Vec3(cx + sgn * 0.15, pr.eyeY - eh * 0.1, zEye - 0.03), pose),
                transformHeadPoint(Vec3(cx,              pr.eyeY - eh * 0.85,zEye + 0.02), pose),
                transformHeadPoint(Vec3(cx - sgn * 0.14, pr.eyeY - eh * 0.2, zEye + 0.02), pose)
            };
            guides.push_back(eyeBox);
        }

        // Linha da boca
        GuidePolyline mouthLine;
        mouthLine.primary = false;
        mouthLine.pts = {
            transformHeadPoint(Vec3(-0.20, pr.mouthY + 0.01, 0.82), pose),
            transformHeadPoint(Vec3( 0.0,  pr.mouthY,        0.87), pose),
            transformHeadPoint(Vec3( 0.20, pr.mouthY + 0.01, 0.82), pose)
        };
        guides.push_back(mouthLine);
    }
}

struct HeadRenderOptions {
    bool showBust = true;
    bool loomisOnly = false;
    bool draftStamp = false;
    bool includeShadowInDraft = false;
    double frameAspect = 0.72;
};

inline void paintHead(QPainter &g, const QRectF &bounds,
                      const Camera &cam, const Proportions &pr, const Pose &pose,
                      const HeadRenderOptions &opt)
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

    // Vetor da luz direcional
    const double lyaw = qDegreesToRadians(pose.lightYawDeg);
    const double lpit = qDegreesToRadians(pose.lightPitchDeg);
    const Vec3 lightDir = norm3(Vec3(std::sin(lyaw) * std::cos(lpit),
                                     std::sin(lpit),
                                     std::cos(lyaw) * std::cos(lpit)));

    QVector<MeshFace> faces;
    QVector<GuidePolyline> guides;
    buildHeadModel(pr, pose, opt.showBust, opt.loomisOnly, faces, guides);

    struct DrawItem {
        QPolygonF poly;
        double depth = 0.0;
        double ndotl = 0.5;
        bool structural = false;
    };
    QVector<DrawItem> drawList;
    drawList.reserve(faces.size());

    for (const MeshFace &mf : faces) {
        const Vec3 toCam = pf.camPos - mf.verts[0];
        if (dot3(mf.normal, toCam) <= 0.0) continue;
        QPolygonF sp;
        double avgZ = 0.0;
        if (!pf.clipPolygon(mf.verts, sp, avgZ)) continue;
        const double nl = dot3(mf.normal, lightDir);
        drawList.push_back({sp, avgZ, nl, mf.structuralEdge});
    }

    std::sort(drawList.begin(), drawList.end(), [](const DrawItem &a, const DrawItem &b) {
        return a.depth > b.depth;
    });

    const QColor blueStrong = opt.draftStamp ? QColor(0x24, 0x72, 0xd6, 240) : QColor(0x25, 0x2f, 0x3d, 235);
    const QColor blueMid    = opt.draftStamp ? QColor(0x46, 0x90, 0xe8, 175) : QColor(0x3b, 0x78, 0xc8, 190);
    const QColor blueSoft   = opt.draftStamp ? QColor(0x6c, 0xac, 0xf2, 110) : QColor(0x78, 0x88, 0x9e, 52);

    // 1. Pinta os volumes 3D ordenados (oclui automaticamente o que fica atrás!)
    for (const DrawItem &di : drawList) {
        const bool inShadow = (di.ndotl < 0.08);
        if (opt.draftStamp) {
            // Limpa linhas traseiras mantendo o fundo transparente
            g.setCompositionMode(QPainter::CompositionMode_Source);
            g.setPen(Qt::NoPen);
            if (opt.includeShadowInDraft && inShadow) {
                g.setBrush(QColor(0x28, 0x76, 0xd8, 46));
            } else {
                g.setBrush(QColor(0, 0, 0, 0));
            }
            g.drawPolygon(di.poly);
            g.setCompositionMode(QPainter::CompositionMode_SourceOver);
        } else {
            // Sombreamento cel-shaded + meio-tom suave para estudo de luz dramática
            QColor fill;
            if (inShadow) {
                const double k = qBound(0.0, -di.ndotl, 1.0);
                fill = QColor(qRound(186 - k * 24), qRound(182 - k * 22), qRound(186 - k * 14));
            } else {
                const double k = qBound(0.0, di.ndotl, 1.0);
                fill = QColor(qRound(218 + k * 30), qRound(213 + k * 29), qRound(204 + k * 28));
            }
            g.setPen(Qt::NoPen);
            g.setBrush(fill);
            g.drawPolygon(di.poly);
        }

        // Arestas dos planos anatômicos (queixo, nariz, orelha, ombros) firmes; malha da esfera bem suave
        g.setPen(QPen(di.structural ? blueStrong : blueSoft,
                      (di.structural ? 1.65 : 0.65) * strokeScale,
                      Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        g.drawPolygon(di.poly);
    }

    // 2. Desenha as linhas-guia de Loomis visíveis para a câmera (cruz, centro, têmporas, olhos)
    const Vec3 headCenter = transformHeadPoint(Vec3(0.0, -0.15, 0.0), pose);
    for (const GuidePolyline &gp : guides) {
        g.setPen(QPen(gp.primary ? blueStrong : blueMid,
                      (gp.primary ? 1.85 : 1.25) * strokeScale,
                      Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        for (int i = 0; i + 1 < gp.pts.size(); ++i) {
            const Vec3 mid = (gp.pts[i] + gp.pts[i + 1]) * 0.5;
            if (gp.requireFront) {
                const Vec3 outNormal = norm3(mid - headCenter);
                const Vec3 toCam = norm3(pf.camPos - mid);
                if (dot3(outNormal, toCam) < -0.08) continue;
            }
            QPointF s0, s1;
            if (pf.clipSegment(gp.pts[i], gp.pts[i + 1], s0, s1)) {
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

class Head3dViewport : public QWidget
{
public:
    enum DragMode { DragHead = 0, DragLight = 1, DragCamera = 2 };

    explicit Head3dViewport(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumSize(460, 380);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setAttribute(Qt::WA_AcceptTouchEvents, true);
        setFocusPolicy(Qt::StrongFocus);
        camera.yawDeg = 0.0;
        camera.pitchDeg = 0.0;
        camera.dist = 5.4;
        camera.focalMm = 50.0;
        camera.target = Vec3(0.0, -0.62, 0.0);
        proportions = presetProportions(0);
    }

    Camera camera;
    Proportions proportions;
    Pose pose;
    DragMode dragMode = DragHead;
    bool showBust = true;
    bool loomisOnly = false;
    bool includeShadowInDraft = false;
    double frameAspect = 0.72;

    std::function<void()> onPoseChanged;

    QImage renderStamp(const QSize &targetSize, bool forceLoomisOnly) const
    {
        QImage img(targetSize, QImage::Format_ARGB32);
        if (img.isNull() || targetSize.width() < 4 || targetSize.height() < 4) return img;
        img.fill(Qt::transparent);
        QPainter g(&img);
        HeadRenderOptions opt;
        opt.showBust = showBust;
        opt.loomisOnly = forceLoomisOnly || loomisOnly;
        opt.draftStamp = true;
        opt.includeShadowInDraft = !opt.loomisOnly && includeShadowInDraft;
        paintHead(g, QRectF(0, 0, targetSize.width(), targetSize.height()), camera, proportions, pose, opt);
        return img;
    }

protected:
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
                        camera.dist = qBound(2.2, camera.dist * (m_lastTouchSpan / span), 14.0);
                        m_lastTouchSpan = span;
                    }
                    const double panScale = camera.dist * 0.0022;
                    camera.target.x -= delta.x() * panScale;
                    camera.target.y += delta.y() * panScale;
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
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!m_dragging || m_twoFinger) return;
        const QPointF d = e->pos() - m_lastPos;
        m_lastPos = e->pos();

        if (dragMode == DragCamera || (e->buttons() & Qt::RightButton) || (e->buttons() & Qt::MiddleButton)) {
            const double panScale = camera.dist * 0.0022;
            camera.target.x -= d.x() * panScale;
            camera.target.y += d.y() * panScale;
        } else if (dragMode == DragLight) {
            pose.lightYawDeg += d.x() * 0.55;
            pose.lightPitchDeg = qBound(-75.0, pose.lightPitchDeg - d.y() * 0.45, 80.0);
        } else {
            pose.headYawDeg = qBound(-88.0, pose.headYawDeg + d.x() * 0.42, 88.0);
            pose.headPitchDeg = qBound(-55.0, pose.headPitchDeg + d.y() * 0.36, 55.0);
        }
        update();
        if (onPoseChanged) onPoseChanged();
    }

    void mouseReleaseEvent(QMouseEvent *) override
    {
        m_dragging = false;
    }

    void wheelEvent(QWheelEvent *e) override
    {
        const double step = e->angleDelta().y() > 0 ? 0.90 : 1.11;
        camera.dist = qBound(2.2, camera.dist * step, 14.0);
        update();
        e->accept();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        HeadRenderOptions opt;
        opt.showBust = showBust;
        opt.loomisOnly = loomisOnly;
        opt.frameAspect = frameAspect;
        paintHead(g, rect().adjusted(2, 2, -2, -2), camera, proportions, pose, opt);

        g.setRenderHint(QPainter::Antialiasing, true);
        const QString badge = QStringLiteral("%1 · Giro %2° · Queixo %3° · Lente %4 mm")
            .arg(proportions.name)
            .arg(qRound(pose.headYawDeg))
            .arg(qRound(-pose.headPitchDeg))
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
    QPointF m_lastPos;
    bool m_dragging = false;
    bool m_twoFinger = false;
    QPointF m_lastTouchCenter;
    double m_lastTouchSpan = 0.0;
};

} // namespace NanquimHead3d

#endif
