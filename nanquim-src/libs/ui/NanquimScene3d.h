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
#include <QHash>
#include <QString>
#include <QStringList>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QElapsedTimer>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include "NanquimTheme.h"
#include "NanquimScene3dGeometry.h"
#include "NanquimCityBuildings.h"
#include "NanquimWallPainter.h"
#include "NanquimGroupPainter.h"
#include "NanquimSceneVehicles.h"
#include "NanquimSceneStreet.h"
#include "NanquimSceneInterior.h"

/**
 * Nanquim: Construtor 3D leve de Cenários e Perspectiva para quadrinhos.
 *
 * Motor 3D próprio em QPainter (zero peso no OpenGL do Krita):
 *  - Câmera real em milímetros (16 mm ultra-amplo até 85 mm tele) + Ângulo Holandês (roll) + Lente Olho de Peixe (5 PF)
 *  - Modo Câmera em 1ª Pessoa (altura do olho 1,65 m / olhar do personagem) + Corte automático de paredes frontais
 *  - Gizmo 3D direto na tela (mover X/Z, elevar Y, esticar altura/andares do prédio e girar com a S Pen)
 *  - Remoção real de linhas ocultas com hierarquia de silhueta externa para quadrinhos + camadas separadas opcionais
 *  - Prédios de Nova York (16 tipos até 110 m / 35 andares, 6 coberturas, detalhes sorteados): NanquimCityBuildings.h
 *  - Móveis paramétricos, árvores volumétricas, postes com fiação em catenária, viaduto elevado e kit urbano de NY
 */
namespace NanquimScene3d
{
inline void buildObjectGeometry(const SceneObject &obj, int idx,
                                QVector<Face3D> &faces, QVector<Edge3D> &edges, QVector<SceneGroup> *groups)
{
    if (obj.kind == KindBuilding) {
        buildCityBuilding(obj, idx, faces, edges, groups);
        return;
    }

    if (obj.kind == KindBox) {
        SceneInterior(obj, idx, faces, edges, groups).block();
        return;
    }
    if (obj.kind == KindWallOpen) {
        SceneInterior(obj, idx, faces, edges, groups).wallOpen();
        return;
    }
    if (obj.kind == KindStairs) {
        SceneInterior(obj, idx, faces, edges, groups).stairs();
        return;
    }
    if (obj.kind == KindCylinder) {
        SceneInterior(obj, idx, faces, edges, groups).cylinder();
        return;
    }
    if (obj.kind == KindRoof) {
        SceneInterior(obj, idx, faces, edges, groups).roof();
        return;
    }
    if (obj.kind == KindRamp) {
        SceneInterior(obj, idx, faces, edges, groups).ramp();
        return;
    }
    if (obj.kind == KindArch) {
        SceneInterior(obj, idx, faces, edges, groups).arch();
        return;
    }
    if (obj.kind == KindDome) {
        SceneInterior(obj, idx, faces, edges, groups).sphere();
        return;
    }
    if (obj.kind == KindVehicle) {
        SceneVehicle(obj, idx, faces, edges, groups).build();
        return;
    }

    if (obj.kind == KindHuman) {
        // Manequim articulado (proporção base 1,70 m, escalável por obj.h):
        // Poses (variant): 0=Em pé, 1=Caminhando, 2=Correndo, 3=Sentado, 4=Agachado, 5=Apontando
        // Silhueta (subParam): 0=Padrão, 1=Esguio, 2=Robusto
        const double sc = obj.h / 1.70;
        const int pose = qBound(0, obj.variant, 5);
        const int build = qBound(0, obj.subParam, 2);
        const double bw = (build == 1) ? 0.84 : (build == 2 ? 1.22 : 1.0);
        const double lw = (build == 1) ? 0.85 : (build == 2 ? 1.18 : 1.0);

        double hipY = 0.86 * sc;
        double torsoPitch = 0.0;
        double lThigh = 0.0, lShin = 0.0;
        double rThigh = 0.0, rShin = 0.0;
        double lArmPitch = 0.0, rArmPitch = 0.0;
        double lArmRoll = 6.0,  rArmRoll = -6.0;

        if (pose == 1) { // Caminhando
            hipY = 0.84 * sc;
            torsoPitch = 5.0;
            lThigh = -24.0; lShin = 16.0;
            rThigh =  22.0; rShin = 10.0;
            lArmPitch = 20.0; rArmPitch = -22.0;
        } else if (pose == 2) { // Correndo / Ação
            hipY = 0.78 * sc;
            torsoPitch = 18.0;
            lThigh = -48.0; lShin = 42.0;
            rThigh =  38.0; rShin = 48.0;
            lArmPitch = 45.0; rArmPitch = -55.0;
            lArmRoll = 12.0;  rArmRoll = -12.0;
        } else if (pose == 3) { // Sentado
            hipY = 0.46 * sc;
            torsoPitch = 4.0;
            lThigh = -86.0; lShin = 86.0;
            rThigh = -86.0; rShin = 86.0;
            lArmPitch = -24.0; rArmPitch = -24.0;
        } else if (pose == 4) { // Agachado
            hipY = 0.56 * sc;
            torsoPitch = 26.0;
            lThigh = -62.0; lShin = 72.0;
            rThigh = -52.0; rShin = 64.0;
            lArmPitch = -35.0; rArmPitch = 18.0;
            lArmRoll = 14.0;   rArmRoll = -14.0;
        } else if (pose == 5) { // Apontando / Conversa
            hipY = 0.86 * sc;
            torsoPitch = 0.0;
            lThigh = -6.0; rThigh = 6.0;
            lArmPitch = -8.0;
            rArmPitch = -88.0;
            rArmRoll = -8.0;
        }

        const double userRaise = qBound(0.0, obj.armRaise, 140.0);
        if (userRaise > 0.5) {
            lArmRoll += userRaise;
            rArmRoll -= userRaise;
        }

        const double thighLen = 0.43 * sc;
        const double shinLen = 0.43 * sc;
        const double legW = 0.135 * sc * lw;
        const double legD = 0.15 * sc * lw;
        const double hipSep = 0.105 * sc * bw;

        auto drawLeg = [&](double sideX, double thighPitch, double shinRelPitch) {
            appendLimbBox(obj, idx, sideX, hipY, 0.0,
                          0.0, -thighLen, 0.0, 0.0, legW, legD,
                          thighPitch, 0.0, 0.0, faces, edges);
            const Vec3 knee = rotateAroundPivot(sideX, hipY, 0.0, 0.0, -thighLen, 0.0, thighPitch, 0.0, 0.0);
            appendLimbBox(obj, idx, knee.x, knee.y, knee.z,
                          0.0, -shinLen, 0.0, 0.0, legW * 0.88, legD * 0.88,
                          thighPitch + shinRelPitch, 0.0, 0.0, faces, edges);
        };
        drawLeg(-hipSep, lThigh, lShin);
        drawLeg( hipSep, rThigh, rShin);

        const double torsoH = 0.56 * sc;
        const double torsoW = 0.40 * sc * bw;
        const double torsoD = 0.21 * sc * bw;
        appendLimbBox(obj, idx, 0.0, hipY, 0.0,
                      0.0, 0.0, torsoH, 0.0, torsoW, torsoD,
                      torsoPitch, 0.0, 0.0, faces, edges);

        const double armLen = 0.54 * sc;
        const double armW = 0.105 * sc * lw;
        const double armD = 0.115 * sc * lw;
        const double shX = (torsoW * 0.5) + armW * 0.55;
        const Vec3 lShoulder = rotateAroundPivot(0.0, hipY, 0.0, -shX, torsoH - 0.06 * sc, 0.0, torsoPitch, 0.0, 0.0);
        const Vec3 rShoulder = rotateAroundPivot(0.0, hipY, 0.0,  shX, torsoH - 0.06 * sc, 0.0, torsoPitch, 0.0, 0.0);
        appendLimbBox(obj, idx, lShoulder.x, lShoulder.y, lShoulder.z,
                      0.0, -armLen, 0.0, 0.0, armW, armD,
                      torsoPitch + lArmPitch, 0.0, lArmRoll, faces, edges);
        appendLimbBox(obj, idx, rShoulder.x, rShoulder.y, rShoulder.z,
                      0.0, -armLen, 0.0, 0.0, armW, armD,
                      torsoPitch + rArmPitch, 0.0, rArmRoll, faces, edges);

        const Vec3 neck = rotateAroundPivot(0.0, hipY, 0.0, 0.0, torsoH + 0.03 * sc, 0.0, torsoPitch, 0.0, 0.0);
        const double headW = 0.20 * sc;
        const double headH = 0.25 * sc;
        const double headD = 0.21 * sc;
        const double hYaw = qBound(-60.0, obj.headYaw, 60.0);
        const double hPitch = qBound(-35.0, obj.headPitch, 35.0) + torsoPitch * 0.35;
        const int headFace = appendLimbBox(obj, idx, neck.x, neck.y, neck.z,
                                           0.0, 0.0, headH, 0.0, headW, headD,
                                           hPitch, hYaw, 0.0, faces, edges);

        const double ez = headD * 0.5 + 0.004;
        const double ey = headH * 0.48;
        auto headPt = [&](double lx, double ly, double lz) -> Vec3 {
            const Vec3 lp = rotateAroundPivot(neck.x, neck.y, neck.z, lx, ly, lz, hPitch, hYaw, 0.0);
            return localToWorld(obj, lp.x, lp.y, lp.z);
        };
        addDetailLine(obj, idx, faces[headFace], headPt(-headW * 0.45, ey, ez), headPt(headW * 0.45, ey, ez), false, edges);
        addDetailLine(obj, idx, faces[headFace], headPt(0.0, headH * 0.06, ez), headPt(0.0, headH * 0.94, ez), true, edges);
        return;
    }

    if (obj.kind == KindFireEscape) {
        SceneStreet(obj, idx, faces, edges, groups).fireEscape();
        return;
    }
    if (obj.kind == KindWaterTower) {
        SceneStreet(obj, idx, faces, edges, groups).waterTower();
        return;
    }
    if (obj.kind == KindBillboard) {
        SceneStreet(obj, idx, faces, edges, groups).billboard();
        return;
    }
    if (obj.kind == KindStreetLamp) {
        SceneStreet(obj, idx, faces, edges, groups).lamp();
        return;
    }
    if (obj.kind == KindCrosswalk) {
        SceneStreet(obj, idx, faces, edges, groups).road();
        return;
    }
    if (obj.kind == KindProp) {
        SceneStreet(obj, idx, faces, edges, groups).prop();
        return;
    }

    if (obj.kind == KindFurniture) {
        SceneInterior(obj, idx, faces, edges, groups).furniture();
        return;
    }
    if (obj.kind == KindTree) {
        SceneStreet(obj, idx, faces, edges, groups).tree();
        return;
    }
    if (obj.kind == KindPowerPole) {
        SceneStreet(obj, idx, faces, edges, groups).powerPole();
        return;
    }
    if (obj.kind == KindViaduct) {
        SceneStreet(obj, idx, faces, edges, groups).viaduct();
        return;
    }
}

// Cache de geometria 3D: evita reconstruir milhares de faces/arestas ao girar ou dar zoom na câmera
struct SceneGeometryCache {
    quint64 signature = 0;
    bool valid = false;
    QVector<Face3D> faces;
    QVector<Edge3D> edges;
    QVector<SceneGroup> groups;

    static quint64 computeSignature(const QVector<SceneObject> &objs)
    {
        quint64 h = 14695981039346656037ULL;
        auto mix = [&](quint64 v) {
            h ^= v;
            h *= 1099511628211ULL;
        };
        auto mixD = [&](double d) {
            mix(static_cast<quint64>(qRound64(d * 10000.0)));
        };
        mix(static_cast<quint64>(objs.size()));
        mix(static_cast<quint64>(sceneDetailLevel()) + 0x5eedULL);
        for (const SceneObject &o : objs) {
            mix(static_cast<quint64>(o.kind));
            mixD(o.x); mixD(o.y); mixD(o.z);
            mixD(o.w); mixD(o.h); mixD(o.d);
            mixD(o.rotY); mixD(o.tiltX);
            mix(static_cast<quint64>(o.variant));
            mix(static_cast<quint64>(o.subParam));
            mix(static_cast<quint64>(o.extraFlag));
            mix(static_cast<quint64>(o.look));
            mixD(o.headYaw); mixD(o.headPitch); mixD(o.armRaise);
        }
        return h;
    }

    void ensureBuilt(const QVector<SceneObject> &objs)
    {
        const quint64 sig = computeSignature(objs);
        if (valid && sig == signature) return;
        faces.clear();
        edges.clear();
        groups.clear();
        for (int i = 0; i < objs.size(); ++i) {
            buildObjectGeometry(objs[i], i, faces, edges, &groups);
        }
        signature = sig;
        valid = true;
    }
};

enum RenderPass {
    PassAll = 0,         // Tudo junto (grade + horizonte + sólidos + sombras)
    PassLinesOnly = 1,   // Somente linhas dos sólidos 3D (sem sombras nem grade)
    PassShadowsOnly = 2, // Somente sombras projetadas e sombreamento de faces
    PassGuidesOnly = 3   // Somente grade, linha do horizonte e pontos de fuga
};

struct RenderOptions {
    bool showGrid = true;
    bool showHorizon = true;
    bool occludeHidden = true;
    bool showShadows = true;      // sombras projetadas no chão e calçadas
    bool showComposition = false; // Regra dos Terços e diagonais de composição no visor
    bool autoCutWalls = true;     // Oculta paredes finas que ficarem bloqueando a frente da câmera
    bool guidesOnly = false;
    RenderPass pass = PassAll;
    bool draftStamp = false;      // true = saída transparente para camada de rascunho do Krita
    bool draftShading = false;    // inclui sombreamento leve + sombras no rascunho exportado
    int draftColorMode = 0;       // 0=Azul, 1=Vermelho, 2=Cinza
    int strokeWeightMode = 1;     // 0=Fino, 1=Médio, 2=Forte
    double sunAzimuthDeg = 38.0;  // direção horizontal do sol (0..360°)
    double sunElevationDeg = 52.0;// altura do sol (12..85°)
    int selectedIndex = -1;
    double frameAspect = 0.0;     // proporção real da página/seleção
    bool interactiveDrag = false; // true apenas durante arraste ativo (restaura qualidade total ao soltar)
    const SceneGeometryCache *geomCache = nullptr;
};

inline void paintScene(QPainter &g, const QRectF &bounds,
                       const Camera &cam, const QVector<SceneObject> &objects,
                       const RenderOptions &opt)
{
    g.save();
    const bool fastDrag = opt.interactiveDrag && !opt.draftStamp;
    g.setRenderHint(QPainter::Antialiasing, !fastDrag);

    const RenderPass activePass = opt.guidesOnly ? PassGuidesOnly : opt.pass;
    const bool drawGuidesLayer = (activePass == PassAll || activePass == PassGuidesOnly);
    const bool drawSolidsLayer = (activePass == PassAll || activePass == PassLinesOnly || activePass == PassShadowsOnly);
    const bool drawLinesPass   = (activePass == PassAll || activePass == PassLinesOnly);
    const bool drawShadowsPass = (activePass == PassAll || activePass == PassShadowsOnly);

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
        QLinearGradient bgGrad(stage.topLeft(), stage.bottomLeft());
        bgGrad.setColorAt(0.0, QColor(0xda, 0xe6, 0xf6));
        bgGrad.setColorAt(0.52, QColor(0xf4, 0xf1, 0xe8));
        bgGrad.setColorAt(1.0, QColor(0xe6, 0xe1, 0xd6));
        g.fillRect(stage, bgGrad);
    }

    g.save();
    g.setClipRect(stage);

    const ProjectedFrame pf = makeFrame(cam, stage);
    const double weightMul = (opt.strokeWeightMode == 0) ? 0.72 : (opt.strokeWeightMode == 2 ? 1.45 : 1.0);
    const double strokeScale = (opt.draftStamp ? qMax(1.0, qMin(stage.width(), stage.height()) / 900.0) : 1.0) * weightMul;

    QColor draftMain(0x22, 0x70, 0xd6, 240);
    QColor draftSub(0x4e, 0x95, 0xe8, 155);
    QColor draftGrid(0x5c, 0xa0, 0xf0, 100);
    QColor draftAxis(0x2e, 0x7c, 0xde, 175);
    QColor draftHoriz(0x19, 0x67, 0xd2, 210);
    QColor draftShade(0x28, 0x76, 0xd8, 64);

    if (opt.draftColorMode == 1) { // Vermelho rascunho
        draftMain  = QColor(0xd2, 0x3b, 0x46, 238);
        draftSub   = QColor(0xe6, 0x6c, 0x75, 155);
        draftGrid  = QColor(0xea, 0x7c, 0x84, 102);
        draftAxis  = QColor(0xd2, 0x3b, 0x46, 175);
        draftHoriz = QColor(0xb8, 0x28, 0x34, 210);
        draftShade = QColor(0xd2, 0x3b, 0x46, 56);
    } else if (opt.draftColorMode == 2) { // Cinza grafite
        draftMain  = QColor(0x36, 0x3a, 0x42, 238);
        draftSub   = QColor(0x64, 0x6a, 0x75, 155);
        draftGrid  = QColor(0x7c, 0x82, 0x8d, 102);
        draftAxis  = QColor(0x46, 0x4c, 0x56, 175);
        draftHoriz = QColor(0x2a, 0x2e, 0x36, 210);
        draftShade = QColor(0x36, 0x3a, 0x42, 60);
    }

    const QColor blueMain = opt.draftStamp ? draftMain  : QColor(0x21, 0x2a, 0x36, 238);
    const QColor blueSub  = opt.draftStamp ? draftSub   : QColor(0x4b, 0x5b, 0x70, 138);
    const QColor gridCol  = opt.draftStamp ? draftGrid  : QColor(0x7c, 0x9c, 0xc8, 108);
    const QColor gridAxis = opt.draftStamp ? draftAxis  : QColor(0x3b, 0x7d, 0xd8, 168);
    const QColor horizCol = opt.draftStamp ? draftHoriz : QColor(0xd9, 0x48, 0x5f, 215);
    const QColor selCol   = NanquimTheme::palette().accent;

