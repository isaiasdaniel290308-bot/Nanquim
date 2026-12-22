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

/**
 * Nanquim: Construtor 3D leve de Cenários e Perspectiva para quadrinhos.
 *
 * Motor 3D próprio em QPainter (zero peso no OpenGL do Krita):
 *  - Câmera real em milímetros (16 mm ultra-amplo até 85 mm tele) + Ângulo Holandês (roll) + Lente Olho de Peixe (5 PF)
 *  - Modo Câmera em 1ª Pessoa (altura do olho 1,65 m / olhar do personagem) + Corte automático de paredes frontais
 *  - Gizmo 3D direto na tela (mover X/Z, elevar Y, esticar altura/andares do prédio e girar com a S Pen)
 *  - Remoção real de linhas ocultas com hierarquia de silhueta externa para quadrinhos + camadas separadas opcionais
 *  - Prédios configuráveis (até 110 m / 35 andares, 8 arquiteturas/silhuetas 3D e 6 tipos de cobertura + Prédio Variado)
 *  - Móveis paramétricos, árvores volumétricas, postes com fiação em catenária, viaduto elevado e kit urbano de NY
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
    KindBox = 0,        // Caixa / bloco / calçada
    KindWallOpen = 1,   // Parede com vão (variant: 0=Porta+Janela, 1=Só porta, 2=Só janela, 3=Vitrine)
    KindStairs = 2,     // Lance de escada 3D com degraus e corrimão
    KindCylinder = 3,   // Coluna / poste / cilindro (decágono 3D)
    KindRoof = 4,       // Telhado de duas águas (prisma triangular)
    KindHuman = 5,      // Manequim articulado (poses, silhueta, cabeça e braços)
    KindBuilding = 6,   // Prédio configurável (andares 1..35, 12 arquiteturas 0..11, 6 coberturas 0..5)
    KindRamp = 7,       // Rampa / declive / telhado 1 água
    KindArch = 8,       // Arco / portal / ponte
    KindDome = 9,       // Esfera / cúpula guia de volume e luz
    KindVehicle = 10,   // Veículo (variant: 0=Carro, 1=Van/Ônibus, 2=Moto, 3=Táxi NY)
    KindFireEscape = 11,// Escada de incêndio metálica de NY (grades, mãos-francesas e escada retrátil)
    KindWaterTower = 12,// Caixa d'água de madeira de NY (treliça em X, aros metálicos, cone e escada)
    KindBillboard = 13, // Outdoor urbano com treliça, passarela e refletores superiores
    KindStreetLamp = 14,// Poste / Semáforo em balanço estilo Nova York com placas de rua
    KindCrosswalk = 15, // Asfalto urbano com faixa de pedestres, linhas tracejadas e bueiro de NY
    KindFurniture = 16, // Móvel paramétrico (variant: 0=Mesa, 1=Cadeira, 2=Cama, 3=Estante, 4=Balcão)
    KindTree = 17,      // Árvore / vegetação volumétrica (variant: 0=Copa Urbana, 1=Pinheiro, 2=Canteiro)
    KindPowerPole = 18, // Poste urbano de madeira/concreto com isoladores e fiação automática em catenária
    KindViaduct = 19    // Viaduto / metrô elevado em aço (pilares, vigas, tabuleiro e trilhos)
};

struct SceneObject {
    ObjectKind kind = KindBox;
    QString name;
    double x = 0.0;       // centro X no piso (metros)
    double y = 0.0;       // base Y (metros; 0 = apoiado no chão)
    double z = 0.0;       // centro Z no piso (metros)
    double w = 1.0;       // largura (metros)
    double h = 1.0;       // altura (metros; até 110 m para arranha-céus)
    double d = 1.0;       // profundidade (metros)
    double rotY = 0.0;    // rotação horizontal em graus (0..360)
    double tiltX = 0.0;   // inclinação frontal/traseira em graus (-45..45)

    // Personalização contextual conforme o tipo:
    int variant = 0;      // WallOpen:  0=Porta+Janela, 1=Só porta, 2=Só janela, 3=Vitrine
                          // Building:  0=Resid.Sacada, 1=Escrit.Vidro, 2=Loja+Marquise, 3=Brownstone,
                          //            4=Escalado(Setback), 5=Chanfrado(Esquina), 6=Galpão/Ind., 7=Torre Curva,
                          //            8=Cortiço NY, 9=Casa/Sobrado, 10=Pilastras Déco, 11=Garagem
                          // Human:     0=Em pé, 1=Caminhando, 2=Correndo, 3=Sentado, 4=Agachado, 5=Apontando
                          // Vehicle:   0=Carro, 1=Van/Ônibus, 2=Moto, 3=Táxi NY
                          // Furniture: 0=Mesa, 1=Cadeira, 2=Cama, 3=Estante, 4=Balcão
                          // Tree:      0=Copa Urbana, 1=Pinheiro, 2=Canteiro/Arbusto
    int subParam = 0;     // Building: número de andares (1..35; 0 = automático por h/3.2)
                          // Human:    silhueta (0=Padrão, 1=Esguio, 2=Robusto)
                          // Stairs:   degraus fixos (0 = automático)
    int extraFlag = 0;    // Building: cobertura (0=Laje, 1=Platibanda, 2=+CasaMáq, 3=ArtDéco, 4=2 Águas, 5=+Cx.Água)
    double headYaw = 0.0;   // Human: giro da cabeça (-60..60°)
    double headPitch = 0.0; // Human: inclinação da cabeça (-35..35°)
    double armRaise = 0.0;  // Human: abertura/elevação dos braços (0..140°)
};

struct Camera {
    double yawDeg = 34.0;      // giro horizontal
    double pitchDeg = 16.0;    // inclinação vertical (+ plongée; - contra-plongée)
    double rollDeg = 0.0;      // inclinação lateral / ângulo holandês (-45..45°)
    double dist = 7.2;         // distância até o alvo (metros)
    double focalMm = 28.0;     // lente equiv. 35mm (16=ultra-amplo .. 85=tele)
    double fisheye = 0.0;      // 0.0 = retilíneo, 1.0 = olho de peixe 5 pontos de fuga
    bool firstPerson = false;  // true = target representa a posição exata dos olhos do observador
    Vec3 target = {0.0, 1.2, 0.0};

    void computeBasis(Vec3 &camPos, Vec3 &right, Vec3 &up, Vec3 &fwd) const
    {
        const double yaw = qDegreesToRadians(yawDeg);
        const double pitch = qDegreesToRadians(qBound(-84.0, pitchDeg, 84.0));
        const double cp = std::cos(pitch);
        const Vec3 dirOut(std::sin(yaw) * cp, std::sin(pitch), std::cos(yaw) * cp);
        if (firstPerson) {
            camPos = target;
            fwd = norm3(dirOut * -1.0);
        } else {
            camPos = target + dirOut * dist;
            fwd = norm3(target - camPos);
        }
        Vec3 worldUp(0.0, 1.0, 0.0);
        if (std::abs(dot3(fwd, worldUp)) > 0.995) {
            worldUp = Vec3(-std::sin(yaw), 0.0, -std::cos(yaw));
        }
        const Vec3 baseRight = norm3(cross3(fwd, worldUp));
        const Vec3 baseUp = norm3(cross3(baseRight, fwd));
        if (std::abs(rollDeg) > 0.01) {
            const double rr = qDegreesToRadians(qBound(-60.0, rollDeg, 60.0));
            const double cr = std::cos(rr);
            const double sr = std::sin(rr);
            right = norm3(baseRight * cr + baseUp * sr);
            up = norm3(baseUp * cr - baseRight * sr);
        } else {
            right = baseRight;
            up = baseUp;
        }
    }

    // Alterna entre Órbita e 1ª Pessoa preservando exatamente a posição e direção do olhar
    void setFirstPerson(bool on, double forceEyeHeight = -1.0)
    {
        Vec3 cp, r, u, f;
        computeBasis(cp, r, u, f);
        if (on) {
            firstPerson = true;
            target = cp;
            if (forceEyeHeight > 0.0) {
                target.y = forceEyeHeight;
            }
        } else if (firstPerson) {
            firstPerson = false;
            dist = qBound(2.0, dist, 65.0);
            target = cp + f * dist;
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
        const double theta = std::atan2(rXY, z);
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

    // Desenha segmento 3D reto ou curvo (quando olho de peixe > 0)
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

    // Recorta polígono convexo contra z = NEAR_Z (subdivide arestas em Olho de Peixe para curvar sólidos)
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

    // Ponto de fuga de uma direção 3D unitária (funciona tanto retilíneo quanto em Olho de Peixe)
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
        const double sign = (dz >= 0.0) ? 1.0 : -1.0;
        const Vec3 d(dx * sign, dy * sign, qMax(0.01, std::abs(dz)));
        outPt = camToScreen(d * 100.0);
        return true;
    }

    // Linha do horizonte retilínea (suporta câmera inclinada / ângulo holandês sem auto-interseção)
    bool horizonLine(QPointF &pLeft, QPointF &pRight) const
    {
        if (std::abs(up.y) < 0.04) return false;
        const double cx = viewRect.center().x();
        const double cy = viewRect.center().y();
        const double nxL = (viewRect.left() - cx) / pxPerUnit;
        const double nxR = (viewRect.right() - cx) / pxPerUnit;
        const double nyL = -(fwd.y + right.y * nxL) / up.y;
        const double nyR = -(fwd.y + right.y * nxR) / up.y;
        pLeft = QPointF(viewRect.left(), cy - nyL * pxPerUnit);
        pRight = QPointF(viewRect.right(), cy - nyR * pxPerUnit);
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
    if (std::abs(obj.tiltX) > 0.01) {
        const double tr = qDegreesToRadians(obj.tiltX);
        const double ct = std::cos(tr);
        const double st = std::sin(tr);
        const double ny = ly * ct - lz * st;
        const double nz = ly * st + lz * ct;
        ly = ny;
        lz = nz;
    }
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
    ToneWoodCedar = 4,   // Madeira de cedro (caixas d'água, móveis, postes)
    ToneTaxiYellow = 5,  // Amarelo clássico de Táxi de NY / marquise
    ToneTaxiGlass = 6,   // Vidro / para-brisa azul-ardósia
    ToneAsphalt = 7,     // Asfalto urbano escuro
    ToneSidewalk = 8,    // Calçada de cimento com juntas
    ToneBillboard = 9,   // Painel luminoso / outdoor claro
    ToneHuman = 10,      // Manequim azul-referência de escala
    ToneGlassTower = 11, // Torre corporativa moderna em cortina de vidro
    ToneFoliage = 12     // Copa de árvores e vegetação urbana
};

struct DetailSeg {
    Vec3 a, b;
    bool subtle = false;
    bool bright = false; // true = faixa clara sobre asfalto na prévia interativa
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

// Rotaciona ponto local (rx, ry, rz) em torno de um pivô (px, py, pz) com pitch(X), yaw(Y), roll(Z)
inline Vec3 rotateAroundPivot(double px, double py, double pz,
                              double rx, double ry, double rz,
                              double pitchDeg, double yawDeg, double rollDeg)
{
    double x = rx, y = ry, z = rz;
    if (std::abs(rollDeg) > 0.01) {
        const double r = qDegreesToRadians(rollDeg);
        const double c = std::cos(r), s = std::sin(r);
        const double nx = x * c - y * s;
        const double ny = x * s + y * c;
        x = nx; y = ny;
    }
    if (std::abs(pitchDeg) > 0.01) {
        const double r = qDegreesToRadians(pitchDeg);
        const double c = std::cos(r), s = std::sin(r);
        const double ny = y * c - z * s;
        const double nz = y * s + z * c;
        y = ny; z = nz;
    }
    if (std::abs(yawDeg) > 0.01) {
        const double r = qDegreesToRadians(yawDeg);
        const double c = std::cos(r), s = std::sin(r);
        const double nx = x * c + z * s;
        const double nz = -x * s + z * c;
        x = nx; z = nz;
    }
    return {px + x, py + y, pz + z};
}

// Adiciona caixa articulada em torno de (px, py, pz); a caixa vai de y0..y1 no espaço do membro
inline int appendLimbBox(const SceneObject &obj, int idx,
                         double px, double py, double pz,
                         double ox, double y0, double y1, double oz,
                         double w, double d,
                         double pitchDeg, double yawDeg, double rollDeg,
                         QVector<Face3D> &faces, QVector<Edge3D> &edges,
                         FaceTone tone = ToneHuman)
{
    const int firstFace = faces.size();
    const double hx = w * 0.5;
    const double hz = d * 0.5;
    const double lx[8] = {ox - hx, ox + hx, ox + hx, ox - hx, ox - hx, ox + hx, ox + hx, ox - hx};
    const double ly[8] = {y0,      y0,      y1,      y1,      y0,      y0,      y1,      y1};
    const double lz[8] = {oz - hz, oz - hz, oz - hz, oz - hz, oz + hz, oz + hz, oz + hz, oz + hz};

    Vec3 p[8];
    for (int i = 0; i < 8; ++i) {
        const Vec3 lp = rotateAroundPivot(px, py, pz, lx[i], ly[i], lz[i], pitchDeg, yawDeg, rollDeg);
        p[i] = localToWorld(obj, lp.x, lp.y, lp.z);
    }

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

inline void addDetailLine(const SceneObject &obj, int idx, Face3D &face,
                          const Vec3 &a, const Vec3 &b, bool subtle,
                          QVector<Edge3D> &edges, bool bright = false)
{
    Q_UNUSED(obj);
    face.details.push_back({a, b, subtle, bright});
    edges.push_back({a, b, idx, subtle});
}

// Nível de detalhe da cidade: 0 = Normal, 1 = Detalhado (molduras de janela, cornijas com
// mísulas, escadas de incêndio nas fachadas, ar-condicionado, tralha de telhado, letreiros).
// Vale para a cena inteira e entra na assinatura do cache de geometria.
inline int &sceneDetailLevel()
{
    static int level = 0;
    return level;
}
inline bool sceneDetailed() { return sceneDetailLevel() > 0; }

// Escada de incêndio metálica de NY: plataformas, grades, lances alternados e escada
// retrátil no primeiro nível. Usada pelo objeto avulso e pelas fachadas dos prédios.
inline void appendFireEscapeGeometry(const SceneObject &obj, int idx, int levels, double stepH,
                                     QVector<Face3D> &faces, QVector<Edge3D> &edges)
{
    auto addDetIdx = [&](int faceIdx, const Vec3 &a, const Vec3 &b, bool subtle) {
        if (faceIdx >= 0 && faceIdx < faces.size()) faces[faceIdx].details.push_back({a, b, subtle, false});
        edges.push_back({a, b, idx, subtle});
    };

        const double hx = obj.w * 0.5;
        const double hz = obj.d * 0.5;
        for (int lv = 0; lv < levels; ++lv) {
            const double yPlat = lv * stepH + 0.15;
            const int pf = appendBoxGeometry(obj, idx, 0.0, yPlat, 0.0, obj.w, 0.09, obj.d, faces, edges, ToneSteelDark);
            const double yTopPlat = yPlat + 0.09;
            const double yRail = yPlat + 0.96;
            auto addRail = [&](const Vec3 &a, const Vec3 &b, bool sub) { addDetIdx(pf, a, b, sub); };

            for (double bx : {-hx * 0.88, hx * 0.88}) {
                addRail(localToWorld(obj, bx, yPlat, hz * 0.85), localToWorld(obj, bx, yPlat - 0.62, -hz), false);
            }
            const Vec3 fl0 = localToWorld(obj, -hx, yTopPlat,  hz);
            const Vec3 fr0 = localToWorld(obj,  hx, yTopPlat,  hz);
            const Vec3 fl1 = localToWorld(obj, -hx, yRail,     hz);
            const Vec3 fr1 = localToWorld(obj,  hx, yRail,     hz);
            const Vec3 bl0 = localToWorld(obj, -hx, yTopPlat, -hz);
            const Vec3 br0 = localToWorld(obj,  hx, yTopPlat, -hz);
            const Vec3 bl1 = localToWorld(obj, -hx, yRail,    -hz);
            const Vec3 br1 = localToWorld(obj,  hx, yRail,    -hz);
            addRail(fl0, fl1, false); addRail(fr0, fr1, false); addRail(fl1, fr1, false);
            addRail(localToWorld(obj, -hx, yRail - 0.14, hz), localToWorld(obj, hx, yRail - 0.14, hz), true);
            addRail(fl1, bl1, false); addRail(fr1, br1, false);
            addRail(bl0, bl1, true);  addRail(br0, br1, true);

            const int nPickets = qBound(4, qRound(obj.w / 0.34), 10);
            for (int p = 1; p < nPickets; ++p) {
                const double px = -hx + (obj.w * p) / nPickets;
                addRail(localToWorld(obj, px, yTopPlat, hz), localToWorld(obj, px, yRail - 0.14, hz), true);
            }
            for (double sz : {-hz * 0.33, hz * 0.33}) {
                addRail(localToWorld(obj, -hx, yTopPlat, sz), localToWorld(obj, -hx, yRail, sz), true);
                addRail(localToWorld(obj,  hx, yTopPlat, sz), localToWorld(obj,  hx, yRail, sz), true);
            }

            if (lv + 1 < levels) {
                const double xBot = (lv % 2 == 0) ? -hx * 0.68 :  hx * 0.68;
                const double xTop = (lv % 2 == 0) ?  hx * 0.68 : -hx * 0.68;
                const double yNext = (lv + 1) * stepH + 0.15;
                const Vec3 sA = localToWorld(obj, xBot, yTopPlat, hz * 0.50);
                const Vec3 sB = localToWorld(obj, xTop, yNext,    hz * 0.50);
                const Vec3 sC = localToWorld(obj, xBot, yTopPlat,-hz * 0.12);
                const Vec3 sD = localToWorld(obj, xTop, yNext,   -hz * 0.12);
                addRail(sA, sB, false); addRail(sC, sD, false);
                const Vec3 hA = localToWorld(obj, xBot, yTopPlat + 0.78, hz * 0.50);
                const Vec3 hB = localToWorld(obj, xTop, yNext + 0.78,    hz * 0.50);
                addRail(hA, hB, true);  addRail(sA, hA, true);
                for (int r = 1; r <= 7; ++r) {
                    const double t = double(r) / 8.0;
                    addRail(sA + (sB - sA) * t, sC + (sD - sC) * t, true);
                }
            }
            if (lv == 0) {
                const double lx0 = hx * 0.52, lx1 = hx * 0.80, lz = hz + 0.06;
                const double lyBot = -1.15, lyTop = yRail + 0.55;
                addRail(localToWorld(obj, lx0, lyBot, lz), localToWorld(obj, lx0, lyTop, lz), false);
                addRail(localToWorld(obj, lx1, lyBot, lz), localToWorld(obj, lx1, lyTop, lz), false);
                for (int r = 0; r <= 7; ++r) {
                    const double ry = lyBot + (lyTop - lyBot) * (double(r) / 7.0);
                    addRail(localToWorld(obj, lx0, ry, lz), localToWorld(obj, lx1, ry, lz), true);
                }
            }
        }
}

inline void buildObjectGeometry(const SceneObject &obj, int idx,
                                QVector<Face3D> &faces, QVector<Edge3D> &edges)
{
    auto addDetIdx = [&](int faceIdx, const Vec3 &a, const Vec3 &b, bool subtle, bool bright = false) {
        if (faceIdx >= 0 && faceIdx < faces.size()) {
            faces[faceIdx].details.push_back({a, b, subtle, bright});
        }
        edges.push_back({a, b, idx, subtle});
    };

    if (obj.kind == KindBox) {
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
                addDetIdx(fb + 4, localToWorld(obj, -hx, ty, zz), localToWorld(obj, hx, ty, zz), true);
            }
            if (obj.w >= 2.6) {
                addDetIdx(fb + 4, localToWorld(obj, 0.0, ty, -hz), localToWorld(obj, 0.0, ty, hz), true);
            }
        }
        return;
    }

    if (obj.kind == KindWallOpen) {
        const int baseFace = appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, obj.w, obj.h, obj.d, faces, edges, ToneLimestone);
        // variant: 0=Porta+Janela, 1=Só porta, 2=Só janela, 3=Vitrine
        const int v = qBound(0, obj.variant, 3);
        const double zs[2] = {obj.d * 0.5 + 0.004, -obj.d * 0.5 - 0.004};
        for (int side = 0; side < 2; ++side) {
            const double zz = zs[side];
            Face3D &face = faces[baseFace + side];

            if (v == 0 || v == 1) {
                const double dw = qMin(obj.w * (v == 1 ? 0.42 : 0.34), 1.05);
                const double dh = qMin(obj.h * 0.82, 2.12);
                const double dx = (v == 1) ? 0.0 : -obj.w * 0.22;
                const Vec3 d0 = localToWorld(obj, dx - dw * 0.5, 0.0, zz);
                const Vec3 d1 = localToWorld(obj, dx - dw * 0.5, dh,  zz);
                const Vec3 d2 = localToWorld(obj, dx + dw * 0.5, dh,  zz);
                const Vec3 d3 = localToWorld(obj, dx + dw * 0.5, 0.0, zz);
                addDetailLine(obj, idx, face, d0, d1, false, edges);
                addDetailLine(obj, idx, face, d1, d2, false, edges);
                addDetailLine(obj, idx, face, d2, d3, false, edges);
                addDetailLine(obj, idx, face,
                              localToWorld(obj, dx - dw * 0.5, dh * 0.84, zz),
                              localToWorld(obj, dx + dw * 0.5, dh * 0.84, zz), true, edges);
            }

            if ((v == 0 && obj.w >= 2.2) || v == 2) {
                const double ww = (v == 2) ? qMin(obj.w * 0.62, 2.20) : qMin(obj.w * 0.34, 1.35);
                const double wh = qMin(obj.h * 0.44, 1.25);
                const double wy = qMin(obj.h - wh - 0.2, 0.95);
                const double wx = (v == 2) ? 0.0 : obj.w * 0.22;
                const Vec3 w0 = localToWorld(obj, wx - ww * 0.5, wy,      zz);
                const Vec3 w1 = localToWorld(obj, wx + ww * 0.5, wy,      zz);
                const Vec3 w2 = localToWorld(obj, wx + ww * 0.5, wy + wh, zz);
                const Vec3 w3 = localToWorld(obj, wx - ww * 0.5, wy + wh, zz);
                const Vec3 mv0 = localToWorld(obj, wx, wy, zz);
                const Vec3 mv1 = localToWorld(obj, wx, wy + wh, zz);
                const Vec3 mh0 = localToWorld(obj, wx - ww * 0.5, wy + wh * 0.52, zz);
                const Vec3 mh1 = localToWorld(obj, wx + ww * 0.5, wy + wh * 0.52, zz);
                addDetailLine(obj, idx, face, w0, w1, false, edges);
                addDetailLine(obj, idx, face, w1, w2, false, edges);
                addDetailLine(obj, idx, face, w2, w3, false, edges);
                addDetailLine(obj, idx, face, w3, w0, false, edges);
                addDetailLine(obj, idx, face, mv0, mv1, true, edges);
                addDetailLine(obj, idx, face, mh0, mh1, true, edges);
                addDetailLine(obj, idx, face,
                              localToWorld(obj, wx - ww * 0.56, wy - 0.05, zz),
                              localToWorld(obj, wx + ww * 0.56, wy - 0.05, zz), false, edges);
            }

            if (v == 3) {
                // Vitrine ampla de loja/café com divisórias verticais
                const double ww = obj.w * 0.84;
                const double wh = qMin(obj.h * 0.78, 2.25);
                const double wy = qMin(0.35, obj.h * 0.14);
                const Vec3 w0 = localToWorld(obj, -ww * 0.5, wy,      zz);
                const Vec3 w1 = localToWorld(obj,  ww * 0.5, wy,      zz);
                const Vec3 w2 = localToWorld(obj,  ww * 0.5, wy + wh, zz);
                const Vec3 w3 = localToWorld(obj, -ww * 0.5, wy + wh, zz);
                addDetailLine(obj, idx, face, w0, w1, false, edges);
                addDetailLine(obj, idx, face, w1, w2, false, edges);
                addDetailLine(obj, idx, face, w2, w3, false, edges);
                addDetailLine(obj, idx, face, w3, w0, false, edges);
                const int panes = qBound(2, int(ww / 1.1), 5);
                for (int p = 1; p < panes; ++p) {
                    const double px = -ww * 0.5 + (ww * p) / panes;
                    addDetailLine(obj, idx, face,
                                  localToWorld(obj, px, wy, zz),
                                  localToWorld(obj, px, wy + wh, zz), true, edges);
                }
            }
        }
        return;
    }

    if (obj.kind == KindStairs) {
        const int steps = (obj.subParam > 0)
            ? qBound(3, obj.subParam, 18)
            : qBound(4, qRound(obj.h / 0.21), 14);
        const double stepH = obj.h / steps;
        const double stepD = obj.d / steps;
        int lastFace = -1;
        for (int s = 0; s < steps; ++s) {
            const double curH = stepH * (s + 1);
            const double cz = -obj.d * 0.5 + stepD * (s + 0.5);
            lastFace = appendBoxGeometry(obj, idx, 0.0, 0.0, cz, obj.w, curH, stepD, faces, edges, ToneLimestone);
        }
        if (lastFace >= 0) {
            const double hx = obj.w * 0.48;
            const double hz = obj.d * 0.5;
            for (double sx : {-hx, hx}) {
                const Vec3 pB0 = localToWorld(obj, sx, stepH,        -hz + stepD * 0.5);
                const Vec3 pB1 = localToWorld(obj, sx, stepH + 0.88, -hz + stepD * 0.5);
                const Vec3 pT0 = localToWorld(obj, sx, obj.h,         hz - stepD * 0.5);
                const Vec3 pT1 = localToWorld(obj, sx, obj.h + 0.88,  hz - stepD * 0.5);
                addDetIdx(lastFace + (sx < 0 ? 2 : 3), pB1, pT1, false);
                addDetIdx(lastFace + (sx < 0 ? 2 : 3), pB0, pB1, false);
                addDetIdx(lastFace + (sx < 0 ? 2 : 3), pT0, pT1, false);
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
        topFace.normal = norm3(cross3(topFace.verts[1] - topFace.verts[0], topFace.verts[2] - topFace.verts[0]));
        faces.push_back(topFace);

        // Tampa inferior: sem ela o cilindro fica oco visto de baixo (contra-plongée)
        Face3D botFace;
        botFace.objIndex = idx;
        botFace.tone = ToneSteelDark;
        for (int i = 0; i < N; ++i) botFace.verts.push_back(bot[i]);
        botFace.normal = norm3(cross3(botFace.verts[1] - botFace.verts[0], botFace.verts[2] - botFace.verts[0]));
        faces.push_back(botFace);

        for (int i = 0; i < N; ++i) {
            const int j = (i + 1) % N;
            Face3D side;
            side.objIndex = idx;
            side.tone = ToneSteelDark;
            side.verts = {bot[i], bot[j], top[j], top[i]};
            side.normal = norm3(cross3(top[i] - bot[i], bot[j] - bot[i])); // para fora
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

    if (obj.kind == KindBuilding) {
        // Prédio configurável: 1..35 andares, 12 arquiteturas/silhuetas (0..11) e 6 coberturas (0..5)
        const int style = qBound(0, obj.variant, 11);
        const int roofFlag = qBound(0, obj.extraFlag, 5);
        const bool det = sceneDetailed();
        const FaceTone wallTone = (style == 1 || style == 7) ? ToneGlassTower
            : (style == 0 || style == 3 || style == 5 || style == 6 || style == 8) ? ToneBrickWarm
            : (style == 9 || style == 11) ? ToneNeutral
            : ToneLimestone;

        auto pushSolidFace = [&](const QVector<Vec3> &v, const Vec3 &insidePt, FaceTone tn) -> int {
            Face3D fc;
            fc.objIndex = idx;
            fc.tone = tn;
            fc.verts = v;
            Vec3 n = norm3(cross3(v[1] - v[0], v[2] - v[0]));
            if (dot3(n, v[0] - insidePt) < 0.0) n = n * -1.0;
            fc.normal = n;
            const int out = faces.size();
            faces.push_back(fc);
            return out;
        };

        // Caixa fechada no mundo: base no centro c, eixo u ao longo da fachada, n para fora.
        // Retorna o índice da face de frente (+n).
        auto worldBox = [&](const Vec3 &c, const Vec3 &u, const Vec3 &n, double hu, double hn, double h, FaceTone tn) -> int {
            const Vec3 up(0.0, 1.0, 0.0);
            Vec3 p[8];
            for (int k = 0; k < 8; ++k) {
                const double su = (k & 1) ? hu : -hu;
                const double sn = (k & 2) ? hn : -hn;
                const double sy = (k & 4) ? h : 0.0;
                p[k] = c + u * su + n * sn + up * sy;
            }
            const Vec3 in = c + up * (h * 0.5);
            const int front = pushSolidFace({p[2], p[3], p[7], p[6]}, in, tn); // +n
            pushSolidFace({p[0], p[1], p[5], p[4]}, in, tn);                    // -n
            pushSolidFace({p[0], p[2], p[6], p[4]}, in, tn);                    // -u
            pushSolidFace({p[1], p[3], p[7], p[5]}, in, tn);                    // +u
            pushSolidFace({p[4], p[5], p[7], p[6]}, in, tn);                    // topo
            pushSolidFace({p[0], p[1], p[3], p[2]}, in, tn);                    // base
            const int e[12][2] = {{0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7}};
            for (const auto &ed : e) edges.push_back({p[ed[0]], p[ed[1]], idx, false});
            return front;
        };

        const int totalFloors = (obj.subParam > 0)
            ? qBound(1, obj.subParam, 35)
            : qBound(1, qRound(obj.h / 3.2), 35);

        // Decorador parametrizado para qualquer face retangular plana (suporta pilastras, vitrines, vidros e janelas)
        auto decoratePlanarFace = [&](int faceIndex, const Vec3 &originCenter, const Vec3 &uAxis, const Vec3 &outNorm,
                                      double spanW, double yBase, int nFl, double flH, bool allowStorefront, int facadeStyle,
                                      int sideSeed = 0) {
            if (nFl <= 0 || spanW < 0.8) return;
            const bool brickWin = (facadeStyle == 0 || facadeStyle == 3 || facadeStyle == 8 || facadeStyle == 9);
            // yVal é altura local (como yBase); originCenter já está na altura do mundo de yBase.
            // (Antes subtraía originCenter.y: com o prédio fora do chão, como o skyline do Rooftop
            // com base a -10 m, janelas e andares flutuavam 10 m acima do telhado.)
            auto pt = [&](double u, double yVal) -> Vec3 {
                return originCenter + uAxis * u + Vec3(0.0, yVal - yBase, 0.0) + outNorm * 0.014;
            };

            const double margin = qMin(0.32, spanW * 0.06);
            if (spanW >= 2.8 && facadeStyle != 1) {
                addDetIdx(faceIndex, pt(-spanW * 0.5 + margin, yBase), pt(-spanW * 0.5 + margin, yBase + nFl * flH), true);
                addDetIdx(faceIndex, pt( spanW * 0.5 - margin, yBase), pt( spanW * 0.5 - margin, yBase + nFl * flH), true);
            }
            for (int f = 1; f < nFl; ++f) {
                const double fy = yBase + f * flH;
                addDetIdx(faceIndex, pt(-spanW * 0.5, fy), pt(spanW * 0.5, fy), true);
            }

            const double innerSpan = qMax(0.6, spanW - 2.0 * margin);
            const int cols = qBound(1, int(innerSpan / (facadeStyle == 6 ? 2.1 : facadeStyle == 9 ? 1.9 : 1.45)), 9);
            const double cellW = innerSpan / cols;
            const bool drawSashes = (nFl <= (det ? 20 : 12));

            // Pilastras Déco: faixas verticais entre as colunas de janela, do chão ao topo
            if (facadeStyle == 10) {
                for (int c = 0; c <= cols; ++c) {
                    const double u = -innerSpan * 0.5 + c * cellW;
                    addDetIdx(faceIndex, pt(u - 0.11, yBase), pt(u - 0.11, yBase + nFl * flH), false);
                    addDetIdx(faceIndex, pt(u + 0.11, yBase), pt(u + 0.11, yBase + nFl * flH), false);
                }
            }

            for (int f = 0; f < nFl; ++f) {
                const double fy = yBase + f * flH;
                if (allowStorefront && (facadeStyle == 2 || facadeStyle == 6 || facadeStyle == 8) && f == 0) {
                    const double vw = innerSpan * (facadeStyle == 6 ? 0.62 : 0.90);
                    const double vh = qMin(flH * 0.80, 2.85);
                    const double vy = yBase + (facadeStyle == 6 ? 0.02 : 0.10);
                    addDetIdx(faceIndex, pt(-vw * 0.5, vy),      pt( vw * 0.5, vy),      false);
                    addDetIdx(faceIndex, pt( vw * 0.5, vy),      pt( vw * 0.5, vy + vh), false);
                    addDetIdx(faceIndex, pt( vw * 0.5, vy + vh), pt(-vw * 0.5, vy + vh), false);
                    addDetIdx(faceIndex, pt(-vw * 0.5, vy + vh), pt(-vw * 0.5, vy),      false);
                    if (facadeStyle == 6) {
                        for (int sl = 1; sl <= 4; ++sl) {
                            const double sy = vy + (vh * sl) / 5.0;
                            addDetIdx(faceIndex, pt(-vw * 0.48, sy), pt(vw * 0.48, sy), true);
                        }
                    } else {
                        addDetIdx(faceIndex, pt(-vw * 0.5, vy + vh * 0.82), pt(vw * 0.5, vy + vh * 0.82), true);
                        const int panes = qBound(2, int(vw / 1.25), 6);
                        for (int p = 1; p < panes; ++p) {
                            const double u = -vw * 0.5 + (vw * p) / panes;
                            addDetIdx(faceIndex, pt(u, vy), pt(u, vy + vh), true);
                        }
                    }
                    continue;
                }

                if (facadeStyle == 1) {
                    const double y0 = fy + flH * 0.22;
                    const double y1 = fy + flH * 0.80;
                    const double hw = innerSpan * 0.47;
                    addDetIdx(faceIndex, pt(-hw, y0), pt( hw, y0), false);
                    addDetIdx(faceIndex, pt(-hw, y1), pt( hw, y1), false);
                    addDetIdx(faceIndex, pt(-hw, y0), pt(-hw, y1), true);
                    addDetIdx(faceIndex, pt( hw, y0), pt( hw, y1), true);
                    for (int c = 1; c < cols; ++c) {
                        const double u = -hw + (2.0 * hw * c) / cols;
                        addDetIdx(faceIndex, pt(u, y0), pt(u, y1), true);
                    }
                    continue;
                }

                const double wy0 = fy + flH * (facadeStyle == 6 ? 0.30 : facadeStyle == 10 ? 0.16 : 0.25);
                const double wy1 = fy + flH * (facadeStyle == 6 ? 0.80 : facadeStyle == 10 ? 0.86 : 0.76);
                const double ww = cellW * (facadeStyle == 6 ? 0.72 : facadeStyle == 10 ? 0.46 : facadeStyle == 9 ? 0.44 : 0.56);
                for (int c = 0; c < cols; ++c) {
                    const double cx = -innerSpan * 0.5 + (c + 0.5) * cellW;
                    const bool doorHere = allowStorefront && f == 0 && c == cols / 2
                        && (facadeStyle == 3 || facadeStyle == 9 || (det && facadeStyle == 0));
                    if (doorHere) {
                        const double dy0 = yBase + qMin(0.62, flH * 0.22);
                        const double dy1 = yBase + flH * 0.86;
                        const double dw = qMin(cellW * 0.70, 1.15);
                        addDetIdx(faceIndex, pt(cx - dw * 0.5, dy0), pt(cx + dw * 0.5, dy0), false);
                        addDetIdx(faceIndex, pt(cx + dw * 0.5, dy0), pt(cx + dw * 0.5, dy1), false);
                        addDetIdx(faceIndex, pt(cx + dw * 0.5, dy1), pt(cx - dw * 0.5, dy1), false);
                        addDetIdx(faceIndex, pt(cx - dw * 0.5, dy1), pt(cx - dw * 0.5, dy0), false);
                        if (det) {
                            // folha da porta, almofadas e bandeira de vidro em cima
                            const double fan = dy1 - qMin(0.42, (dy1 - dy0) * 0.18);
                            addDetIdx(faceIndex, pt(cx - dw * 0.5, fan), pt(cx + dw * 0.5, fan), true);
                            addDetIdx(faceIndex, pt(cx, dy0), pt(cx, fan), true);
                            const double pa = dy0 + (fan - dy0) * 0.12, pb = dy0 + (fan - dy0) * 0.45;
                            for (double sx : {-1.0, 1.0}) {
                                const double x0 = cx + sx * dw * 0.10, x1 = cx + sx * dw * 0.40;
                                addDetIdx(faceIndex, pt(x0, pa), pt(x1, pa), true);
                                addDetIdx(faceIndex, pt(x0, pb), pt(x1, pb), true);
                                addDetIdx(faceIndex, pt(x0, pa), pt(x0, pb), true);
                                addDetIdx(faceIndex, pt(x1, pa), pt(x1, pb), true);
                            }
                            // moldura em volta da porta
                            addDetIdx(faceIndex, pt(cx - dw * 0.62, dy0), pt(cx - dw * 0.62, dy1 + 0.12), false);
                            addDetIdx(faceIndex, pt(cx + dw * 0.62, dy0), pt(cx + dw * 0.62, dy1 + 0.12), false);
                            addDetIdx(faceIndex, pt(cx - dw * 0.70, dy1 + 0.12), pt(cx + dw * 0.70, dy1 + 0.12), false);
                        }
                        continue;
                    }
                    const Vec3 p0 = pt(cx - ww * 0.5, wy0);
                    const Vec3 p1 = pt(cx + ww * 0.5, wy0);
                    const Vec3 p2 = pt(cx + ww * 0.5, wy1);
                    const Vec3 p3 = pt(cx - ww * 0.5, wy1);
                    addDetIdx(faceIndex, p0, p1, false);
                    addDetIdx(faceIndex, p1, p2, false);
                    addDetIdx(faceIndex, p2, p3, false);
                    addDetIdx(faceIndex, p3, p0, false);
                    if (drawSashes) {
                        addDetIdx(faceIndex, pt(cx - ww * 0.58, wy0 - 0.04), pt(cx + ww * 0.58, wy0 - 0.04), false);
                        addDetIdx(faceIndex, pt(cx - ww * 0.5, (wy0 + wy1) * 0.5), pt(cx + ww * 0.5, (wy0 + wy1) * 0.5), true);
                        if (facadeStyle == 3 || facadeStyle == 8) {
                            // Verga superior clássica de Brownstone / cortiço
                            addDetIdx(faceIndex, pt(cx - ww * 0.60, wy1 + 0.05), pt(cx + ww * 0.60, wy1 + 0.05), false);
                        }
                    }
                    if (det && drawSashes) {
                        // Moldura interna, peitoril com espessura e verga com altura
                        const double in = qMin(0.07, ww * 0.08);
                        addDetIdx(faceIndex, pt(cx - ww * 0.5 + in, wy0 + in), pt(cx + ww * 0.5 - in, wy0 + in), true);
                        addDetIdx(faceIndex, pt(cx - ww * 0.5 + in, wy1 - in), pt(cx + ww * 0.5 - in, wy1 - in), true);
                        addDetIdx(faceIndex, pt(cx - ww * 0.5 + in, wy0 + in), pt(cx - ww * 0.5 + in, wy1 - in), true);
                        addDetIdx(faceIndex, pt(cx + ww * 0.5 - in, wy0 + in), pt(cx + ww * 0.5 - in, wy1 - in), true);
                        addDetIdx(faceIndex, pt(cx, (wy0 + wy1) * 0.5), pt(cx, wy1 - in), true);
                        addDetIdx(faceIndex, pt(cx - ww * 0.58, wy0 - 0.13), pt(cx + ww * 0.58, wy0 - 0.13), false);
                        addDetIdx(faceIndex, pt(cx - ww * 0.58, wy0 - 0.13), pt(cx - ww * 0.58, wy0 - 0.04), false);
                        addDetIdx(faceIndex, pt(cx + ww * 0.58, wy0 - 0.13), pt(cx + ww * 0.58, wy0 - 0.04), false);
                        if (brickWin || facadeStyle == 10) {
                            const double hy = wy1 + 0.05, hy2 = wy1 + 0.20;
                            addDetIdx(faceIndex, pt(cx - ww * 0.60, hy2), pt(cx + ww * 0.60, hy2), false);
                            addDetIdx(faceIndex, pt(cx - ww * 0.60, hy), pt(cx - ww * 0.60, hy2), false);
                            addDetIdx(faceIndex, pt(cx + ww * 0.60, hy), pt(cx + ww * 0.60, hy2), false);
                            if (facadeStyle != 10) {
                                // pedra-chave no meio da verga
                                addDetIdx(faceIndex, pt(cx - 0.08, hy), pt(cx - 0.11, hy2 + 0.05), false);
                                addDetIdx(faceIndex, pt(cx + 0.08, hy), pt(cx + 0.11, hy2 + 0.05), false);
                            }
                        }
                        if (facadeStyle == 9) {
                            // venezianas dos dois lados da janela da casa
                            for (double sx : {-1.0, 1.0}) {
                                const double x0 = cx + sx * ww * 0.56, x1 = cx + sx * ww * 0.98;
                                addDetIdx(faceIndex, pt(x0, wy0), pt(x0, wy1), false);
                                addDetIdx(faceIndex, pt(x1, wy0), pt(x1, wy1), false);
                                addDetIdx(faceIndex, pt(x0, wy1), pt(x1, wy1), false);
                                addDetIdx(faceIndex, pt(x0, wy0), pt(x1, wy0), false);
                                for (int sl = 1; sl < 7; ++sl) {
                                    const double sy = wy0 + (wy1 - wy0) * sl / 7.0;
                                    addDetIdx(faceIndex, pt(x0, sy), pt(x1, sy), true);
                                }
                            }
                        }
                        // Ar-condicionado de janela em algumas janelas (sempre as mesmas)
                        const quint32 hsh = quint32(f * 73856093u) ^ quint32(c * 19349663u) ^ quint32((sideSeed + 7) * 83492791u);
                        if ((facadeStyle == 0 || facadeStyle == 3 || facadeStyle == 8) && f >= 1 && nFl <= 14
                            && ww >= 0.55 && (hsh % 6u) == 0u) {
                            const Vec3 base = originCenter + uAxis * cx + Vec3(0.0, wy0 + 0.01 - yBase, 0.0) + outNorm * 0.20;
                            const double hu = qMin(0.33, ww * 0.42);
                            const int ac = worldBox(base, uAxis, outNorm, hu, 0.20, 0.36, ToneNeutral);
                            const Vec3 fo = outNorm * 0.205;
                            for (int gl = 1; gl <= 3; ++gl) {
                                const double gy = wy0 + 0.01 + 0.36 * gl / 4.0 - yBase;
                                addDetIdx(ac, originCenter + uAxis * (cx - hu * 0.8) + Vec3(0.0, gy, 0.0) + outNorm * 0.20 + fo,
                                              originCenter + uAxis * (cx + hu * 0.8) + Vec3(0.0, gy, 0.0) + outNorm * 0.20 + fo, true);
                            }
                        }
                    }
                }
            }
        };

        auto decorateBoxTier = [&](int boxFace, double bxW, double bxD, double yBase, int nFl, double flH, bool allowGround, int fStyle) {
            const Vec3 uX = norm3(localToWorld(obj, 1.0, 0.0, 0.0) - localToWorld(obj, 0.0, 0.0, 0.0));
            const Vec3 uZ = norm3(localToWorld(obj, 0.0, 0.0, 1.0) - localToWorld(obj, 0.0, 0.0, 0.0));
            decoratePlanarFace(boxFace + 0, localToWorld(obj, 0.0, yBase,  bxD * 0.5), uX,      uZ,       bxW, yBase, nFl, flH, allowGround, fStyle, idx * 4 + 0);
            decoratePlanarFace(boxFace + 1, localToWorld(obj, 0.0, yBase, -bxD * 0.5), uX * -1, uZ * -1,  bxW, yBase, nFl, flH, allowGround, fStyle, idx * 4 + 1);
            decoratePlanarFace(boxFace + 2, localToWorld(obj, -bxW * 0.5, yBase, 0.0), uZ,      uX * -1,  bxD, yBase, nFl, flH, allowGround, fStyle, idx * 4 + 2);
            decoratePlanarFace(boxFace + 3, localToWorld(obj,  bxW * 0.5, yBase, 0.0), uZ * -1, uX,       bxD, yBase, nFl, flH, allowGround, fStyle, idx * 4 + 3);
        };

        // Cobertura parametrizada aplicável ao topo (topW × topD na altura topBaseY)
        auto buildRoofTopping = [&](double topW, double topD, double topBaseY) {
            if (roofFlag == 1 || roofFlag == 2 || roofFlag == 5) {
                appendBoxGeometry(obj, idx, 0.0, topBaseY - 0.04, 0.0, topW + 0.24, 0.24, topD + 0.24, faces, edges, ToneLimestone);
                const double ph = 0.48;
                const double pt = qMin(0.22, qMin(topW, topD) * 0.12);
                const double py = topBaseY + 0.20;
                appendBoxGeometry(obj, idx, 0.0, py,  topD * 0.5 - pt * 0.5, topW, ph, pt, faces, edges, wallTone);
                appendBoxGeometry(obj, idx, 0.0, py, -topD * 0.5 + pt * 0.5, topW, ph, pt, faces, edges, wallTone);
                appendBoxGeometry(obj, idx, -topW * 0.5 + pt * 0.5, py, 0.0, pt, ph, qMax(0.1, topD - 2.0 * pt), faces, edges, wallTone);
                appendBoxGeometry(obj, idx,  topW * 0.5 - pt * 0.5, py, 0.0, pt, ph, qMax(0.1, topD - 2.0 * pt), faces, edges, wallTone);
                if (roofFlag == 2) {
                    const double rw = qBound(0.9, topW * 0.36, 3.0);
                    const double rd = qBound(0.9, topD * 0.36, 3.0);
                    const double rh = qBound(1.5, obj.h * 0.14, 2.6);
                    appendBoxGeometry(obj, idx, -topW * 0.15, py, -topD * 0.15, rw, rh, rd, faces, edges, ToneNeutral);
                    appendBoxGeometry(obj, idx,  topW * 0.20, py,  topD * 0.16, rw * 0.55, rh * 0.52, rd * 0.55, faces, edges, ToneSteelDark);
                } else if (roofFlag == 5) {
                    // Caixa d'água clássica de madeira de NY em cima do prédio
                    const double tw = qBound(1.4, qMin(topW, topD) * 0.38, 2.7);
                    const double legH = 1.45;
                    const double tankH = 1.95;
                    const double ox = -topW * 0.14, oz = -topD * 0.12;
                    const double lr = tw * 0.34;
                    for (double sx : {-1.0, 1.0}) {
                        for (double sz : {-1.0, 1.0}) {
                            appendBoxGeometry(obj, idx, ox + sx * lr, py, oz + sz * lr, 0.14, legH, 0.14, faces, edges, ToneSteelDark);
                        }
                    }
                    constexpr int SEG = 8;
                    const Vec3 inTank = localToWorld(obj, ox, py + legH + tankH * 0.5, oz);
                    {
                        QVector<Vec3> tankBase;
                        for (int s = 0; s < SEG; ++s) {
                            const double a = (2.0 * M_PI * s) / SEG;
                            tankBase.push_back(localToWorld(obj, ox + std::cos(a) * tw * 0.5, py + legH, oz + std::sin(a) * tw * 0.5));
                        }
                        pushSolidFace(tankBase, inTank, ToneWoodCedar);
                    }
                    const Vec3 apex = localToWorld(obj, ox, py + legH + tankH + 0.85, oz);
                    for (int s = 0; s < SEG; ++s) {
                        const double a0 = (2.0 * M_PI * s) / SEG;
                        const double a1 = (2.0 * M_PI * ((s + 1) % SEG)) / SEG;
                        const double rT = tw * 0.5;
                        const Vec3 b0 = localToWorld(obj, ox + std::cos(a0) * rT, py + legH, oz + std::sin(a0) * rT);
                        const Vec3 b1 = localToWorld(obj, ox + std::cos(a1) * rT, py + legH, oz + std::sin(a1) * rT);
                        const Vec3 t1 = localToWorld(obj, ox + std::cos(a1) * rT, py + legH + tankH, oz + std::sin(a1) * rT);
                        const Vec3 t0 = localToWorld(obj, ox + std::cos(a0) * rT, py + legH + tankH, oz + std::sin(a0) * rT);
                        pushSolidFace({b0, b1, t1, t0}, inTank, ToneWoodCedar);
                        pushSolidFace({t0, t1, apex}, inTank, ToneSteelDark);
                        edges.push_back({b0, b1, idx, false});
                        edges.push_back({t0, t1, idx, false});
                        edges.push_back({b0, t0, idx, s % 2 == 1});
                        edges.push_back({t0, apex, idx, s % 2 == 1});
                    }
                }
            } else if (roofFlag == 3) {
                // Coroa recuada Art Déco + mastro/pináculo
                appendBoxGeometry(obj, idx, 0.0, topBaseY, 0.0, topW + 0.26, 0.26, topD + 0.26, faces, edges, ToneLimestone);
                const double cw = topW * 0.68, cd = topD * 0.68;
                const double ch = qBound(1.6, obj.h * 0.14, 4.2);
                const int fCr = appendBoxGeometry(obj, idx, 0.0, topBaseY + 0.26, 0.0, cw, ch, cd, faces, edges, wallTone);
                decorateBoxTier(fCr, cw, cd, topBaseY + 0.26, qMax(1, qRound(ch / 2.8)), ch / qMax(1, qRound(ch / 2.8)), false, (style == 1 || style == 7) ? 1 : 0);
                const double t2 = topBaseY + 0.26 + ch;
                appendBoxGeometry(obj, idx, 0.0, t2, 0.0, cw * 0.50, 1.5, cd * 0.50, faces, edges, ToneLimestone);
                appendBoxGeometry(obj, idx, 0.0, t2 + 1.5, 0.0, 0.18, qBound(2.2, obj.h * 0.16, 5.4), 0.18, faces, edges, ToneSteelDark);
            } else if (roofFlag == 4) {
                // Telhado de 2 águas com beiral sobre o prédio
                const double hx = topW * 0.5 + 0.22;
                const double hz = topD * 0.5 + 0.22;
                const double rh = qBound(1.2, qMin(topW, topD) * 0.34, 3.6);
                const Vec3 b0 = localToWorld(obj, -hx, topBaseY, -hz);
                const Vec3 b1 = localToWorld(obj,  hx, topBaseY, -hz);
                const Vec3 b2 = localToWorld(obj,  hx, topBaseY,  hz);
                const Vec3 b3 = localToWorld(obj, -hx, topBaseY,  hz);
                const Vec3 r0 = localToWorld(obj, 0.0, topBaseY + rh, -hz);
                const Vec3 r1 = localToWorld(obj, 0.0, topBaseY + rh,  hz);
                const Vec3 inside = localToWorld(obj, 0.0, topBaseY + rh * 0.3, 0.0);
                pushSolidFace({b0, b1, r0}, inside, wallTone);
                pushSolidFace({b2, b3, r1}, inside, wallTone);
                pushSolidFace({b3, b0, r0, r1}, inside, ToneBrickWarm);
                pushSolidFace({b1, b2, r1, r0}, inside, ToneBrickWarm);
                pushSolidFace({b0, b1, b2, b3}, inside, ToneLimestone);
                edges.push_back({b0, b1, idx, false}); edges.push_back({b1, b2, idx, false});
                edges.push_back({b2, b3, idx, false}); edges.push_back({b3, b0, idx, false});
                edges.push_back({r0, r1, idx, false});
                edges.push_back({b0, r0, idx, false}); edges.push_back({b1, r0, idx, false});
                edges.push_back({b3, r1, idx, false}); edges.push_back({b2, r1, idx, false});
            }
        };

        // --- ESTILO 7: TORRE CURVA / CILÍNDRICA MODERNA (12 faces) ---
        if (style == 7) {
            constexpr int SEG = 12;
            const double rx = obj.w * 0.5;
            const double rz = obj.d * 0.5;
            const double flH = obj.h / totalFloors;
            const Vec3 inside = localToWorld(obj, 0.0, obj.h * 0.5, 0.0);
            QVector<Vec3> bot(SEG), top(SEG);
            for (int i = 0; i < SEG; ++i) {
                const double a = (2.0 * M_PI * i) / SEG;
                bot[i] = localToWorld(obj, std::cos(a) * rx, 0.0,   std::sin(a) * rz);
                top[i] = localToWorld(obj, std::cos(a) * rx, obj.h, std::sin(a) * rz);
            }
            for (int i = 0; i < SEG; ++i) {
                const int j = (i + 1) % SEG;
                const int fi = pushSolidFace({bot[j], bot[i], top[i], top[j]}, inside, ToneGlassTower);
                edges.push_back({bot[i], bot[j], idx, false});
                edges.push_back({top[i], top[j], idx, false});
                edges.push_back({bot[i], top[i], idx, true});
                const double a0 = (2.0 * M_PI * i) / SEG;
                const double a1 = (2.0 * M_PI * j) / SEG;
                for (int f = 1; f < totalFloors; ++f) {
                    const double fy = f * flH;
                    const Vec3 p0 = localToWorld(obj, std::cos(a0) * (rx + 0.014), fy, std::sin(a0) * (rz + 0.014));
                    const Vec3 p1 = localToWorld(obj, std::cos(a1) * (rx + 0.014), fy, std::sin(a1) * (rz + 0.014));
                    addDetIdx(fi, p0, p1, f % 2 != 0);
                }
            }
            pushSolidFace(top, inside, ToneLimestone);
            QVector<Vec3> botRev = bot;
            std::reverse(botRev.begin(), botRev.end());
            pushSolidFace(botRev, inside, ToneLimestone);
            if (roofFlag == 3 || roofFlag == 2 || roofFlag == 5) {
                buildRoofTopping(obj.w * 0.76, obj.d * 0.76, obj.h);
            }
            return;
        }

        // --- ESTILO 5: ESQUINA CHANFRADA / FLATIRON (prisma pentagonal com fachada a 45°) ---
        if (style == 5) {
            const double hx = obj.w * 0.5;
            const double hz = obj.d * 0.5;
            const double chX = qMin(obj.w * 0.42, qMin(obj.w, obj.d) * 0.45);
            const double chZ = qMin(obj.d * 0.42, qMin(obj.w, obj.d) * 0.45);
            // 5 vértices da planta no sentido anti-horário visto de frente:
            // 0: (-hx, +hz), 1: (+hx - chX, +hz), 2: (+hx, +hz - chZ) [chanfro!], 3: (+hx, -hz), 4: (-hx, -hz)
            const double px[5] = {-hx, hx - chX, hx,        hx,  -hx};
            const double pz[5] = { hz, hz,       hz - chZ, -hz,  -hz};
            QVector<Vec3> bot(5), top(5), capB(5), capT(5);
            for (int i = 0; i < 5; ++i) {
                bot[i]  = localToWorld(obj, px[i], 0.0,   pz[i]);
                top[i]  = localToWorld(obj, px[i], obj.h, pz[i]);
                capB[i] = localToWorld(obj, px[i] * 1.04, obj.h,        pz[i] * 1.04);
                capT[i] = localToWorld(obj, px[i] * 1.04, obj.h + 0.28, pz[i] * 1.04);
            }
            const Vec3 inside = localToWorld(obj, -hx * 0.15, obj.h * 0.5, -hz * 0.15);
            const double flH = obj.h / totalFloors;
            for (int i = 0; i < 5; ++i) {
                const int j = (i + 1) % 5;
                const int fi = pushSolidFace({bot[i], bot[j], top[j], top[i]}, inside, wallTone);
                edges.push_back({bot[i], bot[j], idx, false});
                edges.push_back({top[i], top[j], idx, false});
                edges.push_back({bot[i], top[i], idx, false});

                const double span = std::hypot(px[j] - px[i], pz[j] - pz[i]);
                const Vec3 midW = localToWorld(obj, (px[i] + px[j]) * 0.5, 0.0, (pz[i] + pz[j]) * 0.5);
                const Vec3 uAx = norm3(bot[j] - bot[i]);
                const Vec3 fNorm = faces[fi].normal;
                decoratePlanarFace(fi, midW, uAx, fNorm, span, 0.0, totalFloors, flH, (i <= 2), 2);

                // Cornija superior acompanhando o chanfro
                pushSolidFace({capB[i], capB[j], capT[j], capT[i]}, localToWorld(obj, -hx * 0.15, obj.h + 0.14, -hz * 0.15), ToneLimestone);
                // Face de baixo do beiral da cornija (vista em contra-plongée)
                pushSolidFace({top[i], top[j], capB[j], capB[i]}, localToWorld(obj, -hx * 0.15, obj.h + 0.14, -hz * 0.15), ToneLimestone);
                edges.push_back({capT[i], capT[j], idx, false});
            }
            pushSolidFace(capT, inside, ToneLimestone);
            pushSolidFace(bot, inside, ToneLimestone);
            if (roofFlag == 2 || roofFlag == 3 || roofFlag == 5) {
                buildRoofTopping(obj.w * 0.62, obj.d * 0.62, obj.h + 0.28);
            }
            return;
        }

        // --- ESTILO 4: ARRANHA-CÉU ESCALADO (SETBACK 3 NÍVEIS ESTILO EMPIRE / MANHATTAN) ---
        if (style == 4 && totalFloors >= 4) {
            const int fl1 = qMax(2, qRound(totalFloors * 0.42));
            const int fl2 = qMax(1, qRound(totalFloors * 0.34));
            const int fl3 = qMax(1, totalFloors - fl1 - fl2);
            const double flH = obj.h / (fl1 + fl2 + fl3);
            const double h1 = fl1 * flH;
            const double h2 = fl2 * flH;
            const double h3 = obj.h - h1 - h2;

            const int f1 = appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, obj.w, h1, obj.d, faces, edges, ToneLimestone);
            decorateBoxTier(f1, obj.w, obj.d, 0.0, fl1, flH, true, 2);
            appendBoxGeometry(obj, idx, 0.0, h1 - 0.10, 0.0, obj.w + 0.22, 0.20, obj.d + 0.22, faces, edges, ToneLimestone);

            const double w2 = obj.w * 0.76, d2 = obj.d * 0.76;
            const int f2 = appendBoxGeometry(obj, idx, 0.0, h1, 0.0, w2, h2, d2, faces, edges, ToneLimestone);
            decorateBoxTier(f2, w2, d2, h1, fl2, flH, false, 0);
            appendBoxGeometry(obj, idx, 0.0, h1 + h2 - 0.10, 0.0, w2 + 0.20, 0.20, d2 + 0.20, faces, edges, ToneLimestone);

            const double w3 = obj.w * 0.54, d3 = obj.d * 0.54;
            const int f3 = appendBoxGeometry(obj, idx, 0.0, h1 + h2, 0.0, w3, h3, d3, faces, edges, ToneLimestone);
            decorateBoxTier(f3, w3, d3, h1 + h2, fl3, flH, false, 1);

            buildRoofTopping(w3, d3, obj.h);
            return;
        }

        // --- ESTILO 11: GARAGEM / ESTACIONAMENTO (andares abertos, lajes, pilares e muretas) ---
        if (style == 11) {
            const double flH = obj.h / totalFloors;
            const double slab = qMin(0.28, flH * 0.10);
            const double wallT = 0.18;
            const double parH = qMin(1.05, flH * 0.36);
            const int colsX = qBound(2, qRound(obj.w / 5.5) + 1, 6);
            const int colsZ = qBound(2, qRound(obj.d / 5.5) + 1, 6);
            appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, obj.w, 0.10, obj.d, faces, edges, ToneSidewalk);
            for (int f = 1; f <= totalFloors; ++f) {
                const double top = f * flH;
                // pilares do andar de baixo (só os de borda quando o prédio é alto)
                for (int ix = 0; ix < colsX; ++ix) {
                    for (int iz = 0; iz < colsZ; ++iz) {
                        const bool edge = (ix == 0 || iz == 0 || ix == colsX - 1 || iz == colsZ - 1);
                        if (!edge && totalFloors > 8) continue;
                        const double cx = -obj.w * 0.5 + 0.25 + (obj.w - 0.5) * ix / (colsX - 1);
                        const double cz = -obj.d * 0.5 + 0.25 + (obj.d - 0.5) * iz / (colsZ - 1);
                        const double y0 = (f == 1) ? 0.10 : (f - 1) * flH + parH;
                        const double hC = top - slab - y0;
                        if (hC > 0.05) appendBoxGeometry(obj, idx, cx, y0, cz, 0.40, hC, 0.40, faces, edges, ToneNeutral);
                    }
                }
                const int sf = appendBoxGeometry(obj, idx, 0.0, top - slab, 0.0, obj.w, slab, obj.d, faces, edges, ToneNeutral);
                Q_UNUSED(sf);
                // muretas em volta do piso (com uma faixa no meio)
                const int m0 = appendBoxGeometry(obj, idx, 0.0, top,  obj.d * 0.5 - wallT * 0.5, obj.w, parH, wallT, faces, edges, wallTone);
                appendBoxGeometry(obj, idx, 0.0, top, -obj.d * 0.5 + wallT * 0.5, obj.w, parH, wallT, faces, edges, wallTone);
                appendBoxGeometry(obj, idx, -obj.w * 0.5 + wallT * 0.5, top, 0.0, wallT, parH, obj.d - 2.0 * wallT, faces, edges, wallTone);
                appendBoxGeometry(obj, idx,  obj.w * 0.5 - wallT * 0.5, top, 0.0, wallT, parH, obj.d - 2.0 * wallT, faces, edges, wallTone);
                if (det) {
                    const double my = top + parH * 0.5;
                    const double fz = obj.d * 0.5 + 0.014;
                    addDetIdx(m0, localToWorld(obj, -obj.w * 0.5, my, fz), localToWorld(obj, obj.w * 0.5, my, fz), true);
                    for (int ix = 0; ix < colsX; ++ix) {
                        const double cx = -obj.w * 0.5 + 0.25 + (obj.w - 0.5) * ix / (colsX - 1);
                        addDetIdx(m0, localToWorld(obj, cx, top, fz), localToWorld(obj, cx, top + parH, fz), true);
                    }
                }
            }
            if (det) {
                // postes de luz no terraço e a guarita da escada
                for (double sx : {-0.32, 0.32}) {
                    appendBoxGeometry(obj, idx, obj.w * sx, obj.h, 0.0, 0.12, 3.2, 0.12, faces, edges, ToneSteelDark);
                    appendBoxGeometry(obj, idx, obj.w * sx, obj.h + 3.2, 0.0, 0.70, 0.12, 0.26, faces, edges, ToneSteelDark);
                }
                const int st = appendBoxGeometry(obj, idx, obj.w * 0.5 - 1.6, obj.h, -obj.d * 0.5 + 1.5, 2.6, 2.5, 2.4, faces, edges, ToneNeutral);
                const double dz = -obj.d * 0.5 + 1.5 + 1.2 + 0.014;
                const double dx = obj.w * 0.5 - 1.6;
                addDetIdx(st, localToWorld(obj, dx - 0.45, obj.h, dz), localToWorld(obj, dx - 0.45, obj.h + 2.05, dz), false);
                addDetIdx(st, localToWorld(obj, dx + 0.45, obj.h, dz), localToWorld(obj, dx + 0.45, obj.h + 2.05, dz), false);
                addDetIdx(st, localToWorld(obj, dx - 0.45, obj.h + 2.05, dz), localToWorld(obj, dx + 0.45, obj.h + 2.05, dz), false);
            }
            return;
        }

        // --- ESTILOS 0, 1, 2, 3, 6, 8, 9 e 10 (Base retangular com volumes 3D arquitetônicos específicos) ---
        const double flH = obj.h / totalFloors;
        const int baseFace = appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, obj.w, obj.h, obj.d, faces, edges, wallTone);
        decorateBoxTier(baseFace, obj.w, obj.d, 0.0, totalFloors, flH, true, style);
        const bool flatRoof = (roofFlag == 0 || roofFlag == 1 || roofFlag == 2 || roofFlag == 5);

        // Cornija com mísulas no topo (sempre no cortiço; no Detalhado também nos de alvenaria)
        if (flatRoof && (style == 8 || (det && (style == 0 || style == 2 || style == 3 || style == 10)))) {
            const double cH = 0.34;
            const double cY = obj.h - cH - 0.04;
            const int cf = appendBoxGeometry(obj, idx, 0.0, cY, 0.0, obj.w + 0.40, cH, obj.d + 0.40, faces, edges, ToneLimestone);
            Q_UNUSED(cf);
            // friso logo abaixo
            appendBoxGeometry(obj, idx, 0.0, cY - 0.55, 0.0, obj.w + 0.10, 0.14, obj.d + 0.10, faces, edges, ToneLimestone);
            if (det) {
                const int nb = qBound(3, int(obj.w / 0.85), 14);
                for (int b = 0; b < nb; ++b) {
                    const double bx = -obj.w * 0.5 + 0.30 + (obj.w - 0.60) * b / (nb - 1);
                    appendBoxGeometry(obj, idx, bx, cY - 0.40, obj.d * 0.5 + 0.10, 0.13, 0.40, 0.20, faces, edges, ToneLimestone);
                }
            }
        }
        // Faixa (cinta) de pedra acima do térreo
        if (totalFloors >= 2 && (style == 8 || style == 10 || (det && style == 0))) {
            appendBoxGeometry(obj, idx, 0.0, flH - 0.10, 0.0, obj.w + 0.14, 0.20, obj.d + 0.14, faces, edges, ToneLimestone);
        }

        // Escada de incêndio presa na fachada (cortiço sempre; no Detalhado também nos residenciais)
        if (totalFloors >= 3 && (style == 8 || (det && (style == 0 || style == 3)))) {
            const int levels = qMin(totalFloors - 1, 12);
            SceneObject fe;
            fe.kind = KindFireEscape;
            fe.d = 1.15;
            double lx = 0.0, lz = 0.0, rot = 0.0;
            if (style == 0) {
                fe.w = qBound(2.2, obj.d * 0.50, 4.0);
                lx = obj.w * 0.5 + fe.d * 0.5;
                rot = 90.0;
            } else if (style == 3) {
                fe.w = qBound(1.8, obj.w * 0.36, 3.0);
                lx = -obj.w * 0.5 + fe.w * 0.5 + 0.35;
                lz = obj.d * 0.5 + fe.d * 0.5;
            } else {
                fe.w = qBound(2.4, obj.w * 0.55, 4.6);
                lz = obj.d * 0.5 + fe.d * 0.5;
            }
            const Vec3 wp = localToWorld(obj, lx, flH - 0.08, lz);
            fe.x = wp.x;
            fe.y = wp.y;
            fe.z = wp.z;
            fe.rotY = obj.rotY + rot;
            fe.h = levels * flH;
            appendFireEscapeGeometry(fe, idx, levels, flH, faces, edges);
        }

        // Letreiro do cortiço sobre as lojas; letreiro vertical na loja (Detalhado)
        if (style == 8) {
            appendBoxGeometry(obj, idx, 0.0, flH * 0.80, obj.d * 0.5 + 0.07, obj.w * 0.90, 0.50, 0.14, faces, edges, ToneBillboard);
        }
        if (det && style == 2 && totalFloors >= 3) {
            const double sh = qMin(3.4, (totalFloors - 1) * flH * 0.7);
            appendBoxGeometry(obj, idx, obj.w * 0.5 - 0.45, flH + 0.6, obj.d * 0.5 + 0.55, 0.14, sh, 0.90, faces, edges, ToneBillboard);
            appendBoxGeometry(obj, idx, obj.w * 0.5 - 0.45, flH + 0.6 + sh * 0.3, obj.d * 0.5 + 0.06, 0.08, 0.08, 0.12, faces, edges, ToneSteelDark);
        }

        // Casa: varandinha coberta na porta (e chaminé no Detalhado)
        if (style == 9) {
            const double py = qMin(flH * 0.82, 2.6);
            appendBoxGeometry(obj, idx, 0.0, py, obj.d * 0.5 + 0.55, 2.0, 0.12, 1.10, faces, edges, ToneLimestone);
            for (double sx : {-0.88, 0.88}) {
                appendBoxGeometry(obj, idx, sx, 0.12, obj.d * 0.5 + 1.0, 0.12, py - 0.12, 0.12, faces, edges, ToneNeutral);
            }
            appendBoxGeometry(obj, idx, 0.0, 0.0, obj.d * 0.5 + 0.55, 2.0, 0.12, 1.10, faces, edges, ToneSidewalk);
            if (det && roofFlag == 4) {
                const double rh = qBound(1.2, qMin(obj.w, obj.d) * 0.34, 3.6);
                appendBoxGeometry(obj, idx, obj.w * 0.28, obj.h, -obj.d * 0.18, 0.60, rh + 0.7, 0.60, faces, edges, ToneBrickWarm);
            }
        }

        // Tralha de telhado: guarita da escada, condensadoras e respiros (Detalhado)
        if (det && flatRoof && style != 6 && obj.w >= 3.4 && obj.d >= 3.4) {
            const double ry = (roofFlag == 0) ? obj.h : obj.h + 0.20;
            if (roofFlag != 2) {
                const double bw = qMin(2.2, obj.w * 0.32), bd = qMin(2.0, obj.d * 0.30);
                const double bx = obj.w * 0.5 - bw * 0.5 - 0.45, bz = -obj.d * 0.5 + bd * 0.5 + 0.45;
                const int bh = appendBoxGeometry(obj, idx, bx, ry, bz, bw, 2.3, bd, faces, edges, ToneNeutral);
                const double fz = bz + bd * 0.5 + 0.014;
                addDetIdx(bh, localToWorld(obj, bx - 0.40, ry, fz), localToWorld(obj, bx - 0.40, ry + 1.95, fz), false);
                addDetIdx(bh, localToWorld(obj, bx + 0.40, ry, fz), localToWorld(obj, bx + 0.40, ry + 1.95, fz), false);
                addDetIdx(bh, localToWorld(obj, bx - 0.40, ry + 1.95, fz), localToWorld(obj, bx + 0.40, ry + 1.95, fz), false);
            }
            const double aw = qMin(1.0, obj.w * 0.16);
            const int nAc = (obj.w >= 6.0) ? 2 : 1;
            for (int a = 0; a < nAc; ++a) {
                const double ax = -obj.w * 0.5 + 0.6 + aw * 0.5 + a * (aw + 0.35);
                const double az = obj.d * 0.5 - 0.95;
                const int ac = appendBoxGeometry(obj, idx, ax, ry, az, aw, 0.85, 0.80, faces, edges, ToneNeutral);
                const double ty = ry + 0.85 + 0.014;
                const double rr = aw * 0.32;
                // grade do ventilador em cima
                for (int k = 0; k < 6; ++k) {
                    const double a0 = 2.0 * M_PI * k / 6.0, a1 = 2.0 * M_PI * (k + 1) / 6.0;
                    addDetIdx(ac + 4, localToWorld(obj, ax + std::cos(a0) * rr, ty, az + std::sin(a0) * rr),
                                      localToWorld(obj, ax + std::cos(a1) * rr, ty, az + std::sin(a1) * rr), false);
                }
                addDetIdx(ac + 4, localToWorld(obj, ax - rr, ty, az), localToWorld(obj, ax + rr, ty, az), true);
                addDetIdx(ac + 4, localToWorld(obj, ax, ty, az - rr), localToWorld(obj, ax, ty, az + rr), true);
            }
            const double vents[3][2] = {{0.30, 0.12}, {0.05, -0.34}, {-0.30, -0.05}};
            for (const auto &v : vents) {
                appendBoxGeometry(obj, idx, obj.w * v[0], ry, obj.d * v[1], 0.16, 0.95, 0.16, faces, edges, ToneSteelDark);
                appendBoxGeometry(obj, idx, obj.w * v[0], ry + 0.95, obj.d * v[1], 0.30, 0.10, 0.30, faces, edges, ToneSteelDark);
            }
            if (style == 1 || style == 10) {
                appendBoxGeometry(obj, idx, -obj.w * 0.20, ry, obj.d * 0.20, 0.10, qBound(3.0, obj.h * 0.12, 7.0), 0.10, faces, edges, ToneSteelDark);
            }
        }

        if (style == 0 && totalFloors >= 2 && obj.w >= 2.8) {
            // Estilo 0 (Residencial c/ Sacadas): varandas projetadas em relevo 3D na fachada frontal (+Z)
            const int balCols = (obj.w >= 7.2) ? 2 : 1;
            const double bw = qBound(1.4, obj.w * (balCols == 2 ? 0.32 : 0.48), 2.8);
            const double bd = 0.58;
            const int step = (totalFloors > 14) ? 2 : 1;
            for (int f = 1; f < totalFloors; f += step) {
                const double by = f * flH;
                for (int bc = 0; bc < balCols; ++bc) {
                    const double bx = (balCols == 1) ? 0.0 : (bc == 0 ? -obj.w * 0.24 : obj.w * 0.24);
                    // Laje da sacada + guarda-corpo frontal
                    appendBoxGeometry(obj, idx, bx, by - 0.08, obj.d * 0.5 + bd * 0.5, bw, 0.12, bd, faces, edges, ToneLimestone);
                    appendBoxGeometry(obj, idx, bx, by + 0.04, obj.d * 0.5 + bd - 0.04, bw, qMin(0.88, flH * 0.30), 0.07, faces, edges, ToneSteelDark);
                }
            }
        } else if (style == 2) {
            // Estilo 2 (Loja + Marquise): marquise/toldo 3D saliente sobre a calçada + cornija comercial
            const double canopyY = qMin(obj.h * 0.85, flH - 0.08);
            const double canopyD = 0.92;
            appendBoxGeometry(obj, idx, 0.0, canopyY, obj.d * 0.5 + canopyD * 0.5, obj.w * 0.94, 0.22, canopyD, faces, edges, ToneTaxiYellow);
            if (totalFloors >= 2) {
                appendBoxGeometry(obj, idx, 0.0, flH - 0.10, 0.0, obj.w + 0.18, 0.16, obj.d + 0.18, faces, edges, ToneLimestone);
            }
        } else if (style == 3) {
            // Estilo 3 (Brownstone NY): escadaria frontal (stoop) + patamar de entrada + cornijas de pedra
            const double stoopW = qBound(1.1, obj.w * 0.28, 1.9);
            const double stoopH = qMin(0.62, flH * 0.22);
            for (int st = 0; st < 3; ++st) {
                const double sh = stoopH * (3 - st) / 3.0;
                const double sd = 0.34;
                appendBoxGeometry(obj, idx, 0.0, 0.0, obj.d * 0.5 + 0.18 + st * sd, stoopW, sh, sd, faces, edges, ToneLimestone);
            }
            for (int f = 1; f < totalFloors; f += 2) {
                appendBoxGeometry(obj, idx, 0.0, f * flH - 0.07, 0.0, obj.w + 0.16, 0.14, obj.d + 0.16, faces, edges, ToneLimestone);
            }
        } else if (style == 6) {
            // Estilo 6 (Galpão / Industrial): sheds dente-de-serra (sawtooth skylights) no telhado!
            const int sheds = qBound(2, qRound(obj.d / 3.2), 5);
            const double segD = (obj.d * 0.92) / sheds;
            const double shH = qBound(0.85, segD * 0.42, 1.85);
            const double hx = obj.w * 0.46;
            for (int s = 0; s < sheds; ++s) {
                const double z0 = -obj.d * 0.46 + s * segD;
                const double z1 = z0 + segD;
                const Vec3 b0 = localToWorld(obj, -hx, obj.h, z0);
                const Vec3 b1 = localToWorld(obj,  hx, obj.h, z0);
                const Vec3 b2 = localToWorld(obj,  hx, obj.h, z1);
                const Vec3 b3 = localToWorld(obj, -hx, obj.h, z1);
                const Vec3 t2 = localToWorld(obj,  hx, obj.h + shH, z1);
                const Vec3 t3 = localToWorld(obj, -hx, obj.h + shH, z1);
                const Vec3 inS = localToWorld(obj, 0.0, obj.h + shH * 0.3, (z0 + z1) * 0.5);
                pushSolidFace({b3, b2, t2, t3}, inS, ToneGlassTower); // claraboia vertical envidraçada
                pushSolidFace({b0, b1, t2, t3}, inS, ToneSteelDark);  // água inclinada metálica
                pushSolidFace({b0, b3, t3}, inS, wallTone);
                pushSolidFace({b1, b2, t2}, inS, wallTone);
                edges.push_back({t3, t2, idx, false});
                edges.push_back({b0, t3, idx, false}); edges.push_back({b1, t2, idx, false});
                edges.push_back({b3, t3, idx, false}); edges.push_back({b2, t2, idx, false});
            }
            return;
        }

        buildRoofTopping(obj.w, obj.d, obj.h);
        return;
    }

    if (obj.kind == KindRamp) {
        const double hx = obj.w * 0.5;
        const double hz = obj.d * 0.5;
        const Vec3 b0 = localToWorld(obj, -hx, 0.0,   -hz);
        const Vec3 b1 = localToWorld(obj,  hx, 0.0,   -hz);
        const Vec3 b2 = localToWorld(obj,  hx, 0.0,    hz);
        const Vec3 b3 = localToWorld(obj, -hx, 0.0,    hz);
        const Vec3 t0 = localToWorld(obj, -hx, obj.h, -hz);
        const Vec3 t1 = localToWorld(obj,  hx, obj.h, -hz);

        auto pushFace = [&](const QVector<Vec3> &v) {
            Face3D fc;
            fc.objIndex = idx;
            fc.tone = ToneLimestone;
            fc.verts = v;
            fc.normal = norm3(cross3(v[1] - v[0], v[2] - v[0]));
            faces.push_back(fc);
        };
        pushFace({b3, b2, t1, t0});
        pushFace({b1, b0, t0, t1});
        pushFace({b0, b3, t0});
        pushFace({b2, b1, t1});
        pushFace({b0, b1, b2, b3});

        edges.push_back({b0, b1, idx, false});
        edges.push_back({b1, b2, idx, false});
        edges.push_back({b2, b3, idx, false});
        edges.push_back({b3, b0, idx, false});
        edges.push_back({t0, t1, idx, false});
        edges.push_back({b0, t0, idx, false});
        edges.push_back({b1, t1, idx, false});
        edges.push_back({b3, t0, idx, false});
        edges.push_back({b2, t1, idx, false});
        return;
    }

    if (obj.kind == KindArch) {
        const double pilW = qMax(0.18, obj.w * 0.24);
        const double topH = qMax(0.24, obj.h * 0.24);
        const double openH = qMax(0.2, obj.h - topH);
        appendBoxGeometry(obj, idx, -obj.w * 0.5 + pilW * 0.5, 0.0, 0.0, pilW, openH, obj.d, faces, edges, ToneLimestone);
        appendBoxGeometry(obj, idx,  obj.w * 0.5 - pilW * 0.5, 0.0, 0.0, pilW, openH, obj.d, faces, edges, ToneLimestone);
        appendBoxGeometry(obj, idx,  0.0, openH, 0.0, obj.w, topH, obj.d, faces, edges, ToneLimestone);
        const double ch = qMin((obj.w - 2.0 * pilW) * 0.22, openH * 0.22);
        if (ch > 0.06) {
            appendBoxGeometry(obj, idx, -obj.w * 0.5 + pilW + ch * 0.45, openH - ch, 0.0, ch, ch, obj.d * 0.96, faces, edges, ToneLimestone);
            appendBoxGeometry(obj, idx,  obj.w * 0.5 - pilW - ch * 0.45, openH - ch, 0.0, ch, ch, obj.d * 0.96, faces, edges, ToneLimestone);
        }
        return;
    }

    if (obj.kind == KindDome) {
        constexpr int SLICES = 8;
        constexpr int RINGS = 4;
        const double rx = obj.w * 0.5;
        const double ry = obj.h * 0.5;
        const double rz = obj.d * 0.5;
        const double cy = ry;

        QVector<QVector<Vec3>> rings(RINGS + 1, QVector<Vec3>(SLICES));
        for (int r = 0; r <= RINGS; ++r) {
            const double phi = -M_PI * 0.5 + (M_PI * r) / RINGS;
            const double cp = std::cos(phi);
            const double sp = std::sin(phi);
            for (int s = 0; s < SLICES; ++s) {
                const double th = (2.0 * M_PI * s) / SLICES;
                rings[r][s] = localToWorld(obj, std::cos(th) * cp * rx, cy + sp * ry, std::sin(th) * cp * rz);
            }
        }
        for (int r = 0; r < RINGS; ++r) {
            for (int s = 0; s < SLICES; ++s) {
                const int sn = (s + 1) % SLICES;
                QVector<Vec3> v;
                if (r == 0) {
                    v = {rings[0][0], rings[1][s], rings[1][sn]};
                } else if (r == RINGS - 1) {
                    v = {rings[r][sn], rings[r][s], rings[RINGS][0]};
                } else {
                    v = {rings[r][sn], rings[r][s], rings[r + 1][s], rings[r + 1][sn]};
                }
                Face3D fc;
                fc.objIndex = idx;
                fc.tone = ToneLimestone;
                fc.verts = v;
                fc.normal = norm3(cross3(v[1] - v[0], v[2] - v[0]));
                faces.push_back(fc);
                edges.push_back({v[0], v[1], idx, r != 2});
                if (r == 0) edges.push_back({v[1], v[2], idx, true});
                if (v.size() == 4) edges.push_back({v[1], v[2], idx, s % 2 == 1});
            }
        }
        return;
    }

    if (obj.kind == KindVehicle) {
        const int v = qBound(0, obj.variant, 3);
        if (v == 3) {
            // 3: Táxi Amarelo de Nova York esculpido (para-brisa inclinado, faróis, portas e luminoso TAXI)
            const double w = obj.w, h = obj.h, d = obj.d;
            const double yClear = h * 0.16;
            const double yBelt  = h * 0.54;
            const double yRoof  = h * 0.89;
            const double wx = w * 0.43, wz = d * 0.30, ww = w * 0.15, wd = d * 0.17, wh = h * 0.34;
            appendBoxGeometry(obj, idx, -wx, 0.0, -wz, ww, wh, wd, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx,  wx, 0.0, -wz, ww, wh, wd, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx, -wx, 0.0,  wz, ww, wh, wd, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx,  wx, 0.0,  wz, ww, wh, wd, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx, 0.0, yClear * 0.85,  d * 0.49, w * 0.96, h * 0.13, d * 0.06, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx, 0.0, yClear * 0.85, -d * 0.49, w * 0.96, h * 0.13, d * 0.06, faces, edges, ToneSteelDark);

            const int fBody = appendBoxGeometry(obj, idx, 0.0, yClear, 0.0, w, yBelt - yClear, d, faces, edges, ToneTaxiYellow);
            const double fz = d * 0.5 + 0.008;
            auto addRectDet = [&](int fi, const Vec3 &p0, const Vec3 &p1, const Vec3 &p2, const Vec3 &p3, bool sub, bool br = false) {
                addDetIdx(fi, p0, p1, sub, br); addDetIdx(fi, p1, p2, sub, br);
                addDetIdx(fi, p2, p3, sub, br); addDetIdx(fi, p3, p0, sub, br);
            };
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
            for (int s = 0; s < 2; ++s) {
                const double lx = (s == 0 ? -1.0 : 1.0) * (w * 0.5 + 0.008);
                const int fi = fBody + 2 + s;
                addDetIdx(fi, localToWorld(obj, lx, yClear + 0.04,  d * 0.18), localToWorld(obj, lx, yBelt,  d * 0.18), true);
                addDetIdx(fi, localToWorld(obj, lx, yClear + 0.04, -d * 0.04), localToWorld(obj, lx, yBelt, -d * 0.04), true);
                addDetIdx(fi, localToWorld(obj, lx, yClear + 0.04, -d * 0.24), localToWorld(obj, lx, yBelt, -d * 0.24), true);
                addDetIdx(fi, localToWorld(obj, lx, yBelt - 0.08, -d * 0.28), localToWorld(obj, lx, yBelt - 0.08, d * 0.22), true);
            }

            const double bX = w * 0.45, tX = w * 0.39;
            const Vec3 cb0 = localToWorld(obj, -bX, yBelt, -d * 0.30);
            const Vec3 cb1 = localToWorld(obj,  bX, yBelt, -d * 0.30);
            const Vec3 cb4 = localToWorld(obj, -bX, yBelt,  d * 0.22);
            const Vec3 cb5 = localToWorld(obj,  bX, yBelt,  d * 0.22);
            const Vec3 ct3 = localToWorld(obj, -tX, yRoof, -d * 0.19);
            const Vec3 ct2 = localToWorld(obj,  tX, yRoof, -d * 0.19);
            const Vec3 ct7 = localToWorld(obj, -tX, yRoof,  d * 0.07);
            const Vec3 ct6 = localToWorld(obj,  tX, yRoof,  d * 0.07);
            auto pushCabFace = [&](const QVector<Vec3> &vt, FaceTone tn) -> int {
                Face3D fc;
                fc.objIndex = idx;
                fc.tone = tn;
                fc.verts = vt;
                fc.normal = norm3(cross3(vt[1] - vt[0], vt[2] - vt[0]));
                const int out = faces.size();
                faces.push_back(fc);
                return out;
            };
            pushCabFace({cb4, cb5, ct6, ct7}, ToneTaxiGlass);
            pushCabFace({cb1, cb0, ct3, ct2}, ToneTaxiGlass);
            const int fCabL = pushCabFace({cb0, cb4, ct7, ct3}, ToneTaxiGlass);
            const int fCabR = pushCabFace({cb5, cb1, ct2, ct6}, ToneTaxiGlass);
            pushCabFace({ct7, ct6, ct2, ct3}, ToneTaxiYellow);
            addDetIdx(fCabL, (cb0 + cb4) * 0.5, (ct3 + ct7) * 0.5, false);
            addDetIdx(fCabR, (cb1 + cb5) * 0.5, (ct2 + ct6) * 0.5, false);
            const Vec3 cabEdges[12][2] = {
                {cb0,cb1},{cb1,cb5},{cb5,cb4},{cb4,cb0},
                {ct3,ct2},{ct2,ct6},{ct6,ct7},{ct7,ct3},
                {cb0,ct3},{cb1,ct2},{cb4,ct7},{cb5,ct6}
            };
            for (int i = 0; i < 12; ++i) edges.push_back({cabEdges[i][0], cabEdges[i][1], idx, false});
            appendBoxGeometry(obj, idx, 0.0, yRoof, -d * 0.04, w * 0.34, h * 0.10, d * 0.11, faces, edges, ToneBillboard);
            return;
        }
        if (v == 0) {
            // 0: Carro em blocos limpos (chassi + cabine + rodas)
            const double wheelH = obj.h * 0.24;
            const double bodyH = obj.h * 0.36;
            const double cabH = obj.h * 0.40;
            appendBoxGeometry(obj, idx, 0.0, wheelH * 0.55, 0.0, obj.w, bodyH, obj.d, faces, edges, ToneLimestone);
            appendBoxGeometry(obj, idx, 0.0, wheelH * 0.55 + bodyH, -obj.d * 0.05, obj.w * 0.86, cabH, obj.d * 0.50, faces, edges, ToneTaxiGlass);
            const double wx = obj.w * 0.44;
            const double wz = obj.d * 0.30;
            const double ww = qMax(0.16, obj.w * 0.14);
            const double wd = qMax(0.38, obj.d * 0.16);
            appendBoxGeometry(obj, idx, -wx, 0.0,  wz, ww, wheelH * 1.4, wd, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx,  wx, 0.0,  wz, ww, wheelH * 1.4, wd, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx, -wx, 0.0, -wz, ww, wheelH * 1.4, wd, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx,  wx, 0.0, -wz, ww, wheelH * 1.4, wd, faces, edges, ToneSteelDark);
        } else if (v == 1) {
            // 1: Van / Ônibus em blocos com faixa de janelas
            const double wheelH = qMin(0.65, obj.h * 0.22);
            const int bodyFace = appendBoxGeometry(obj, idx, 0.0, wheelH * 0.45, 0.0, obj.w, obj.h - wheelH * 0.45, obj.d, faces, edges, ToneLimestone);
            const double wy0 = wheelH * 0.45 + (obj.h - wheelH * 0.45) * 0.48;
            const double wy1 = wheelH * 0.45 + (obj.h - wheelH * 0.45) * 0.86;
            addDetailLine(obj, idx, faces[bodyFace + 0],
                          localToWorld(obj, -obj.w * 0.44, wy0, obj.d * 0.5 + 0.006),
                          localToWorld(obj,  obj.w * 0.44, wy0, obj.d * 0.5 + 0.006), false, edges);
            addDetailLine(obj, idx, faces[bodyFace + 0],
                          localToWorld(obj, -obj.w * 0.44, wy1, obj.d * 0.5 + 0.006),
                          localToWorld(obj,  obj.w * 0.44, wy1, obj.d * 0.5 + 0.006), false, edges);
            for (int side = 0; side < 2; ++side) {
                const double sx = side == 0 ? (-obj.w * 0.5 - 0.006) : (obj.w * 0.5 + 0.006);
                Face3D &sf = faces[bodyFace + (side == 0 ? 2 : 3)];
                addDetailLine(obj, idx, sf, localToWorld(obj, sx, wy0, -obj.d * 0.44), localToWorld(obj, sx, wy0, obj.d * 0.44), false, edges);
                addDetailLine(obj, idx, sf, localToWorld(obj, sx, wy1, -obj.d * 0.44), localToWorld(obj, sx, wy1, obj.d * 0.44), false, edges);
            }
            const double wx = obj.w * 0.44;
            const double wz = obj.d * 0.30;
            appendBoxGeometry(obj, idx, -wx, 0.0,  wz, obj.w * 0.12, wheelH, obj.d * 0.14, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx,  wx, 0.0,  wz, obj.w * 0.12, wheelH, obj.d * 0.14, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx, -wx, 0.0, -wz, obj.w * 0.12, wheelH, obj.d * 0.14, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx,  wx, 0.0, -wz, obj.w * 0.12, wheelH, obj.d * 0.14, faces, edges, ToneSteelDark);
        } else {
            // 2: Moto simples
            const double wheelH = obj.h * 0.48;
            appendBoxGeometry(obj, idx, 0.0, wheelH * 0.55, 0.0, obj.w * 0.55, obj.h * 0.35, obj.d * 0.58, faces, edges, ToneLimestone);
            appendBoxGeometry(obj, idx, 0.0, obj.h * 0.72, obj.d * 0.24, obj.w * 0.95, obj.h * 0.12, obj.d * 0.12, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx, 0.0, 0.0,  obj.d * 0.32, obj.w * 0.28, wheelH, obj.d * 0.26, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx, 0.0, 0.0, -obj.d * 0.32, obj.w * 0.28, wheelH, obj.d * 0.26, faces, edges, ToneSteelDark);
        }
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
        const int levels = qBound(2, qRound(obj.h / 2.85), 7);
        appendFireEscapeGeometry(obj, idx, levels, obj.h / levels, faces, edges);
        return;
    }

    if (obj.kind == KindWaterTower) {
        // Caixa d'água de madeira de Nova York sobre treliça em X
        const double legH = obj.h * 0.42, tankH = obj.h * 0.37, coneH = obj.h * 0.21;
        const double legOffX = obj.w * 0.31, legOffZ = obj.d * 0.31;
        const double legW = qMax(0.11, qMin(obj.w, obj.d) * 0.08);
        appendBoxGeometry(obj, idx, -legOffX, 0.0, -legOffZ, legW, legH, legW, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx,  legOffX, 0.0, -legOffZ, legW, legH, legW, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx, -legOffX, 0.0,  legOffZ, legW, legH, legW, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx,  legOffX, 0.0,  legOffZ, legW, legH, legW, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, legW * 1.4, legH, legW * 1.4, faces, edges, ToneSteelDark);
        const int fDeck = appendBoxGeometry(obj, idx, 0.0, legH - 0.14, 0.0, obj.w * 0.98, 0.14, obj.d * 0.98, faces, edges, ToneSteelDark);

        auto addXBrace = [&](double x0, double z0, double x1, double z1, int attachFace) {
            const double ym = legH * 0.50, yt = legH - 0.14;
            addDetIdx(attachFace, localToWorld(obj, x0, 0.05, z0), localToWorld(obj, x1, ym, z1), false);
            addDetIdx(attachFace, localToWorld(obj, x1, 0.05, z1), localToWorld(obj, x0, ym, z0), false);
            addDetIdx(attachFace, localToWorld(obj, x0, ym,   z0), localToWorld(obj, x1, ym, z1), true);
            addDetIdx(attachFace, localToWorld(obj, x0, ym,   z0), localToWorld(obj, x1, yt, z1), false);
            addDetIdx(attachFace, localToWorld(obj, x1, ym,   z1), localToWorld(obj, x0, yt, z0), false);
        };
        addXBrace(-legOffX,  legOffZ,  legOffX,  legOffZ, fDeck + 0);
        addXBrace(-legOffX, -legOffZ,  legOffX, -legOffZ, fDeck + 1);
        addXBrace(-legOffX, -legOffZ, -legOffX,  legOffZ, fDeck + 2);
        addXBrace( legOffX, -legOffZ,  legOffX,  legOffZ, fDeck + 3);

        constexpr int N = 12;
        const double rx = obj.w * 0.45, rz = obj.d * 0.45, crx = obj.w * 0.50, crz = obj.d * 0.50;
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

        // Fundo do tanque: visível de baixo, entre as pernas da treliça
        Face3D tankBottom;
        tankBottom.objIndex = idx;
        tankBottom.tone = ToneWoodCedar;
        for (int i = 0; i < N; ++i) tankBottom.verts.push_back(bot[i]);
        tankBottom.normal = norm3(cross3(tankBottom.verts[1] - tankBottom.verts[0], tankBottom.verts[2] - tankBottom.verts[0]));
        faces.push_back(tankBottom);

        for (int i = 0; i < N; ++i) {
            const int j = (i + 1) % N;
            Face3D side;
            side.objIndex = idx;
            side.tone = ToneWoodCedar;
            side.verts = {bot[i], bot[j], top[j], top[i]};
            side.normal = norm3(cross3(top[i] - bot[i], bot[j] - bot[i])); // para fora
            for (double f : {0.20, 0.50, 0.80}) {
                const Vec3 h0 = bot[i] + (top[i] - bot[i]) * f;
                const Vec3 h1 = bot[j] + (top[j] - bot[j]) * f;
                side.details.push_back({h0, h1, false, false});
                edges.push_back({h0, h1, idx, false});
            }
            side.details.push_back({(bot[i] + bot[j]) * 0.5, (top[i] + top[j]) * 0.5, true, false});
            if (i == 3) {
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

            Face3D cone;
            cone.objIndex = idx;
            cone.tone = ToneSteelDark;
            cone.verts = {eave[i], eave[j], apex};
            cone.normal = norm3(cross3(apex - eave[i], eave[j] - eave[i])); // para fora
            if (i == 0) cone.details.push_back({apex, finial, false, false});
            faces.push_back(cone);

            // Face de baixo do beiral do cone (aparece olhando de baixo)
            Face3D eaveUnder;
            eaveUnder.objIndex = idx;
            eaveUnder.tone = ToneSteelDark;
            eaveUnder.verts = {top[i], top[j], eave[j], eave[i]};
            eaveUnder.normal = norm3(cross3(eaveUnder.verts[1] - eaveUnder.verts[0], eaveUnder.verts[3] - eaveUnder.verts[0]));
            if (eaveUnder.normal.y > 0.0) eaveUnder.normal = eaveUnder.normal * -1.0;
            faces.push_back(eaveUnder);
            edges.push_back({eave[i], eave[j], idx, false});
            edges.push_back({eave[i], apex, idx, i % 2 == 1});
        }
        return;
    }

    if (obj.kind == KindBillboard) {
        const double legH = obj.h * 0.38, boardH = obj.h * 0.62;
        const double pOff = obj.w * 0.34, pW = qMax(0.14, obj.w * 0.05), bD = qMax(0.22, obj.d);
        appendBoxGeometry(obj, idx, -pOff, 0.0, 0.0, pW, legH, bD, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx,  pOff, 0.0, 0.0, pW, legH, bD, faces, edges, ToneSteelDark);
        const int bf = appendBoxGeometry(obj, idx, 0.0, legH, 0.0, obj.w, boardH, bD, faces, edges, ToneBillboard);

        addDetIdx(bf, localToWorld(obj, -pOff, 0.08, 0.0), localToWorld(obj,  pOff, legH, 0.0), false);
        addDetIdx(bf, localToWorld(obj,  pOff, 0.08, 0.0), localToWorld(obj, -pOff, legH, 0.0), false);
        addDetIdx(bf, localToWorld(obj, -pOff, legH * 0.52, 0.0), localToWorld(obj, pOff, legH * 0.52, 0.0), true);

        const double cwZ = bD * 0.5 + 0.24;
        appendBoxGeometry(obj, idx, 0.0, legH - 0.08, cwZ, obj.w * 0.94, 0.07, 0.42, faces, edges, ToneSteelDark);
        const double rZ = cwZ + 0.19, rY0 = legH - 0.01, rY1 = legH + 0.42;
        addDetIdx(bf, localToWorld(obj, -obj.w * 0.46, rY1, rZ), localToWorld(obj, obj.w * 0.46, rY1, rZ), true);
        for (double rx : {-0.46, -0.15, 0.15, 0.46}) {
            addDetIdx(bf, localToWorld(obj, obj.w * rx, rY0, rZ), localToWorld(obj, obj.w * rx, rY1, rZ), true);
        }

        const double mx = obj.w * 0.45, my0 = legH + boardH * 0.10, my1 = legH + boardH * 0.90, mz = bD * 0.5 + 0.016;
        const Vec3 m0 = localToWorld(obj, -mx, my0, mz), m1 = localToWorld(obj, mx, my0, mz);
        const Vec3 m2 = localToWorld(obj,  mx, my1, mz), m3 = localToWorld(obj, -mx, my1, mz);
        addDetIdx(bf, m0, m1, false); addDetIdx(bf, m1, m2, false);
        addDetIdx(bf, m2, m3, false); addDetIdx(bf, m3, m0, false);
        const double hyLine = legH + boardH * 0.66;
        addDetIdx(bf, localToWorld(obj, -mx * 0.88, hyLine, mz), localToWorld(obj, mx * 0.88, hyLine, mz), true);

        const double topY = legH + boardH;
        for (double lx : {-0.30, 0.0, 0.30}) {
            const double px = obj.w * lx;
            const Vec3 a0 = localToWorld(obj, px, topY, 0.0);
            const Vec3 a1 = localToWorld(obj, px, topY + 0.30, 0.0);
            const Vec3 a2 = localToWorld(obj, px, topY + 0.24, bD * 0.5 + 0.55);
            addDetIdx(bf, a0, a1, false);
            addDetIdx(bf, a1, a2, false);
            appendBoxGeometry(obj, idx, px, topY + 0.14, bD * 0.5 + 0.55, 0.28, 0.14, 0.22, faces, edges, ToneSteelDark);
        }
        return;
    }

    if (obj.kind == KindStreetLamp) {
        const double poleW = qBound(0.14, qMin(obj.w, obj.d) * 0.18, 0.26);
        const double baseH = qMin(0.85, obj.h * 0.16);
        appendBoxGeometry(obj, idx, 0.0, 0.0,   0.0, poleW * 1.85, baseH, poleW * 1.85, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx, 0.0, baseH, 0.0, poleW, obj.h - baseH, poleW, faces, edges, ToneSteelDark);

        const double armSpan = qMax(0.95, obj.w);
        const double armY = obj.h - 0.18;
        appendBoxGeometry(obj, idx, armSpan * 0.5, armY, 0.0, armSpan, 0.10, 0.10, faces, edges, ToneSteelDark);
        edges.push_back({localToWorld(obj, 0.0, armY - 0.65, 0.0),
                         localToWorld(obj, armSpan * 0.45, armY, 0.0), idx, true});
        appendBoxGeometry(obj, idx, armSpan - 0.16, armY - 0.12, 0.0, 0.42, 0.14, 0.24, faces, edges, ToneBillboard);

        if (obj.w >= 1.8) {
            const double signY = obj.h * 0.64;
            appendBoxGeometry(obj, idx, 0.36, signY,        0.0,  0.76, 0.18, 0.05, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx, 0.0,  signY + 0.22, 0.36, 0.05, 0.18, 0.76, faces, edges, ToneSteelDark);
            const double tlX = armSpan * 0.74, tlH = 0.88;
            const int fTl = appendBoxGeometry(obj, idx, tlX, armY - tlH - 0.08, 0.0, 0.30, tlH, 0.28, faces, edges, ToneTaxiYellow);
            for (int l = 0; l < 3; ++l) {
                const double ly = armY - tlH + 0.12 + l * 0.26;
                for (int s : {0, 1}) {
                    const double zz = (s == 0 ? 1.0 : -1.0) * 0.146;
                    addDetIdx(fTl + s, localToWorld(obj, tlX - 0.08, ly,        zz), localToWorld(obj, tlX + 0.08, ly,        zz), false);
                    addDetIdx(fTl + s, localToWorld(obj, tlX + 0.08, ly,        zz), localToWorld(obj, tlX + 0.08, ly + 0.14, zz), false);
                    addDetIdx(fTl + s, localToWorld(obj, tlX + 0.08, ly + 0.14, zz), localToWorld(obj, tlX - 0.08, ly + 0.14, zz), false);
                    addDetIdx(fTl + s, localToWorld(obj, tlX - 0.08, ly + 0.14, zz), localToWorld(obj, tlX - 0.08, ly,        zz), false);
                }
            }
        }
        return;
    }

    if (obj.kind == KindCrosswalk) {
        const double slabH = qMax(0.03, qMin(obj.h, 0.08));
        const int fRoad = appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, obj.w, slabH, obj.d, faces, edges, ToneAsphalt);
        const int topFi = fRoad + 4;
        const double ty = slabH + 0.005, hx = obj.w * 0.5, hz = obj.d * 0.5;

        if (obj.d <= 5.5) {
            const int nBars = qBound(4, qRound(obj.w / 1.05), 14);
            const double pitch = (obj.w * 0.88) / nBars;
            const double barHW = pitch * 0.27;
            const double z0 = -hz * 0.72, z1 = hz * 0.72;
            for (int b = 0; b < nBars; ++b) {
                const double cx = -obj.w * 0.44 + (b + 0.5) * pitch;
                const Vec3 p0 = localToWorld(obj, cx - barHW, ty, z0);
                const Vec3 p1 = localToWorld(obj, cx + barHW, ty, z0);
                const Vec3 p2 = localToWorld(obj, cx + barHW, ty, z1);
                const Vec3 p3 = localToWorld(obj, cx - barHW, ty, z1);
                addDetIdx(topFi, p0, p1, false, true);
                addDetIdx(topFi, p1, p2, false, true);
                addDetIdx(topFi, p2, p3, false, true);
                addDetIdx(topFi, p3, p0, false, true);
            }
            addDetIdx(topFi, localToWorld(obj, -hx * 0.92, ty, hz * 0.92),
                             localToWorld(obj,  hx * 0.92, ty, hz * 0.92), false, true);
        } else {
            for (double cx : {-0.10, 0.10}) {
                addDetIdx(topFi, localToWorld(obj, cx, ty, -hz * 0.95),
                                 localToWorld(obj, cx, ty,  hz * 0.95), true, true);
            }
            if (obj.w >= 7.5) {
                const int dashes = qBound(3, qRound(obj.d / 3.4), 16);
                const double seg = obj.d / dashes;
                for (double lx : {-obj.w * 0.25, obj.w * 0.25}) {
                    for (int s = 0; s < dashes; ++s) {
                        addDetIdx(topFi, localToWorld(obj, lx, ty, -hz + s * seg + seg * 0.18),
                                         localToWorld(obj, lx, ty, -hz + s * seg + seg * 0.68), true, true);
                    }
                }
            }
            constexpr int M = 8;
            const double mr = 0.46;
            for (int i = 0; i < M; ++i) {
                const double a0 = (2.0 * M_PI * i) / M;
                const double a1 = (2.0 * M_PI * ((i + 1) % M)) / M;
                addDetIdx(topFi,
                          localToWorld(obj, 0.75 + std::cos(a0) * mr, ty, 1.2 + std::sin(a0) * mr),
                          localToWorld(obj, 0.75 + std::cos(a1) * mr, ty, 1.2 + std::sin(a1) * mr),
                          true, false);
            }
        }
        return;
    }

    if (obj.kind == KindFurniture) {
        // Móvel paramétrico: 0=Mesa, 1=Cadeira, 2=Cama, 3=Estante, 4=Balcão
        const int v = qBound(0, obj.variant, 4);
        const double w = obj.w, h = obj.h, d = obj.d;
        if (v == 0) {
            // 0: Mesa (tampo + 4 pernas)
            const double topT = qBound(0.04, h * 0.10, 0.10);
            const double legW = qBound(0.05, qMin(w, d) * 0.08, 0.12);
            const double legH = qMax(0.10, h - topT);
            appendBoxGeometry(obj, idx, 0.0, legH, 0.0, w, topT, d, faces, edges, ToneWoodCedar);
            const double ox = w * 0.5 - legW * 0.85;
            const double oz = d * 0.5 - legW * 0.85;
            for (double sx : {-1.0, 1.0}) {
                for (double sz : {-1.0, 1.0}) {
                    appendBoxGeometry(obj, idx, sx * ox, 0.0, sz * oz, legW, legH, legW, faces, edges, ToneWoodCedar);
                }
            }
        } else if (v == 1) {
            // 1: Cadeira (assento + encosto + 4 pernas)
            const double seatY = h * 0.48;
            const double seatT = qBound(0.04, h * 0.07, 0.08);
            const double legW = qBound(0.04, qMin(w, d) * 0.11, 0.08);
            appendBoxGeometry(obj, idx, 0.0, seatY, 0.0, w, seatT, d, faces, edges, ToneWoodCedar);
            appendBoxGeometry(obj, idx, 0.0, seatY + seatT, -d * 0.5 + legW * 0.6, w, h - seatY - seatT, legW * 1.1, faces, edges, ToneWoodCedar);
            const double ox = w * 0.5 - legW * 0.7;
            const double oz = d * 0.5 - legW * 0.7;
            for (double sx : {-1.0, 1.0}) {
                for (double sz : {-1.0, 1.0}) {
                    appendBoxGeometry(obj, idx, sx * ox, 0.0, sz * oz, legW, seatY, legW, faces, edges, ToneWoodCedar);
                }
            }
        } else if (v == 2) {
            // 2: Cama (base + colchão + cabeceira + travesseiros)
            const double baseH = h * 0.34;
            const double matH = h * 0.28;
            appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, w, baseH, d, faces, edges, ToneWoodCedar);
            appendBoxGeometry(obj, idx, 0.0, baseH, 0.0, w * 0.96, matH, d * 0.96, faces, edges, ToneBillboard);
            appendBoxGeometry(obj, idx, 0.0, 0.0, -d * 0.5 + 0.06, w, h, 0.11, faces, edges, ToneWoodCedar);
            const double pw = (w >= 1.35) ? w * 0.38 : w * 0.62;
            if (w >= 1.35) {
                appendBoxGeometry(obj, idx, -w * 0.24, baseH + matH, -d * 0.34, pw, h * 0.15, d * 0.20, faces, edges, ToneNeutral);
                appendBoxGeometry(obj, idx,  w * 0.24, baseH + matH, -d * 0.34, pw, h * 0.15, d * 0.20, faces, edges, ToneNeutral);
            } else {
                appendBoxGeometry(obj, idx, 0.0, baseH + matH, -d * 0.34, pw, h * 0.15, d * 0.20, faces, edges, ToneNeutral);
            }
        } else if (v == 3) {
            // 3: Estante (laterais + fundo + prateleiras internas)
            const double sideT = qBound(0.04, w * 0.06, 0.09);
            appendBoxGeometry(obj, idx, -w * 0.5 + sideT * 0.5, 0.0, 0.0, sideT, h, d, faces, edges, ToneWoodCedar);
            appendBoxGeometry(obj, idx,  w * 0.5 - sideT * 0.5, 0.0, 0.0, sideT, h, d, faces, edges, ToneWoodCedar);
            appendBoxGeometry(obj, idx, 0.0, 0.0, -d * 0.5 + 0.03, w - 2.0 * sideT, h, 0.05, faces, edges, ToneWoodCedar);
            const int shelves = qBound(3, qRound(h / 0.42), 7);
            for (int s = 0; s <= shelves; ++s) {
                const double sy = (s == shelves) ? (h - 0.05) : (s * (h - 0.05) / shelves);
                appendBoxGeometry(obj, idx, 0.0, sy, 0.02, w - 2.0 * sideT, 0.045, d - 0.04, faces, edges, ToneWoodCedar);
            }
        } else {
            // 4: Balcão / Bancada com tampo saliente e rodapé recuado
            const double topH = qBound(0.06, h * 0.09, 0.12);
            const double kickH = qBound(0.08, h * 0.11, 0.15);
            appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, w * 0.96, kickH, d * 0.84, faces, edges, ToneSteelDark);
            const int fb = appendBoxGeometry(obj, idx, 0.0, kickH, 0.0, w * 0.98, h - kickH - topH, d * 0.92, faces, edges, ToneWoodCedar);
            appendBoxGeometry(obj, idx, 0.0, h - topH, 0.0, w, topH, d, faces, edges, ToneLimestone);
            const int panels = qBound(2, qRound(w / 0.75), 6);
            for (int p = 1; p < panels; ++p) {
                const double ux = -w * 0.49 + (w * 0.98 * p) / panels;
                addDetIdx(fb + 0, localToWorld(obj, ux, kickH + 0.06, d * 0.465), localToWorld(obj, ux, h - topH - 0.06, d * 0.465), true);
            }
        }
        return;
    }

    if (obj.kind == KindTree) {
        // Árvore / vegetação volumétrica: 0=Copa Urbana, 1=Pinheiro, 2=Canteiro/Arbusto
        const int v = qBound(0, obj.variant, 2);
        const double w = obj.w, h = obj.h, d = obj.d;
        auto pushPoly = [&](const QVector<Vec3> &vt, const Vec3 &inPt, FaceTone tn) {
            Face3D fc;
            fc.objIndex = idx;
            fc.tone = tn;
            fc.verts = vt;
            Vec3 n = norm3(cross3(vt[1] - vt[0], vt[2] - vt[0]));
            if (dot3(n, vt[0] - inPt) < 0.0) n = n * -1.0;
            fc.normal = n;
            faces.push_back(fc);
        };

        if (v == 2) {
            // 2: Canteiro urbano com mureta + folhagem volumétrica
            const double boxH = qMin(0.65, h * 0.42);
            appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, w, boxH, d, faces, edges, ToneLimestone);
            appendBoxGeometry(obj, idx, 0.0, boxH, 0.0, w * 0.88, (h - boxH) * 0.78, d * 0.86, faces, edges, ToneFoliage);
            appendBoxGeometry(obj, idx, -w * 0.16, boxH + (h - boxH) * 0.55, 0.0, w * 0.48, (h - boxH) * 0.45, d * 0.62, faces, edges, ToneFoliage);
            return;
        }

        // Tronco central
        const double trunkH = (v == 1) ? h * 0.28 : h * 0.44;
        const double trunkR = qBound(0.10, qMin(w, d) * 0.09, 0.34);
        appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, trunkR * 2.0, trunkH, trunkR * 2.0, faces, edges, ToneWoodCedar);

        if (v == 1) {
            // 1: Pinheiro (3 cones sobrepostos)
            constexpr int SEG = 7;
            for (int tier = 0; tier < 3; ++tier) {
                const double t0 = trunkH * 0.80 + tier * (h - trunkH * 0.80) * 0.28;
                const double t1 = (tier == 2) ? h : (t0 + (h - trunkH * 0.80) * 0.46);
                const double rX = w * 0.5 * (1.0 - tier * 0.24);
                const double rZ = d * 0.5 * (1.0 - tier * 0.24);
                const Vec3 apex = localToWorld(obj, 0.0, t1, 0.0);
                const Vec3 inPt = localToWorld(obj, 0.0, (t0 + t1) * 0.5, 0.0);
                QVector<Vec3> ring(SEG);
                for (int s = 0; s < SEG; ++s) {
                    const double a = (2.0 * M_PI * s) / SEG;
                    ring[s] = localToWorld(obj, std::cos(a) * rX, t0, std::sin(a) * rZ);
                }
                for (int s = 0; s < SEG; ++s) {
                    const int sn = (s + 1) % SEG;
                    pushPoly({ring[s], ring[sn], apex}, inPt, ToneFoliage);
                    edges.push_back({ring[s], ring[sn], idx, false});
                    edges.push_back({ring[s], apex, idx, true});
                }
                pushPoly(ring, inPt, ToneFoliage);
            }
        } else {
            // 0: Copa urbana poliédrica (3 volumes orgânicos facetados em octaedro/domo)
            auto addCrownBlob = [&](double ox, double oy, double oz, double rx, double ry, double rz) {
                constexpr int SL = 6;
                const Vec3 bot = localToWorld(obj, ox, oy - ry, oz);
                const Vec3 top = localToWorld(obj, ox, oy + ry, oz);
                const Vec3 midIn = localToWorld(obj, ox, oy, oz);
                QVector<Vec3> eq(SL);
                for (int s = 0; s < SL; ++s) {
                    const double a = (2.0 * M_PI * s) / SL;
                    eq[s] = localToWorld(obj, ox + std::cos(a) * rx, oy, oz + std::sin(a) * rz);
                }
                for (int s = 0; s < SL; ++s) {
                    const int sn = (s + 1) % SL;
                    pushPoly({bot, eq[s], eq[sn]}, midIn, ToneFoliage);
                    pushPoly({eq[s], eq[sn], top}, midIn, ToneFoliage);
                    edges.push_back({eq[s], eq[sn], idx, true});
                    edges.push_back({eq[s], top, idx, s % 2 == 1});
                }
            };
            const double cy = trunkH + (h - trunkH) * 0.50;
            const double ry = (h - trunkH) * 0.50;
            addCrownBlob(0.0, cy, 0.0, w * 0.44, ry, d * 0.44);
            addCrownBlob(-w * 0.22, cy - ry * 0.14, d * 0.12, w * 0.30, ry * 0.72, d * 0.30);
            addCrownBlob( w * 0.22, cy - ry * 0.08, -d * 0.10, w * 0.30, ry * 0.76, d * 0.30);
        }
        return;
    }

    if (obj.kind == KindPowerPole) {
        // Poste urbano com cruzetas, transformador e isoladores (fios em catenária conectados automaticamente em paintScene!)
        const double h = obj.h;
        const double r = qBound(0.10, obj.d * 0.45, 0.24);
        const double armW = qBound(1.2, obj.w, 3.0);
        appendBoxGeometry(obj, idx, 0.0, 0.0, 0.0, r * 2.0, h, r * 2.0, faces, edges, ToneWoodCedar);
        // Cruzeta superior + cruzeta média + isoladores
        const double yTop = h - 0.35;
        const double yMid = h - 1.15;
        appendBoxGeometry(obj, idx, 0.0, yTop, 0.0, armW, 0.12, 0.12, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx, 0.0, yMid, 0.0, armW * 0.82, 0.11, 0.11, faces, edges, ToneSteelDark);
        // Mãos-francesas da cruzeta
        edges.push_back({localToWorld(obj, 0.0, yTop - 0.55, 0.0), localToWorld(obj, -armW * 0.36, yTop, 0.0), idx, true});
        edges.push_back({localToWorld(obj, 0.0, yTop - 0.55, 0.0), localToWorld(obj,  armW * 0.36, yTop, 0.0), idx, true});
        // Transformador cilíndrico/caixa lateral
        appendBoxGeometry(obj, idx, r + 0.28, h - 2.15, 0.0, 0.46, 0.78, 0.46, faces, edges, ToneSteelDark);
        for (double sx : {-0.44, 0.0, 0.44}) {
            appendBoxGeometry(obj, idx, sx * armW, yTop + 0.12, 0.0, 0.10, 0.16, 0.10, faces, edges, ToneBillboard);
        }
        return;
    }

    if (obj.kind == KindViaduct) {
        // Viaduto / Metrô elevado em aço (pilares duplos, vigas transversais, tabuleiro, guarda-corpo e trilhos)
        const double w = obj.w;
        const double h = obj.h;
        const double d = obj.d;
        const double deckY = qMax(2.2, h - 1.15);
        const double deckH = 0.65;
        // Tabuleiro principal + vigas laterais
        const int fDeck = appendBoxGeometry(obj, idx, 0.0, deckY, 0.0, w, deckH, d, faces, edges, ToneSteelDark);
        // Guarda-corpos laterais
        appendBoxGeometry(obj, idx, -w * 0.5 + 0.12, deckY + deckH, 0.0, 0.16, 0.68, d, faces, edges, ToneSteelDark);
        appendBoxGeometry(obj, idx,  w * 0.5 - 0.12, deckY + deckH, 0.0, 0.16, 0.68, d, faces, edges, ToneSteelDark);
        // Trilhos no topo do tabuleiro
        const double railY = deckY + deckH + 0.03;
        for (double rx : {-w * 0.28, -w * 0.12, w * 0.12, w * 0.28}) {
            addDetIdx(fDeck + 4, localToWorld(obj, rx, railY, -d * 0.5), localToWorld(obj, rx, railY, d * 0.5), false);
        }
        // Treliças laterais no tabuleiro
        const int bays = qBound(3, qRound(d / 2.2), 14);
        const double bayD = d / bays;
        for (int b = 0; b < bays; ++b) {
            const double z0 = -d * 0.5 + b * bayD;
            const double z1 = z0 + bayD;
            for (int side = 0; side < 2; ++side) {
                const double lx = (side == 0 ? -1.0 : 1.0) * (w * 0.5 + 0.01);
                addDetIdx(fDeck + 2 + side, localToWorld(obj, lx, deckY, z0), localToWorld(obj, lx, deckY + deckH, z1), true);
                addDetIdx(fDeck + 2 + side, localToWorld(obj, lx, deckY + deckH, z0), localToWorld(obj, lx, deckY, z1), true);
            }
        }
        // Pilares em pórtico ao longo do comprimento
        const int portals = qBound(2, qRound(d / 6.5) + 1, 5);
        for (int p = 0; p < portals; ++p) {
            const double pz = (portals == 1) ? 0.0 : (-d * 0.42 + (d * 0.84 * p) / (portals - 1));
            const double px = w * 0.36;
            appendBoxGeometry(obj, idx, -px, 0.0, pz, 0.55, deckY, 0.55, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx,  px, 0.0, pz, 0.55, deckY, 0.55, faces, edges, ToneSteelDark);
            appendBoxGeometry(obj, idx, 0.0, deckY - 0.58, pz, w * 0.84, 0.58, 0.52, faces, edges, ToneSteelDark);
            // Mãos-francesas metálicas sob a viga
            edges.push_back({localToWorld(obj, -px, deckY - 1.45, pz), localToWorld(obj, -px + 1.05, deckY - 0.58, pz), idx, false});
            edges.push_back({localToWorld(obj,  px, deckY - 1.45, pz), localToWorld(obj,  px - 1.05, deckY - 0.58, pz), idx, false});
        }
        return;
    }
}

// Cache de geometria 3D: evita reconstruir milhares de faces/arestas ao girar ou dar zoom na câmera
struct SceneGeometryCache {
    quint64 signature = 0;
    bool valid = false;
    QVector<Face3D> faces;
    QVector<Edge3D> edges;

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
        for (int i = 0; i < objs.size(); ++i) {
            buildObjectGeometry(objs[i], i, faces, edges);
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
        const bool useCache = (opt.geomCache && opt.geomCache->valid);
        if (!useCache) {
            for (int i = 0; i < objects.size(); ++i) {
                if (hiddenWall[i]) continue;
                buildObjectGeometry(objects[i], i, localFaces, localEdges);
            }
        }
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
                if (isGroundSlabObj(fc.objIndex) || so.y < -0.5) continue;
                if (dot3(fc.normal, sunDir) <= 0.0) continue;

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
        };
        QVector<DrawFace> drawFaces;
        drawFaces.reserve(allFaces.size());

        const QRectF cullRect = stage.adjusted(-24.0, -24.0, 24.0, 24.0);
        for (int fi = 0; fi < allFaces.size(); ++fi) {
            const Face3D &fc = allFaces[fi];
            if (fc.objIndex >= 0 && fc.objIndex < hiddenWall.size() && hiddenWall[fc.objIndex]) continue;
            const Vec3 toCamVec = pf.camPos - fc.verts[0];
            if (dot3(fc.normal, toCamVec) <= 0.0) continue;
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
            if (fc.verts.size() == 4) {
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
            QVector<Vec3> tile(4);
            for (int iu = 0; iu < nu; ++iu) {
                for (int iv = 0; iv < nv; ++iv) {
                    const double u0 = double(iu) / nu, u1 = double(iu + 1) / nu;
                    const double v0 = double(iv) / nv, v1 = double(iv + 1) / nv;
                    tile[0] = bilerp(u0, v0);
                    tile[1] = bilerp(u1, v0);
                    tile[2] = bilerp(u1, v1);
                    tile[3] = bilerp(u0, v1);
                    DrawFace part = base;
                    if (!pf.clipPolygon(tile, part.screenPoly, part.depth)) continue;
                    if (!cullRect.intersects(part.screenPoly.boundingRect())) continue;
                    part.tiled = true;
                    part.border = quint8((iv == 0 ? 0x1 : 0) | (iu == nu - 1 ? 0x2 : 0)
                                       | (iv == nv - 1 ? 0x4 : 0) | (iu == 0 ? 0x8 : 0));
                    for (int k = 0; k < 4; ++k) part.tv[k] = tile[k];
                    drawFaces.push_back(part);
                }
            }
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
                    box[k] = drawFaces[t2Begin + k].screenPoly.boundingRect();
                    byLeft[k] = k;
                }
                std::sort(byLeft.begin(), byLeft.end(), [&](int a, int b) { return box[a].left() < box[b].left(); });
                auto vertsOf = [&](const DrawFace &df, Vec3 *out) -> int {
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
                    vertsOf(pl, pv);
                    const int oc = vertsOf(other, ov);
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
                        if (fi.faceIndex == fj.faceIndex) continue;
                        const int sji = planeSide(fi, fj); // j em relação ao plano de i
                        const int sij = planeSide(fj, fi); // i em relação ao plano de j
                        bool iFirst = (sji == 1 || sij == -1);
                        bool jFirst = (sij == 1 || sji == -1);
                        if (!iFirst && !jFirst && pf.fisheye <= 0.005) {
                            // Faces que se atravessam (coluna entrando no teto, viga no tabuleiro): decide pela
                            // profundidade exata dos dois planos no centro da área sobreposta na tela
                            const QPointF c = ov.center();
                            const Vec3 ray = pf.right * ((c.x() - pf.viewRect.center().x()) / pf.pxPerUnit)
                                           + pf.up * (-(c.y() - pf.viewRect.center().y()) / pf.pxPerUnit) + pf.fwd;
                            auto planeDepth = [&](const DrawFace &df) -> double {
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
            for (const DrawFace &df : drawFaces) {
                if (!shadowsDrawn && df.tier == 2) {
                    emitCastShadows();
                    shadowsDrawn = true;
                }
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
                const bool tileNoAA = df.tiled && !fastDrag;
                if (tileNoAA) g.setRenderHint(QPainter::Antialiasing, false);

                if (opt.draftStamp) {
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

                if (!drawLinesPass) continue;

                // Contorno principal com peso encorpado estilo arte-final de HQ
                QColor edgeC = isSel ? selCol : blueMain;
                if (!isSel && fogT > 0.05) {
                    edgeC.setAlpha(qRound(edgeC.alpha() * (1.0 - fogT * 0.40)));
                }
                const double penW = (isSel ? 2.45 : 1.85 * depthW) * strokeScale;
                g.setPen(QPen(edgeC, penW, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                g.setBrush(Qt::NoBrush);
                if (!df.tiled) {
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
                            g.setPen(QPen(dc, 1.25 * depthW * strokeScale, Qt::SolidLine, Qt::RoundCap));
                            g.drawLines(batchMain.constData(), batchMain.size());
                        }
                        if (!batchSubtle.isEmpty()) {
                            QColor dc = tintSel ? selCol : blueSub;
                            if (!tintSel && fogT > 0.05) dc.setAlpha(qRound(dc.alpha() * (1.0 - fogT * 0.46)));
                            g.setPen(QPen(dc, 0.85 * depthW * strokeScale, Qt::SolidLine, Qt::RoundCap));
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
                            g.setPen(QPen(dc, dw, Qt::SolidLine, Qt::RoundCap));
                            pf.drawWorldSegment(g, ds.a, ds.b, fastDrag ? 3 : 6);
                        }
                    }
                }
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

// Gera as 14 cenas prontas: 0..8 cenas clássicas/cotidianas + 9..13 cenários detalhados de Nova York
inline void loadPreset(int presetId, QVector<SceneObject> &objs, Camera &cam)
{
    objs.clear();
    cam.rollDeg = 0.0;
    cam.fisheye = 0.0;

    if (presetId == 9) {
        // 9: Avenida de Nova York (Midtown Canyon: faixa zebra, semáforo NY, prédios editáveis, táxis NY e pedestres)
        cam.yawDeg = 14.0; cam.pitchDeg = -11.0; cam.dist = 14.2; cam.focalMm = 22.0;
        cam.target = {0.0, 3.1, -1.8};
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Pista Avenida"),   0.0, 0.0,  -5.5, 9.2,  0.04, 24.0,  0.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa pedestre"),  0.0, 0.02,  5.6, 9.0,  0.05,  3.2,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Calçada esq."),   -6.4, 0.0,  -4.0, 3.6,  0.18, 30.0,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Calçada dir."),    6.4, 0.0,  -4.0, 3.6,  0.18, 30.0,  0.0));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Brownstone E1"),  -10.2,0.18,  4.4, 5.6, 15.0,  7.2,  0.0, 2,  5, 1));
        objs.push_back(makeObj(KindFireEscape, QStringLiteral("Esc. incêndio E"), -7.0,1.5,   4.2, 2.4, 11.4,  0.9, 90.0));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Edifício ArtDéco"),-10.4,0.18,-4.6, 6.0, 24.0,  8.0,  0.0, 0,  8, 3));
        objs.push_back(makeObj(KindWaterTower, QStringLiteral("Cx. d'água E"),   -10.0,15.4,  4.0, 2.4,  5.0,  2.4,  0.0));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Arranha-céu FE"), -10.2,0.18,-14.6, 6.2, 31.0,  8.4,  0.0, 1, 11, 3));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Edifício D1"),     10.2,0.18,  4.0, 5.6, 17.5,  7.4,  0.0, 2,  6, 1));
        objs.push_back(makeObj(KindBillboard,  QStringLiteral("Outdoor Midtown"),  6.8,4.0,   3.0, 4.0,  3.0,  0.24,-90.0));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Torre Midtown D"), 10.4,0.18, -5.2, 6.0, 26.5,  8.2,  0.0, 1,  9, 3));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Arranha-céu FD"),  10.0,0.18,-15.0, 6.2, 29.0,  8.0,  0.0, 0, 10, 3));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Semáforo NY"),     -4.9,0.18,  3.8, 2.8,  5.6,  0.24,  0.0));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Poste dir. 1"),     4.9,0.18, -1.6, 1.2,  5.2,  0.22,180.0));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Poste esq. 2"),    -4.9,0.18, -8.2, 1.2,  5.2,  0.22,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Banca jornal"),    -5.5,0.18,  6.8, 1.5,  2.2,  2.4,  0.0));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi 1º plano"),   -1.9,0.04,  1.6, 1.85, 1.52, 4.4,  2.0, 3));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi pista D"),     2.0,0.04, -3.4, 1.85, 1.52, 4.4,180.0, 3));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi fundo"),      -1.8,0.04, -9.2, 1.85, 1.52, 4.4,  0.0, 3));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Pedestre faixa"),  -1.2,0.05,  5.5, 0.45, 1.70, 0.28, 82.0, 1));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Pedestre calçada"), 5.3,0.18,  4.8, 0.45, 1.70, 0.28,-20.0, 0));
        return;
    }
    if (presetId == 10) {
        // 10: Beco de Nova York (Hell's Kitchen: escadas de incêndio cruzadas, duto aéreo, caçamba e personagem em ação)
        cam.yawDeg = 5.0; cam.pitchDeg = -9.0; cam.dist = 10.2; cam.focalMm = 20.0; cam.fisheye = 0.16;
        cam.target = {0.0, 2.35, -3.0};
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Asfalto beco"),     0.0, 0.0,  -3.0, 4.8,  0.04, 18.0,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Guia esq."),       -2.5, 0.0,  -3.0, 0.5,  0.14, 18.0,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Guia dir."),        2.5, 0.0,  -3.0, 0.5,  0.14, 18.0,  0.0));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Cortiço esq."),    -5.4, 0.0,  -2.2, 5.4, 17.0, 15.0,  0.0, 0, 6, 1));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Prédio dir."),      5.4, 0.0,  -2.2, 5.4, 18.8, 15.0,  0.0, 0, 6, 1));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Torre avenida"),    0.0, 0.0, -14.2,12.0, 25.0,  6.0,  0.0, 1, 9, 3));
        objs.push_back(makeObj(KindFireEscape, QStringLiteral("Esc. inc. esq. 1"),-2.22,2.2,   0.4, 3.0, 12.2,  0.92, 90.0));
        objs.push_back(makeObj(KindFireEscape, QStringLiteral("Esc. inc. dir. 1"), 2.22,2.4,  -3.8, 3.0, 12.6,  0.92,-90.0));
        objs.push_back(makeObj(KindFireEscape, QStringLiteral("Esc. inc. esq. 2"),-2.22,2.2,  -7.2, 2.8, 12.2,  0.92, 90.0));
        objs.push_back(makeObj(KindWaterTower, QStringLiteral("Cx. d'água topo"),  4.6,18.8,  -5.0, 2.5,  5.2,  2.5,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Duto aéreo"),       0.0, 8.6,  -5.5, 5.4,  0.42, 0.48,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Caçamba lixo"),    -1.65,0.04,  1.5, 1.35, 1.22, 2.25,  3.0));
        objs.push_back(makeObj(KindRoof,       QStringLiteral("Tampa caçamba"),   -1.65,1.26,  1.5, 1.40, 0.22, 2.28,  3.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Caixote G"),        1.75,0.04, -1.2, 0.95, 0.85, 0.95, 14.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Caixote P"),        1.70,0.89, -1.2, 0.65, 0.58, 0.65, -8.0));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Luminária beco"),   2.25,0.14,  2.8, 1.0,  4.5,  0.20,180.0));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Personagem"),       0.25,0.04,  0.6, 0.45, 1.70, 0.28, -8.0, 1));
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
        objs.push_back(makeObj(KindWallOpen,   QStringLiteral("Guarita escada"),   3.1, 0.18,  2.0, 3.2,  2.85, 2.6, -90.0, 1));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Laje guarita"),     3.1, 3.03,  2.0, 3.4,  0.16, 2.8,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Ar-condic. 1"),     3.2, 0.18, -2.4, 1.65, 1.18, 1.25,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Ar-condic. 2"),     1.2, 0.18, -2.6, 1.15, 0.95, 1.05,  0.0));
        objs.push_back(makeObj(KindCylinder,   QStringLiteral("Chaminé ventil."), -0.6, 0.18,  2.8, 0.42, 1.95, 0.42,  0.0));
        objs.push_back(makeObj(KindBillboard,  QStringLiteral("Outdoor telhado"),  3.2, 0.18, -4.9, 4.2,  3.6,  0.24, -12.0));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Torre Oeste"),    -12.5,-10.0, -9.5, 6.2, 23.0,  6.4,  0.0, 0,  8, 1));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Arranha-céu NO"),  -6.8,-10.0,-16.5, 6.8, 31.5,  6.8,  0.0, 1, 11, 3));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Empire Tower"),     0.8,-10.0,-18.5, 7.4, 36.0,  7.4,  0.0, 0, 13, 3));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Torre NE"),         9.2,-10.0,-15.5, 6.4, 27.5,  6.4,  0.0, 1,  9, 3));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Prédio Leste"),    12.8,-10.0, -5.5, 6.0, 19.5,  6.8,  0.0, 0,  7, 2));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Vigilante"),       -0.8, 1.26, -5.45,0.45, 1.70, 0.28,180.0, 4));
        return;
    }
    if (presetId == 12) {
        // 12: Cruzamento / Esquina de NY (Times Square / Broadway: 4 faixas, outdoors, semáforos e táxis)
        cam.yawDeg = 40.0; cam.pitchDeg = -12.0; cam.dist = 16.8; cam.focalMm = 21.0;
        cam.target = {0.0, 3.3, 0.0};
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Av. Norte-Sul"),    0.0, 0.0,   0.0, 9.6,  0.03, 28.0,  0.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Rua Leste-Oeste"),  0.0, 0.01,  0.0, 9.6,  0.03, 28.0, 90.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa Norte"),      0.0, 0.03, -6.2, 9.0,  0.04,  3.0,  0.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa Sul"),        0.0, 0.03,  6.2, 9.0,  0.04,  3.0,180.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa Oeste"),     -6.2, 0.03,  0.0, 9.0,  0.04,  3.0, 90.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa Leste"),      6.2, 0.03,  0.0, 9.0,  0.04,  3.0,-90.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Calçada NO"),      -9.8, 0.0,  -9.8,10.0,  0.18, 10.0,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Calçada NE"),       9.8, 0.0,  -9.8,10.0,  0.18, 10.0,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Calçada SO"),      -9.8, 0.0,   9.8,10.0,  0.18, 10.0,  0.0));
        objs.push_back(makeObj(KindBox,        QStringLiteral("Calçada SE"),       9.8, 0.0,   9.8,10.0,  0.18, 10.0,  0.0));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Torre Esquina NO"),-10.2,0.18,-10.2, 8.2, 26.5,  8.2,  0.0, 1, 9, 3));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Edifício NE"),      10.2,0.18,-10.2, 8.0, 20.5,  8.0,  0.0, 2, 7, 1));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Edifício SO"),     -10.2,0.18, 10.2, 8.0, 16.5,  8.0,  0.0, 2, 5, 1));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Torre SE"),         10.2,0.18, 10.2, 8.2, 23.0,  8.2,  0.0, 0, 8, 3));
        objs.push_back(makeObj(KindBillboard,  QStringLiteral("Outdoor Broadway"),-5.8, 4.2,  -5.8, 4.8,  3.6,  0.26, 45.0));
        objs.push_back(makeObj(KindBillboard,  QStringLiteral("Painel Topo NO"),  -5.8, 8.4,  -5.8, 4.4,  3.2,  0.26, 45.0));
        objs.push_back(makeObj(KindBillboard,  QStringLiteral("Outdoor Leste"),    5.9, 4.0,  -5.9, 4.6,  3.2,  0.26,-45.0));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Semáforo NO"),     -5.1, 0.18, -5.1, 3.0,  5.6,  0.24,  0.0));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Semáforo SE"),      5.1, 0.18,  5.1, 3.0,  5.6,  0.24,180.0));
        objs.push_back(makeObj(KindStreetLamp, QStringLiteral("Semáforo NE"),      5.1, 0.18, -5.1, 2.8,  5.6,  0.24,-90.0));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi Av. 1"),      -1.8, 0.04,  1.6, 1.85, 1.52, 4.4,  0.0, 3));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Táxi Rua 2"),       1.4, 0.04, -2.1, 1.85, 1.52, 4.4, 90.0, 3));
        objs.push_back(makeObj(KindVehicle,    QStringLiteral("Ônibus NY"),       -2.0, 0.04, -9.8, 2.35, 2.85, 7.2,  0.0, 1));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Pedestre 1"),      -5.3, 0.18,  5.3, 0.45, 1.70, 0.28, 45.0, 1));
        objs.push_back(makeObj(KindHuman,      QStringLiteral("Pedestre 2"),       1.8, 0.04,  6.1, 0.45, 1.70, 0.28,-90.0, 1));
        return;
    }
    if (presetId == 13) {
        // 13: Voo / Queda entre Prédios (Olho de Peixe 82% + Ângulo Holandês olhando o cânion de arranha-céus!)
        cam.yawDeg = 18.0; cam.pitchDeg = 66.0; cam.rollDeg = -14.0; cam.dist = 25.0; cam.focalMm = 18.0; cam.fisheye = 0.82;
        cam.target = {0.0, 5.0, 0.0};
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Avenida fundo"),    0.0, 0.0,   0.0, 9.2,  0.04, 28.0,  0.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa Norte"),      0.0, 0.03, -5.6, 8.8,  0.05,  3.0,  0.0));
        objs.push_back(makeObj(KindCrosswalk,  QStringLiteral("Faixa Sul"),        0.0, 0.03,  5.6, 8.8,  0.05,  3.0,  0.0));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Torre NO"),        -8.6, 0.0,  -8.0, 6.8, 29.0,  6.8,  0.0, 1, 10, 3));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Torre NE"),         8.6, 0.0,  -8.0, 6.8, 33.5,  6.8,  0.0, 0, 12, 3));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Torre SO"),        -8.6, 0.0,   8.0, 6.8, 27.0,  6.8,  0.0, 0,  9, 3));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Torre SE"),         8.6, 0.0,   8.0, 6.8, 31.0,  6.8,  0.0, 1, 11, 3));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Arranha-céu N"),    0.0, 0.0, -15.2, 7.6, 26.0,  6.4,  0.0, 1,  9, 2));
        objs.push_back(makeObj(KindBuilding,   QStringLiteral("Arranha-céu S"),    0.0, 0.0,  15.2, 7.6, 24.5,  6.4,  0.0, 0,  8, 2));
        objs.push_back(makeObj(KindWaterTower, QStringLiteral("Cx. d'água NO"),   -8.2,29.0,  -7.6, 2.8,  5.6,  2.8,  0.0));
        objs.push_back(makeObj(KindBillboard,  QStringLiteral("Outdoor topo"),     8.0,31.0,   5.2, 4.4,  3.2,  0.25,-35.0));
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
        objs.push_back(makeObj(KindBox,      QStringLiteral("Calçada esq."),  -3.6, 0.0,  -2.0, 2.6, 0.16, 16.0, 0.0));
        objs.push_back(makeObj(KindBox,      QStringLiteral("Calçada dir."),   3.6, 0.0,  -2.0, 2.6, 0.16, 16.0, 0.0));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Prédio loja"),   -4.8, 0.16,  1.2, 3.6, 9.0,  4.2,  0.0, 2, 3, 1));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Torre esq."),    -5.0, 0.16, -4.4, 4.0, 18.0, 4.8,  0.0, 1, 6, 2));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Prédio dir."),    4.8, 0.16,  0.8, 3.6, 12.0, 4.2,  0.0, 0, 4, 1));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Prédio fundo"),   5.0, 0.16, -4.8, 4.0, 15.0, 4.6,  0.0, 1, 5, 1));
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
        // 14: Treino de Skyline / Quarteirão (variedade completa de prédios com alturas e silhuetas distintas na grade)
        cam.yawDeg = 36.0; cam.pitchDeg = -4.0; cam.dist = 24.0; cam.focalMm = 24.0;
        cam.target = {0.0, 7.0, 0.0};
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Sobrado Sacada"), -8.0, 0.0,  5.5, 4.8,  9.6, 4.6, 0.0, 0,  3, 4));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Brownstone"),     -2.0, 0.0,  6.0, 4.4, 12.8, 5.0, 0.0, 3,  4, 1));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Loja Marquise"),   4.2, 0.0,  5.5, 5.2, 16.0, 4.8, 0.0, 2,  5, 5));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Esquina Chanfro"), 9.5, 0.0,  2.0, 5.8, 22.0, 5.8, 0.0, 5,  7, 1));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Galpão Shed"),    -9.2, 0.0, -2.2, 6.2,  7.5, 7.0, 0.0, 6,  2, 0));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Torre Escalada"), -1.5, 0.0, -3.5, 6.8, 42.0, 6.8, 0.0, 4, 13, 3));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Torre Vidro"),     6.2, 0.0, -5.5, 6.2, 34.0, 6.0, 0.0, 1, 11, 2));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Torre Curva"),    -8.5, 0.0, -10.0,6.0, 38.0, 6.0, 0.0, 7, 12, 3));
        objs.push_back(makeObj(KindTree,     QStringLiteral("Árvore calçada"),  0.8, 0.0,  9.5, 2.8,  5.2, 2.8, 0.0, 0));
        objs.push_back(makeObj(KindHuman,    QStringLiteral("Escala 1,70m"),   -2.0, 0.0, 10.2, 0.45, 1.70, 0.28, 0.0, 0));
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
        objs.push_back(makeObj(KindBuilding,  QStringLiteral("Casa sacada E1"), -7.6, 0.16,  3.2, 4.4,  9.2, 5.2, 90.0, 0, 3, 4));
        objs.push_back(makeObj(KindBuilding,  QStringLiteral("Loja esquina E2"),-7.8, 0.16, -4.2, 4.6, 12.4, 5.4, 90.0, 2, 4, 1));
        objs.push_back(makeObj(KindBuilding,  QStringLiteral("Prédio fundo E"), -7.8, 0.16,-11.5, 4.8, 16.0, 5.6, 90.0, 3, 5, 5));
        objs.push_back(makeObj(KindBuilding,  QStringLiteral("Comércio D1"),     7.6, 0.16,  2.5, 4.6, 10.5, 5.4,-90.0, 2, 3, 1));
        objs.push_back(makeObj(KindBuilding,  QStringLiteral("Residencial D2"),  7.8, 0.16, -5.2, 4.8, 14.0, 5.8,-90.0, 0, 4, 2));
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
        objs.push_back(makeObj(KindBuilding,  QStringLiteral("Prédio esq. 1"), -10.5, 0.18,  3.0, 5.6, 17.0, 7.2, 0.0, 3, 5, 1));
        objs.push_back(makeObj(KindBuilding,  QStringLiteral("Torre esq. 2"),  -10.6, 0.18, -6.5, 6.2, 28.0, 8.0, 0.0, 4, 9, 3));
        objs.push_back(makeObj(KindBuilding,  QStringLiteral("Loja dir. 1"),    10.5, 0.18,  3.5, 5.6, 15.0, 7.2, 0.0, 2, 5, 5));
        objs.push_back(makeObj(KindBuilding,  QStringLiteral("Torre dir. 2"),   10.6, 0.18, -6.5, 6.0, 32.0, 8.0, 0.0, 1, 10, 2));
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
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Prédio fundo 1"),-5.5, -8.0, -10.5, 4.8, 20.0, 4.8, 0.0, 1, 7, 1));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Prédio fundo 2"), 2.2, -9.0, -12.0, 5.4, 24.0, 5.2, 0.0, 4, 8, 2));
        objs.push_back(makeObj(KindHuman,    QStringLiteral("Personagem"),   -0.8, 0.20, -2.2, 0.45, 1.70, 0.28, 165.0, 0));
        return;
    }
    if (presetId == 7) {
        // 7: Cruzamento urbano (esquina dramática com prédios altos)
        cam.yawDeg = 42.0; cam.pitchDeg = -8.0; cam.dist = 15.0; cam.focalMm = 20.0;
        cam.target = {0.0, 4.5, 0.0};
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Torre NO"), -6.5, 0.0, -6.5, 5.5, 28.0, 5.5, 0.0, 4, 9, 3));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Prédio NE"), 6.5, 0.0, -6.5, 5.2, 18.0, 5.2, 0.0, 5, 6, 1));
        objs.push_back(makeObj(KindBuilding, QStringLiteral("Prédio SO"),-6.8, 0.0,  6.5, 5.0, 15.0, 5.0, 0.0, 2, 5, 5));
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
                    if (m_activeGizmo == GizmoMoveX) o.x = snapVal(qBound(-36.0, o.x + deltaM, 36.0));
                    else                             o.z = snapVal(qBound(-36.0, o.z + deltaM, 36.0));
                }
            } else if (m_activeGizmo == GizmoMoveY) {
                o.y = snapVal(qBound(-20.0, o.y - d.y() * metersPerPx, 80.0));
            } else if (m_activeGizmo == GizmoHeightH) {
                o.h = qBound(0.08, o.h - d.y() * metersPerPx * 1.15, 110.0);
                if (o.kind == KindBuilding) {
                    o.subParam = qBound(1, qRound(o.h / 3.2), 35);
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
                double nx = qBound(-36.0, floorHit.x + m_grabOffset.x, 36.0);
                double nz = qBound(-36.0, floorHit.z + m_grabOffset.z, 36.0);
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
