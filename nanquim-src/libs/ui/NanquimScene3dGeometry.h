/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_SCENE_3D_GEOMETRY_H
#define NANQUIM_SCENE_3D_GEOMETRY_H

#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QRectF>
#include <QString>
#include <QVarLengthArray>
#include <QVector>
#include <QtMath>
#include <algorithm>
#include <cmath>

/**
 * Cena 3D do Nanquim: vetores, câmera, objetos, faces e as peças básicas (caixa, membro,
 * escada de incêndio). Quem monta os prédios é o NanquimCityBuildings.h; quem desenha o que
 * fica preso nas paredes é o NanquimWallPainter.h; o resto da cena está no NanquimScene3d.h.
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
    KindWallOpen = 1,   // Parede com vão (variant: 0=Porta+Janela, 1=Só porta, 2=Só janela, 3=Vitrine, 4=Lisa)
    KindStairs = 2,     // Lance de escada 3D com degraus e corrimão
    KindCylinder = 3,   // Coluna / poste / cilindro (decágono 3D)
    KindRoof = 4,       // Telhado de duas águas (prisma triangular)
    KindHuman = 5,      // Manequim articulado (poses, silhueta, cabeça e braços)
    KindBuilding = 6,   // Prédio de Nova York (andares 1..35, 16 tipos 0..15, 6 coberturas 0..5)
    KindRamp = 7,       // Rampa / declive / telhado 1 água
    KindArch = 8,       // Arco / portal / ponte
    KindDome = 9,       // Esfera / cúpula guia de volume e luz
    KindVehicle = 10,   // Veículo (variant: ver vehicleSpec em NanquimSceneVehicles.h)
    KindFireEscape = 11,// Escada de incêndio metálica de NY (grades, mãos-francesas e escada retrátil)
    KindWaterTower = 12,// Caixa d'água de madeira de NY (treliça em X, aros metálicos, cone e escada)
    KindBillboard = 13, // Outdoor urbano com treliça, passarela e refletores superiores
    KindStreetLamp = 14,// Poste / Semáforo em balanço estilo Nova York com placas de rua
    KindCrosswalk = 15, // Asfalto urbano com faixa de pedestres, linhas tracejadas e bueiro de NY
    KindFurniture = 16, // Móvel (variant: ver FurnitureType em NanquimSceneInterior.h)
    KindTree = 17,      // Árvore / vegetação volumétrica (variant: ver treeSpec em NanquimSceneStreet.h)
    KindPowerPole = 18, // Poste urbano de madeira/concreto com isoladores e fiação automática em catenária
    KindViaduct = 19,   // Viaduto / metrô elevado em aço (pilares, vigas, tabuleiro e trilhos)
    KindProp = 20       // Peça de rua ou de telhado (variant: ver PropType em NanquimSceneStreet.h)
};
constexpr int SCENE_KINDS = 21;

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
    int variant = 0;      // WallOpen:  0=Porta+Janela, 1=Só porta, 2=Só janela, 3=Vitrine, 4=Lisa
                          // Box:       0=Liso/calçada, 1=Tijolo, 2=Azulejo, 3=Tábuas, 4=Concreto, 5=Chapa, 6=Xadrez, 7=Mureta
                          // Stairs:    0=Concreto, 1=Madeira, 2=Metal; Cylinder: 0=Lisa, 1=Clássica, 2=Aço
                          // StreetLamp: 0=pela largura (cena antiga), 1=Luminária, 2=Antigo, 3=Semáforo
                          // Crosswalk: 0=Rua (faixa de pedestre se for curta), 1=Trilho, 2=Linha amarela, 3=Asfalto liso
                          // Building:  0=Pós-guerra, 1=Escritório de vidro, 2=Lojas, 3=Brownstone,
                          //            4=Art Déco escalonado, 5=Cunha (Flatiron), 6=Armazém, 7=Torre curva,
                          //            8=Cortiço, 9=Casa, 10=Ferro fundido (SoHo), 11=Garagem,
                          //            12=Pré-guerra, 13=Torre fina, 14=Conjunto, 15=Teatro
                          // Human:     0=Em pé, 1=Caminhando, 2=Correndo, 3=Sentado, 4=Agachado, 5=Apontando
                          // Vehicle, Furniture, Tree e Prop: tabelas vehicleSpec, furnitureSpec, treeSpec e propSpec
    int subParam = 0;     // Building: número de andares (1..35; 0 = automático por h/3.2)
                          // Human:    silhueta (0=Padrão, 1=Esguio, 2=Robusto)
                          // Stairs:   degraus fixos (0 = automático)
    int extraFlag = 0;    // Building: cobertura (0=Laje, 1=Platibanda, 2=+CasaMáq, 3=ArtDéco, 4=2 Águas, 5=+Cx.Água)
    double headYaw = 0.0;   // Human: giro da cabeça (-60..60°)
    double headPitch = 0.0; // Human: inclinação da cabeça (-35..35°)
    double armRaise = 0.0;  // Human: abertura/elevação dos braços (0..140°)
    int look = 0;           // Building: sorteio dos detalhes. Dois do mesmo tipo com números diferentes
                            // saem com tijolo, vergas, lojas e telhado diferentes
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

// Traço fino com ponta quadrada: na tela é igual ao redondo e custa bem menos para pintar
inline QPen inkPen(const QColor &c, double w)
{
    return w > 3.0 ? QPen(c, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin) : QPen(c, w, Qt::SolidLine, Qt::SquareCap, Qt::BevelJoin);
}
// Contorno com a pena atual. Com ponta quadrada vai lado a lado: o Qt tem um caminho direto para
// segmentos soltos, de cinco a oito vezes mais rápido que montar o contorno do polígono
inline void strokeLoop(QPainter &g, const QPointF *p, int n, bool closed = true)
{
    if (n < 2) return;
    if (g.pen().capStyle() != Qt::SquareCap) {
        g.setBrush(Qt::NoBrush);
        if (closed) g.drawPolygon(p, n);
        else g.drawPolyline(p, n);
        return;
    }
    QVarLengthArray<QLineF, 48> l;
    for (int i = 0; i + (closed ? 0 : 1) < n; ++i) l.append(QLineF(p[i], p[i + 1 == n ? 0 : i + 1]));
    g.drawLines(l.constData(), l.size());
}
inline void strokeLoop(QPainter &g, const QVector<QPointF> &p, bool closed = true) { strokeLoop(g, p.constData(), p.size(), closed); }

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
        QVarLengthArray<QPointF, 16> path;
        for (int i = 0; i <= curveSteps; ++i) path.append(camToScreen(a + (b - a) * (double(i) / curveSteps)));
        strokeLoop(g, path.constData(), path.size(), false);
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
    ToneFoliage = 12,    // Copa de árvores e vegetação urbana
    ToneBrickRed = 13,   // Tijolo vermelho dos cortiços e conjuntos
    ToneBrownstone = 14, // Arenito marrom
    ToneBrickWhite = 15, // Tijolo branco vitrificado do pós-guerra
    ToneBrickTan = 16,   // Tijolo bege do pré-guerra
    ToneIronCream = 17,  // Ferro fundido pintado de creme
    ToneWindow = 18,     // Vidro de janela visto da rua
    ToneDoor = 19,       // Porta de madeira pintada
    ToneAwningGreen = 20,
    ToneAwningRed = 21,
    ToneCopper = 22,     // Cobre azinhavrado das cornijas
    ToneTar = 23,        // Manta asfáltica dos telhados
    ToneCurtain = 24,    // Persiana e cortina
    ToneCarRed = 25,
    ToneCarBlue = 26,
    ToneCarGraphite = 27,
    ToneCarWhite = 28,
    ToneCarGreen = 29,
    ToneCarSand = 30,
    ToneRubber = 31,     // Pneu, borracha, saco de lixo
    ToneChrome = 32,     // Inox, calota, para-choque
    ToneSignGreen = 33,  // Placa de rua
    ToneMailBlue = 34,   // Caixa de correio
    ToneLeafDark = 35,
    ToneLeafLight = 36,
    ToneBark = 37,       // Casca de árvore
    ToneFabric = 38,     // Tecido azul-acinzentado
    ToneFabricWarm = 39,
    ToneLinen = 40,      // Lençol, papel
    ToneFloorWood = 41,
    ToneTile = 42,       // Azulejo branco
    ToneBoard = 43,      // Quadro-negro
    ToneGlow = 44,       // Luz acesa
    ToneOrange = 45,     // Cone, barreira
    ToneRoadWhite = 46,  // Pintura do asfalto
    ToneRoadYellow = 47,
    ToneHole = 48,       // Vão escuro, bueiro, interior
    ToneDayGlass = 49,   // Janela vista de dentro, com o dia lá fora
    TonePlaster = 50,    // Parede interna pintada
    ToneWoodDark = 51,
    ToneSoil = 52,
    TonePavement = 53,   // Concreto de piso, mais claro que a calçada
    ToneRust = 54
};

struct DetailSeg {
    Vec3 a, b;
    bool subtle = false;
    bool bright = false; // true = faixa clara sobre asfalto na prévia interativa
};

// Abertura na parede (janela, porta, vitrine), em metros no plano dela: u ao longo, v para cima.
// Fica atrás do plano da parede, então é desenhada logo depois dela, sem entrar na ordenação.
enum OpeningKind : quint8 {
    OpSash = 0,     // guilhotina de duas folhas
    OpSash2,        // guilhotina com um montante em cada folha
    OpSash6,        // seis vidros em cima, um embaixo
    OpSteel,        // caixilho industrial em grade (cols x rows)
    OpPlate,        // vidro inteiro
    OpTriple,       // Chicago: painel fixo no meio e guilhotina dos lados
    OpStrip,        // coluna de janelas de vários andares, com peitoril metálico entre elas (rows)
    OpShop,         // vitrine: mureta, vidros (cols) e bandeira
    OpDoor,
    OpDoubleDoor,
    OpRollDown,     // porta de enrolar
    OpLouver,       // veneziana de casa de máquinas
    OpDark          // vão escuro (passagem, doca, garagem)
};

struct Opening {
    float u0 = 0, u1 = 1, v0 = 0, v1 = 1;
    float rise = 0;         // flecha do arco no alto (0 = reto)
    float depth = 0.2f;     // recuo do vidro
    quint8 kind = OpSash;
    quint8 rows = 1, cols = 1;
    quint8 blind = 0;       // persiana fechada, em décimos da altura
    quint8 seed = 0;        // OpStrip: sorteio das persianas (0 = nenhuma)
    bool soft = false;      // contorno fino (módulos de cortina de vidro)
    FaceTone tone = ToneWindow;
    FaceTone spandrel = ToneSteelDark; // OpStrip: o que fica entre um andar e outro
};

// Peça saliente presa na parede (peitoril, verga, pilastra, cinta, mísula): um contorno em u,v
// com espessura. Também é desenhada junto com a parede.
enum ReliefKind : quint8 {
    ReBox = 0,
    RePediment,     // frontão triangular
    ReArchHood,     // arco em relevo em volta de uma janela arqueada (rise = flecha)
    ReStar,         // placa de tirante dos armazéns
    ReBricks,       // punhado de tijolos aparentes (só linhas)
    ReSign,         // letreiro: caixa com uma moldura fina, em branco para o artista escrever
    ReGrille,       // caixa com frisos horizontais (rows)
    ReBalcony       // laje de sacada com grade em volta
};

struct Relief {
    float u0 = 0, u1 = 1, v0 = 0, v1 = 1;
    float depth = 0.1f;
    float rise = 0;
    quint8 kind = ReBox;
    quint8 rows = 0;
    bool openEnds = false;  // cinta ou pilastra contínua: sem risco nas pontas, onde emenda na próxima
    FaceTone tone = ToneLimestone;
};

// Figura chapada sobre uma face (vidro do carro, faixa pintada, farol): polígono convexo no plano dela
struct Decal {
    QVector<Vec3> p;
    FaceTone tone = ToneNeutral;
    quint8 ink = 1;         // contorno: 0 = nenhum, 1 = fino, 2 = normal
};

// Textura de uma parede ou piso, traçada na hora com o espaço que houver no papel
enum FinishKind : quint8 {
    FinNone = 0,
    FinTiles,       // quadros du x dv
    FinBond,        // azulejo e bloco em amarração
    FinBricks,      // punhados de tijolo aqui e ali
    FinBoards,      // tábuas ao longo de u, largura dv, emendas a cada du
    FinRibs,        // frisos verticais a cada du
    FinCheck        // xadrez du x dv
};

struct Finish {
    FinishKind kind = FinNone;
    float du = 1.0f, dv = 1.0f;
    FaceTone tone = ToneHole; // FinCheck: a outra cor
};

struct Face3D {
    QVector<Vec3> verts;
    Vec3 normal;
    int objIndex = -1;
    FaceTone tone = ToneNeutral;
    QVector<DetailSeg> details;

    // Parede com aberturas e relevos: origem no canto de baixo à esquerda (vista de fora)
    bool wall = false;
    bool linesOnly = false;         // grade, corrimão, antena: só os traços, sem preenchimento
    Vec3 wo, wu, wv;
    double ww = 0.0, wh = 0.0;
    QVector<Opening> openings;
    QVector<Relief> reliefs;
    QVector<float> cutsU, cutsV;    // onde a parede pode ser dividida sem cortar uma janela
    double bulge = 0.0;             // quanto o relevo mais saliente avança sobre a rua
    Finish finish;

    // Superfície curva: normal da face vizinha em cada aresta. Vetor nulo = quina, sempre traçada;
    // y > 1,5 = emenda, nunca traçada; o resto só aparece quando a vizinha está virada para trás.
    QVector<Vec3> nb;
    QVector<Decal> decals;
    bool oneSided = false;          // com linesOnly: só vale para quem olha pela frente
    int group = -1;                 // índice em SceneGroup, ou -1 = entra sozinha na ordenação
};

// Peças que se desenham pela silhueta, juntas: o contorno sai em volta do conjunto, sem emendas
struct Limb {               // tubo, galho, cano, poste redondo
    Vec3 a, b;
    double ra = 0.05, rb = 0.05;
    FaceTone tone = ToneSteelDark;
    bool capA = false, capB = false; // ponta arredondada
};
struct Puff {               // tufo de folhas
    Vec3 c;
    double r = 0.5;
    double light = 0.5;     // 0 = lado de baixo da copa, 1 = topo
    quint8 style = 0;       // 0 = folha larga, 1 = agulha, 2 = arbusto aparado
    quint32 seed = 0;
};

// Uma peça convexa de um grupo, ou um feixe de tubos ou de folhas
struct ScenePart {
    int first = 0, count = 0;       // faces, em SceneGroup::faceBase + first
    int limb0 = 0, limbs = 0;
    int puff0 = 0, puffs = 0;
    Vec3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9}; // caixa no espaço do objeto, usada para ordenar
    bool convex = true;             // senão, as faces dela são ordenadas pela distância
};

// Objeto (ou pedaço dele) que entra na ordenação da cena como uma caixa só
struct SceneGroup {
    int objIndex = -1;
    int firstFace = 0;
    Vec3 o, ax, ay, az;             // espaço do objeto -> mundo
    Vec3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
    QVector<ScenePart> parts;
    QVector<Limb> limbs;
    QVector<Puff> puffs;
    double ink = 0.62;              // espessura dos traços de dentro em relação à silhueta (negativo: sem silhueta)
    bool overPrev = false;          // sempre por cima do grupo anterior (a copa sobre o tronco dela)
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

} // namespace NanquimScene3d

#endif // NANQUIM_SCENE_3D_GEOMETRY_H