    // 1. Céu com recorte geométrico seguro acima do horizonte
    QPointF hLeft, hRight;
    const bool hasHoriz = pf.horizonLine(hLeft, hRight);
    if (!opt.draftStamp && hasHoriz && pf.fisheye <= 0.02) {
        const QPointF skyUp2D(pf.right.y, -pf.up.y);
        const QPointF corners[4] = {stage.topLeft(), stage.topRight(), stage.bottomRight(), stage.bottomLeft()};
        QPolygonF skyPoly;
        for (int i = 0; i < 4; ++i) {
            const QPointF &cur = corners[i];
            const QPointF &prev = corners[(i + 3) % 4];
            const double dCur  = (cur.x()  - hLeft.x()) * skyUp2D.x() + (cur.y()  - hLeft.y()) * skyUp2D.y();
            const double dPrev = (prev.x() - hLeft.x()) * skyUp2D.x() + (prev.y() - hLeft.y()) * skyUp2D.y();
            const bool curIn = dCur >= 0.0;
            const bool prevIn = dPrev >= 0.0;
            if (curIn != prevIn && std::abs(dCur - dPrev) > 1e-6) {
                const double t = -dPrev / (dCur - dPrev);
                skyPoly << (prev + (cur - prev) * t);
            }
            if (curIn) skyPoly << cur;
        }
        g.fillRect(stage, QColor(0xee, 0xea, 0xe0));
        if (skyPoly.size() >= 3) {
            QLinearGradient skyG(stage.topLeft(), QPointF(stage.left(), qBound(stage.top() + 8.0, (hLeft.y() + hRight.y()) * 0.5, stage.bottom())));
            skyG.setColorAt(0.0, QColor(0xc8, 0xdb, 0xf3));
            skyG.setColorAt(0.76, QColor(0xe4, 0xed, 0xf8));
            skyG.setColorAt(1.0, QColor(0xf6, 0xf2, 0xe9));
            g.setPen(Qt::NoPen);
            g.setBrush(skyG);
            g.drawPolygon(skyPoly);
        }
    }

    // 2. Grade métrica de piso
    if (drawGuidesLayer && opt.showGrid) {
        const int R = (cam.dist > 14.0) ? 22 : 16;
        const int step = (R > 16) ? 2 : 1;
        for (int i = -R; i <= R; i += step) {
            const bool major = (i == 0) || (step == 1 ? (i % 5 == 0) : (i % 6 == 0));
            g.setPen(QPen(i == 0 ? gridAxis : gridCol,
                          (major ? 1.48 : 0.88) * strokeScale,
                          Qt::SolidLine, Qt::RoundCap));
            pf.drawWorldSegment(g, Vec3(i, 0.0, -R), Vec3(i, 0.0, R), 10);
            pf.drawWorldSegment(g, Vec3(-R, 0.0, i), Vec3(R, 0.0, i), 10);
        }
    }

    // 3. Linha do horizonte + Pontos de Fuga PF1/PF2/PF3
    if (drawGuidesLayer && opt.showHorizon) {
        QPen hp(horizCol, 1.6 * strokeScale, Qt::DashLine);
        g.setPen(hp);
        if (pf.fisheye > 0.02) {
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
                    if (c.z <= 0.04) { started = false; continue; }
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
                if (activePass == PassGuidesOnly) {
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
            g.drawLine(hLeft, hRight);
        }

        const Vec3 axes[3] = {{1.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, {0.0, 1.0, 0.0}};
        const char *labels[3] = {"PF1", "PF2", "PF3"};
        for (int k = 0; k < 3; ++k) {
            QPointF vp;
            if (!pf.vanishingPoint(axes[k], vp)) continue;
            if (activePass == PassGuidesOnly && k < 2 && pf.fisheye <= 0.10) {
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

    // Vetor do sol configurado pelo usuário
    const double az = qDegreesToRadians(opt.sunAzimuthDeg);
    const double el = qDegreesToRadians(qBound(12.0, opt.sunElevationDeg, 85.0));
    const Vec3 sunDir = norm3(Vec3(std::cos(el) * std::sin(az),
                                   std::sin(el),
                                   std::cos(el) * std::cos(az)));

    // 4. Sólidos 3D + Corte automático de paredes + Sombras projetadas + Fiação catenária + Hierarquia de traço
    if (drawSolidsLayer && !objects.isEmpty()) {
        // Corte automático de paredes finas que ficarem entre a câmera e o centro da cena (ideal para quartos/salas)
        QVector<bool> hiddenWall(objects.size(), false);
        if (opt.autoCutWalls && !cam.firstPerson) {
            const Vec3 viewVec = cam.target - pf.camPos;
            const double viewDist = std::sqrt(dot3(viewVec, viewVec));
            const Vec3 viewDir = norm3(viewVec);
            for (int i = 0; i < objects.size(); ++i) {
                const SceneObject &so = objects[i];
                const bool isThinWall = (so.kind == KindWallOpen)
                    || (so.kind == KindBox && so.h >= 2.0 && (so.d <= 0.40 || so.w <= 0.40) && qMax(so.w, so.d) >= 2.2);
                if (!isThinWall) continue;
                const Vec3 wCenter(so.x, so.y + so.h * 0.5, so.z);
                const Vec3 fromCam = wCenter - pf.camPos;
                const double proj = dot3(fromCam, viewDir);
                if (proj > 0.25 && proj < viewDist - 0.55) {
                    const Vec3 perp = fromCam - viewDir * proj;
                    const double lat = std::sqrt(dot3(perp, perp));
                    if (lat < qMax(so.w, so.d) * 0.52) {
                        hiddenWall[i] = true;
                    }
                }
            }
        }

        QVector<Face3D> localFaces;
        QVector<Edge3D> localEdges;
        QVector<SceneGroup> localGroups;
        const bool useCache = (opt.geomCache && opt.geomCache->valid);
        if (!useCache) {
            for (int i = 0; i < objects.size(); ++i) {
                if (hiddenWall[i]) continue;
                buildObjectGeometry(objects[i], i, localFaces, localEdges, &localGroups);
            }
        }
        const QVector<SceneGroup> &allGroups = useCache ? opt.geomCache->groups : localGroups;
        const QVector<Face3D> &allFaces = useCache ? opt.geomCache->faces : localFaces;
        const QVector<Edge3D> &allEdges = useCache ? opt.geomCache->edges : localEdges;

        auto isGroundSlabObj = [&](int oi) -> bool {
            if (oi < 0 || oi >= objects.size()) return false;
            const SceneObject &so = objects[oi];
            return (so.kind == KindCrosswalk || so.kind == KindBox)
                && so.y >= -0.25 && so.y <= 0.05 && so.h <= 0.28
                && (so.w >= 1.8 || so.d >= 1.8);
        };

        // Monta o path único (WindingFill) das sombras projetadas sobre o chão / calçadas / terraço
        QPainterPath shadowPath;
        const bool drawCastShadows = !fastDrag && drawShadowsPass && opt.showShadows
            && (!opt.draftStamp || opt.draftShading || activePass == PassShadowsOnly)
            && (sunDir.y > 0.15);
        if (drawCastShadows) {
            shadowPath.setFillRule(Qt::WindingFill);
            QVector<Vec3> projVerts;
            for (const Face3D &fc : allFaces) {
                if (fc.objIndex < 0 || fc.objIndex >= objects.size() || hiddenWall[fc.objIndex]) continue;
                const SceneObject &so = objects[fc.objIndex];
                if (fc.linesOnly || isGroundSlabObj(fc.objIndex) || so.y < -0.5) continue;
                if (dot3(fc.normal, sunDir) <= 0.0) continue;
                if (so.kind == KindBuilding && fc.verts.size() >= 3) {
                    // peças miúdas do prédio caem dentro da sombra dele e só pesam no contorno
                    const Vec3 a = cross3(fc.verts[2] - fc.verts[0], fc.verts.last() - fc.verts[1]);
                    if (dot3(a, a) < 4.0) continue; // menos de 1 m²
                }

                const double planeY = (so.y > 0.04 && so.y <= 0.28) ? so.y + 0.003 : 0.003;
                projVerts.clear();
                projVerts.reserve(fc.verts.size());
                bool anyAbove = false;
                for (const Vec3 &v : fc.verts) {
                    const double dy = qMax(0.0, v.y - planeY);
                    if (dy > 0.02) anyAbove = true;
                    const double t = dy / sunDir.y;
                    projVerts.push_back(Vec3(v.x - sunDir.x * t, planeY, v.z - sunDir.z * t));
                }
                if (!anyAbove) continue;
                QPolygonF sp;
                double dummyZ = 0.0;
                if (pf.clipPolygon(projVerts, sp, dummyZ)) {
                    shadowPath.addPolygon(sp);
                }
            }
            // copas e tubos: a sombra de cada tufo é uma elipse deitada, a de cada tubo é uma faixa
            const Vec3 side = norm3(cross3(sunDir, Vec3(0.0, 1.0, 0.0)));
            const Vec3 across = cross3(side, sunDir);
            for (const SceneGroup &gr : allGroups) {
                if (gr.puffs.isEmpty() && gr.limbs.isEmpty()) continue;
                if (gr.objIndex < 0 || gr.objIndex >= objects.size() || hiddenWall[gr.objIndex]) continue;
                const double oy = objects[gr.objIndex].y;
                if (oy < -0.5) continue;
                const double planeY = (oy > 0.04 && oy <= 0.28) ? oy + 0.003 : 0.003;
                auto drop = [&](const Vec3 &p) {
                    const double t = qMax(0.0, p.y - planeY) / sunDir.y;
                    return Vec3(p.x - sunDir.x * t, planeY, p.z - sunDir.z * t);
                };
                QPolygonF sp;
                double dummyZ = 0.0;
                for (const Puff &p : gr.puffs) {
                    projVerts.clear();
                    for (int k = 0; k < 11; ++k) { // sentido igual ao das faces, para as áreas somarem
                        const double a = -2.0 * M_PI * k / 11.0, rr = p.r * (k % 2 ? 0.86 : 1.0);
                        projVerts.push_back(drop(p.c + side * (std::cos(a) * rr) + across * (std::sin(a) * rr)));
                    }
                    if (pf.clipPolygon(projVerts, sp, dummyZ)) shadowPath.addPolygon(sp);
                }
                for (const Limb &l : gr.limbs) {
                    if (qMax(l.ra, l.rb) < 0.012) continue;
                    const Vec3 w = norm3(cross3(l.b - l.a, sunDir));
                    projVerts = {drop(l.a + w * l.ra), drop(l.b + w * l.rb), drop(l.b - w * l.rb), drop(l.a - w * l.ra)};
                    if (pf.clipPolygon(projVerts, sp, dummyZ)) shadowPath.addPolygon(sp);
                }
            }
        }

        struct DrawFace {
            QPolygonF screenPoly;
            double depth = 0.0;
            double shade = 0.8;
            int objIndex = -1;
            int faceIndex = -1;
            bool groundSlab = false;
            int tier = 2; // ordem de desenho: 0 = começa abaixo do piso, 1 = laje de chão, 2 = resto
            int slabTopCm = 0;      // lajes: altura do topo em cm (a mais alta é desenhada por cima)
            double styleDepth = 0.0; // profundidade da face inteira (neblina, espessura e cor não variam por pedaço)
            bool tiled = false;     // pedaço de uma face grande subdividida só para a ordenação
            quint8 border = 0x0F;   // arestas do pedaço que pertencem ao contorno da face original
            Vec3 tv[4];             // cantos do pedaço (3D)
            double u0 = 0.0, u1 = 1e9, v0 = 0.0, v1 = 1e9; // parede: trecho deste pedaço, em metros
            int group = -1;         // objeto montado em peças: vale por todas as faces dele
        };
        QVector<DrawFace> drawFaces;
        drawFaces.reserve(allFaces.size());

        const QRectF cullRect = stage.adjusted(-24.0, -24.0, 24.0, 24.0);
        for (int fi = 0; fi < allFaces.size(); ++fi) {
            const Face3D &fc = allFaces[fi];
            if (fc.objIndex >= 0 && fc.objIndex < hiddenWall.size() && hiddenWall[fc.objIndex]) continue;
            if (fc.group >= 0) continue; // entra pelo grupo, logo abaixo
            const Vec3 toCamVec = pf.camPos - fc.verts[0];
            if ((!fc.linesOnly || fc.oneSided) && dot3(fc.normal, toCamVec) <= 0.0) continue;
            QPolygonF sp;
            double avgZ = 0.0;
            if (!pf.clipPolygon(fc.verts, sp, avgZ)) continue;
            if (!cullRect.intersects(sp.boundingRect())) continue;
            const double nl = qBound(0.0, dot3(fc.normal, sunDir) * 0.54 + 0.46, 1.0);
            const bool slab = isGroundSlabObj(fc.objIndex);
            // Objetos que começam abaixo do piso (skyline do Terraço/Rooftop, y negativo) vão antes das
            // lajes: assim o piso cobre a parte de baixo deles em vez de ser coberto por ela.
            const bool validObj = fc.objIndex >= 0 && fc.objIndex < objects.size();
            const bool belowFloor = !slab && validObj && objects[fc.objIndex].y < -0.25;
            DrawFace base;
            base.screenPoly = sp;
            base.depth = avgZ;
            base.shade = nl;
            base.objIndex = fc.objIndex;
            base.faceIndex = fi;
            base.groundSlab = slab;
            base.tier = belowFloor ? 0 : (slab ? 1 : 2);
            base.slabTopCm = validObj ? qRound((objects[fc.objIndex].y + objects[fc.objIndex].h) * 100.0) : 0;
            base.styleDepth = avgZ;

            // Faces grandes que atravessam muita profundidade (fachadas, calçadas, pisos) são ordenadas
            // em pedaços: pela profundidade média da face inteira elas passavam à frente de objetos mais
            // próximos. O tamanho do pedaço cresce com a distância, então faces longe quase não se dividem.
            int nu = 1, nv = 1;
            if (fc.verts.size() == 4 && !fc.linesOnly && !slab) {
                double z[4];
                double zMin = 1e18;
                for (int k = 0; k < 4; ++k) {
                    z[k] = qMax(ProjectedFrame::NEAR_Z, pf.toCam(fc.verts[k]).z);
                    zMin = qMin(zMin, z[k]);
                }
                const double tileDepth = qMax(1.0, zMin * 0.15);
                const int maxTiles = fastDrag ? 6 : 12;
                nu = qBound(1, int(std::ceil(qMax(std::abs(z[1] - z[0]), std::abs(z[2] - z[3])) / tileDepth)), maxTiles);
                nv = qBound(1, int(std::ceil(qMax(std::abs(z[3] - z[0]), std::abs(z[2] - z[1])) / tileDepth)), maxTiles);
            }
            if (nu * nv == 1) {
                drawFaces.push_back(base);
                continue;
            }
            const Vec3 &q0 = fc.verts[0], &q1 = fc.verts[1], &q2 = fc.verts[2], &q3 = fc.verts[3];
            auto bilerp = [&](double u, double v) -> Vec3 {
                const Vec3 ab = q0 + (q1 - q0) * u;
                const Vec3 dc = q3 + (q2 - q3) * u;
                return ab + (dc - ab) * v;
            };
            // Nas paredes com janelas, o corte vai para a divisa de vão ou de andar mais próxima
            auto snapped = [&](int parts, const QVector<float> &cuts, double length) {
                QVector<double> at{0.0};
                for (int k = 1; k < parts; ++k) {
                    double pos = double(k) / parts;
                    if (fc.wall && !(fc.openings.isEmpty() && fc.reliefs.isEmpty())) {
                        double best = -1.0;
                        for (float c : cuts) {
                            const double q = c / qMax(0.01, length);
                            if (q > 0.01 && q < 0.99 && (best < 0.0 || std::abs(q - pos) < std::abs(best - pos))) best = q;
                        }
                        if (best < 0.0) continue;
                        pos = best;
                    }
                    if (pos > at.last() + 0.005) at.push_back(pos);
                }
                at.push_back(1.0);
                return at;
            };
            const QVector<double> cutU = snapped(nu, fc.cutsU, fc.ww), cutV = snapped(nv, fc.cutsV, fc.wh);
            nu = cutU.size() - 1;
            nv = cutV.size() - 1;
            QVector<Vec3> tile(4);
            for (int iu = 0; iu < nu; ++iu) {
                for (int iv = 0; iv < nv; ++iv) {
                    const double u0 = cutU[iu], u1 = cutU[iu + 1];
                    const double v0 = cutV[iv], v1 = cutV[iv + 1];
                    tile[0] = bilerp(u0, v0);
                    tile[1] = bilerp(u1, v0);
                    tile[2] = bilerp(u1, v1);
                    tile[3] = bilerp(u0, v1);
                    DrawFace part = base;
                    if (!pf.clipPolygon(tile, part.screenPoly, part.depth)) continue;
                    if (!cullRect.intersects(part.screenPoly.boundingRect())) continue;
                    part.tiled = true;
                    part.u0 = u0 * fc.ww; part.u1 = u1 * fc.ww;
                    part.v0 = v0 * fc.wh; part.v1 = v1 * fc.wh;
                    part.border = quint8((iv == 0 ? 0x1 : 0) | (iu == nu - 1 ? 0x2 : 0)
                                       | (iv == nv - 1 ? 0x4 : 0) | (iu == 0 ? 0x8 : 0));
                    for (int k = 0; k < 4; ++k) part.tv[k] = tile[k];
                    drawFaces.push_back(part);
                }
            }
        }

        // Objetos montados em peças: uma caixa cada
        auto groupCorners = [](const SceneGroup &gr, Vec3 *out) {
            for (int k = 0; k < 8; ++k) {
                out[k] = gr.o + gr.ax * (k & 1 ? gr.hi.x : gr.lo.x) + gr.ay * (k & 2 ? gr.hi.y : gr.lo.y) + gr.az * (k & 4 ? gr.hi.z : gr.lo.z);
            }
        };
        for (int gi = 0; gi < allGroups.size(); ++gi) {
            const SceneGroup &gr = allGroups[gi];
            if (gr.parts.isEmpty() || gr.objIndex < 0 || gr.objIndex >= objects.size() || hiddenWall[gr.objIndex]) continue;
            Vec3 c[8];
            groupCorners(gr, c);
            QRectF br;
            double zSum = 0.0;
            int behind = 0;
            for (const Vec3 &p : c) {
                const Vec3 q = pf.toCam(p);
                if (q.z < ProjectedFrame::NEAR_Z) {
                    ++behind;
                    continue;
                }
                zSum += q.z;
                const QPointF sp = pf.camToScreen(q);
                br = br.isNull() ? QRectF(sp, QSizeF(0.01, 0.01)) : br.united(QRectF(sp, QSizeF(0.01, 0.01)));
            }
            if (behind == 8) continue;
            if (behind) br = stage;
            if (!cullRect.intersects(br)) continue;
            DrawFace item;
            item.group = gi;
            item.objIndex = gr.objIndex;
            item.screenPoly = QPolygonF(br);
            item.depth = item.styleDepth = zSum / (8 - behind);
            item.tier = objects[gr.objIndex].y < -0.25 ? 0 : 2;
            drawFaces.push_back(item);
        }

        std::sort(drawFaces.begin(), drawFaces.end(), [](const DrawFace &a, const DrawFace &b) {
            if (a.tier != b.tier) return a.tier < b.tier;
            // Lajes quase no mesmo plano (faixa sobre o asfalto): a de topo mais alto vem por cima
            if (a.tier == 1 && a.slabTopCm != b.slabTopCm) return a.slabTopCm < b.slabTopCm;
            return a.depth > b.depth;
        });

        // Ajuste fino da ordem (camada principal) pelo teste de plano do algoritmo de Newell: quando duas
        // faces se sobrepõem na tela e uma está inteira do lado da câmera do plano da outra, ela é desenhada
        // depois. Resolve peças encostadas em faces grandes (escada de incêndio, marquise, placas) e faces
        // grandes vizinhas, onde só a profundidade média erra. A profundidade decide o resto e desfaz ciclos.
        {
            int t2Begin = 0;
            while (t2Begin < drawFaces.size() && drawFaces[t2Begin].tier < 2) ++t2Begin;
            const int n = drawFaces.size() - t2Begin;
            if (n > 1 && (!fastDrag || n <= 900)) {
                constexpr double kPlaneTol = 0.10; // peças que entram até 10 cm na parede contam como encostadas
                QVector<QRectF> box(n);
                QVector<int> byLeft(n);
                for (int k = 0; k < n; ++k) {
                    const DrawFace &df = drawFaces[t2Begin + k];
                    box[k] = df.screenPoly.boundingRect();
                    byLeft[k] = k;
                    if (df.group >= 0) continue;
                    // cornijas e colunas são pintadas com a parede e passam do contorno dela
                    const Face3D &wf = allFaces[df.faceIndex];
                    if (wf.bulge > 0.05) {
                        const Vec3 out = wf.normal * wf.bulge;
                        for (int q = 0; q < 4; ++q) {
                            const Vec3 c = pf.toCam((df.tiled ? df.tv[q] : wf.verts[q]) + out);
                            if (c.z < ProjectedFrame::NEAR_Z) continue;
                            const QPointF s = pf.camToScreen(c);
                            box[k] |= QRectF(s - QPointF(0.5, 0.5), QSizeF(1.0, 1.0));
                        }
                    }
                }
                std::sort(byLeft.begin(), byLeft.end(), [&](int a, int b) { return box[a].left() < box[b].left(); });
                auto vertsOf = [&](const DrawFace &df, Vec3 *out) -> int {
                    if (df.group >= 0) {
                        groupCorners(allGroups[df.group], out);
                        return 8;
                    }
                    if (df.tiled) {
                        for (int k = 0; k < 4; ++k) out[k] = df.tv[k];
                        return 4;
                    }
                    const QVector<Vec3> &vv = allFaces[df.faceIndex].verts;
                    const int cnt = qMin(vv.size(), 16);
                    for (int k = 0; k < cnt; ++k) out[k] = vv[k];
                    return cnt;
                };
                // +1: 'other' inteira do lado da câmera do plano de 'pl'; -1: inteira do outro lado; 0: indefinido
                auto planeSide = [&](const DrawFace &pl, const DrawFace &other) -> int {
                    Vec3 pv[16], ov[16];
                    const int oc = vertsOf(other, ov);
                    if (pl.group >= 0) {
                        // caixa: basta um dos seis lados dela separar as duas coisas
                        const SceneGroup &gr = allGroups[pl.group];
                        const Vec3 eye = pf.camPos - gr.o;
                        const Vec3 *axis[3] = {&gr.ax, &gr.ay, &gr.az};
                        const double lo[3] = {gr.lo.x, gr.lo.y, gr.lo.z}, hi[3] = {gr.hi.x, gr.hi.y, gr.hi.z};
                        double bestGap = -kPlaneTol;
                        int res = 0;
                        bool clearFront = false, clearBack = false;
                        for (int a = 0; a < 3; ++a) {
                            double mn = 1e18, mx = -1e18;
                            for (int k = 0; k < oc; ++k) {
                                const double d = dot3(ov[k] - gr.o, *axis[a]);
                                mn = qMin(mn, d);
                                mx = qMax(mx, d);
                            }
                            const double e = dot3(eye, *axis[a]);
                            if (mn - hi[a] > -1e-3) (e > hi[a] ? clearFront : clearBack) = true;
                            if (lo[a] - mx > -1e-3) (e < lo[a] ? clearFront : clearBack) = true;
                            if (mn - hi[a] > bestGap) {
                                bestGap = mn - hi[a];
                                res = e > hi[a] ? 1 : -1;
                            }
                            if (lo[a] - mx > bestGap) {
                                bestGap = lo[a] - mx;
                                res = e < lo[a] ? 1 : -1;
                            }
                        }
                        // dois lados separam e discordam: nenhuma das duas consegue tapar a outra
                        return clearFront && clearBack ? 2 : res;
                    }
                    vertsOf(pl, pv);
                    const Vec3 &nrm = allFaces[pl.faceIndex].normal;
                    const double sg = (dot3(nrm, pf.camPos - pv[0]) >= 0.0) ? 1.0 : -1.0;
                    bool allFront = true, allBack = true;
                    double sum = 0.0;
                    for (int k = 0; k < oc; ++k) {
                        const double d = sg * dot3(nrm, ov[k] - pv[0]);
                        sum += d;
                        if (d < -kPlaneTol) allFront = false;
                        if (d > kPlaneTol) allBack = false;
                    }
                    if (allFront && allBack) {
                        const double m = sum / qMax(1, oc);
                        return (m > 0.01) ? 1 : ((m < -0.01) ? -1 : 0);
                    }
                    return allFront ? 1 : (allBack ? -1 : 0);
                };
                QVector<QVector<int>> after(n);
                QVector<int> indeg(n, 0);
                for (int ai = 0; ai < n; ++ai) {
                    const int i = byLeft[ai];
                    for (int bj = ai + 1; bj < n; ++bj) {
                        const int j = byLeft[bj];
                        if (box[j].left() > box[i].right()) break;
                        const QRectF ov = box[i].intersected(box[j]);
                        if (ov.width() <= 0.5 || ov.height() <= 0.5) continue;
                        const DrawFace &fi = drawFaces[t2Begin + i];
                        const DrawFace &fj = drawFaces[t2Begin + j];
                        if (fi.group < 0 && fi.faceIndex == fj.faceIndex) {
                            // Pedaços da mesma parede só se tapam pelos relevos: o mais longe do pé da
                            // câmera na parede vem antes (primeiro por andar, depois por vão)
                            const Face3D &wf = allFaces[fi.faceIndex];
                            if (wf.bulge < 0.01) continue;
                            const Vec3 eye = pf.camPos - wf.wo;
                            const double eu = dot3(eye, wf.wu), ev = dot3(eye, wf.wv);
                            bool iFar;
                            if (fi.v0 >= fj.v1 - 1e-6) iFar = ev < fi.v0;
                            else if (fj.v0 >= fi.v1 - 1e-6) iFar = ev >= fj.v0;
                            else if (fi.u0 >= fj.u1 - 1e-6) iFar = eu < fi.u0;
                            else iFar = eu >= fj.u0;
                            after[iFar ? i : j].push_back(iFar ? j : i);
                            indeg[iFar ? j : i]++;
                            continue;
                        }
                        const int sji = planeSide(fi, fj); // j em relação ao plano de i
                        const int sij = planeSide(fj, fi); // i em relação ao plano de j
                        if (sji == 2 || sij == 2) continue;
                        bool iFirst = (sji == 1 || sij == -1);
                        bool jFirst = (sij == 1 || sji == -1);
                        if (!iFirst && !jFirst && pf.fisheye <= 0.005) {
                            // Faces que se atravessam (coluna entrando no teto, viga no tabuleiro): decide pela
                            // profundidade exata dos dois planos no centro da área sobreposta na tela
                            const QPointF c = ov.center();
                            const Vec3 ray = pf.right * ((c.x() - pf.viewRect.center().x()) / pf.pxPerUnit)
                                           + pf.up * (-(c.y() - pf.viewRect.center().y()) / pf.pxPerUnit) + pf.fwd;
                            auto planeDepth = [&](const DrawFace &df) -> double {
                                if (df.group >= 0) { // entrada do raio na caixa
                                    const SceneGroup &gr = allGroups[df.group];
                                    const Vec3 eye = pf.camPos - gr.o;
                                    const Vec3 *axis[3] = {&gr.ax, &gr.ay, &gr.az};
                                    const double lo[3] = {gr.lo.x, gr.lo.y, gr.lo.z}, hi[3] = {gr.hi.x, gr.hi.y, gr.hi.z};
                                    double t0 = 0.0, t1 = 1e18;
                                    for (int a = 0; a < 3; ++a) {
                                        const double d = dot3(ray, *axis[a]), e = dot3(eye, *axis[a]);
                                        if (std::abs(d) < 1e-9) {
                                            if (e < lo[a] || e > hi[a]) return -1.0;
                                            continue;
                                        }
                                        const double p = (lo[a] - e) / d, q = (hi[a] - e) / d;
                                        t0 = qMax(t0, qMin(p, q));
                                        t1 = qMin(t1, qMax(p, q));
                                    }
                                    return t0 < t1 ? t0 : -1.0;
                                }
                                const Vec3 &nrm = allFaces[df.faceIndex].normal;
                                const Vec3 p0 = df.tiled ? df.tv[0] : allFaces[df.faceIndex].verts[0];
                                const double den = dot3(nrm, ray);
                                if (std::abs(den) < 1e-9) return -1.0;
                                return dot3(nrm, p0 - pf.camPos) / den;
                            };
                            const double zi = planeDepth(fi), zj = planeDepth(fj);
                            if (zi > ProjectedFrame::NEAR_Z && zj > ProjectedFrame::NEAR_Z && std::abs(zi - zj) > 0.01) {
                                iFirst = (zi > zj);
                                jFirst = !iFirst;
                            }
                        }
                        if (iFirst == jFirst) continue; // sem decisão (ou contraditório): fica a profundidade
                        const int first = iFirst ? i : j;
                        const int second = iFirst ? j : i;
                        after[first].push_back(second);
                        indeg[second]++;
                    }
                }
                // Kahn com prioridade na ordem por profundidade (índice menor = mais ao fundo primeiro)
                std::priority_queue<int, std::vector<int>, std::greater<int>> ready;
                for (int k = 0; k < n; ++k) if (indeg[k] == 0) ready.push(k);
                QVector<char> done(n, 0);
                QVector<DrawFace> ordered;
                ordered.reserve(n);
                while (ordered.size() < n) {
                    if (ready.empty()) {
                        // Ciclo: libera a face com menos pendências (desempate pela profundidade)
                        int best = -1;
                        for (int k = 0; k < n; ++k) {
                            if (!done[k] && (best < 0 || indeg[k] < indeg[best])) best = k;
                        }
                        indeg[best] = 0;
                        ready.push(best);
                    }
                    const int k = ready.top();
                    ready.pop();
                    if (done[k]) continue;
                    done[k] = 1;
                    ordered.push_back(drawFaces[t2Begin + k]);
                    for (int w : after[k]) {
                        if (--indeg[w] == 0 && !done[w]) ready.push(w);
                    }
                }
                for (int k = 0; k < n; ++k) drawFaces[t2Begin + k] = ordered[k];
            }
        }

        auto materialColor = [](FaceTone tn, double sh) -> QColor {
            auto c = [](double v) { return qBound(0, qRound(v), 255); };
            switch (tn) {
            case ToneBrickWarm:  return QColor(c(176 + sh * 48), c(154 + sh * 44), c(139 + sh * 38));
            case ToneLimestone:  return QColor(c(196 + sh * 48), c(192 + sh * 46), c(183 + sh * 42));
            case ToneSteelDark:  return QColor(c( 82 + sh * 46), c( 88 + sh * 48), c( 98 + sh * 50));
            case ToneWoodCedar:  return QColor(c(156 + sh * 52), c(126 + sh * 46), c( 96 + sh * 38));
            case ToneTaxiYellow: return QColor(c(224 + sh * 30), c(182 + sh * 42), c( 48 + sh * 40));
            case ToneTaxiGlass:  return QColor(c(112 + sh * 54), c(138 + sh * 58), c(166 + sh * 56));
            case ToneAsphalt:    return QColor(c( 96 + sh * 34), c(100 + sh * 34), c(108 + sh * 36));
            case ToneSidewalk:   return QColor(c(196 + sh * 38), c(194 + sh * 38), c(188 + sh * 36));
            case ToneBillboard:  return QColor(c(232 + sh * 22), c(236 + sh * 18), c(242 + sh * 13));
            case ToneHuman:      return QColor(c(182 + sh * 46), c(208 + sh * 36), c(238 + sh * 15));
            case ToneGlassTower: return QColor(c(142 + sh * 56), c(174 + sh * 52), c(204 + sh * 42));
            case ToneFoliage:    return QColor(c(112 + sh * 52), c(154 + sh * 54), c(108 + sh * 42));
            case ToneBrickRed:   return QColor(c(146 + sh * 52), c( 92 + sh * 38), c( 78 + sh * 32));
            case ToneBrownstone: return QColor(c(116 + sh * 46), c( 84 + sh * 38), c( 68 + sh * 32));
            case ToneBrickWhite: return QColor(c(200 + sh * 48), c(200 + sh * 46), c(194 + sh * 46));
            case ToneBrickTan:   return QColor(c(178 + sh * 48), c(160 + sh * 46), c(130 + sh * 42));
            case ToneIronCream:  return QColor(c(196 + sh * 50), c(188 + sh * 48), c(166 + sh * 46));
            case ToneWindow:     return QColor(c( 58 + sh * 44), c( 74 + sh * 50), c( 92 + sh * 54));
            case ToneDoor:       return QColor(c( 86 + sh * 34), c( 52 + sh * 26), c( 44 + sh * 22));
            case ToneAwningGreen:return QColor(c( 38 + sh * 38), c( 84 + sh * 48), c( 66 + sh * 38));
            case ToneAwningRed:  return QColor(c(142 + sh * 58), c( 44 + sh * 26), c( 42 + sh * 24));
            case ToneCopper:     return QColor(c( 92 + sh * 44), c(138 + sh * 50), c(122 + sh * 46));
            case ToneTar:        return QColor(c(104 + sh * 40), c(102 + sh * 40), c(100 + sh * 40));
            case ToneCurtain:    return QColor(c(206 + sh * 38), c(198 + sh * 38), c(178 + sh * 38));
            case ToneCarRed:     return QColor(c(130 + sh * 78), c( 44 + sh * 30), c( 40 + sh * 28));
            case ToneCarBlue:    return QColor(c( 50 + sh * 50), c( 78 + sh * 60), c(118 + sh * 72));
            case ToneCarGraphite:return QColor(c( 58 + sh * 56), c( 62 + sh * 58), c( 70 + sh * 60));
            case ToneCarWhite:   return QColor(c(190 + sh * 58), c(194 + sh * 55), c(200 + sh * 50));
            case ToneCarGreen:   return QColor(c( 48 + sh * 42), c( 82 + sh * 50), c( 72 + sh * 44));
            case ToneCarSand:    return QColor(c(158 + sh * 58), c(144 + sh * 54), c(120 + sh * 48));
            case ToneRubber:     return QColor(c( 34 + sh * 34), c( 36 + sh * 35), c( 42 + sh * 37));
            case ToneChrome:     return QColor(c(154 + sh * 72), c(162 + sh * 70), c(172 + sh * 66));
            case ToneSignGreen:  return QColor(c( 20 + sh * 22), c( 88 + sh * 40), c( 60 + sh * 30));
            case ToneMailBlue:   return QColor(c( 34 + sh * 36), c( 62 + sh * 50), c(120 + sh * 66));
            case ToneLeafDark:   return QColor(c( 70 + sh * 34), c(110 + sh * 40), c( 78 + sh * 30));
            case ToneLeafLight:  return QColor(c(140 + sh * 50), c(178 + sh * 44), c(112 + sh * 40));
            case ToneBark:       return QColor(c(104 + sh * 48), c( 90 + sh * 44), c( 78 + sh * 40));
            case ToneFabric:     return QColor(c( 92 + sh * 52), c(112 + sh * 54), c(136 + sh * 56));
            case ToneFabricWarm: return QColor(c(160 + sh * 54), c(108 + sh * 46), c( 84 + sh * 38));
            case ToneLinen:      return QColor(c(212 + sh * 36), c(210 + sh * 36), c(204 + sh * 38));
            case ToneFloorWood:  return QColor(c(168 + sh * 48), c(136 + sh * 44), c(102 + sh * 38));
            case ToneTile:       return QColor(c(206 + sh * 42), c(212 + sh * 38), c(212 + sh * 38));
            case ToneBoard:      return QColor(c( 36 + sh * 28), c( 66 + sh * 34), c( 56 + sh * 30));
            case ToneGlow:       return QColor(255, 244, c(196 + sh * 20));
            case ToneOrange:     return QColor(c(206 + sh * 44), c( 98 + sh * 40), c( 34 + sh * 26));
            case ToneRoadWhite:  return QColor(c(208 + sh * 34), c(208 + sh * 33), c(202 + sh * 33));
            case ToneRoadYellow: return QColor(c(206 + sh * 34), c(164 + sh * 32), c( 62 + sh * 26));
            case ToneHole:       return QColor(c( 30 + sh * 18), c( 32 + sh * 18), c( 38 + sh * 20));
            case ToneDayGlass:   return QColor(c(186 + sh * 34), c(212 + sh * 26), c(232 + sh * 18));
            case TonePlaster:    return QColor(c(198 + sh * 46), c(190 + sh * 46), c(172 + sh * 46));
            case ToneWoodDark:   return QColor(c(100 + sh * 44), c( 72 + sh * 36), c( 54 + sh * 30));
            case ToneSoil:       return QColor(c( 92 + sh * 36), c( 76 + sh * 32), c( 62 + sh * 28));
            case TonePavement:   return QColor(c(176 + sh * 42), c(174 + sh * 41), c(168 + sh * 40));
            case ToneRust:       return QColor(c(128 + sh * 46), c( 78 + sh * 34), c( 58 + sh * 28));
            case ToneNeutral:
            default:             return QColor(c(192 + sh * 50), c(189 + sh * 48), c(183 + sh * 46));
            }
        };

        // Com objetos abaixo do piso (skyline do Terraço/Rooftop), as sombras projetadas ficam
        // recortadas na área das lajes, para não vazarem por cima dos prédios lá embaixo.
        bool hasBelowFloor = false;
        QPainterPath floorClip;
        floorClip.setFillRule(Qt::WindingFill);
        if (drawCastShadows) {
            for (const DrawFace &df : drawFaces) {
                if (df.tier == 0) hasBelowFloor = true;
                else if (df.tier == 1) floorClip.addPolygon(df.screenPoly);
            }
        }

        auto emitCastShadows = [&]() {
            if (!drawCastShadows || shadowPath.isEmpty()) return;
            const bool clipToFloor = hasBelowFloor && !floorClip.isEmpty();
            if (clipToFloor) {
                g.save();
                g.setClipPath(floorClip, Qt::IntersectClip);
            }
            g.setPen(Qt::NoPen);
            g.setBrush(opt.draftStamp
                ? QColor(draftShade.red(), draftShade.green(), draftShade.blue(), activePass == PassShadowsOnly ? 68 : 42)
                : QColor(0x20, 0x28, 0x38, 46));
            g.drawPath(shadowPath);
            if (clipToFloor) {
                g.restore();
            }
        };

        if (opt.occludeHidden) {
            bool shadowsDrawn = false;
            QVector<QLineF> batchMain, batchSubtle, batchBright;
            batchMain.reserve(64);
            batchSubtle.reserve(64);
            batchBright.reserve(16);
            const bool rectilinear = (pf.fisheye <= 0.02);
            const double subtleCutDepth = fastDrag ? 16.0 : 44.0;
            // Com a câmera girando, traço de 1 px: o Qt desenha direto, sem montar o contorno de cada linha
            auto softPen = [fastDrag](const QColor &c, double width) {
                return fastDrag ? QPen(c, 1, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin)
                                : QPen(c, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            };
            // inkMul: peças de um grupo têm traço mais leve que a silhueta dele; detPx: pixels por metro, para
            // largar o que não cabe no papel
            auto paintFace = [&](const DrawFace &df, double inkMul, double detPx) {
                const bool isSelObj = (!opt.draftStamp && df.objIndex == opt.selectedIndex);
                const Face3D &srcFace = allFaces[df.faceIndex];
                // Piso, calçada ou asfalto selecionado: só o contorno da face de cima. Tingir uma laje
                // que ocupa a cena inteira e pintar a borda fina dela virava uma faixa colorida enorme
                // (com o destaque vermelho, igual ao eixo X).
                const bool isSel = isSelObj && (!df.groundSlab || srcFace.normal.y > 0.7);
                const bool tintSel = isSelObj && !df.groundSlab;
                const double depthW = qBound(0.56, 1.18 - df.styleDepth * 0.013, 1.15);
                const double fogT   = qBound(0.0, (df.styleDepth - 14.0) / 48.0, 0.46);
                // Pedaços de uma face subdividida: preenchimento sem antialias para não surgir fresta entre eles
                // (o contorno, desenhado com antialias por cima, cobre a borda serrilhada)
                const bool curvedFace = !srcFace.nb.isEmpty(); // superfície curva: emendas internas sem risco e sem fresta
                const bool tileNoAA = (df.tiled || curvedFace) && !fastDrag;
                if (tileNoAA) g.setRenderHint(QPainter::Antialiasing, false);

                if (srcFace.linesOnly) {
                    // grade, corrimão, antena: nada a preencher
                } else if (opt.draftStamp) {
                    g.setCompositionMode(QPainter::CompositionMode_Source);
                    g.setPen(Qt::NoPen);
                    const bool wantFaceShade = drawShadowsPass && (opt.draftShading || activePass == PassShadowsOnly) && df.shade < 0.54;
                    if (wantFaceShade) {
                        const int a = qRound((0.54 - df.shade) * (activePass == PassShadowsOnly ? 195.0 : 145.0));
                        g.setBrush(QColor(draftShade.red(), draftShade.green(), draftShade.blue(), qBound(20, a, 105)));
                    } else {
                        g.setBrush(QColor(0, 0, 0, 0));
                    }
                    g.drawPolygon(df.screenPoly);
                    g.setCompositionMode(QPainter::CompositionMode_SourceOver);
                } else {
                    QColor fill = materialColor(srcFace.tone, df.shade);
                    if (fogT > 0.01) {
                        fill = NanquimTheme::mixColor(fill, skyHaze, fogT);
                    }
                    if (tintSel) {
                        fill = NanquimTheme::mixColor(fill, selCol, 0.28);
                    }
                    g.setPen(Qt::NoPen);
                    g.setBrush(fill);
                    g.drawPolygon(df.screenPoly);
                }
                if (tileNoAA) g.setRenderHint(QPainter::Antialiasing, true);

                // Figuras chapadas (vidros, faixas pintadas, faróis): por cima da cor, por baixo dos traços
                if (!srcFace.decals.isEmpty()) {
                    QPolygonF dp;
                    double dz = 0.0;
                    QVector<P2d> clipWin;
                    if (df.tiled) for (const QPointF &q : df.screenPoly) clipWin.push_back({q.x(), q.y()});
                    for (const Decal &dc : srcFace.decals) {
                        if (!pf.clipPolygon(dc.p, dp, dz)) continue;
                        const QRectF br = dp.boundingRect();
                        const double unit = opt.draftStamp ? strokeScale / weightMul : 1.0;
                        const double size = qMin(br.width(), br.height()) / unit, span = qMax(br.width(), br.height()) / unit;
                        if (span < 2.0 || size < 0.5 || !cullRect.intersects(br)) continue;
                        QPolygonF seen = dp;
                        if (df.tiled) {
                            seen = clipConvex(dp, clipWin);
                            if (seen.size() < 3) continue;
                            g.setRenderHint(QPainter::Antialiasing, false);
                        }
                        g.setPen(Qt::NoPen);
                        if (opt.draftStamp) {
                            const bool dark = drawShadowsPass && (opt.draftShading || activePass == PassShadowsOnly) && df.shade < 0.54;
                            g.setCompositionMode(QPainter::CompositionMode_Source);
                            g.setBrush(dark ? QColor(draftShade.red(), draftShade.green(), draftShade.blue(), qBound(20, qRound((0.54 - df.shade) * 145.0), 105)) : QColor(0, 0, 0, 0));
                            g.drawPolygon(seen);
                            g.setCompositionMode(QPainter::CompositionMode_SourceOver);
                        } else {
                            QColor fill = materialColor(dc.tone, df.shade);
                            if (fogT > 0.01) fill = NanquimTheme::mixColor(fill, skyHaze, fogT);
                            if (tintSel) fill = NanquimTheme::mixColor(fill, selCol, 0.28);
                            g.setBrush(fill);
                            g.drawPolygon(seen);
                        }
                        if (df.tiled && !fastDrag) g.setRenderHint(QPainter::Antialiasing, true);
                        // tinta branca no asfalto não leva contorno na prévia, e na página é só ele que aparece
                        const bool paint = dc.tone == ToneRoadWhite || dc.tone == ToneRoadYellow;
                        if (!drawLinesPass || dc.ink == 0 || size < 2.2 || (paint && !opt.draftStamp)) continue;
                        QColor c = tintSel ? selCol : (dc.ink > 1 ? blueMain : blueSub);
                        if (dc.ink == 1 && !tintSel) c.setAlpha(qMin(255, c.alpha() + 60));
                        if (!tintSel && fogT > 0.05) c.setAlpha(qRound(c.alpha() * (1.0 - fogT * 0.46)));
                        g.setPen(softPen(c, (dc.ink > 1 ? 1.35 : 0.95) * depthW * strokeScale * qBound(0.6, size / 14.0, 1.0)));
                        g.setBrush(Qt::NoBrush);
                        if (!df.tiled) {
                            g.drawPolygon(dp);
                        } else {
                            for (int k = 0; k < dp.size(); ++k) {
                                QPointF p0 = dp[k], p1 = dp[(k + 1) % dp.size()];
                                if (clipLineConvex(p0, p1, clipWin)) g.drawLine(p0, p1);
                            }
                        }
                    }
                }

                // Janelas, vergas e o mais que fica preso na parede, depois dos traços dela
                auto paintAttached = [&]() {
                    if (!srcFace.wall || (srcFace.openings.isEmpty() && srcFace.reliefs.isEmpty())) return;
                    if (detPx * qMax(srcFace.ww, srcFace.wh) < 7.0) return;
                    WallStyle ws;
                    ws.lines = drawLinesPass;
                    ws.stamp = opt.draftStamp;
                    ws.fast = fastDrag;
                    ws.shade = drawShadowsPass && (opt.draftShading || activePass == PassShadowsOnly);
                    ws.unit = opt.draftStamp ? strokeScale / weightMul : 1.0;
                    ws.stroke = depthW * strokeScale;
                    ws.detail = (fastDrag ? 0.28 : 1.0) * (sceneDetailed() ? 1.35 : 0.85);
                    ws.main = tintSel ? selCol : blueMain;
                    ws.sub = tintSel ? selCol : blueSub;
                    if (!tintSel && fogT > 0.05) {
                        ws.main.setAlpha(qRound(ws.main.alpha() * (1.0 - fogT * 0.46)));
                        ws.sub.setAlpha(qRound(ws.sub.alpha() * (1.0 - fogT * 0.46)));
                    }
                    ws.shadeColor = draftShade;
                    ws.glassLine = NanquimTheme::mixColor(QColor(0xc4, 0xd2, 0xe0), skyHaze, fogT);
                    ws.glassLine.setAlpha(150);
                    ws.sun = sunDir;
                    ws.color = [&](FaceTone tn, double sh) {
                        QColor c = materialColor(tn, sh);
                        if (fogT > 0.01) c = NanquimTheme::mixColor(c, skyHaze, fogT);
                        if (tintSel) c = NanquimTheme::mixColor(c, selCol, 0.28);
                        return c;
                    };
                    WallPainter(g, pf, ws, srcFace).paint(df.u0, df.u1, df.v0, df.v1);
                };
                if (!drawLinesPass) {
                    paintAttached();
                    return;
                }

                // Contorno principal com peso encorpado estilo arte-final de HQ
                QColor edgeC = isSel ? selCol : blueMain;
                if (!isSel && fogT > 0.05) {
                    edgeC.setAlpha(qRound(edgeC.alpha() * (1.0 - fogT * 0.40)));
                }
                const double penW = (isSel ? 2.45 : 1.85 * depthW) * strokeScale * inkMul;
                g.setPen(softPen(edgeC, penW));
                g.setBrush(Qt::NoBrush);
                if (srcFace.finish.kind != FinNone && !srcFace.linesOnly && !opt.guidesOnly) {
                    const double unit = opt.draftStamp ? strokeScale / weightMul : 1.0;
                    QColor c = tintSel ? selCol : blueSub;
                    c.setAlpha(qRound(c.alpha() * (fogT > 0.05 ? 1.0 - fogT * 0.5 : 1.0)));
                    paintFinish(g, pf, srcFace, df.screenPoly, unit, softPen(c, 0.80 * depthW * strokeScale), fastDrag,
                                [&](FaceTone tn) {
                                    QColor q = materialColor(tn, df.shade);
                                    return fogT > 0.01 ? NanquimTheme::mixColor(q, skyHaze, fogT) : q;
                                }, opt.draftStamp, df.u0, df.u1, df.v0, df.v1);
                    g.setPen(softPen(edgeC, penW));
                    g.setBrush(Qt::NoBrush);
                }
                if (srcFace.linesOnly) {
                    // sem contorno: só os traços da grade
                } else if (curvedFace) {
                    for (int k = 0; k < srcFace.verts.size(); ++k) {
                        const Vec3 &ea = srcFace.verts[k], &eb = srcFace.verts[(k + 1) % srcFace.verts.size()], &nb = srcFace.nb[k];
                        if (nb.y > 1.5) continue;
                        if (dot3(nb, nb) > 0.5 && dot3(nb, pf.camPos - ea) > 0.0) continue;
                        pf.drawWorldSegment(g, ea, eb, fastDrag ? 3 : 6);
                    }
                } else if (!df.tiled) {
                    g.drawPolygon(df.screenPoly);
                } else {
                    // Só as arestas do pedaço que ficam no contorno da face original (sem grade interna)
                    for (int k = 0; k < 4; ++k) {
                        if (!(df.border & (1 << k))) continue;
                        const Vec3 &ea = df.tv[k];
                        const Vec3 &eb = df.tv[(k + 1) % 4];
                        if (rectilinear) {
                            QPointF s0, s1;
                            if (pf.clipSegment(ea, eb, s0, s1)) g.drawLine(s0, s1);
                        } else {
                            pf.drawWorldSegment(g, ea, eb, fastDrag ? 3 : 6);
                        }
                    }
                }

                // Detalhes internos em lote (batch g.drawLines) para máxima fluidez sem perder detalhes
                QVector<DetailSeg> tileDets;
                if (df.tiled && !srcFace.details.isEmpty()) {
                    // Recorta cada detalhe no pedaço (só pelas arestas internas; o que passa do contorno
                    // da face original continua inteiro, como antes)
                    const Vec3 e1 = norm3(df.tv[1] - df.tv[0]);
                    const Vec3 e2 = norm3(cross3(srcFace.normal, e1));
                    double px[4], py[4];
                    for (int k = 0; k < 4; ++k) {
                        const Vec3 d = df.tv[k] - df.tv[0];
                        px[k] = dot3(d, e1);
                        py[k] = dot3(d, e2);
                    }
                    double area2 = 0.0;
                    for (int k = 0; k < 4; ++k) area2 += px[k] * py[(k + 1) % 4] - px[(k + 1) % 4] * py[k];
                    const double orient = (area2 >= 0.0) ? 1.0 : -1.0;
                    for (const DetailSeg &ds : srcFace.details) {
                        const Vec3 da = ds.a - df.tv[0], db = ds.b - df.tv[0];
                        const double ax = dot3(da, e1), ay = dot3(da, e2);
                        const double bx = dot3(db, e1), by = dot3(db, e2);
                        double t0 = 0.0, t1 = 1.0;
                        bool keep = true;
                        for (int k = 0; k < 4 && keep; ++k) {
                            if (df.border & (1 << k)) continue;
                            const int k2 = (k + 1) % 4;
                            const double ex = px[k2] - px[k], ey = py[k2] - py[k];
                            const double fa = orient * (ex * (ay - py[k]) - ey * (ax - px[k]));
                            const double fb = orient * (ex * (by - py[k]) - ey * (bx - px[k]));
                            const double eps = 1e-7;
                            if (fa < -eps && fb < -eps) { keep = false; break; }
                            if (fa < -eps) t0 = qMax(t0, fa / (fa - fb));
                            else if (fb < -eps) t1 = qMin(t1, fa / (fa - fb));
                        }
                        if (!keep || t1 <= t0) continue;
                        DetailSeg cut = ds;
                        cut.a = ds.a + (ds.b - ds.a) * t0;
                        cut.b = ds.a + (ds.b - ds.a) * t1;
                        tileDets.push_back(cut);
                    }
                }
                const QVector<DetailSeg> &dets = df.tiled ? tileDets : srcFace.details;
                if (!dets.isEmpty()) {
                    if (rectilinear) {
                        batchMain.clear();
                        batchSubtle.clear();
                        batchBright.clear();
                        for (const DetailSeg &ds : dets) {
                            if (ds.subtle && df.styleDepth > subtleCutDepth) continue;
                            if (detPx < 1e8) { // risco que daria menos de 3 px não ajuda em nada
                                const Vec3 dv = ds.b - ds.a;
                                if (dot3(dv, dv) * detPx * detPx < (ds.subtle ? 30.0 : 9.0)) continue;
                            }
                            QPointF s0, s1;
                            if (!pf.clipSegment(ds.a, ds.b, s0, s1)) continue;
                            if (!opt.draftStamp && !tintSel && ds.bright) {
                                batchBright.push_back(QLineF(s0, s1));
                            } else if (ds.subtle) {
                                batchSubtle.push_back(QLineF(s0, s1));
                            } else {
                                batchMain.push_back(QLineF(s0, s1));
                            }
                        }
                        if (!batchMain.isEmpty()) {
                            QColor dc = tintSel ? selCol : blueMain;
                            if (!tintSel && fogT > 0.05) dc.setAlpha(qRound(dc.alpha() * (1.0 - fogT * 0.46)));
                            g.setPen(softPen(dc, 1.25 * depthW * strokeScale * (0.4 + 0.6 * inkMul)));
                            g.drawLines(batchMain.constData(), batchMain.size());
                        }
                        if (!batchSubtle.isEmpty()) {
                            QColor dc = tintSel ? selCol : blueSub;
                            if (!tintSel && fogT > 0.05) dc.setAlpha(qRound(dc.alpha() * (1.0 - fogT * 0.46)));
                            g.setPen(softPen(dc, 0.85 * depthW * strokeScale * (0.4 + 0.6 * inkMul)));
                            g.drawLines(batchSubtle.constData(), batchSubtle.size());
                        }
                        if (!batchBright.isEmpty()) {
                            g.setPen(QPen(QColor(0xf4, 0xf2, 0xea, 225), 1.25 * depthW * strokeScale, Qt::SolidLine, Qt::RoundCap));
                            g.drawLines(batchBright.constData(), batchBright.size());
                        }
                    } else {
                        for (const DetailSeg &ds : dets) {
                            if (ds.subtle && df.styleDepth > subtleCutDepth) continue;
                            QColor dc;
                            if (tintSel) {
                                dc = selCol;
                            } else if (!opt.draftStamp && ds.bright) {
                                dc = QColor(0xf4, 0xf2, 0xea, 225);
                            } else {
                                dc = ds.subtle ? blueSub : blueMain;
                                if (fogT > 0.05) dc.setAlpha(qRound(dc.alpha() * (1.0 - fogT * 0.46)));
                            }
                            const double dw = (ds.subtle ? 0.85 : 1.25) * depthW * strokeScale;
                            g.setPen(softPen(dc, dw));
                            pf.drawWorldSegment(g, ds.a, ds.b, fastDrag ? 3 : 6);
                        }
                    }
                }
                paintAttached();
            };
            for (const DrawFace &df : drawFaces) {
                if (!shadowsDrawn && df.tier == 2) {
                    emitCastShadows();
                    shadowsDrawn = true;
                }
                if (df.group < 0) {
                    paintFace(df, 1.0, 1e9);
                    continue;
                }
                const SceneGroup &gr = allGroups[df.group];
                const bool sel = !opt.draftStamp && gr.objIndex == opt.selectedIndex;
                const double fogT = qBound(0.0, (df.styleDepth - 14.0) / 48.0, 0.46);
                WallStyle gs;
                gs.lines = drawLinesPass;
                gs.stamp = opt.draftStamp;
                gs.fast = fastDrag;
                gs.shade = drawShadowsPass && (opt.draftShading || activePass == PassShadowsOnly);
                gs.unit = opt.draftStamp ? strokeScale / weightMul : 1.0;
                gs.stroke = qBound(0.56, 1.18 - df.styleDepth * 0.013, 1.15) * strokeScale;
                gs.detail = sceneDetailed() ? 1.35 : 0.85;
                gs.main = sel ? selCol : blueMain;
                gs.sub = sel ? selCol : blueSub;
                if (!sel && fogT > 0.05) {
                    gs.main.setAlpha(qRound(gs.main.alpha() * (1.0 - fogT * 0.40)));
                    gs.sub.setAlpha(qRound(gs.sub.alpha() * (1.0 - fogT * 0.46)));
                }
                gs.shadeColor = draftShade;
                gs.sun = sunDir;
                gs.color = [&](FaceTone tn, double sh) {
                    QColor c = materialColor(tn, sh);
                    if (fogT > 0.01) c = NanquimTheme::mixColor(c, skyHaze, fogT);
                    if (sel) c = NanquimTheme::mixColor(c, selCol, 0.28);
                    return c;
                };
                GroupPainter(g, pf, gs, gr, allFaces, cullRect).paint([&](int fi, const QPolygonF &poly, double depth, double inkMul, double detPx) {
                    DrawFace part;
                    part.screenPoly = poly;
                    part.depth = depth;
                    part.styleDepth = df.styleDepth;
                    part.objIndex = gr.objIndex;
                    part.faceIndex = fi;
                    part.shade = qBound(0.0, dot3(allFaces[fi].normal, sunDir) * 0.54 + 0.46, 1.0);
                    paintFace(part, inkMul, detPx);
                });
            }
            if (!shadowsDrawn) {
                emitCastShadows();
            }
        } else {
            emitCastShadows();
            if (drawLinesPass) {
                for (const Edge3D &ed : allEdges) {
                    if (ed.objIndex >= 0 && ed.objIndex < hiddenWall.size() && hiddenWall[ed.objIndex]) continue;
                    const bool isSel = (!opt.draftStamp && ed.objIndex == opt.selectedIndex);
                    g.setPen(QPen(isSel ? selCol : (ed.subtle ? blueSub : blueMain),
                                  (isSel ? 2.2 : (ed.subtle ? 0.90 : 1.45)) * strokeScale,
                                  Qt::SolidLine, Qt::RoundCap));
                    pf.drawWorldSegment(g, ed.a, ed.b, 6);
                }
            }
        }

        // Fiação automática em catenária conectando postes (KindPowerPole) vizinhos até 19 m!
        if (drawLinesPass) {
            QVector<int> poles;
            for (int i = 0; i < objects.size(); ++i) {
                if (objects[i].kind == KindPowerPole) poles.push_back(i);
            }
            if (poles.size() >= 2) {
                g.setPen(QPen(blueMain, 1.25 * strokeScale, Qt::SolidLine, Qt::RoundCap));
                for (int a = 0; a < poles.size(); ++a) {
                    const SceneObject &pa = objects[poles[a]];
                    // Conecta aos 2 postes mais próximos à frente para evitar teia confusa
                    QVector<QPair<double, int>> nbrs;
                    for (int b = a + 1; b < poles.size(); ++b) {
                        const SceneObject &pb = objects[poles[b]];
                        const double dd = std::hypot(pa.x - pb.x, pa.z - pb.z);
                        if (dd >= 1.5 && dd <= 19.0) nbrs.push_back({dd, poles[b]});
                    }
                    std::sort(nbrs.begin(), nbrs.end(), [](const QPair<double,int> &u, const QPair<double,int> &v) { return u.first < v.first; });
                    const int maxLinks = qMin(2, nbrs.size());
                    for (int k = 0; k < maxLinks; ++k) {
                        const SceneObject &pb = objects[nbrs[k].second];
                        const double span = nbrs[k].first;
                        const double sag = qBound(0.28, span * 0.065, 1.15);
                        const double armA = qBound(1.2, pa.w, 3.0) * 0.42;
                        const double armB = qBound(1.2, pb.w, 3.0) * 0.42;
                        const double wireX[3] = {-1.0, 0.0, 1.0};
                        for (int wIdx = 0; wIdx < 3; ++wIdx) {
                            const Vec3 p0 = localToWorld(pa, wireX[wIdx] * armA, pa.h - 0.22, 0.0);
                            const Vec3 p1 = localToWorld(pb, wireX[wIdx] * armB, pb.h - 0.22, 0.0);
                            const int STEPS = fastDrag ? 4 : 8;
                            Vec3 prevW = p0;
                            for (int st = 1; st <= STEPS; ++st) {
                                const double t = double(st) / STEPS;
                                Vec3 curW = p0 + (p1 - p0) * t;
                                curW.y -= 4.0 * sag * t * (1.0 - t);
                                pf.drawWorldSegment(g, prevW, curW, 3);
                                prevW = curW;
                            }
                        }
                    }
                }
            }
        }
    }

    // 5. Guias de Composição (Regra dos Terços + Diagonais Dramáticas no visor)
    if (!opt.draftStamp && opt.showComposition) {
        QPen compPen(QColor(0xee, 0x9b, 0x26, 130), 1.1, Qt::DashLine);
        g.setPen(compPen);
        for (int k = 1; k <= 2; ++k) {
            const double x = stage.left() + stage.width() * k / 3.0;
            const double y = stage.top() + stage.height() * k / 3.0;
            g.drawLine(QPointF(x, stage.top()), QPointF(x, stage.bottom()));
            g.drawLine(QPointF(stage.left(), y), QPointF(stage.right(), y));
        }
        QPen diagPen(QColor(0xee, 0x9b, 0x26, 65), 0.9, Qt::DotLine);
        g.setPen(diagPen);
        g.drawLine(stage.topLeft(), stage.bottomRight());
        g.drawLine(stage.topRight(), stage.bottomLeft());
    }

    g.restore(); // clip stage

    if (!opt.draftStamp) {
        g.setPen(QPen(QColor(0x18, 0x19, 0x1d, 195), 2.0));
        g.setBrush(Qt::NoBrush);
        g.drawRect(stage);
    }

    g.restore();
}

// Auxiliar de criação para presets
inline SceneObject makeObj(ObjectKind kind, const QString &name,
                           double x, double y, double z,
                           double w, double h, double d,
                           double rotY = 0.0, int variant = 0,
                           int subParam = 0, int extraFlag = 0)
{
    SceneObject o;
    o.kind = kind;
    o.name = name;
    o.x = x; o.y = y; o.z = z;
    o.w = w; o.h = h; o.d = d;
    o.rotY = rotY;
    o.variant = variant;
    o.subParam = subParam;
    o.extraFlag = extraFlag;
    return o;
}

// Medidas com que cada tipo de prédio entra na cena (as mais comuns na cidade)
struct CitySpec {
    const char *name;
    double w, d;
    int floors, roof;
    double storey; // altura de um andar
};
inline const CitySpec &citySpec(int style)
{
    static const CitySpec specs[CITY_BUILDING_STYLES] = {
        {"Pós-guerra",       18.0, 16.0, 14, 2, 2.95},
        {"Escritório",       24.0, 20.0, 24, 2, 3.70},
        {"Lojas",            14.0, 14.0,  3, 1, 3.90},
        {"Brownstones",      17.4, 13.0,  4, 1, 3.50},
        {"Torre Art Déco",   24.0, 22.0, 28, 3, 3.60},
        {"Prédio em cunha",  14.0, 26.0, 14, 1, 3.70},
        {"Armazém",          20.0, 18.0,  6, 5, 3.90},
        {"Torre curva",      20.0, 18.0, 24, 2, 3.70},
        {"Cortiço",           7.6, 18.0,  6, 5, 3.10},
        {"Casa",              8.0, 11.0,  2, 4, 3.20},
        {"Ferro fundido",    12.8, 20.0,  6, 5, 4.20},
        {"Garagem",          18.0, 24.0,  5, 0, 3.10},
        {"Pré-guerra",       20.0, 18.0, 13, 5, 3.20},
        {"Torre fina",       12.0, 12.0, 32, 2, 3.40},
        {"Conjunto",         22.0, 22.0, 14, 5, 2.80},
        {"Teatro",           17.0, 26.0,  5, 1, 3.20},
    };
    return specs[qBound(0, style, CITY_BUILDING_STYLES - 1)];
}

inline SceneObject city(int style, double x, double z, double rotY, int floors, int roof, int look, double w, double d, double y = 0.18)
{
    const CitySpec &c = citySpec(style);
    SceneObject o = makeObj(KindBuilding, QString::fromUtf8(c.name), x, y, z, w, qBound(3.0, floors * c.storey, 110.0), d, rotY, style, floors, roof);
    o.look = look;
    return o;
}

// Quarteirão: prédios de tipos e alturas diferentes, encostados e alinhados na calçada (fachadas para +Z)
inline QVector<SceneObject> cityBlock(double x, double z, int seed)
{
    static const int mixes[4][6] = {
        {8, 10, 8, 12, 2, 8},   // Lower East Side
        {3, 12, 3, 0, 8, 2},    // Upper West Side
        {2, 4, 15, 1, 12, 13},  // Midtown
        {10, 6, 10, 8, 11, 6},  // SoHo e DUMBO
    };
    const int *mix = mixes[qAbs(seed) % 4];
    QVector<SceneObject> out;
    double total = 0.0;
    for (int i = 0; i < 6; ++i) total += citySpec(mix[i]).w;
    double u = x - total * 0.5;
    for (int part = 0; part < 1 + int(total / 40.0); ++part) {
        const double len = total / (1 + int(total / 40.0));
        out.push_back(makeObj(KindBox, QStringLiteral("Calçada"), u + len * (part + 0.5), 0.0, z + 2.0, len, 0.18, 4.5));
    }
    for (int i = 0; i < 6; ++i) {
        const CitySpec &c = citySpec(mix[i]);
        const int look = seed * 7 + i * 3 + 1;
        const int floors = qBound(1, c.floors + (look * 5) % 3 - 1, 35);
        out.push_back(city(mix[i], u + c.w * 0.5, z - c.d * 0.5, 0.0, floors, i % 2 ? c.roof : (c.floors < 9 ? 5 : c.roof), look, c.w, c.d));
        u += c.w;
    }
    return out;
}

// Gera as cenas prontas: 0..8 cotidianas, 9..13 e 18..19 cenários de Nova York, 14 o mostruário de prédios,
// 15..17 metrô, rua com fiação e viaduto
inline void loadPreset(int presetId, QVector<SceneObject> &objs, Camera &cam)
{
    objs.clear();
    cam.rollDeg = 0.0;
    cam.fisheye = 0.0;

    // side: -1 = lado esquerdo da rua, 1 = direito. Fachadas alinhadas em x = ±edge, viradas para a rua,
    // uma encostada na outra a partir de zNear e indo para o fundo
    struct Lot { int style, floors, roof, look; double w, d; };
    auto street = [&](int side, double edge, double zNear, std::initializer_list<Lot> lots, double gap = 0.0) {
        for (const Lot &l : lots) {
            objs.push_back(city(l.style, side * (edge + l.d * 0.5), zNear - l.w * 0.5, side < 0 ? 90.0 : -90.0, l.floors, l.roof, l.look, l.w, l.d));
            zNear -= l.w + gap;
        }
    };
    // pista e duas calçadas, em trechos de 40 m
    auto ground = [&](double road, double walk, double zNear, int parts) {
        for (int i = 0; i < parts; ++i) {
            const double z = zNear - 20.0 - 40.0 * i;
            objs.push_back(makeObj(KindCrosswalk, QStringLiteral("Pista"), 0.0, 0.0, z, road, 0.04, 40.0));
            for (double sd : {-1.0, 1.0}) {
                objs.push_back(makeObj(KindBox, QStringLiteral("Calçada"), sd * (road + walk) * 0.5, 0.0, z, walk, 0.18, 40.0));
            }
        }
    };

    if (presetId == 9) {
        // 9: Avenida de Midtown: paredão de prédios dos dois lados, do sobrado de lojas ao arranha-céu
        cam.yawDeg = 7.0; cam.pitchDeg = -9.0; cam.dist = 17.0; cam.focalMm = 21.0;
        cam.target = {0.6, 4.3, -6.0};
        ground(14.0, 4.5, 20.0, 2);
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa pedestre"),  0.0, 0.03,  4.6, 13.6,  0.05,  3.6,  0.0));
        street(-1, 11.5, 16.0, {{8, 5, 5, 1, 7.6, 16}, {10, 6, 5, 3, 12.8, 18}, {12, 13, 5, 1, 18, 18}, {4, 28, 3, 2, 24, 22}, {13, 32, 2, 1, 12, 12}});
        street(1, 11.5, 17.0, {{2, 3, 1, 4, 14, 14}, {15, 5, 1, 1, 17, 24}, {0, 14, 2, 2, 18, 16}, {1, 26, 2, 2, 24, 20}, {4, 30, 3, 5, 22, 22}});
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Semáforo NY"),     -7.6, 0.18,  2.2, 4.2,  6.2,  0.24,  0.0));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Poste dir. 1"),     7.6, 0.18, -6.0, 1.6,  6.4,  0.22,180.0));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Poste esq. 2"),    -7.6, 0.18,-16.0, 1.6,  6.4,  0.22,  0.0));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi 1º plano"),   -2.0, 0.04, -1.6, 1.85, 1.52, 4.4,  2.0, 3));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi pista D"),     5.4, 0.04, -5.4, 1.85, 1.52, 4.4,180.0, 3));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Ônibus"),           1.7, 0.04,-15.0, 2.45, 2.95, 9.0,180.0, 1));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi fundo"),      -5.2, 0.04,-12.0, 1.85, 1.52, 4.4,  0.0, 3));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Pedestre faixa"),  -0.6, 0.08,  4.7, 0.45, 1.70, 0.28, 82.0, 1));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Pedestre calçada"), 8.4, 0.18,  1.8, 0.45, 1.70, 0.28,-20.0, 0));
        return;
    }
    if (presetId == 10) {
        // 10: Beco: armazém de um lado, fundos de cortiço com escadas de incêndio do outro
        cam.yawDeg = 5.0; cam.pitchDeg = -10.0; cam.dist = 11.5; cam.focalMm = 19.0; cam.fisheye = 0.14;
        cam.target = {0.2, 3.2, -4.0};
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Asfalto beco"),     0.0, 0.0,  -8.0, 7.0,  0.04, 38.0,  0.0));
        street(-1, 3.4, 9.0, {{6, 5, 5, 3, 20, 12}, {10, 6, 1, 2, 12, 12}});
        objs.push_back(city(8, 3.4 + 7.0,  5.2, 90.0, 6, 5, 2, 7.6, 14.0, 0.0));
        objs.push_back(city(8, 3.4 + 7.0, -2.4, 90.0, 5, 1, 5, 7.6, 14.0, 0.0));
        objs.push_back(city(8, 3.4 + 7.0,-10.0, 90.0, 6, 1, 4, 7.6, 14.0, 0.0));
        objs.push_back(city(10, 3.4 + 7.0,-19.0, -90.0, 6, 5, 6, 10.0, 14.0, 0.0));
        objs.push_back(city(12, 0.0, -44.0, 0.0, 14, 5, 3, 24.0, 16.0, 0.0));
        objs.push_back(makeObj(KindFireEscape, QStringLiteral("Esc. inc. dir. 1"), 2.80, 3.3,   3.4, 3.0, 15.0,  1.00,-90.0));
        objs.push_back(makeObj(KindFireEscape, QStringLiteral("Esc. inc. dir. 2"), 2.80, 3.3, -10.0, 3.0, 15.0,  1.00,-90.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Caçamba lixo"),     2.10, 0.04, -3.2, 1.55, 1.22, 2.45, -3.0));
        objs.push_back(makeObj(KindRoof,       QStringLiteral("Tampa caçamba"),    2.10, 1.26, -3.2, 1.60, 0.22, 2.48, -3.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Caixote G"),       -2.60, 1.00, -2.2, 0.95, 0.85, 0.95, 14.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Caixote P"),       -2.62, 1.85, -2.2, 0.65, 0.58, 0.65, -8.0));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Personagem"),       0.30, 0.04, -0.6, 0.45, 1.70, 0.28, -8.0, 1));
        return;
    }
    if (presetId == 11) {
        // 11: Rooftop / Cobertura de NY (caixa d'água em treliça, guarita, HVAC, outdoor, skyline e vigilante agachado na mureta!)
        cam.yawDeg = 28.0; cam.pitchDeg = 6.0; cam.dist = 11.8; cam.focalMm = 22.0;
        cam.target = {0.0, 2.1, -1.2};
        objs.push_back(makeObj(KindBox,        QStringLiteral("Piso cobertura"),   0.0, 0.0,   0.0,11.4,  0.18,11.4,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Parapeito Norte"),  0.0, 0.18, -5.5,11.4,  0.98, 0.36,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Pingadeira N"),     0.0, 1.16, -5.5,11.5,  0.10, 0.46,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Parapeito Oeste"), -5.5, 0.18,  0.0, 0.36, 0.98,11.0,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Pingadeira O"),    -5.5, 1.16,  0.0, 0.46, 0.10,11.1,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Parapeito Leste"),  5.5, 0.18,  0.0, 0.36, 0.98,11.0,  0.0));
        objs.push_back(makeObj(KindWaterTower, QStringLiteral("Caixa d'água NY"), -3.1, 0.18, -2.4, 2.7,  5.8,  2.7, 15.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Guarita escada"),  -4.0, 0.18,  2.4, 2.4,  2.85, 2.8,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Laje guarita"),    -4.0, 3.03,  2.4, 2.6,  0.16, 3.0,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Ar-condic. 1"),     3.2, 0.18, -2.4, 1.65, 1.18, 1.25,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Ar-condic. 2"),     1.2, 0.18, -2.6, 1.15, 0.95, 1.05,  0.0));
        objs.push_back(makeObj(KindCylinder,   QStringLiteral("Chaminé ventil."), -0.6, 0.18,  2.8, 0.42, 1.95, 0.42,  0.0));
        objs.push_back(makeObj(KindBillboard,  QStringLiteral("Outdoor telhado"),  3.2, 0.18, -4.9, 4.2,  3.6,  0.24, -12.0));
        // a rua fica 20 m abaixo: vizinhos baixos mostram o telhado, os altos fecham o fundo
        objs.push_back(city(8,  -14.0, -18.0,  90.0,  7, 5, 1,  7.6, 16.0, -20.0));
        objs.push_back(city(8,  -14.0, -25.6,  90.0,  7, 5, 6,  7.6, 16.0, -20.0));
        objs.push_back(city(10,   4.0, -22.0,   0.0,  5, 5, 4, 13.0, 14.0, -20.0));
        objs.push_back(city(12, -30.0, -34.0,  90.0, 12, 5, 2, 20.0, 18.0, -20.0));
        objs.push_back(city(4,    2.0, -62.0,   0.0, 30, 3, 1, 26.0, 24.0, -20.0));
        objs.push_back(city(13, -26.0, -66.0,   0.0, 32, 2, 3, 12.0, 12.0, -20.0));
        objs.push_back(city(1,   27.0, -46.0, -90.0, 24, 2, 2, 24.0, 18.0, -20.0));
        objs.push_back(city(0,   24.0, -14.0, -90.0, 13, 2, 3, 18.0, 16.0, -20.0));
        objs.push_back(city(14, -34.0, -10.0,  90.0, 14, 5, 1, 20.0, 20.0, -20.0));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Vigilante"),       -0.8, 1.26, -5.45,0.45, 1.70, 0.28,180.0, 4));
        return;
    }
    if (presetId == 12) {
        // 12: Esquina de Midtown: quatro faixas, lojas na quina, outdoors, teatro e torres atrás
        cam.yawDeg = 24.0; cam.pitchDeg = -9.0; cam.dist = 15.0; cam.focalMm = 20.0;
        cam.target = {-1.0, 4.2, -1.5};
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Av. Norte-Sul"),    0.0, 0.0, -10.0,14.0,  0.03, 40.0,  0.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Av. fundo"),        0.0, 0.0, -50.0,14.0,  0.03, 40.0,  0.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Rua Leste-Oeste"),  0.0, 0.01,  0.0,14.0,  0.03, 40.0, 90.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa Norte"),      0.0, 0.03, -8.6,13.6,  0.04,  3.0,  0.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa Oeste"),     -8.6, 0.03,  0.0,13.6,  0.04,  3.0, 90.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa Leste"),      8.6, 0.03,  0.0,13.6,  0.04,  3.0,-90.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Calçada NO"),     -26.0, 0.0, -26.0,38.0,  0.18, 38.0,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Calçada NE"),      26.0, 0.0, -26.0,38.0,  0.18, 38.0,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Calçada SO"),     -26.0, 0.0,  26.0,38.0,  0.18, 38.0,  0.0));
        street(-1, 11.5, -11.5, {{4, 27, 3, 4, 24, 24}, {15, 5, 1, 3, 17, 22}, {13, 32, 2, 2, 12, 12}});
        street(1, 11.5, -11.5, {{2, 3, 1, 3, 15, 15}, {1, 25, 2, 1, 24, 20}, {12, 14, 5, 2, 20, 18}});
        objs.push_back(city(15, -24.0, -11.5 - 24.0 - 2.0, 0.0, 5, 1, 5, 17.0, 20.0));
        objs.push_back(city(12, -21.0, 22.0, 90.0, 12, 5, 4, 20.0, 18.0));
        objs.push_back(makeObj(KindBillboard,  QStringLiteral("Outdoor quina"),  -11.0, 7.0, -11.0, 6.4,  4.2,  0.26, 45.0));
        objs.push_back(makeObj(KindBillboard,  QStringLiteral("Painel alto"),    -11.0,13.5, -11.0, 5.8,  5.0,  0.26, 45.0));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Semáforo NO"),     -7.6, 0.18, -7.6, 4.0,  6.0,  0.24,  0.0));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Semáforo NE"),      7.6, 0.18, -7.6, 3.4,  6.0,  0.24,-90.0));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi Av. 1"),      -1.9, 0.04, -3.4, 1.85, 1.52, 4.4,  0.0, 3));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi Rua 2"),       3.4, 0.04, -2.6, 1.85, 1.52, 4.4, 90.0, 3));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Ônibus NY"),       -5.0, 0.04,-17.0, 2.45, 2.95, 9.0,  0.0, 1));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Pedestre 1"),      -8.2, 0.08,  1.4, 0.45, 1.70, 0.28, 10.0, 1));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Pedestre 2"),       2.4, 0.08, -8.4, 0.45, 1.70, 0.28,-90.0, 1));
        return;
    }
    if (presetId == 13) {
        // 13: Voo / Queda entre Prédios (Olho de Peixe 82% + Ângulo Holandês olhando o cânion de arranha-céus!)
        cam.yawDeg = 18.0; cam.pitchDeg = 66.0; cam.rollDeg = -14.0; cam.dist = 25.0; cam.focalMm = 18.0; cam.fisheye = 0.82;
        cam.target = {0.0, 5.0, 0.0};
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Avenida fundo"),    0.0, 0.0, -10.0,14.0,  0.04, 40.0,  0.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa Norte"),      0.0, 0.03, -7.6,13.6,  0.05,  3.0,  0.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa Sul"),        0.0, 0.03,  7.6,13.6,  0.05,  3.0,  0.0));
        street(-1, 8.0, 22.0, {{12, 9, 5, 5, 18, 16}, {4, 26, 3, 3, 24, 22}, {10, 6, 5, 2, 12.8, 18}});
        street(1, 8.0, 25.0, {{1, 22, 2, 4, 22, 20}, {8, 6, 5, 2, 7.6, 16}, {0, 14, 2, 1, 18, 16}, {13, 30, 2, 4, 12, 12}});
        objs.push_back(city(12, 0.0, -42.0, 0.0, 15, 5, 6, 24.0, 16.0, 0.0));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi rua 1"),      -1.7, 0.04, -1.0, 1.85, 1.52, 4.4,  0.0, 3));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi rua 2"),       1.9, 0.04,  2.8, 1.85, 1.52, 4.4,180.0, 3));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi rua 3"),      -1.8, 0.04, -8.5, 1.85, 1.52, 4.4,  4.0, 3));
        SceneObject hero = makeObj(KindHuman,  QStringLiteral("Herói no ar"),      0.2,17.0,   0.2, 0.45, 1.70, 0.28, 25.0, 2);
        hero.armRaise = 65.0;
        objs.push_back(hero);
        return;
    }

    if (presetId == 0) {
        // 0: Quarto / Sala de mangá
        cam.yawDeg = 36.0; cam.pitchDeg = 18.0; cam.dist = 6.6; cam.focalMm = 26.0;
        cam.target = {0.0, 1.15, 0.0};
        objs.push_back(makeObj(KindWallOpen, QStringLiteral("Parede fundo"),  0.0,  0.0, -2.5, 5.0, 2.7, 0.18, 0.0, 0));
        objs.push_back(makeObj(KindWallOpen, QStringLiteral("Parede esq."),  -2.5,  0.0,  0.0, 5.0, 2.7, 0.18, 90.0, 2));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Cama"),         -1.35, 0.0, -1.1, 1.9, 0.52, 1.05, 0.0));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Cabeceira"),    -2.22, 0.0, -1.1, 0.14, 0.95, 1.05, 0.0));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Mesa"),          1.25, 0.0, -1.9, 1.35, 0.76, 0.68, 0.0));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Cadeira"),       1.25, 0.0, -1.1, 0.48, 0.85, 0.48, 0.0));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Estante"),      -2.05, 0.0,  1.2, 0.45, 1.85, 1.10, 0.0));
        objs.push_back(makeObj(KindHuman,    QStringLiteral("Personagem"),    0.15, 0.0,  0.35, 0.45, 1.70, 0.28, -18.0, 0));
        return;
    }
    if (presetId == 1) {
        // 1: Rua / Beco urbano com prédios editáveis e carro
        cam.yawDeg = 18.0; cam.pitchDeg = 6.0; cam.dist = 11.5; cam.focalMm = 24.0;
        cam.target = {0.0, 2.20, -1.5};
        objs.push_back(makeObj(KindBox,      QStringLiteral("Calçada esq."),  -3.6, 0.0,  -5.0, 2.6, 0.16, 30.0, 0.0));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Calçada dir."),   3.6, 0.0,  -5.0, 2.6, 0.16, 30.0, 0.0));
        street(-1, 4.9, 9.0, {{2, 2, 1, 2, 9, 10}, {8, 5, 5, 3, 7.6, 14}, {10, 5, 1, 1, 10, 14}});
        street(1, 4.9, 6.0, {{8, 4, 1, 7, 7.6, 14}, {3, 4, 1, 2, 11.6, 12}, {8, 6, 5, 1, 7.6, 14}});
        objs.push_back(makeObj(KindCylinder, QStringLiteral("Poste"),         -2.4, 0.16,  1.8, 0.22, 4.6, 0.22, 0.0));
        objs.push_back(makeObj(KindVehicle,  QStringLiteral("Carro"),          0.8, 0.0,  -1.8, 1.85, 1.45, 4.2, 0.0, 0));
        objs.push_back(makeObj(KindHuman,    QStringLiteral("Pedestre"),      -2.8, 0.16,  2.8, 0.45, 1.70, 0.28, 12.0, 1));
        return;
    }
    if (presetId == 2) {
        // 2: Corredor / Escola (1 ponto de fuga clássico)
        cam.yawDeg = 4.0; cam.pitchDeg = 4.0; cam.dist = 6.4; cam.focalMm = 26.0;
        cam.target = {0.0, 1.50, -1.5};
        objs.push_back(makeObj(KindWallOpen, QStringLiteral("Parede salas"), -1.7, 0.0, -2.0, 8.5, 2.9, 0.18, 90.0, 0));
        objs.push_back(makeObj(KindWallOpen, QStringLiteral("Janelas dir."),  1.7, 0.0, -2.0, 8.5, 2.9, 0.18, -90.0, 2));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Armários"),     -1.42,0.0,  0.4, 0.42, 1.80, 2.4, 0.0));
        objs.push_back(makeObj(KindHuman,    QStringLiteral("Estudante"),     0.25,0.0,  0.5, 0.45, 1.70, 0.28, 0.0, 1));
        return;
    }
    if (presetId == 3) {
        // 3: Escadaria / Patamar
        cam.yawDeg = -28.0; cam.pitchDeg = 14.0; cam.dist = 8.0; cam.focalMm = 25.0;
        cam.target = {0.0, 1.45, 0.0};
        objs.push_back(makeObj(KindStairs,   QStringLiteral("Escadaria"),     0.0, 0.0,  0.4, 2.4, 2.2, 3.4, 0.0));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Patamar"),       0.0, 0.0, -2.5, 4.2, 2.2, 2.4, 0.0));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Mureta esq."),  -1.3, 0.0,  0.4, 0.22, 2.8, 3.4, 0.0));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Mureta dir."),   1.3, 0.0,  0.4, 0.22, 2.8, 3.4, 0.0));
        objs.push_back(makeObj(KindCylinder, QStringLiteral("Poste topo"),   -1.6, 2.2, -1.5, 0.20, 2.8, 0.20, 0.0));
        objs.push_back(makeObj(KindHuman,    QStringLiteral("Personagem"),    0.0, 2.2, -1.6, 0.45, 1.70, 0.28, 0.0, 0));
        return;
    }
    if (presetId == 4) {
        // 4: Treino de formas base e perspectiva (cubo, cilindro, arco, rampa, escada, árvore e manequim)
        cam.yawDeg = 32.0; cam.pitchDeg = 16.0; cam.dist = 8.4; cam.focalMm = 28.0;
        cam.target = {0.0, 1.3, 0.0};
        objs.push_back(makeObj(KindBox,      QStringLiteral("Cubo 1m"),     -2.2, 0.0,  0.8, 1.0, 1.0, 1.0, 0.0));
        objs.push_back(makeObj(KindCylinder, QStringLiteral("Cilindro"),    -0.5, 0.0,  1.2, 0.9, 1.8, 0.9, 0.0));
        objs.push_back(makeObj(KindRamp,     QStringLiteral("Rampa"),        1.4, 0.0,  1.0, 1.4, 1.2, 1.8, 0.0));
        objs.push_back(makeObj(KindArch,     QStringLiteral("Arco"),        -1.6, 0.0, -2.2, 2.6, 2.8, 0.65, 0.0));
        objs.push_back(makeObj(KindStairs,   QStringLiteral("Escada"),       1.8, 0.0, -2.0, 1.5, 1.6, 2.2, 0.0));
        objs.push_back(makeObj(KindHuman,    QStringLiteral("Manequim"),     0.0, 0.0, -0.2, 0.45, 1.70, 0.28, 12.0, 0));
        return;
    }
    if (presetId == 14) {
        // 14: Mostruário: um prédio de cada tipo, em três fileiras, para treinar silhueta e copiar para outra cena
        cam.yawDeg = 20.0; cam.pitchDeg = 17.0; cam.dist = 110.0; cam.focalMm = 16.0;
        cam.target = {1.0, 34.0, -30.0};
        const int rows[3][6] = {{9, 3, 8, 10, 2, 15}, {6, 11, 14, 12, 0, 5}, {7, 4, 1, 13, -1, -1}};
        double z = 14.0;
        for (int r = 0; r < 3; ++r) {
            double total = 0.0, deep = 0.0;
            for (int st : rows[r]) if (st >= 0) { total += citySpec(st).w + 5.0; deep = qMax(deep, citySpec(st).d); }
            double x = -total * 0.5;
            for (int st : rows[r]) {
                if (st < 0) continue;
                const CitySpec &c = citySpec(st);
                objs.push_back(city(st, x + c.w * 0.5, z - c.d * 0.5, 0.0, c.floors, c.roof, r + 1, c.w, c.d, 0.0));
                x += c.w + 5.0;
            }
            z -= deep + 9.0;
        }
        objs.push_back(makeObj(KindTree,     QStringLiteral("Árvore calçada"),  0.8, 0.0, 18.5, 2.8,  5.2, 2.8, 0.0, 0));
        objs.push_back(makeObj(KindHuman,    QStringLiteral("Escala 1,70m"),   -2.0, 0.0, 18.2, 0.45, 1.70, 0.28, 0.0, 0));
        return;
    }
    if (presetId == 18) {
        // 18: Rua de brownstones: escadarias, árvores e carros estacionados (Harlem, Park Slope)
        cam.yawDeg = 13.0; cam.pitchDeg = -4.0; cam.dist = 13.0; cam.focalMm = 22.0;
        cam.target = {-1.2, 2.9, -5.0};
        ground(9.0, 5.0, 22.0, 2);
        street(-1, 9.5, 14.0, {{3, 4, 1, 3, 17.4, 13}, {3, 4, 1, 8, 23.2, 13}, {3, 5, 1, 5, 17.4, 13}});
        street(1, 9.5, 12.0, {{3, 4, 1, 6, 23.2, 13}, {3, 4, 1, 11, 17.4, 13}, {12, 8, 5, 5, 18, 16}});
        for (int i = 0; i < 4; ++i) {
            objs.push_back(makeObj(KindTree, QStringLiteral("Árvore esq."), -5.2, 0.18, 3.0 - i * 12.0, 4.0, 7.4 + (i % 2), 4.0, 40.0 * i, 0));
            objs.push_back(makeObj(KindTree, QStringLiteral("Árvore dir."),  5.2, 0.18,-4.0 - i * 12.0, 4.2, 8.0 - (i % 2), 4.2, 70.0 * i, 0));
        }
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Carro parado 1"),  -3.4, 0.04, -1.6, 1.85, 1.45, 4.3,  0.0, 0));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Carro parado 2"),  -3.4, 0.04, -7.4, 1.85, 1.50, 4.5,  0.0, 0));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Carro parado 3"),   3.4, 0.04, -9.0, 1.85, 1.45, 4.3,180.0, 0));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi"),             0.3, 0.04,-18.0, 1.85, 1.52, 4.4,  0.0, 3));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Poste"),            4.9, 0.18,  2.0, 1.5,  6.0,  0.22,180.0));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Morador"),         -6.4, 0.18, -0.6, 0.45, 1.70, 0.28, 12.0, 1));
        return;
    }
    if (presetId == 19) {
        // 19: SoHo: ferro fundido dos dois lados e um prédio em cunha fechando a rua
        cam.yawDeg = -6.0; cam.pitchDeg = -8.0; cam.dist = 14.0; cam.focalMm = 23.0;
        cam.target = {0.2, 4.4, -6.0};
        ground(8.4, 3.2, 20.0, 2);
        street(-1, 7.4, 14.0, {{10, 5, 5, 1, 12.8, 18}, {10, 6, 1, 4, 10.4, 18}, {6, 6, 5, 2, 16.5, 18}, {10, 6, 5, 9, 15.2, 18}});
        street(1, 7.4, 13.0, {{10, 6, 5, 7, 15.2, 18}, {8, 5, 5, 3, 7.6, 16}, {10, 5, 1, 5, 12.8, 18}, {10, 6, 5, 12, 15.2, 18}});
        objs.push_back(city(5, 0.0, -62.0, 0.0, 17, 1, 1, 17.0, 26.0, 0.0));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Van de entrega"),  -2.8, 0.04, -9.0, 2.10, 2.40, 5.6,  0.0, 1));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi"),             1.6, 0.04,-14.0, 1.85, 1.52, 4.4,180.0, 3));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Poste"),            4.5, 0.18, -2.0, 1.5,  6.0,  0.22,180.0));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Poste fundo"),     -4.5, 0.18,-20.0, 1.5,  6.0,  0.22,  0.0));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Pedestre 1"),      -5.0, 0.18, -1.2, 0.45, 1.72, 0.28,  8.0, 1));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Pedestre 2"),       1.0, 0.04, -4.6, 0.45, 1.68, 0.28,-60.0, 1));
        return;
    }
    if (presetId == 15) {
        // 15: Estação de Metrô (plataforma, colunas de aço, vagão, trilhos e passageiros — 1 PF clássico)
        cam.yawDeg = 6.0; cam.pitchDeg = 3.0; cam.dist = 9.5; cam.focalMm = 22.0;
        cam.target = {0.0, 1.75, -2.5};
        objs.push_back(makeObj(KindBox,       QStringLiteral("Plataforma"),     -3.0, 0.0, -2.0, 5.2, 1.05, 22.0, 0.0));
        objs.push_back(makeObj(KindCrosswalk, QStringLiteral("Leito trilho"),    2.2, 0.0, -2.0, 5.2, 0.05, 22.0, 0.0));
        objs.push_back(makeObj(KindBox,       QStringLiteral("Parede azulejo"), -5.7, 0.0, -2.0, 0.28, 4.5, 22.0, 0.0));
        objs.push_back(makeObj(KindBox,       QStringLiteral("Parede trilho"),   4.9, 0.0, -2.0, 0.28, 4.5, 22.0, 0.0));
        objs.push_back(makeObj(KindBox,       QStringLiteral("Teto estação"),   -0.4, 4.5, -2.0,10.8, 0.35, 22.0, 0.0));
        for (int p = -2; p <= 2; ++p) {
            objs.push_back(makeObj(KindBox, QStringLiteral("Pilar aço"), -1.4, 1.05, p * 4.2, 0.34, 3.45, 0.34, 0.0));
        }
        objs.push_back(makeObj(KindVehicle,   QStringLiteral("Vagão Metrô 1"),   1.6, 0.08, -1.5, 2.75, 3.25, 11.5, 0.0, 1));
        objs.push_back(makeObj(KindVehicle,   QStringLiteral("Vagão Metrô 2"),   1.6, 0.08,-13.4, 2.75, 3.25, 11.5, 0.0, 1));
        objs.push_back(makeObj(KindFurniture, QStringLiteral("Banco espera"),   -4.4, 1.05,  1.2, 2.2, 0.80, 0.58, 90.0, 4));
        objs.push_back(makeObj(KindHuman,     QStringLiteral("Passageiro 1"),   -2.2, 1.05,  2.2, 0.45, 1.72, 0.28, 70.0, 0));
        objs.push_back(makeObj(KindHuman,     QStringLiteral("Passageiro 2"),   -3.1, 1.05, -2.4, 0.45, 1.66, 0.28, 10.0, 1));
        return;
    }
    if (presetId == 16) {
        // 16: Rua com Fiação (estilo mangá/bairro urbano: postes com fios em catenária, árvores e prédios variados)
        cam.yawDeg = 14.0; cam.pitchDeg = -6.0; cam.dist = 12.8; cam.focalMm = 24.0;
        cam.target = {0.0, 2.6, -2.0};
        objs.push_back(makeObj(KindCrosswalk, QStringLiteral("Rua bairro"),      0.0, 0.0, -4.0, 6.4, 0.04, 24.0, 0.0));
        objs.push_back(makeObj(KindBox,       QStringLiteral("Calçada esq."),   -4.4, 0.0, -4.0, 2.4, 0.16, 24.0, 0.0));
        objs.push_back(makeObj(KindBox,       QStringLiteral("Calçada dir."),    4.4, 0.0, -4.0, 2.4, 0.16, 24.0, 0.0));
        street(-1, 5.6, 9.0, {{9, 2, 4, 1, 7.6, 10}, {2, 2, 1, 5, 9, 10}, {9, 2, 1, 4, 7.0, 10}, {9, 2, 4, 6, 7.6, 10}, {2, 3, 5, 1, 9, 10}}, 0.8);
        street(1, 5.6, 8.0, {{2, 2, 1, 7, 10, 10}, {9, 2, 4, 3, 7.6, 10}, {9, 3, 4, 8, 8.0, 10}, {9, 2, 1, 2, 7.0, 10}}, 0.8);
        objs.push_back(makeObj(KindPowerPole, QStringLiteral("Poste 1"),        -3.5, 0.16,  5.5, 2.0,  7.6, 0.28, 0.0));
        objs.push_back(makeObj(KindPowerPole, QStringLiteral("Poste 2"),        -3.5, 0.16, -3.5, 2.0,  7.6, 0.28, 0.0));
        objs.push_back(makeObj(KindPowerPole, QStringLiteral("Poste 3"),        -3.5, 0.16,-12.5, 2.0,  7.6, 0.28, 0.0));
        objs.push_back(makeObj(KindPowerPole, QStringLiteral("Poste dir."),      3.5, 0.16, -1.0, 1.8,  7.4, 0.28, 0.0));
        objs.push_back(makeObj(KindTree,      QStringLiteral("Árvore dir."),     4.3, 0.16,  4.2, 2.8,  5.0, 2.8, 0.0, 0));
        objs.push_back(makeObj(KindTree,      QStringLiteral("Árvore fundo"),    4.3, 0.16, -8.5, 3.0,  5.4, 3.0, 0.0, 0));
        objs.push_back(makeObj(KindVehicle,   QStringLiteral("Carro rua"),       1.3, 0.04, -2.5, 1.85, 1.45, 4.2, 180.0, 0));
        objs.push_back(makeObj(KindHuman,     QStringLiteral("Estudante"),      -4.1, 0.16,  3.8, 0.45, 1.68, 0.28, 5.0, 1));
        return;
    }
    if (presetId == 17) {
        // 17: Viaduto / Sob os Trilhos Elevados (estilo Chicago / NY / Brooklyn)
        cam.yawDeg = 16.0; cam.pitchDeg = -8.0; cam.dist = 13.5; cam.focalMm = 21.0;
        cam.target = {0.0, 2.9, -2.0};
        objs.push_back(makeObj(KindCrosswalk, QStringLiteral("Avenida"),         0.0, 0.0, -4.0, 9.6, 0.04, 26.0, 0.0));
        objs.push_back(makeObj(KindCrosswalk, QStringLiteral("Faixa pedestre"),  0.0, 0.02, 5.8, 9.2, 0.04,  3.0, 0.0));
        objs.push_back(makeObj(KindBox,       QStringLiteral("Calçada esq."),   -6.6, 0.0, -4.0, 3.6, 0.18, 26.0, 0.0));
        objs.push_back(makeObj(KindBox,       QStringLiteral("Calçada dir."),    6.6, 0.0, -4.0, 3.6, 0.18, 26.0, 0.0));
        objs.push_back(makeObj(KindViaduct,   QStringLiteral("Metrô Elevado"),   0.0, 0.0, -4.0, 7.6, 6.2, 26.0, 0.0));
        street(-1, 8.4, 9.0, {{8, 5, 5, 4, 7.6, 14}, {2, 3, 1, 1, 12, 14}, {8, 6, 1, 6, 7.6, 14}, {14, 14, 5, 2, 20, 20}});
        street(1, 8.4, 9.0, {{2, 3, 1, 6, 13, 14}, {8, 5, 5, 9, 7.6, 14}, {6, 6, 5, 4, 16.5, 16}, {0, 14, 2, 3, 18, 16}});
        objs.push_back(makeObj(KindVehicle,   QStringLiteral("Táxi NY 1"),      -1.6, 0.04,  1.2, 1.85, 1.52, 4.4, 0.0, 3));
        objs.push_back(makeObj(KindVehicle,   QStringLiteral("Táxi NY 2"),       1.8, 0.04, -5.2, 1.85, 1.52, 4.4, 180.0, 3));
        objs.push_back(makeObj(KindStreetLamp,QStringLiteral("Semáforo"),       -5.0, 0.18,  4.2, 2.6,  5.2, 0.24, 0.0));
        objs.push_back(makeObj(KindHuman,     QStringLiteral("Pedestre"),       -5.6, 0.18,  5.6, 0.45, 1.70, 0.28, 40.0, 1));
        return;
    }
    if (presetId == 5) {
        // 5: Sala de aula
        cam.yawDeg = 32.0; cam.pitchDeg = 12.0; cam.dist = 7.4; cam.focalMm = 26.0;
        cam.target = {0.0, 1.20, -0.4};
        objs.push_back(makeObj(KindWallOpen, QStringLiteral("Parede quadro"), 0.0, 0.0, -3.2, 6.4, 3.0, 0.18, 0.0, 1));
        objs.push_back(makeObj(KindWallOpen, QStringLiteral("Parede janela"), -3.2, 0.0, 0.0, 6.4, 3.0, 0.18, 90.0, 2));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Quadro negro"),  0.3, 0.95, -3.08, 3.2, 1.25, 0.08, 0.0));
        objs.push_back(makeObj(KindFurniture,QStringLiteral("Mesa prof."),    0.3, 0.0,  -2.2, 1.25, 0.78, 0.65, 0.0, 0));
        for (int row = 0; row < 2; ++row) {
            for (int col = -1; col <= 1; ++col) {
                const double z = -0.5 + row * 1.45;
                const double x = col * 1.45;
                objs.push_back(makeObj(KindFurniture, QStringLiteral("Carteira"), x, 0.0, z, 0.72, 0.74, 0.52, 0.0, 0));
            }
        }
        objs.push_back(makeObj(KindHuman, QStringLiteral("Aluno sentado"), -1.45, 0.0, -0.05, 0.45, 1.65, 0.28, 180.0, 3));
        objs.push_back(makeObj(KindHuman, QStringLiteral("Professor"),      0.30, 0.0, -1.65, 0.45, 1.75, 0.28, 0.0, 5));
        return;
    }
    if (presetId == 6) {
        // 6: Terraço de escola (mureta + acesso + skyline de prédios ao fundo)
        cam.yawDeg = -34.0; cam.pitchDeg = 9.0; cam.dist = 8.4; cam.focalMm = 24.0;
        cam.target = {0.0, 1.50, -0.5};
        objs.push_back(makeObj(KindBox,      QStringLiteral("Piso terraço"),  0.0, 0.0,  0.0, 7.4, 0.20, 6.4, 0.0));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Mureta fundo"),  0.0, 0.20,-3.1, 7.4, 1.15, 0.22, 0.0));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Mureta esq."),  -3.6, 0.20, 0.0, 0.22, 1.15, 6.4, 0.0));
        objs.push_back(makeObj(KindWallOpen, QStringLiteral("Acesso escada"), 2.2, 0.20, 1.6, 2.6, 2.6, 2.2, 0.0, 1));
        objs.push_back(city(0,  -16.0, -20.0, 0.0,  8, 2, 2, 18.0, 14.0, -14.0));
        objs.push_back(city(8,    1.0, -18.0, 0.0,  5, 5, 3,  7.6, 14.0, -14.0));
        objs.push_back(city(12,  14.0, -26.0, 0.0, 10, 5, 1, 18.0, 16.0, -14.0));
        objs.push_back(city(1,   -6.0, -46.0, 0.0, 16, 2, 3, 22.0, 18.0, -14.0));
        objs.push_back(makeObj(KindHuman,    QStringLiteral("Personagem"),   -0.8, 0.20, -2.2, 0.45, 1.70, 0.28, 165.0, 0));
        return;
    }
    if (presetId == 7) {
        // 7: Cruzamento urbano (esquina dramática com prédios altos)
        cam.yawDeg = 42.0; cam.pitchDeg = -8.0; cam.dist = 15.0; cam.focalMm = 20.0;
        cam.target = {0.0, 4.5, 0.0};
        objs.push_back(city(4,  -17.0, -17.0, 90.0, 24, 3, 6, 22.0, 22.0, 0.0));
        objs.push_back(city(5,   15.0, -21.0,-20.0, 13, 1, 2, 14.0, 26.0, 0.0));
        objs.push_back(city(2,  -14.0,  15.0, 90.0,  3, 1, 8, 16.0, 16.0, 0.0));
        objs.push_back(makeObj(KindVehicle,  QStringLiteral("Carro"),    -1.2, 0.0,  1.2, 1.85, 1.45, 4.2, 0.0, 0));
        objs.push_back(makeObj(KindVehicle,  QStringLiteral("Ônibus"),    2.4, 0.0, -1.6, 2.35, 2.85, 7.2, 90.0, 1));
        objs.push_back(makeObj(KindCylinder, QStringLiteral("Semáforo"), -3.4, 0.0, -3.4, 0.20, 4.8, 0.20, 0.0));
        objs.push_back(makeObj(KindHuman,    QStringLiteral("Pedestre"), -3.0, 0.0, -2.5, 0.45, 1.70, 0.28, 35.0, 1));
        return;
    }
    // 8: Café / Balcão
    cam.yawDeg = 30.0; cam.pitchDeg = 14.0; cam.dist = 6.2; cam.focalMm = 28.0;
    cam.target = {0.0, 1.15, -0.4};
    objs.push_back(makeObj(KindWallOpen,  QStringLiteral("Vitrine rua"),  -2.6, 0.0,  0.0, 5.2, 2.8, 0.18, 90.0, 3));
    objs.push_back(makeObj(KindWallOpen,  QStringLiteral("Parede fundo"),  0.0, 0.0, -2.6, 5.2, 2.8, 0.18, 0.0, 1));
    objs.push_back(makeObj(KindFurniture, QStringLiteral("Balcão"),        0.6, 0.0, -1.2, 3.0, 1.05, 0.65, 0.0, 4));
    objs.push_back(makeObj(KindFurniture, QStringLiteral("Mesa janela"),  -1.6, 0.0,  0.4, 0.90, 0.76, 0.90, 0.0, 0));
    objs.push_back(makeObj(KindCylinder,  QStringLiteral("Banqueta 1"),    0.0, 0.0, -0.35, 0.36, 0.68, 0.36, 0.0));
    objs.push_back(makeObj(KindCylinder,  QStringLiteral("Banqueta 2"),    1.1, 0.0, -0.35, 0.36, 0.68, 0.36, 0.0));
    objs.push_back(makeObj(KindHuman,     QStringLiteral("Atendente"),     0.5, 0.0, -1.95, 0.45, 1.70, 0.28, 0.0, 0));
    objs.push_back(makeObj(KindHuman,     QStringLiteral("Cliente"),      -1.6, 0.0,  1.05, 0.45, 1.68, 0.28, 180.0, 3));
}

// --- Serialização JSON e biblioteca de cenas salvas ---
inline QJsonObject serializeScene(const Camera &cam, const QVector<SceneObject> &objs)
{
    QJsonObject jc;
    jc[QStringLiteral("yaw")] = cam.yawDeg;
    jc[QStringLiteral("pitch")] = cam.pitchDeg;
    jc[QStringLiteral("roll")] = cam.rollDeg;
    jc[QStringLiteral("dist")] = cam.dist;
    jc[QStringLiteral("focal")] = cam.focalMm;
    jc[QStringLiteral("fisheye")] = cam.fisheye;
    jc[QStringLiteral("fp")] = cam.firstPerson;
    jc[QStringLiteral("tx")] = cam.target.x;
    jc[QStringLiteral("ty")] = cam.target.y;
    jc[QStringLiteral("tz")] = cam.target.z;

    QJsonArray arr;
    for (const SceneObject &o : objs) {
        QJsonObject jo;
        jo[QStringLiteral("k")] = int(o.kind);
        jo[QStringLiteral("n")] = o.name;
        jo[QStringLiteral("x")] = o.x;
        jo[QStringLiteral("y")] = o.y;
        jo[QStringLiteral("z")] = o.z;
        jo[QStringLiteral("w")] = o.w;
        jo[QStringLiteral("h")] = o.h;
        jo[QStringLiteral("d")] = o.d;
        jo[QStringLiteral("ry")] = o.rotY;
        jo[QStringLiteral("tx")] = o.tiltX;
        jo[QStringLiteral("v")] = o.variant;
        jo[QStringLiteral("sp")] = o.subParam;
        jo[QStringLiteral("ef")] = o.extraFlag;
        jo[QStringLiteral("hy")] = o.headYaw;
        jo[QStringLiteral("hp")] = o.headPitch;
        jo[QStringLiteral("ar")] = o.armRaise;
        jo[QStringLiteral("lk")] = o.look;
        arr.append(jo);
    }

    QJsonObject root;
    root[QStringLiteral("camera")] = jc;
    root[QStringLiteral("objects")] = arr;
    return root;
}

inline bool deserializeScene(const QJsonObject &root, Camera &cam, QVector<SceneObject> &objs)
{
    if (!root.contains(QStringLiteral("objects"))) return false;
    const QJsonObject jc = root.value(QStringLiteral("camera")).toObject();
    if (!jc.isEmpty()) {
        cam.yawDeg      = jc.value(QStringLiteral("yaw")).toDouble(34.0);
        cam.pitchDeg    = jc.value(QStringLiteral("pitch")).toDouble(16.0);
        cam.rollDeg     = jc.value(QStringLiteral("roll")).toDouble(0.0);
        cam.dist        = qBound(1.4, jc.value(QStringLiteral("dist")).toDouble(7.2), 110.0);
        cam.focalMm     = qBound(16.0, jc.value(QStringLiteral("focal")).toDouble(28.0), 85.0);
        cam.fisheye     = qBound(0.0, jc.value(QStringLiteral("fisheye")).toDouble(0.0), 1.0);
        cam.firstPerson = jc.value(QStringLiteral("fp")).toBool(false);
        cam.target.x    = jc.value(QStringLiteral("tx")).toDouble(0.0);
        cam.target.y    = jc.value(QStringLiteral("ty")).toDouble(1.2);
        cam.target.z    = jc.value(QStringLiteral("tz")).toDouble(0.0);
    }

    const QJsonArray arr = root.value(QStringLiteral("objects")).toArray();
    objs.clear();
    for (const QJsonValue &val : arr) {
        const QJsonObject jo = val.toObject();
        SceneObject o;
        o.kind      = static_cast<ObjectKind>(qBound(0, jo.value(QStringLiteral("k")).toInt(0), int(KindViaduct)));
        o.name      = jo.value(QStringLiteral("n")).toString(QStringLiteral("Bloco"));
        o.x         = jo.value(QStringLiteral("x")).toDouble(0.0);
        o.y         = qBound(-20.0, jo.value(QStringLiteral("y")).toDouble(0.0), 80.0);
        o.z         = jo.value(QStringLiteral("z")).toDouble(0.0);
        o.w         = qBound(0.10, jo.value(QStringLiteral("w")).toDouble(1.0), 40.0);
        o.h         = qBound(0.03, jo.value(QStringLiteral("h")).toDouble(1.0), 115.0);
        o.d         = qBound(0.10, jo.value(QStringLiteral("d")).toDouble(1.0), 40.0);
        o.rotY      = jo.value(QStringLiteral("ry")).toDouble(0.0);
        o.tiltX     = qBound(-45.0, jo.value(QStringLiteral("tx")).toDouble(0.0), 45.0);
        o.variant   = jo.value(QStringLiteral("v")).toInt(0);
        o.subParam  = jo.value(QStringLiteral("sp")).toInt(0);
        o.extraFlag = jo.value(QStringLiteral("ef")).toInt(0);
        o.headYaw   = qBound(-60.0, jo.value(QStringLiteral("hy")).toDouble(0.0), 60.0);
        o.headPitch = qBound(-35.0, jo.value(QStringLiteral("hp")).toDouble(0.0), 35.0);
        o.armRaise  = qBound(0.0, jo.value(QStringLiteral("ar")).toDouble(0.0), 140.0);
        o.look      = jo.value(QStringLiteral("lk")).toInt(objs.size() + 1); // cena antiga: cada prédio com o seu
        objs.push_back(o);
    }
    return true;
}

inline QString scenesStoragePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/nanquim_scenes3d.json");
}

inline QJsonObject readScenesStore()
{
    QFile f(scenesStoragePath());
    if (!f.open(QIODevice::ReadOnly)) return QJsonObject();
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    return doc.isObject() ? doc.object() : QJsonObject();
}

inline void writeScenesStore(const QJsonObject &store)
{
    QFile f(scenesStoragePath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    f.write(QJsonDocument(store).toJson(QJsonDocument::Compact));
}

inline void saveLastScene(const Camera &cam, const QVector<SceneObject> &objs)
{
    QJsonObject store = readScenesStore();
    store[QStringLiteral("last")] = serializeScene(cam, objs);
    writeScenesStore(store);
}

inline bool loadLastScene(Camera &cam, QVector<SceneObject> &objs)
{
    const QJsonObject store = readScenesStore();
    const QJsonObject last = store.value(QStringLiteral("last")).toObject();
    return !last.isEmpty() && deserializeScene(last, cam, objs);
}

inline QStringList savedSceneNames()
{
    const QJsonObject saved = readScenesStore().value(QStringLiteral("saved")).toObject();
    QStringList names = saved.keys();
    names.sort(Qt::CaseInsensitive);
    return names;
}

inline void saveNamedScene(const QString &name, const Camera &cam, const QVector<SceneObject> &objs)
{
    if (name.trimmed().isEmpty()) return;
    QJsonObject store = readScenesStore();
    QJsonObject saved = store.value(QStringLiteral("saved")).toObject();
    saved[name.trimmed()] = serializeScene(cam, objs);
    store[QStringLiteral("saved")] = saved;
    writeScenesStore(store);
}

inline bool loadNamedScene(const QString &name, Camera &cam, QVector<SceneObject> &objs)
{
    const QJsonObject saved = readScenesStore().value(QStringLiteral("saved")).toObject();
    const QJsonObject sc = saved.value(name).toObject();
    return !sc.isEmpty() && deserializeScene(sc, cam, objs);
}

inline void deleteNamedScene(const QString &name)
{
    QJsonObject store = readScenesStore();
    QJsonObject saved = store.value(QStringLiteral("saved")).toObject();
    saved.remove(name);
    store[QStringLiteral("saved")] = saved;
    writeScenesStore(store);
}

// Widget interativo do visor 3D (Gizmo 3D direto na tela + 1ª Pessoa + Órbita + Pan + Arrastar bloco)
class Scene3dViewport : public QWidget
{
public:
    enum DragTool { ToolOrbit = 0, ToolPan = 1, ToolMoveBlock = 2 };
    enum GizmoHandle { GizmoNone = 0, GizmoMoveX = 1, GizmoMoveZ = 2, GizmoMoveY = 3, GizmoHeightH = 4, GizmoRotY = 5 };

    explicit Scene3dViewport(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumSize(460, 240);   // tela baixa: a vista 3D encolhe, os botões não somem
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setAttribute(Qt::WA_AcceptTouchEvents, true);
        setFocusPolicy(Qt::StrongFocus);
        m_uiSyncTimer.start();
        if (!loadLastScene(camera, objects)) {
            loadPreset(9, objects, camera);
        }
        selectedIndex = objects.isEmpty() ? -1 : 0;
    }

    Camera camera;
    QVector<SceneObject> objects;
    int selectedIndex = -1;
    DragTool tool = ToolOrbit;
    bool showGrid = true;
    bool showHorizon = true;
    bool occludeHidden = true;
    bool showShadows = true;
    bool showComposition = false;
    bool autoCutWalls = true;
    bool showGizmo = true;
    bool draftShading = false;
    int draftColorMode = 0;
    int strokeWeightMode = 1;
    double sunAzimuthDeg = 38.0;
    double sunElevationDeg = 52.0;
    double snapStep = 0.0;
    double frameAspect = 0.72;

    std::function<void()> onSelectionChanged;
    std::function<void()> onCameraChanged;
    std::function<void()> onUndoChanged;
    std::function<void()> onObjectEdited;

    void pushUndo()
    {
        m_undoStack.push_back({objects, selectedIndex});
        if (m_undoStack.size() > 25) m_undoStack.removeFirst();
        if (onUndoChanged) onUndoChanged();
    }

    bool canUndo() const { return !m_undoStack.isEmpty(); }

    void undo()
    {
        if (m_undoStack.isEmpty()) return;
        const UndoSnap snap = m_undoStack.takeLast();
        objects = snap.objects;
        selectedIndex = qBound(-1, snap.selectedIndex, objects.size() - 1);
        update();
        if (onSelectionChanged) onSelectionChanged();
        if (onUndoChanged) onUndoChanged();
    }

    QImage renderStampLayer(const QSize &targetSize, RenderPass pass) const
    {
        QImage img(targetSize, QImage::Format_ARGB32);
        if (img.isNull() || targetSize.width() < 4 || targetSize.height() < 4) return img;
        img.fill(Qt::transparent);
        QPainter g(&img);
        RenderOptions ro;
        ro.showGrid = showGrid;
        ro.showHorizon = showHorizon;
        ro.occludeHidden = occludeHidden;
        ro.showShadows = showShadows;
        ro.autoCutWalls = autoCutWalls;
        ro.guidesOnly = (pass == PassGuidesOnly);
        ro.pass = pass;
        ro.draftStamp = true;
        ro.draftShading = draftShading || (pass == PassShadowsOnly);
        ro.draftColorMode = draftColorMode;
        ro.strokeWeightMode = strokeWeightMode;
        ro.sunAzimuthDeg = sunAzimuthDeg;
        ro.sunElevationDeg = sunElevationDeg;
        ro.selectedIndex = -1;
        m_geomCache.ensureBuilt(objects);
        ro.geomCache = &m_geomCache;
        paintScene(g, QRectF(0, 0, targetSize.width(), targetSize.height()), camera, objects, ro);
        return img;
    }

    QImage renderStamp(const QSize &targetSize, bool guidesOnly) const
    {
        return renderStampLayer(targetSize, guidesOnly ? PassGuidesOnly : PassAll);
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

    struct GizmoPoints {
        bool valid = false;
        QPointF origin, tipX, tipZ, tipY, tipH, tipR;
    };

    GizmoPoints computeGizmo() const
    {
        GizmoPoints gp;
        if (!showGizmo || selectedIndex < 0 || selectedIndex >= objects.size()) return gp;
        const SceneObject &o = objects[selectedIndex];
        const ProjectedFrame pf = makeFrame(camera, activeStageRect());
        const double arm = qBound(1.1, qMax(o.w, o.d) * 0.68, 5.5);
        const Vec3 base(o.x, o.y, o.z);
        const Vec3 top(o.x, o.y + o.h, o.z);
        const Vec3 wX = base + Vec3(arm, 0.0, 0.0);
        const Vec3 wZ = base + Vec3(0.0, 0.0, arm);
        const Vec3 wY = base + Vec3(0.0, qMax(1.0, qMin(o.h * 0.55, 3.2)), 0.0);
        const Vec3 wH = top + Vec3(0.0, qBound(0.6, arm * 0.45, 2.2), 0.0);
        const double rRad = qDegreesToRadians(o.rotY);
        const Vec3 wR = base + Vec3(std::sin(rRad) * arm * 0.95, 0.12, std::cos(rRad) * arm * 0.95);

        const Vec3 cO = pf.toCam(base);
        const Vec3 cT = pf.toCam(top);
        if (cO.z < ProjectedFrame::NEAR_Z && cT.z < ProjectedFrame::NEAR_Z) return gp;
        gp.origin = pf.camToScreen(cO.z >= ProjectedFrame::NEAR_Z ? cO : cT);
        gp.tipX = pf.camToScreen(pf.toCam(wX));
        gp.tipZ = pf.camToScreen(pf.toCam(wZ));
        gp.tipY = pf.camToScreen(pf.toCam(wY));
        gp.tipH = pf.camToScreen(pf.toCam(wH));
        gp.tipR = pf.camToScreen(pf.toCam(wR));
        gp.valid = true;
        return gp;
    }

    GizmoHandle hitTestGizmo(const QPointF &pt) const
    {
        const GizmoPoints gp = computeGizmo();
        if (!gp.valid) return GizmoNone;
        constexpr double R = 19.0;
        if (QLineF(pt, gp.tipH).length() <= R) return GizmoHeightH;
        if (QLineF(pt, gp.tipX).length() <= R) return GizmoMoveX;
        if (QLineF(pt, gp.tipZ).length() <= R) return GizmoMoveZ;
        if (QLineF(pt, gp.tipY).length() <= R) return GizmoMoveY;
        if (QLineF(pt, gp.tipR).length() <= R) return GizmoRotY;
        return GizmoNone;
    }

    int hitTestObject(const QPointF &pt) const
    {
        const ProjectedFrame pf = makeFrame(camera, activeStageRect());
        m_geomCache.ensureBuilt(objects);
        int bestIdx = -1;
        double bestDepth = 1e18;
        for (const Face3D &fc : m_geomCache.faces) {
            if (fc.objIndex < 0 || fc.objIndex >= objects.size()) continue;
            if (dot3(fc.normal, pf.camPos - fc.verts[0]) <= 0.0) continue;
            QPolygonF sp;
            double avgZ = 0.0;
            if (pf.clipPolygon(fc.verts, sp, avgZ) && sp.containsPoint(pt, Qt::OddEvenFill)) {
                if (avgZ < bestDepth) {
                    bestDepth = avgZ;
                    bestIdx = fc.objIndex;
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
        if (t <= 0.1 || t > 180.0) return false;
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
                    m_activeGizmo = GizmoNone;
                    m_lastTouchCenter = c0;
                    m_lastTouchSpan = qMax(12.0, span);
                } else {
                    const QPointF delta = c0 - m_lastTouchCenter;
                    m_lastTouchCenter = c0;
                    Vec3 cp, r, u, f;
                    camera.computeBasis(cp, r, u, f);
                    if (camera.firstPerson) {
                        if (span > 12.0 && m_lastTouchSpan > 12.0) {
                            const double stepFwd = (span - m_lastTouchSpan) * 0.025;
                            camera.target = camera.target + Vec3(f.x, 0.0, f.z) * stepFwd;
                            m_lastTouchSpan = span;
                        }
                        camera.target = camera.target - r * (delta.x() * 0.015);
                        camera.target.y = qBound(0.4, camera.target.y + delta.y() * 0.012, 45.0);
                    } else {
                        if (span > 12.0 && m_lastTouchSpan > 12.0) {
                            camera.dist = qBound(1.4, camera.dist * (m_lastTouchSpan / span), 110.0);
                            m_lastTouchSpan = span;
                        }
                        const double panScale = camera.dist * 0.0024;
                        camera.target = camera.target - r * (delta.x() * panScale) + u * (delta.y() * panScale);
                    }
                    update();
                    if (onCameraChanged && m_uiSyncTimer.elapsed() >= 40) {
                        m_uiSyncTimer.restart();
                        onCameraChanged();
                    }
                }
                if (e->type() == QEvent::TouchEnd) {
                    m_twoFinger = false;
                    update();
                    if (onCameraChanged) onCameraChanged();
                }
                e->accept();
                return true;
            }
            if (e->type() == QEvent::TouchEnd && m_twoFinger) {
                m_twoFinger = false;
                update();
                if (onCameraChanged) onCameraChanged();
            }
        }
        return QWidget::event(e);
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (m_twoFinger) return;
        m_lastPos = e->pos();
        m_dragging = true;
        m_pushedMoveUndo = false;
        m_activeGizmo = GizmoNone;

        if (e->button() == Qt::LeftButton) {
            const GizmoHandle gh = hitTestGizmo(e->pos());
            if (gh != GizmoNone && selectedIndex >= 0 && selectedIndex < objects.size()) {
                m_activeGizmo = gh;
                m_movingBlock = false;
                update();
                return;
            }
        }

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

        // Arraste direto das alças do Gizmo 3D (X, Z, Y elevação, H altura/andares, R rotação)
        if (m_activeGizmo != GizmoNone && selectedIndex >= 0 && selectedIndex < objects.size()) {
            if (!m_pushedMoveUndo) {
                pushUndo();
                m_pushedMoveUndo = true;
            }
            SceneObject &o = objects[selectedIndex];
            const ProjectedFrame pf = makeFrame(camera, activeStageRect());
            const Vec3 cObj = pf.toCam(Vec3(o.x, o.y + o.h * 0.5, o.z));
            const double metersPerPx = qMax(1.0, cObj.z) / qMax(40.0, pf.pxPerUnit);
            auto snapVal = [&](double val) {
                return (snapStep > 0.01) ? std::round(val / snapStep) * snapStep : val;
            };

            if (m_activeGizmo == GizmoMoveX || m_activeGizmo == GizmoMoveZ) {
                const GizmoPoints gp = computeGizmo();
                const QPointF axisVec = (m_activeGizmo == GizmoMoveX ? gp.tipX : gp.tipZ) - gp.origin;
                const double aLen = std::hypot(axisVec.x(), axisVec.y());
                if (aLen > 4.0) {
                    const double projPx = (d.x() * axisVec.x() + d.y() * axisVec.y()) / aLen;
                    const double deltaM = projPx * metersPerPx;
                    if (m_activeGizmo == GizmoMoveX) o.x = snapVal(qBound(-120.0, o.x + deltaM, 120.0));
                    else                             o.z = snapVal(qBound(-120.0, o.z + deltaM, 120.0));
                }
            } else if (m_activeGizmo == GizmoMoveY) {
                o.y = snapVal(qBound(-20.0, o.y - d.y() * metersPerPx, 80.0));
            } else if (m_activeGizmo == GizmoHeightH) {
                o.h = qBound(0.08, o.h - d.y() * metersPerPx * 1.15, 110.0);
                if (o.kind == KindBuilding) {
                    o.subParam = qBound(1, qRound(o.h / citySpec(o.variant).storey), 35);
                }
            } else if (m_activeGizmo == GizmoRotY) {
                o.rotY = std::fmod(o.rotY + d.x() * 0.9, 360.0);
                if (o.rotY < 0.0) o.rotY += 360.0;
            }
            update();
            if (onObjectEdited && m_uiSyncTimer.elapsed() >= 40) {
                m_uiSyncTimer.restart();
                onObjectEdited();
            }
            return;
        }

        if (m_movingBlock && selectedIndex >= 0 && selectedIndex < objects.size()) {
            Vec3 floorHit;
            if (screenRayFloor(e->pos(), objects[selectedIndex].y, floorHit)) {
                if (!m_pushedMoveUndo) {
                    pushUndo();
                    m_pushedMoveUndo = true;
                }
                double nx = qBound(-120.0, floorHit.x + m_grabOffset.x, 120.0);
                double nz = qBound(-120.0, floorHit.z + m_grabOffset.z, 120.0);
                if (snapStep > 0.01) {
                    nx = std::round(nx / snapStep) * snapStep;
                    nz = std::round(nz / snapStep) * snapStep;
                }
                objects[selectedIndex].x = nx;
                objects[selectedIndex].z = nz;
                update();
                if (onObjectEdited && m_uiSyncTimer.elapsed() >= 40) {
                    m_uiSyncTimer.restart();
                    onObjectEdited();
                }
            }
            return;
        }

        if (tool == ToolPan || (e->buttons() & Qt::RightButton) || (e->buttons() & Qt::MiddleButton)) {
            Vec3 cp, r, u, f;
            camera.computeBasis(cp, r, u, f);
            const double panScale = camera.firstPerson ? 0.018 : (camera.dist * 0.0024);
            camera.target = camera.target - r * (d.x() * panScale) + u * (d.y() * panScale);
        } else {
            camera.yawDeg -= d.x() * 0.38;
            camera.pitchDeg = qBound(-82.0, camera.pitchDeg + d.y() * 0.32, 82.0);
        }
        update();
        if (onCameraChanged && m_uiSyncTimer.elapsed() >= 40) {
            m_uiSyncTimer.restart();
            onCameraChanged();
        }
    }

    void mouseReleaseEvent(QMouseEvent *) override
    {
        const bool editedObj = (m_activeGizmo != GizmoNone || m_movingBlock);
        const bool wasDrag = m_dragging;
        m_dragging = false;
        m_movingBlock = false;
        m_activeGizmo = GizmoNone;
        m_pushedMoveUndo = false;
        update();
        if (editedObj && onObjectEdited) onObjectEdited();
        else if (wasDrag && onCameraChanged) onCameraChanged();
    }

    void wheelEvent(QWheelEvent *e) override
    {
        if (camera.firstPerson) {
            Vec3 cp, r, u, f;
            camera.computeBasis(cp, r, u, f);
            const double step = e->angleDelta().y() > 0 ? 0.85 : -0.85;
            camera.target = camera.target + Vec3(f.x, 0.0, f.z) * step;
        } else {
            const double step = e->angleDelta().y() > 0 ? 0.88 : 1.14;
            camera.dist = qBound(1.4, camera.dist * step, 110.0);
        }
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
        ro.showShadows = showShadows;
        ro.showComposition = showComposition;
        ro.autoCutWalls = autoCutWalls;
        ro.sunAzimuthDeg = sunAzimuthDeg;
        ro.sunElevationDeg = sunElevationDeg;
        ro.selectedIndex = selectedIndex;
        ro.frameAspect = frameAspect;
        const bool fastDrag = (m_dragging || m_twoFinger);
        ro.interactiveDrag = fastDrag;
        m_geomCache.ensureBuilt(objects);
        ro.geomCache = &m_geomCache;
        const QRect dstRect = rect().adjusted(2, 2, -2, -2);
        if (fastDrag && dstRect.width() >= 240 && dstRect.height() >= 180) {
            // Renderiza em meia resolução (0.5x = 4x menos pixels na CPU) só enquanto arrasta;
            // ao soltar o dedo, redesenha em resolução nativa 100% com AA e sombras!
            const QSize halfSz(qMax(120, dstRect.width() / 2), qMax(90, dstRect.height() / 2));
            if (m_dragBuf.size() != halfSz) {
                m_dragBuf = QImage(halfSz, QImage::Format_RGB32);
            }
            {
                QPainter bg(&m_dragBuf);
                paintScene(bg, QRectF(0, 0, halfSz.width(), halfSz.height()), camera, objects, ro);
            }
            g.setRenderHint(QPainter::SmoothPixmapTransform, false);
            g.drawImage(dstRect, m_dragBuf);
        } else {
            paintScene(g, dstRect, camera, objects, ro);
        }

        // Gizmo 3D interativo sobre o objeto selecionado (apenas na prévia, nunca vai para o carimbo!)
        const GizmoPoints gp = computeGizmo();
        if (gp.valid) {
            g.setRenderHint(QPainter::Antialiasing, true);
            auto drawHandle = [&](const QPointF &a, const QPointF &b, const QColor &col, const QString &lbl, GizmoHandle id) {
                const bool active = (m_activeGizmo == id);
                g.setPen(QPen(col, active ? 3.2 : 2.2, Qt::SolidLine, Qt::RoundCap));
                g.drawLine(a, b);
                g.setPen(QPen(QColor(0x18, 0x19, 0x1d), 1.4));
                g.setBrush(active ? col.lighter(125) : col);
                const double rad = active ? 11.5 : 9.5;
                g.drawEllipse(b, rad, rad);
                QFont gf = font();
                gf.setPixelSize(10);
                gf.setWeight(QFont::Bold);
                g.setFont(gf);
                if (id == GizmoRotY) {
                    // Seta de girar desenhada: o símbolo ↻ não existe na fonte do app no Android (virava ▯)
                    const double r = rad * 0.48;
                    g.setPen(QPen(Qt::white, 1.6, Qt::SolidLine, Qt::RoundCap));
                    g.setBrush(Qt::NoBrush);
                    g.drawArc(QRectF(b.x() - r, b.y() - r, 2 * r, 2 * r), 60 * 16, 270 * 16);
                    const double ang = qDegreesToRadians(60.0);
                    const QPointF tip(b.x() + r * std::cos(ang), b.y() - r * std::sin(ang));
                    g.setPen(Qt::NoPen);
                    g.setBrush(Qt::white);
                    g.drawPolygon(QPolygonF({tip + QPointF(-3.2, -2.2), tip + QPointF(2.6, -0.6), tip + QPointF(-0.4, 3.2)}));
                } else {
                    g.setPen(Qt::white);
                    g.drawText(QRectF(b.x() - 10, b.y() - 10, 20, 20), Qt::AlignCenter, lbl);
                }
            };
            drawHandle(gp.origin, gp.tipX, QColor(0xd9, 0x4b, 0x4b), QStringLiteral("X"), GizmoMoveX);
            drawHandle(gp.origin, gp.tipZ, QColor(0x3a, 0x7c, 0xd9), QStringLiteral("Z"), GizmoMoveZ);
            drawHandle(gp.origin, gp.tipY, QColor(0x2e, 0x9b, 0x67), QStringLiteral("Y"), GizmoMoveY);
            drawHandle(gp.origin, gp.tipR, QColor(0x8e, 0x5c, 0xd6), QString(), GizmoRotY); // seta desenhada no drawHandle
            drawHandle(gp.origin, gp.tipH, QColor(0xe6, 0x9a, 0x24), QStringLiteral("↕"), GizmoHeightH);
        }

        g.setRenderHint(QPainter::Antialiasing, true);
        QString badge = camera.firstPerson
            ? QStringLiteral("1ª Pessoa · %1 mm · Olho %2 m")
                .arg(qRound(camera.focalMm))
                .arg(camera.target.y, 0, 'f', 2)
            : QStringLiteral("%1 mm · Altura %2° · Dist %3 m")
                .arg(qRound(camera.focalMm))
                .arg(qRound(camera.pitchDeg))
                .arg(camera.dist, 0, 'f', 1);
        if (camera.fisheye > 0.02) {
            badge += QStringLiteral(" · Peixe %1%").arg(qRound(camera.fisheye * 100.0));
        }
        if (std::abs(camera.rollDeg) >= 1.0) {
            badge += QStringLiteral(" · Giro %1°").arg(qRound(camera.rollDeg));
        }
        if (m_activeGizmo == GizmoHeightH && selectedIndex >= 0 && selectedIndex < objects.size()) {
            badge = QStringLiteral("Altura: %1 m").arg(objects[selectedIndex].h, 0, 'f', 1);
            if (objects[selectedIndex].kind == KindBuilding) {
                badge += QStringLiteral(" (%1 andares)").arg(qMax(1, objects[selectedIndex].subParam));
            }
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
    struct UndoSnap {
        QVector<SceneObject> objects;
        int selectedIndex = -1;
    };
    mutable SceneGeometryCache m_geomCache;
    QImage m_dragBuf;
    QElapsedTimer m_uiSyncTimer;
    QVector<UndoSnap> m_undoStack;
    QPointF m_lastPos;
    bool m_dragging = false;
    bool m_movingBlock = false;
    GizmoHandle m_activeGizmo = GizmoNone;
    bool m_pushedMoveUndo = false;
    bool m_twoFinger = false;
    QPointF m_lastTouchCenter;
    double m_lastTouchSpan = 0.0;
    Vec3 m_grabOffset;
};

} // namespace NanquimScene3d

#endif
