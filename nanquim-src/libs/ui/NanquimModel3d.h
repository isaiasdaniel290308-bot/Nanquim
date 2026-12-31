/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_MODEL_3D_H
#define NANQUIM_MODEL_3D_H

#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QOpenGLFramebufferObject>
#include <QMatrix4x4>
#include <QVector2D>
#include <QVector3D>
#include <QVector4D>
#include <QQuaternion>
#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QTouchEvent>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QLocale>
#include <QImage>
#include <QLineF>
#include <QFontMetrics>
#include <QVector>
#include <QHash>
#include <QMap>
#include <QThread>
#include <QString>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <memory>
#include <thread>
#include <vector>
#include "NanquimTheme.h"

/**
 * Nanquim: Estúdio 3D Intuitivo para modelos glTF 2.0 (.glb) com rig humano.
 *
 * Projetado para rodar a 60 FPS no Android (OpenGL ES 2.0/3.0) sem bibliotecas externas:
 *  - Leitor glTF 2.0 (.glb) nativo com deduplicação de vértices e suporte a uint8/uint16/uint32
 *  - Skinning leve em CPU (compatível com rigs de 186 a 359+ ossos sem estourar uniforms da GPU)
 *  - IK analítico de 2 ossos em espaço-mundo: puxe a mão ou o pé com a S Pen e o membro dobra sozinho
 *  - 7 alças limpas na tela + 6 poses prontas + Espelhar (⇄) + 5 poses de mão independentes (Esq./Dir.)
 *  - 3 sliders simples de proporção (Cabeças, Ombros, Pernas)
 *  - 3 estilos visuais em shader (Argila suave, 3 Tons de Mangá, Linha azul) + Esfera de luz 360° + Rim light
 *  - Exporta direto para a Janela de Referência (Sub View) ou carimba Rascunho Azul transparente
 */
namespace NanquimModel3d
{

// Cor de destaque do app. Este cabeçalho não lê o tema (roda nos testes sem o
// Krita), então quem abre o Estúdio 3D copia NanquimTheme::palette().accent aqui.
inline QColor &accentColor()
{
    static QColor c(0x3e, 0x8e, 0x7e);
    return c;
}
inline QColor accentMix(const QColor &to, double t)
{
    const QColor a = accentColor();
    return QColor::fromRgbF(a.redF() + (to.redF() - a.redF()) * t,
                            a.greenF() + (to.greenF() - a.greenF()) * t,
                            a.blueF() + (to.blueF() - a.blueF()) * t);
}
inline QColor accentLight() { return accentMix(QColor(255, 255, 255), 0.35); }
// Lado esquerdo do boneco: a cor de destaque, ou ciano quando ela é branca (o centro já é branco)
inline QColor leftSideColor()
{
    const QColor c = accentLight();
    return c.hsvSaturationF() < 0.15 ? QColor(0x62, 0xc6, 0xc9) : c;
}
inline QColor accentDark() { return accentMix(QColor(0, 0, 0), 0.18); }

enum RenderStyle {
    StyleClay = 0,
    StyleToon3 = 1,
    StyleBlueLine = 2,
    StyleDoll = 3      // argila com os cortes de boneco articulado nas juntas
};

enum HandPose {
    HandRelaxed = 0,
    HandFist = 1,
    HandPoint = 2,
    HandHold = 3,
    HandOpen = 4,
    HandPeace = 5
};

struct HandState {
    int preset = HandRelaxed;
    // Curvatura individual dos 4 dedos (0 = reto, 1 = fechado): [0]=indicador, [1]=médio, [2]=anelar, [3]=mínimo
    float fingerCurl[4] = {0.22f, 0.26f, 0.30f, 0.35f};
    float spread = 0.08f;       // -0.20 (unidos) .. 1.0 (leque aberto)
    float thumbOppose = 0.28f;  // 0..1 (rotação da base do polegar sobre a palma)
    float thumbCurl = 0.20f;    // 0..1 (dobra das falanges do polegar)
    float wristTwistDeg = 0.0f; // -90..+90 (pronação / supinação do punho)

    float averageFingerCurl() const
    {
        return 0.25f * (fingerCurl[0] + fingerCurl[1] + fingerCurl[2] + fingerCurl[3]);
    }
};

inline HandState handPreset(HandPose hp)
{
    HandState h;
    h.preset = int(hp);
    switch (hp) {
    case HandFist:
        h.fingerCurl[0] = 0.96f; h.fingerCurl[1] = 1.00f; h.fingerCurl[2] = 1.00f; h.fingerCurl[3] = 0.98f;
        h.spread = -0.10f;
        h.thumbOppose = 0.95f;
        h.thumbCurl = 0.85f;
        break;
    case HandPoint:
        h.fingerCurl[0] = 0.04f; h.fingerCurl[1] = 0.95f; h.fingerCurl[2] = 0.98f; h.fingerCurl[3] = 0.98f;
        h.spread = 0.05f;
        h.thumbOppose = 0.88f;
        h.thumbCurl = 0.72f;
        break;
    case HandHold:
        h.fingerCurl[0] = 0.62f; h.fingerCurl[1] = 0.66f; h.fingerCurl[2] = 0.70f; h.fingerCurl[3] = 0.74f;
        h.spread = 0.06f;
        h.thumbOppose = 0.78f;
        h.thumbCurl = 0.45f;
        break;
    case HandOpen:
        h.fingerCurl[0] = 0.02f; h.fingerCurl[1] = 0.02f; h.fingerCurl[2] = 0.02f; h.fingerCurl[3] = 0.03f;
        h.spread = 0.65f;
        h.thumbOppose = 0.10f;
        h.thumbCurl = 0.05f;
        break;
    case HandPeace:
        h.fingerCurl[0] = 0.03f; h.fingerCurl[1] = 0.05f; h.fingerCurl[2] = 0.96f; h.fingerCurl[3] = 0.98f;
        h.spread = 0.35f;
        h.thumbOppose = 0.90f;
        h.thumbCurl = 0.78f;
        break;
    case HandRelaxed:
    default:
        h.fingerCurl[0] = 0.22f; h.fingerCurl[1] = 0.26f; h.fingerCurl[2] = 0.30f; h.fingerCurl[3] = 0.36f;
        h.spread = 0.08f;
        h.thumbOppose = 0.28f;
        h.thumbCurl = 0.20f;
        break;
    }
    return h;
}

enum HandleId {
    HHead = 0,
    HChest = 1,
    HPelvis = 2,
    HHandL = 3,
    HHandR = 4,
    HFootL = 5,
    HFootR = 6,
    HCount = 7
};

inline QString handleDisplayName(int id)
{
    switch (id) {
    case HHead:   return QStringLiteral("Cabeça");
    case HChest:  return QStringLiteral("Tronco");
    case HPelvis: return QStringLiteral("Quadril");
    case HHandL:  return QStringLiteral("Mão Esq.");
    case HHandR:  return QStringLiteral("Mão Dir.");
    case HFootL:  return QStringLiteral("Pé Esq.");
    case HFootR:  return QStringLiteral("Pé Dir.");
    default:      return QStringLiteral("Alça");
    }
}

struct NodeData {
    QString name;
    int parent = -1;
    QVector<int> children;
    QMatrix4x4 localBind;
    QMatrix4x4 worldBind;
    QMatrix4x4 worldPosed;
    QQuaternion turned;        // giro somado pela pose; o sinal guarda por que lado ele foi (passa de 180 graus)
};

struct VertexGpu {
    float px, py, pz;
    float nx, ny, nz;
    // Boneco articulado: 4 canais de corte. Em cada canal, a distância com sinal (m) ao corte
    // daquele canal e o peso do corte (0..1). Cortes vizinhos ficam em canais diferentes.
    float cutD[4];
    float cutA[4];
};
static const int kCutChannels = 4;

// Grupos de "carne" do corpo, usados pelo físico e pelos cortes do boneco articulado.
// O lado direito é o esquerdo + BgSideOffset.
enum BodyGroup {
    BgNone = -1,
    BgPelve = 0, BgAbdomen, BgPeito, BgPescoco, BgCabeca,
    BgBracoL, BgAntebracoL, BgMaoL, BgCoxaL, BgCanelaL, BgPeL,
    BgBracoR, BgAntebracoR, BgMaoR, BgCoxaR, BgCanelaR, BgPeR,
    BgCount
};
static const int BgSideOffset = BgBracoR - BgBracoL;

struct RigBoneMap {
    int pelvis = -1;
    QVector<int> spines; // spine_01..05
    int neck = -1;
    int head = -1;
    int clavL = -1, upperArmL = -1, lowerArmL = -1, handL = -1;
    int clavR = -1, upperArmR = -1, lowerArmR = -1, handR = -1;
    int thighL = -1, calfL = -1, footL = -1;
    int thighR = -1, calfR = -1, footR = -1;
    int ballL = -1, ballR = -1; // dedos do pé
    // 5 dedos x 3 falanges para cada mão: [0]=thumb, [1]=index, [2]=middle, [3]=ring, [4]=pinky
    int fingersL[5][3];
    int fingersR[5][3];

    RigBoneMap()
    {
        for (int f = 0; f < 5; ++f) {
            for (int k = 0; k < 3; ++k) {
                fingersL[f][k] = -1;
                fingersR[f][k] = -1;
            }
        }
    }

    bool hasBodyRig() const
    {
        return pelvis >= 0 && upperArmL >= 0 && lowerArmL >= 0 && handL >= 0
            && upperArmR >= 0 && lowerArmR >= 0 && handR >= 0;
    }
};

// ---------------------------------------------------------------------------------
// Articulações para posar à mão (estilo boneco Revoltech): cada uma gira em 3 eixos
// anatômicos. x = Dobrar (positivo = para a frente; no joelho, para trás),
// y = Abrir (positivo = para fora do corpo; no centro, para a esquerda do modelo),
// z = Girar (em volta do próprio osso).
// ---------------------------------------------------------------------------------
enum PoseJoint {
    JPelvis = 0, JWaist, JChest, JNeck, JHead,
    JClavL, JShoulderL, JElbowL, JWristL, JThighL, JKneeL, JAnkleL, JToesL,
    JClavR, JShoulderR, JElbowR, JWristR, JThighR, JKneeR, JAnkleR, JToesR,
    // Dedos das mãos: polegar, indicador, médio, anelar e mínimo, cada um com base, meio e ponta.
    // Ficam no fim: poses salvas antes deles continuam abrindo.
    JFingerL,
    JFingerR = JFingerL + 15,
    JCount = JFingerR + 15
};
static const int JSideOffset = JClavR - JClavL;
static const int JBodyCount = JFingerL;

inline bool isFingerJoint(int j) { return j >= JFingerL && j < JCount; }
inline int fingerOfJoint(int j) { return ((j - JFingerL) % 15) / 3; }   // 0 = polegar .. 4 = mínimo
inline int phalanxOfJoint(int j) { return (j - JFingerL) % 3; }         // 0 = base, 1 = meio, 2 = ponta
inline int fingerJoint(bool left, int finger, int phalanx) { return (left ? JFingerL : JFingerR) + finger * 3 + phalanx; }
inline bool jointOnLeft(int j) { return isFingerJoint(j) ? j < JFingerR : (j >= JClavL && j < JClavR); }
inline bool jointOnCenter(int j) { return j < JClavL; }
/// A mesma junta do outro lado do corpo (no centro, ela mesma).
inline int jointMirror(int j)
{
    if (j < JClavL || j >= JCount) return j;
    if (isFingerJoint(j)) return j < JFingerR ? j + 15 : j - 15;
    return j < JClavR ? j + JSideOffset : j - JSideOffset;
}

struct PoseJointInfo {
    const char *name;      // nome na interface
    float lim[3][2];       // limites anatômicos (graus) de Dobrar, Abrir, Girar; {0,0} = eixo travado
    const char *axis[3];   // nome de cada eixo nesta articulação
};

// Lado esquerdo e direito usam os mesmos limites (o sinal de Abrir e Girar já é espelhado)
static const PoseJointInfo kPoseJoints[JCount] = {
    {"Quadril",     {{-40, 40}, {-30, 30}, {-45, 45}},  {"Inclinar p/ frente", "Inclinar p/ o lado", "Girar"}},
    {"Cintura",     {{-30, 45}, {-30, 30}, {-40, 40}},  {"Dobrar", "Inclinar", "Torcer"}},
    {"Peito",       {{-25, 35}, {-25, 25}, {-35, 35}},  {"Dobrar", "Inclinar", "Torcer"}},
    {"Pescoço",     {{-40, 50}, {-35, 35}, {-60, 60}},  {"Baixar", "Inclinar", "Virar"}},
    {"Cabeça",      {{-35, 35}, {-30, 30}, {-45, 45}},  {"Acenar", "Inclinar", "Virar"}},
    {"Clavícula E", {{-20, 25}, {-15, 35}, {0, 0}},     {"Para a frente", "Erguer", "Girar"}},
    {"Ombro E",     {{-60, 180}, {-30, 170}, {-90, 90}}, {"Levantar à frente", "Abrir", "Girar"}},
    {"Cotovelo E",  {{0, 150}, {0, 0}, {-80, 80}},      {"Dobrar", "Abrir", "Girar antebraço"}},
    {"Punho E",     {{-70, 80}, {-25, 35}, {0, 0}},     {"Dobrar", "Desviar", "Girar"}},
    {"Coxa E",      {{-30, 130}, {-30, 80}, {-45, 45}}, {"Levantar", "Abrir", "Girar"}},
    {"Joelho E",    {{0, 150}, {0, 0}, {-20, 20}},      {"Dobrar", "Abrir", "Girar"}},
    {"Tornozelo E", {{-45, 30}, {-30, 30}, {-20, 20}},  {"Ponta p/ cima", "Virar p/ fora", "Girar"}},
    {"Dedos do pé E", {{-40, 60}, {0, 0}, {0, 0}},      {"Dobrar", "Abrir", "Girar"}},
    {"Clavícula D", {{-20, 25}, {-15, 35}, {0, 0}},     {"Para a frente", "Erguer", "Girar"}},
    {"Ombro D",     {{-60, 180}, {-30, 170}, {-90, 90}}, {"Levantar à frente", "Abrir", "Girar"}},
    {"Cotovelo D",  {{0, 150}, {0, 0}, {-80, 80}},      {"Dobrar", "Abrir", "Girar antebraço"}},
    {"Punho D",     {{-70, 80}, {-25, 35}, {0, 0}},     {"Dobrar", "Desviar", "Girar"}},
    {"Coxa D",      {{-30, 130}, {-30, 80}, {-45, 45}}, {"Levantar", "Abrir", "Girar"}},
    {"Joelho D",    {{0, 150}, {0, 0}, {-20, 20}},      {"Dobrar", "Abrir", "Girar"}},
    {"Tornozelo D", {{-45, 30}, {-30, 30}, {-20, 20}},  {"Ponta p/ cima", "Virar p/ fora", "Girar"}},
    {"Dedos do pé D", {{-40, 60}, {0, 0}, {0, 0}},      {"Dobrar", "Abrir", "Girar"}},
    // Dedos: os limites de Dobrar valem para o ângulo final (pose da mão + ajuste), ver jointRange
    {"Polegar E, base", {{-45, 70}, {-35, 55}, {-60, 60}}, {"Cruzar a palma", "Afastar da palma", "Girar"}},
    {"Polegar E, meio", {{-25, 75}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Polegar E, ponta", {{-30, 90}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Indicador E, base", {{-35, 95}, {-28, 28}, {-25, 25}}, {"Dobrar", "Abrir", "Girar"}},
    {"Indicador E, meio", {{-10, 115}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Indicador E, ponta", {{-20, 90}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Médio E, base", {{-35, 95}, {-28, 28}, {-25, 25}}, {"Dobrar", "Abrir", "Girar"}},
    {"Médio E, meio", {{-10, 115}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Médio E, ponta", {{-20, 90}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Anelar E, base", {{-35, 95}, {-28, 28}, {-25, 25}}, {"Dobrar", "Abrir", "Girar"}},
    {"Anelar E, meio", {{-10, 115}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Anelar E, ponta", {{-20, 90}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Mínimo E, base", {{-35, 95}, {-28, 28}, {-25, 25}}, {"Dobrar", "Abrir", "Girar"}},
    {"Mínimo E, meio", {{-10, 115}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Mínimo E, ponta", {{-20, 90}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Polegar D, base", {{-45, 70}, {-35, 55}, {-60, 60}}, {"Cruzar a palma", "Afastar da palma", "Girar"}},
    {"Polegar D, meio", {{-25, 75}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Polegar D, ponta", {{-30, 90}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Indicador D, base", {{-35, 95}, {-28, 28}, {-25, 25}}, {"Dobrar", "Abrir", "Girar"}},
    {"Indicador D, meio", {{-10, 115}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Indicador D, ponta", {{-20, 90}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Médio D, base", {{-35, 95}, {-28, 28}, {-25, 25}}, {"Dobrar", "Abrir", "Girar"}},
    {"Médio D, meio", {{-10, 115}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Médio D, ponta", {{-20, 90}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Anelar D, base", {{-35, 95}, {-28, 28}, {-25, 25}}, {"Dobrar", "Abrir", "Girar"}},
    {"Anelar D, meio", {{-10, 115}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Anelar D, ponta", {{-20, 90}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Mínimo D, base", {{-35, 95}, {-28, 28}, {-25, 25}}, {"Dobrar", "Abrir", "Girar"}},
    {"Mínimo D, meio", {{-10, 115}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
    {"Mínimo D, ponta", {{-20, 90}, {0, 0}, {0, 0}}, {"Dobrar", "Abrir", "Girar"}},
};

// Sem limites anatômicos a articulação gira livre como num boneco, mas eixos travados continuam travados
inline QVector3D clampJoint(int j, const QVector3D &deg, bool anatomical)
{
    const PoseJointInfo &ji = kPoseJoints[qBound(0, j, JCount - 1)];
    float v[3] = {deg.x(), deg.y(), deg.z()};
    for (int a = 0; a < 3; ++a) {
        const float lo = ji.lim[a][0], hi = ji.lim[a][1];
        if (lo == 0.0f && hi == 0.0f) v[a] = 0.0f;
        else if (anatomical) v[a] = qBound(lo, v[a], hi);
        else v[a] = qBound(-180.0f, v[a], 180.0f);
    }
    return QVector3D(v[0], v[1], v[2]);
}

// Vizinhas na cadeia: ‹ sobe para o pai, › desce para o filho (-1 = não há)
inline int jointParent(int j)
{
    static const int base[JClavR] = {
        -1, JPelvis, JWaist, JChest, JNeck,
        JChest, JClavL, JShoulderL, JElbowL, JPelvis, JThighL, JKneeL, JAnkleL
    };
    if (j < 0 || j >= JCount) return -1;
    if (isFingerJoint(j)) return phalanxOfJoint(j) > 0 ? j - 1 : jointOnLeft(j) ? JWristL : JWristR;
    if (j < JClavR) return base[j];
    const int pb = base[j - JSideOffset];
    return (pb >= JClavL) ? pb + JSideOffset : pb;
}

inline int jointChild(int j)
{
    static const int base[JClavR] = {
        JWaist, JChest, JNeck, JHead, -1,
        JShoulderL, JElbowL, JWristL, -1, JKneeL, JAnkleL, JToesL, -1
    };
    if (j < 0 || j >= JCount) return -1;
    if (isFingerJoint(j)) return phalanxOfJoint(j) < 2 ? j + 1 : -1;
    if (j == JWristL || j == JWristR) return fingerJoint(j == JWristL, 1, 0);
    if (j < JClavR) return base[j];
    const int cb = base[j - JSideOffset];
    return (cb >= JClavL) ? cb + JSideOffset : cb;
}

// Tamanho do anel de giro (m) de cada articulação
inline float jointRingRadius(int j)
{
    static const float r[JClavR] = {0.20f, 0.18f, 0.19f, 0.10f, 0.13f,
                                    0.08f, 0.13f, 0.10f, 0.075f, 0.16f, 0.12f, 0.085f, 0.065f};
    if (j < 0 || j >= JCount) return 0.1f;
    if (isFingerJoint(j)) return phalanxOfJoint(j) == 0 ? 0.034f : phalanxOfJoint(j) == 1 ? 0.027f : 0.022f;
    return r[j < JClavR ? j : j - JSideOffset];
}

struct PoseParams {
    // Alvos de IK relativos à posição em bind-pose (em metros, espaço-mundo)
    QVector3D handOffsetL;
    QVector3D handOffsetR;
    QVector3D footOffsetL;
    QVector3D footOffsetR;
    // Rotações simples do tronco/cabeça/quadril (graus: yaw=Y, pitch=X, roll=Z)
    QVector3D pelvisRot;
    QVector3D chestRot;
    QVector3D headRot;
    QVector3D pelvisShift; // deslocamento vertical/lateral (ex.: agachar/sentar)

    HandState handL = handPreset(HandRelaxed);
    HandState handR = handPreset(HandRelaxed);

    // Rotação de cada articulação (graus: Dobrar, Abrir, Girar), somada por cima do resto da pose
    QVector3D joint[JCount];
    bool limitFingers = true;    // os dedos não passam do ângulo de um dedo de verdade

    // 3 controles simples de proporção
    float headScale = 1.0f;      // 0.80..1.25 (~8,5 a 6,5 cabeças)
    float shoulderScale = 1.0f;  // 0.82..1.22
    float legScale = 1.0f;       // 0.85..1.18

    // Físico (escala da "carne" em volta dos ossos, sem mexer no esqueleto)
    float muscle = 1.0f;         // 0.65..1.30 braços, pernas e pescoço; também peito
    float chest = 1.0f;          // 0.75..1.20 largura e profundidade do peito
    float waist = 1.0f;          // 0.75..1.35 barriga e cintura
    float hip = 1.0f;            // 0.85..1.20 largura do quadril (afasta as coxas)

    // Leva proporções e físico de outra pose (trocar de pose ou de modelo não desfaz o corpo)
    void copyBodyFrom(const PoseParams &o)
    {
        headScale = o.headScale;
        shoulderScale = o.shoulderScale;
        legScale = o.legScale;
        muscle = o.muscle;
        chest = o.chest;
        waist = o.waist;
        hip = o.hip;
    }

    void resetPoseOnly()
    {
        handOffsetL = handOffsetR = footOffsetL = footOffsetR = QVector3D();
        pelvisRot = chestRot = headRot = pelvisShift = QVector3D();
        handL = handPreset(HandRelaxed);
        handR = handPreset(HandRelaxed);
        for (QVector3D &j : joint) j = QVector3D();
    }

    void mirrorPose()
    {
        auto flipX = [](const QVector3D &v) { return QVector3D(-v.x(), v.y(), v.z()); };
        auto flipRot = [](const QVector3D &r) { return QVector3D(-r.x(), r.y(), -r.z()); };
        const QVector3D tmpH = handOffsetL;
        handOffsetL = flipX(handOffsetR);
        handOffsetR = flipX(tmpH);
        const QVector3D tmpF = footOffsetL;
        footOffsetL = flipX(footOffsetR);
        footOffsetR = flipX(tmpF);
        pelvisRot = flipRot(pelvisRot);
        chestRot = flipRot(chestRot);
        headRot = flipRot(headRot);
        pelvisShift = flipX(pelvisShift);
        std::swap(handL, handR);
        // Articulações: os lados trocam; Dobrar fica, Abrir já é relativo ao lado. No centro,
        // inclinar e girar invertem.
        for (int j = JClavL; j < JClavR; ++j) std::swap(joint[j], joint[j + JSideOffset]);
        for (int j = JFingerL; j < JFingerR; ++j) std::swap(joint[j], joint[jointMirror(j)]);
        for (int j = JPelvis; j <= JHead; ++j) joint[j] = QVector3D(joint[j].x(), -joint[j].y(), -joint[j].z());
    }
};

// Quanto a pose da mão já dobra esta falange (graus). Os ângulos são os de applyHand.
inline float fingerPresetFlex(const PoseParams &p, int j)
{
    static const float full[3] = {86.0f, 102.0f, 74.0f};
    const int f = fingerOfJoint(j);
    if (!isFingerJoint(j) || f == 0) return 0.0f;
    const HandState &h = jointOnLeft(j) ? p.handL : p.handR;
    return qBound(0.0f, h.fingerCurl[f - 1], 1.15f) * full[phalanxOfJoint(j)];
}

// Faixa do ajuste de um eixo. Nos dedos ela desconta o que a pose da mão já dobrou:
// num punho fechado quase não sobra para fechar, e sobra tudo para abrir.
inline void jointRange(const PoseParams &p, int j, int axis, float &lo, float &hi)
{
    const PoseJointInfo &ji = kPoseJoints[qBound(0, j, JCount - 1)];
    lo = ji.lim[axis][0];
    hi = ji.lim[axis][1];
    if (axis == 0 && isFingerJoint(j)) {
        const float used = fingerPresetFlex(p, j);
        lo = qMin(0.0f, lo - used);
        hi = qMax(0.0f, hi - used);
    }
}

inline QVector3D clampJoint(const PoseParams &p, int j, const QVector3D &deg, bool anatomical)
{
    QVector3D v = clampJoint(j, deg, anatomical && !isFingerJoint(j));
    if (anatomical && isFingerJoint(j)) {
        for (int a = 0; a < 3; ++a) {
            float lo, hi;
            jointRange(p, j, a, lo, hi);
            v[a] = qBound(lo, v[a], hi);
        }
    }
    return v;
}

// Escolher uma pose de mão pronta desfaz os ajustes dedo a dedo daquela mão
inline void resetFingers(PoseParams &p, bool left)
{
    for (int k = 0; k < 15; ++k) p.joint[(left ? JFingerL : JFingerR) + k] = QVector3D();
}

// ---- Minhas poses: só a pose vai para o arquivo (o físico fica com quem abrir)
inline QJsonArray vec3Json(const QVector3D &v)
{
    return QJsonArray{double(v.x()), double(v.y()), double(v.z())};
}

inline QVector3D jsonVec3(const QJsonValue &v)
{
    const QJsonArray a = v.toArray();
    if (a.size() < 3) return QVector3D();
    return QVector3D(float(a[0].toDouble()), float(a[1].toDouble()), float(a[2].toDouble()));
}

inline QJsonObject handJson(const HandState &h)
{
    QJsonObject o;
    o[QStringLiteral("preset")] = h.preset;
    o[QStringLiteral("curl")] = QJsonArray{double(h.fingerCurl[0]), double(h.fingerCurl[1]),
                                           double(h.fingerCurl[2]), double(h.fingerCurl[3])};
    o[QStringLiteral("spread")] = double(h.spread);
    o[QStringLiteral("thumbOppose")] = double(h.thumbOppose);
    o[QStringLiteral("thumbCurl")] = double(h.thumbCurl);
    o[QStringLiteral("wristTwist")] = double(h.wristTwistDeg);
    return o;
}

inline HandState jsonHand(const QJsonObject &o)
{
    HandState h;
    h.preset = o.value(QStringLiteral("preset")).toInt(HandRelaxed);
    const QJsonArray c = o.value(QStringLiteral("curl")).toArray();
    for (int k = 0; k < 4 && k < c.size(); ++k) h.fingerCurl[k] = float(c[k].toDouble());
    h.spread = float(o.value(QStringLiteral("spread")).toDouble(h.spread));
    h.thumbOppose = float(o.value(QStringLiteral("thumbOppose")).toDouble(h.thumbOppose));
    h.thumbCurl = float(o.value(QStringLiteral("thumbCurl")).toDouble(h.thumbCurl));
    h.wristTwistDeg = float(o.value(QStringLiteral("wristTwist")).toDouble(0.0));
    return h;
}

inline QJsonObject poseToJson(const PoseParams &p)
{
    QJsonObject o;
    o[QStringLiteral("versao")] = 1;
    o[QStringLiteral("handOffsetL")] = vec3Json(p.handOffsetL);
    o[QStringLiteral("handOffsetR")] = vec3Json(p.handOffsetR);
    o[QStringLiteral("footOffsetL")] = vec3Json(p.footOffsetL);
    o[QStringLiteral("footOffsetR")] = vec3Json(p.footOffsetR);
    o[QStringLiteral("pelvisRot")] = vec3Json(p.pelvisRot);
    o[QStringLiteral("chestRot")] = vec3Json(p.chestRot);
    o[QStringLiteral("headRot")] = vec3Json(p.headRot);
    o[QStringLiteral("pelvisShift")] = vec3Json(p.pelvisShift);
    o[QStringLiteral("handL")] = handJson(p.handL);
    o[QStringLiteral("handR")] = handJson(p.handR);
    QJsonArray j;
    for (int k = 0; k < JCount; ++k) j.append(vec3Json(p.joint[k]));
    o[QStringLiteral("articulacoes")] = j;
    return o;
}

// Lê a pose para dentro de 'p', sem mexer no físico de 'p'
inline void poseFromJson(const QJsonObject &o, PoseParams &p)
{
    p.resetPoseOnly();
    p.handOffsetL = jsonVec3(o.value(QStringLiteral("handOffsetL")));
    p.handOffsetR = jsonVec3(o.value(QStringLiteral("handOffsetR")));
    p.footOffsetL = jsonVec3(o.value(QStringLiteral("footOffsetL")));
    p.footOffsetR = jsonVec3(o.value(QStringLiteral("footOffsetR")));
    p.pelvisRot = jsonVec3(o.value(QStringLiteral("pelvisRot")));
    p.chestRot = jsonVec3(o.value(QStringLiteral("chestRot")));
    p.headRot = jsonVec3(o.value(QStringLiteral("headRot")));
    p.pelvisShift = jsonVec3(o.value(QStringLiteral("pelvisShift")));
    p.handL = jsonHand(o.value(QStringLiteral("handL")).toObject());
    p.handR = jsonHand(o.value(QStringLiteral("handR")).toObject());
    const QJsonArray j = o.value(QStringLiteral("articulacoes")).toArray();
    for (int k = 0; k < JCount && k < j.size(); ++k) p.joint[k] = clampJoint(k, jsonVec3(j[k]), false);
}

inline PoseParams posePreset(int id)
{
    PoseParams p;
    if (id == 1) {
        // 1: Contrapposto (em pé relaxado): peso na perna esquerda, perna direita livre.
        // O quadril sobe do lado do apoio (+8°), os ombros inclinam para o lado oposto (~-7°),
        // a pelve vai para cima do pé de apoio e a cabeça volta quase a prumo.
        p.pelvisRot = QVector3D(-8.0f, 0.0f, 8.0f);
        p.chestRot  = QVector3D(12.0f, -3.0f, -15.0f);
        p.headRot   = QVector3D(-10.0f, -4.0f, 6.0f);
        p.pelvisShift = QVector3D(0.045f, -0.01f, 0.0f);
        p.handOffsetL = QVector3D(-0.10f, -0.06f, 0.06f);
        p.handOffsetR = QVector3D(0.14f, 0.05f, 0.10f);
        p.footOffsetL = QVector3D(-0.06f, 0.0f, 0.0f);
        p.footOffsetR = QVector3D(0.06f, 0.0f, 0.14f);
        p.handL = handPreset(HandRelaxed);
        p.handR = handPreset(HandRelaxed);
        return p;
    }
    if (id == 2) {
        // 2: Corrida / Ação
        p.pelvisRot = QVector3D(-16.0f, 14.0f, 0.0f);
        p.chestRot  = QVector3D(24.0f, 16.0f, 0.0f);
        p.headRot   = QVector3D(-8.0f, -20.0f, 0.0f);
        p.handOffsetL = QVector3D(-0.14f, 0.24f, 0.34f);
        p.handOffsetR = QVector3D(0.14f, 0.14f, -0.32f);
        p.footOffsetL = QVector3D(-0.04f, 0.20f, -0.40f);
        p.footOffsetR = QVector3D(0.04f, 0.24f, 0.42f);
        p.pelvisShift = QVector3D(0.0f, -0.10f, 0.0f);
        p.handL = handPreset(HandFist);
        p.handR = handPreset(HandFist);
        return p;
    }
    if (id == 3) {
        // 3: Soco em escorço (punho direito avançando para a câmera)
        p.pelvisRot = QVector3D(-26.0f, 8.0f, 0.0f);
        p.chestRot  = QVector3D(42.0f, 12.0f, -4.0f);
        p.headRot   = QVector3D(-16.0f, -12.0f, 3.0f);
        p.handOffsetR = QVector3D(0.32f, 0.36f, 0.56f);
        p.handOffsetL = QVector3D(-0.18f, 0.22f, -0.18f);
        p.footOffsetR = QVector3D(-0.04f, 0.0f, 0.32f);
        p.footOffsetL = QVector3D(0.08f, 0.0f, -0.28f);
        p.pelvisShift = QVector3D(0.0f, -0.12f, 0.0f);
        p.handR = handPreset(HandFist);
        p.handR.wristTwistDeg = 45.0f;
        p.handL = handPreset(HandFist);
        return p;
    }
    if (id == 4) {
        // 4: Guarda de luta
        p.pelvisRot = QVector3D(-24.0f, 6.0f, 0.0f);
        p.chestRot  = QVector3D(14.0f, 10.0f, -3.0f);
        p.headRot   = QVector3D(10.0f, -8.0f, 3.0f);
        p.handOffsetL = QVector3D(-0.18f, 0.36f, 0.32f);
        p.handOffsetR = QVector3D(0.24f, 0.38f, 0.24f);
        p.footOffsetL = QVector3D(-0.02f, 0.0f, 0.24f);
        p.footOffsetR = QVector3D(0.04f, 0.0f, -0.20f);
        p.pelvisShift = QVector3D(0.0f, -0.09f, 0.0f);
        p.handL = handPreset(HandFist);
        p.handR = handPreset(HandFist);
        return p;
    }
    if (id == 5) {
        // 5: Sentado
        p.pelvisRot = QVector3D(0.0f, -6.0f, 0.0f);
        p.chestRot  = QVector3D(6.0f, 10.0f, 0.0f);
        p.headRot   = QVector3D(-6.0f, -6.0f, 0.0f);
        p.handOffsetL = QVector3D(-0.16f, -0.02f, 0.28f);
        p.handOffsetR = QVector3D(0.16f, -0.02f, 0.28f);
        p.footOffsetL = QVector3D(-0.05f, 0.0f, 0.38f);
        p.footOffsetR = QVector3D(0.05f, 0.0f, 0.36f);
        p.pelvisShift = QVector3D(0.0f, -0.44f, 0.0f);
        p.handL = handPreset(HandRelaxed);
        p.handR = handPreset(HandRelaxed);
        return p;
    }
    // 0: Neutro / A-pose natural
    return p;
}

// Tipos de corpo prontos (os valores vêm do protótipo aprovado).
struct PhysiquePreset {
    const char *name;
    float muscle, chest, waist, hip, shoulders, head, legs;
};
static const PhysiquePreset kPhysiquePresets[] = {
    {"Padrão",      1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f},
    {"Esguio",      0.88f, 0.92f, 0.88f, 0.95f, 0.94f, 1.00f, 1.04f},
    {"Atlético",    1.12f, 1.06f, 0.94f, 0.98f, 1.06f, 1.00f, 1.00f},
    {"Heroico",     1.20f, 1.08f, 0.92f, 0.96f, 1.10f, 0.92f, 1.05f},
    {"Pesado",      1.12f, 1.12f, 1.28f, 1.12f, 1.08f, 1.00f, 0.96f},
    {"Anime",       0.92f, 0.95f, 0.90f, 1.00f, 0.96f, 1.14f, 1.10f},
    {"Jovem",       0.78f, 0.86f, 0.84f, 0.92f, 0.90f, 1.06f, 1.00f},
    {"Muito magro", 0.70f, 0.80f, 0.80f, 0.90f, 0.86f, 1.06f, 1.02f},
};
static const int kPhysiquePresetCount = int(sizeof(kPhysiquePresets) / sizeof(kPhysiquePresets[0]));

inline void applyPhysiquePreset(PoseParams &p, int id)
{
    const PhysiquePreset &k = kPhysiquePresets[qBound(0, id, kPhysiquePresetCount - 1)];
    p.muscle = k.muscle;
    p.chest = k.chest;
    p.waist = k.waist;
    p.hip = k.hip;
    p.shoulderScale = k.shoulders;
    p.headScale = k.head;
    p.legScale = k.legs;
}

class GltfModel
{
public:
    bool valid = false;
    bool skinned = false;
    QString title;
    QVector3D bboxMin = QVector3D(-0.3f, 0.0f, -0.2f);
    QVector3D bboxMax = QVector3D(0.3f, 1.7f, 0.2f);

    QVector<QVector3D> bindPos;
    QVector<QVector3D> bindNorm;
    QVector<uint16_t> jointIdx;   // 4 por vértice
    QVector<float> jointWeight;   // 4 por vértice

    QVector<uint32_t> indices32;
    QVector<uint16_t> indices16;
    bool useU16Indices = true;

    QVector<VertexGpu> gpuVerts;  // posição + normal deformadas atuais

    QVector<NodeData> nodes;
    QVector<int> roots;
    QVector<int> skinJointNodes;
    QVector<QMatrix4x4> invBindMats;
    RigBoneMap rig;

    // Físico e boneco articulado (preparados ao carregar; só para corpos com rig)
    QVector<int> jointGroup;          // BodyGroup de cada junta da skin
    QVector<float> torsoWeight;       // peso de peito + abdômen por vértice
    QVector<QVector3D> smoothNorm;    // normais suavizadas (amaciam o abdômen esculpido no corpo magro)
    QVector<float> vCutD, vCutA;      // cortes do boneco, 4 canais por vértice (ver VertexGpu)
    QVector<QMatrix4x4> fleshMats;    // escala de "carne" por junta, no espaço da bind
    QVector<QMatrix4x4> fleshNormMats;
    QVector<QVector3D> shapedBind;    // bind com o físico aplicado (as guias medem aqui)
    QVector<QVector3D> shapedNorm;    // e as normais dela
    QVector<QVector3D> turnCenter;    // em volta de que ponto a carne de cada vértice gira (ver prepareTurnCenters)
    bool shapeChanged = false;        // o físico mudou desde a última leitura (a tela re-mede as guias)

    // Articulações depois da última pose: ponto de giro e os 3 eixos (Dobrar, Abrir, Girar)
    // em espaço-mundo. A tela usa para desenhar os pontos e os anéis de giro.
    QVector3D jointPivot[JCount];
    QVector3D jointAxis[JCount][3];
    bool jointValid[JCount] = {};
    int jointNode[JCount] = {};

    // "Encostar no chão": depois da pose, o ponto mais baixo da malha volta para o chão da bind
    // (ajoelhar ou deitar não afunda). Desligado, só os pés são assentados.
    bool groundByMesh = true;
    float bindMinY = 0.0f;
    float physKey[4] = {-1.0f, -1.0f, -1.0f, -1.0f};

    static QMatrix4x4 nodeLocalMatrix(const QJsonObject &nd)
    {
        QMatrix4x4 m;
        if (nd.contains(QLatin1String("matrix"))) {
            const QJsonArray a = nd.value(QLatin1String("matrix")).toArray();
            if (a.size() == 16) {
                float d[16];
                for (int i = 0; i < 16; ++i) d[i] = float(a[i].toDouble());
                // glTF é column-major, QMatrix4x4::data() também é column-major
                std::memcpy(m.data(), d, sizeof(d));
                return m;
            }
        }
        if (nd.contains(QLatin1String("translation"))) {
            const QJsonArray t = nd.value(QLatin1String("translation")).toArray();
            if (t.size() == 3) m.translate(float(t[0].toDouble()), float(t[1].toDouble()), float(t[2].toDouble()));
        }
        if (nd.contains(QLatin1String("rotation"))) {
            const QJsonArray r = nd.value(QLatin1String("rotation")).toArray();
            if (r.size() == 4) {
                // glTF quaternion: [x, y, z, w] -> QQuaternion(scalar=w, x, y, z)
                m.rotate(QQuaternion(float(r[3].toDouble()), float(r[0].toDouble()),
                                     float(r[1].toDouble()), float(r[2].toDouble())));
            }
        }
        if (nd.contains(QLatin1String("scale"))) {
            const QJsonArray s = nd.value(QLatin1String("scale")).toArray();
            if (s.size() == 3) m.scale(float(s[0].toDouble()), float(s[1].toDouble()), float(s[2].toDouble()));
        }
        return m;
    }

    bool loadFromGlb(const QString &filePath, const QString &displayTitle)
    {
        *this = GltfModel();
        title = displayTitle;
        QFile f(filePath);
        if (!f.open(QIODevice::ReadOnly)) return false;
        const QByteArray raw = f.readAll();
        if (raw.size() < 28) return false;

        const char *ptr = raw.constData();
        uint32_t magic = 0, version = 0, totalLen = 0;
        std::memcpy(&magic, ptr, 4);
        std::memcpy(&version, ptr + 4, 4);
        std::memcpy(&totalLen, ptr + 8, 4);
        if (magic != 0x46546C67u || version != 2u) return false; // "glTF"

        uint32_t jsonLen = 0, jsonType = 0;
        std::memcpy(&jsonLen, ptr + 12, 4);
        std::memcpy(&jsonType, ptr + 16, 4);
        if (jsonType != 0x4E4F534Au || int(20 + jsonLen + 8) > raw.size()) return false; // "JSON"

        const QJsonDocument jdoc = QJsonDocument::fromJson(QByteArray(ptr + 20, int(jsonLen)));
        if (!jdoc.isObject()) return false;
        const QJsonObject doc = jdoc.object();

        const int binHeaderOff = int(20 + jsonLen);
        uint32_t binLen = 0, binType = 0;
        std::memcpy(&binLen, ptr + binHeaderOff, 4);
        std::memcpy(&binType, ptr + binHeaderOff + 4, 4);
        if (binType != 0x004E4942u) return false; // "BIN\0"
        const char *binBase = ptr + binHeaderOff + 8;
        const int binAvail = raw.size() - (binHeaderOff + 8);
        if (binAvail <= 0) return false;

        const QJsonArray accessors = doc.value(QLatin1String("accessors")).toArray();
        const QJsonArray bufferViews = doc.value(QLatin1String("bufferViews")).toArray();
        const QJsonArray meshes = doc.value(QLatin1String("meshes")).toArray();
        if (meshes.isEmpty()) return false;

        auto accessorPtr = [&](int accIdx, int &count, int &compType, int &stride) -> const char* {
            if (accIdx < 0 || accIdx >= accessors.size()) return nullptr;
            const QJsonObject acc = accessors[accIdx].toObject();
            const int bvIdx = acc.value(QLatin1String("bufferView")).toInt(-1);
            if (bvIdx < 0 || bvIdx >= bufferViews.size()) return nullptr;
            const QJsonObject bv = bufferViews[bvIdx].toObject();
            count = acc.value(QLatin1String("count")).toInt(0);
            compType = acc.value(QLatin1String("componentType")).toInt(0);
            const int offset = bv.value(QLatin1String("byteOffset")).toInt(0) + acc.value(QLatin1String("byteOffset")).toInt(0);
            stride = bv.value(QLatin1String("byteStride")).toInt(0);
            if (offset < 0 || offset >= binAvail) return nullptr;
            return binBase + offset;
        };

        // Carrega todas as primitives da primeira malha (deduplicando se compartilharem o mesmo POSITION)
        const QJsonArray prims = meshes[0].toObject().value(QLatin1String("primitives")).toArray();
        QMap<int, uint32_t> posAccToBaseVertex;

        bboxMin = QVector3D(1e9f, 1e9f, 1e9f);
        bboxMax = QVector3D(-1e9f, -1e9f, -1e9f);

        for (const QJsonValue &pv : prims) {
            const QJsonObject prim = pv.toObject();
            const QJsonObject attrs = prim.value(QLatin1String("attributes")).toObject();
            const int posAcc = attrs.value(QLatin1String("POSITION")).toInt(-1);
            const int normAcc = attrs.value(QLatin1String("NORMAL")).toInt(-1);
            const int jAcc = attrs.value(QLatin1String("JOINTS_0")).toInt(-1);
            const int wAcc = attrs.value(QLatin1String("WEIGHTS_0")).toInt(-1);
            const int idxAcc = prim.value(QLatin1String("indices")).toInt(-1);
            if (posAcc < 0) continue;

            uint32_t baseVert = 0;
            if (posAccToBaseVertex.contains(posAcc)) {
                baseVert = posAccToBaseVertex.value(posAcc);
            } else {
                int pCount = 0, pType = 0, pStride = 0;
                const char *pPtr = accessorPtr(posAcc, pCount, pType, pStride);
                if (!pPtr || pCount <= 0 || pType != 5126) continue;
                if (pStride <= 0) pStride = 12;

                int nCount = 0, nType = 0, nStride = 0;
                const char *nPtr = accessorPtr(normAcc, nCount, nType, nStride);
                if (nStride <= 0) nStride = 12;

                int jCount = 0, jType = 0, jStride = 0;
                const char *jPtr = accessorPtr(jAcc, jCount, jType, jStride);
                if (jStride <= 0) jStride = (jType == 5121) ? 4 : 8;

                int wCount = 0, wType = 0, wStride = 0;
                const char *wPtr = accessorPtr(wAcc, wCount, wType, wStride);
                if (wStride <= 0) wStride = 16;

                baseVert = uint32_t(bindPos.size());
                posAccToBaseVertex.insert(posAcc, baseVert);
                bindPos.reserve(bindPos.size() + pCount);
                bindNorm.reserve(bindNorm.size() + pCount);
                const bool primSkinned = (jPtr && wPtr && jCount == pCount && wCount == pCount);
                if (primSkinned) {
                    skinned = true;
                    jointIdx.reserve(jointIdx.size() + pCount * 4);
                    jointWeight.reserve(jointWeight.size() + pCount * 4);
                }

                for (int i = 0; i < pCount; ++i) {
                    float px[3];
                    std::memcpy(px, pPtr + i * pStride, 12);
                    const QVector3D v(px[0], px[1], px[2]);
                    bindPos.push_back(v);
                    bboxMin.setX(qMin(bboxMin.x(), v.x()));
                    bboxMin.setY(qMin(bboxMin.y(), v.y()));
                    bboxMin.setZ(qMin(bboxMin.z(), v.z()));
                    bboxMax.setX(qMax(bboxMax.x(), v.x()));
                    bboxMax.setY(qMax(bboxMax.y(), v.y()));
                    bboxMax.setZ(qMax(bboxMax.z(), v.z()));

                    if (nPtr && i < nCount && nType == 5126) {
                        float nx[3];
                        std::memcpy(nx, nPtr + i * nStride, 12);
                        bindNorm.push_back(QVector3D(nx[0], nx[1], nx[2]).normalized());
                    } else {
                        bindNorm.push_back(QVector3D(0.0f, 1.0f, 0.0f));
                    }

                    if (primSkinned) {
                        uint16_t ji[4] = {0, 0, 0, 0};
                        if (jType == 5121) {
                            const uint8_t *b = reinterpret_cast<const uint8_t*>(jPtr + i * jStride);
                            for (int k = 0; k < 4; ++k) ji[k] = b[k];
                        } else if (jType == 5123) {
                            std::memcpy(ji, jPtr + i * jStride, 8);
                        }
                        float jw[4] = {1.0f, 0.0f, 0.0f, 0.0f};
                        if (wType == 5126) std::memcpy(jw, wPtr + i * wStride, 16);
                        const float sum = jw[0] + jw[1] + jw[2] + jw[3];
                        const float invSum = (sum > 1e-5f) ? (1.0f / sum) : 1.0f;
                        for (int k = 0; k < 4; ++k) {
                            jointIdx.push_back(ji[k]);
                            jointWeight.push_back(jw[k] * invSum);
                        }
                    }
                }
            }

            if (idxAcc >= 0) {
                int iCount = 0, iType = 0, iStride = 0;
                const char *iPtr = accessorPtr(idxAcc, iCount, iType, iStride);
                if (!iPtr || iCount <= 0) continue;
                indices32.reserve(indices32.size() + iCount);
                if (iType == 5125) {
                    const uint32_t *u = reinterpret_cast<const uint32_t*>(iPtr);
                    for (int i = 0; i < iCount; ++i) indices32.push_back(baseVert + u[i]);
                } else if (iType == 5123) {
                    const uint16_t *u = reinterpret_cast<const uint16_t*>(iPtr);
                    for (int i = 0; i < iCount; ++i) indices32.push_back(baseVert + u[i]);
                } else if (iType == 5121) {
                    const uint8_t *u = reinterpret_cast<const uint8_t*>(iPtr);
                    for (int i = 0; i < iCount; ++i) indices32.push_back(baseVert + u[i]);
                }
            }
        }

        if (bindPos.isEmpty() || indices32.isEmpty()) return false;

        useU16Indices = (bindPos.size() <= 65535);
        if (useU16Indices) {
            indices16.resize(indices32.size());
            for (int i = 0; i < indices32.size(); ++i) indices16[i] = uint16_t(indices32[i]);
        }

        // Carrega nós e esqueleto (se houver)
        const QJsonArray jNodes = doc.value(QLatin1String("nodes")).toArray();
        nodes.resize(jNodes.size());
        for (int i = 0; i < jNodes.size(); ++i) {
            const QJsonObject nd = jNodes[i].toObject();
            nodes[i].name = nd.value(QLatin1String("name")).toString();
            nodes[i].localBind = nodeLocalMatrix(nd);
            const QJsonArray ch = nd.value(QLatin1String("children")).toArray();
            for (const QJsonValue &cv : ch) {
                const int cid = cv.toInt(-1);
                if (cid >= 0 && cid < nodes.size()) {
                    nodes[i].children.push_back(cid);
                    nodes[cid].parent = i;
                }
            }
        }
        for (int i = 0; i < nodes.size(); ++i) {
            if (nodes[i].parent < 0) roots.push_back(i);
        }

        std::function<void(int, const QMatrix4x4&)> computeBindWorld = [&](int idx, const QMatrix4x4 &pm) {
            nodes[idx].worldBind = pm * nodes[idx].localBind;
            nodes[idx].worldPosed = nodes[idx].worldBind;
            for (int c : nodes[idx].children) computeBindWorld(c, nodes[idx].worldBind);
        };
        for (int r : roots) computeBindWorld(r, QMatrix4x4());

        const QJsonArray skins = doc.value(QLatin1String("skins")).toArray();
        if (skinned && !skins.isEmpty()) {
            const QJsonObject sk = skins[0].toObject();
            const QJsonArray jArr = sk.value(QLatin1String("joints")).toArray();
            skinJointNodes.reserve(jArr.size());
            for (const QJsonValue &jv : jArr) skinJointNodes.push_back(jv.toInt(-1));

            const int ibmAcc = sk.value(QLatin1String("inverseBindMatrices")).toInt(-1);
            int mCount = 0, mType = 0, mStride = 0;
            const char *mPtr = accessorPtr(ibmAcc, mCount, mType, mStride);
            invBindMats.resize(skinJointNodes.size());
            if (mPtr && mCount == skinJointNodes.size() && mType == 5126) {
                if (mStride <= 0) mStride = 64;
                for (int i = 0; i < mCount; ++i) {
                    std::memcpy(invBindMats[i].data(), mPtr + i * mStride, 64);
                }
            } else {
                for (int i = 0; i < skinJointNodes.size(); ++i) {
                    const int nid = skinJointNodes[i];
                    if (nid >= 0 && nid < nodes.size()) invBindMats[i] = nodes[nid].worldBind.inverted();
                }
            }
            mapRigBones();
            setupBody();
            softenWeights();
            prepareTurnCenters();
            bindMinY = 1e9f;
            for (const QVector3D &v : bindPos) bindMinY = qMin(bindMinY, v.y());
        } else {
            skinned = false;
        }

        // Inicializa vértices GPU na bind pose
        gpuVerts.resize(bindPos.size());
        for (int i = 0; i < bindPos.size(); ++i) {
            VertexGpu &g = gpuVerts[i];
            g.px = bindPos[i].x(); g.py = bindPos[i].y(); g.pz = bindPos[i].z();
            g.nx = bindNorm[i].x(); g.ny = bindNorm[i].y(); g.nz = bindNorm[i].z();
            writeCuts(i, g);
        }
        valid = true;
        return true;
    }

    // Ossos de cada articulação: o primeiro é o ponto de giro; a direção do osso vai até 'tip'.
    // Cintura e peito repartem o giro entre as vértebras do trecho.
    void jointBones(int j, QVector<int> &bones, int &tip) const
    {
        bones.clear();
        tip = -1;
        if (isFingerJoint(j)) {
            const int (&fg)[5][3] = jointOnLeft(j) ? rig.fingersL : rig.fingersR;
            const int f = fingerOfJoint(j), k = phalanxOfJoint(j);
            if (fg[f][k] >= 0) bones = {fg[f][k]};
            if (k < 2) tip = fg[f][k + 1];
            return;
        }
        const bool L = (j < JClavR);
        const int b = (j >= JClavL && !L) ? j - JSideOffset : j;
        const int nSp = rig.spines.size();
        switch (b) {
        case JPelvis: bones = {rig.pelvis}; tip = nSp > 0 ? rig.spines[0] : -1; break;
        case JWaist:
            for (int k = 0; k < qMin(2, nSp); ++k) bones.push_back(rig.spines[k]);
            tip = nSp > 2 ? rig.spines[2] : rig.neck;
            break;
        case JChest:
            for (int k = 2; k < nSp; ++k) bones.push_back(rig.spines[k]);
            tip = rig.neck;
            break;
        case JNeck: bones = {rig.neck}; tip = rig.head; break;
        case JHead: bones = {rig.head}; tip = -1; break;
        case JClavL: bones = {L ? rig.clavL : rig.clavR}; tip = L ? rig.upperArmL : rig.upperArmR; break;
        case JShoulderL: bones = {L ? rig.upperArmL : rig.upperArmR}; tip = L ? rig.lowerArmL : rig.lowerArmR; break;
        case JElbowL: bones = {L ? rig.lowerArmL : rig.lowerArmR}; tip = L ? rig.handL : rig.handR; break;
        case JWristL: bones = {L ? rig.handL : rig.handR}; tip = L ? rig.fingersL[2][0] : rig.fingersR[2][0]; break;
        case JThighL: bones = {L ? rig.thighL : rig.thighR}; tip = L ? rig.calfL : rig.calfR; break;
        case JKneeL: bones = {L ? rig.calfL : rig.calfR}; tip = L ? rig.footL : rig.footR; break;
        case JAnkleL: bones = {L ? rig.footL : rig.footR}; tip = L ? rig.ballL : rig.ballR; break;
        case JToesL: bones = {L ? rig.ballL : rig.ballR}; tip = -1; break;
        default: break;
        }
        for (int k = bones.size() - 1; k >= 0; --k) {
            if (bones[k] < 0) bones.removeAt(k);
        }
    }

    // Direções da mão: para a ponta dos dedos, do mínimo para o indicador, e para dentro da palma
    bool palmFrame(bool left, bool posed, QVector3D &along, QVector3D &across, QVector3D &inward) const
    {
        const int hand = left ? rig.handL : rig.handR;
        const int (&fg)[5][3] = left ? rig.fingersL : rig.fingersR;
        if (hand < 0 || fg[2][0] < 0 || fg[1][0] < 0 || fg[4][0] < 0) return false;
        const auto at = [&](int n) { return posed ? nodeWorldPos(n) : nodeBindPos(n); };
        along = (at(fg[2][0]) - at(hand)).normalized();
        across = at(fg[1][0]) - at(fg[4][0]);
        inward = QVector3D::crossProduct(along, across) * (left ? 1.0f : -1.0f);
        if (inward.lengthSquared() < 1e-10f) return false;
        inward.normalize();
        across = QVector3D::crossProduct(inward, along) * (left ? 1.0f : -1.0f);
        return true;
    }

    bool fingerBindAxes(int j, QVector3D ax[3]) const
    {
        const bool L = jointOnLeft(j);
        const int (&fg)[5][3] = L ? rig.fingersL : rig.fingersR;
        const int f = fingerOfJoint(j), k = phalanxOfJoint(j);
        QVector3D along, across, inward;
        if (fg[f][k] < 0 || !palmFrame(L, false, along, across, inward)) return false;
        // a ponta não tem osso depois dela: segue a direção da falange do meio
        const int a = k < 2 ? k : 1;
        QVector3D t = along;
        if (fg[f][a] >= 0 && fg[f][a + 1] >= 0) t = (nodeBindPos(fg[f][a + 1]) - nodeBindPos(fg[f][a])).normalized();
        // O polegar dobra atravessando a palma; os outros, para dentro dela. Abrir afasta do dedo médio.
        const QVector3D flexTo = f == 0 ? (across * -0.85f + inward * 0.52f) : inward;
        const QVector3D sideTo = f == 0 ? inward : f <= 2 ? across : -across;
        QVector3D fx = QVector3D::crossProduct(t, flexTo);
        if (fx.lengthSquared() < 1e-6f) return false;
        fx.normalize();
        QVector3D sv = QVector3D::crossProduct(t, sideTo);
        sv -= fx * QVector3D::dotProduct(sv, fx);
        if (sv.lengthSquared() < 1e-6f) sv = QVector3D::crossProduct(fx, t);
        ax[0] = fx;
        ax[1] = sv.normalized();
        ax[2] = L ? t : -t;
        return true;
    }

    // Eixos anatômicos da articulação na bind-pose: {Dobrar, Abrir, Girar}
    bool jointBindAxes(int j, QVector3D ax[3]) const
    {
        if (isFingerJoint(j)) return fingerBindAxes(j, ax);
        QVector<int> bones;
        int tip = -1;
        jointBones(j, bones, tip);
        if (bones.isEmpty()) return false;
        const QVector3D p = nodeBindPos(bones.first());
        QVector3D t;
        const bool L = (j < JClavR);
        const int b = (j >= JClavL && !L) ? j - JSideOffset : j;
        const bool side = (j >= JClavL);
        const QVector3D out(side ? (L ? 1.0f : -1.0f) : 1.0f, 0.0f, 0.0f);
        if (tip >= 0) t = nodeBindPos(tip) - p;
        if (t.lengthSquared() < 1e-8f) {
            // Cabeça: para cima. Dedos do pé: para a frente.
            t = (b == JToesL) ? QVector3D(0, 0, 1) : QVector3D(0, 1, 0);
        }
        t.normalize();
        // Para onde o filho vai com Dobrar positivo e com Abrir positivo
        QVector3D flexTo(0, 0, 1);
        if (b == JKneeL) flexTo = QVector3D(0, 0, -1);
        if (b == JAnkleL || b == JToesL) flexTo = QVector3D(0, 1, 0);
        QVector3D sideTo = out;
        if (b == JClavL) sideTo = QVector3D(0, 1, 0);
        QVector3D f = QVector3D::crossProduct(t, flexTo);
        if (f.lengthSquared() < 1e-6f) f = QVector3D::crossProduct(t, QVector3D(0, 1, 0));
        f.normalize();
        QVector3D sv = QVector3D::crossProduct(t, sideTo);
        sv -= f * QVector3D::dotProduct(sv, f);
        if (sv.lengthSquared() < 1e-6f) sv = QVector3D::crossProduct(f, t);
        sv.normalize();
        // Girar: no lado direito o sentido é espelhado, para o mesmo valor dar o mesmo gesto
        ax[0] = f;
        ax[1] = sv;
        ax[2] = (side && !L) ? -t : t;
        if (!side) ax[2] = t;
        return true;
    }

    // Membros: braço, antebraço, coxa e canela, esquerdos e depois direitos. O osso gira inteiro, mas
    // a carne torce aos poucos de uma ponta à outra (ver deformSkin). Aqui fica quanto falta girar
    // em cada ponta, em graus, em volta da linha do membro.
    enum Limb { UpperArm = 0, ForeArm, Thigh, Calf, LimbSide, LimbCount = LimbSide * 2 };
    struct Twist { float top = 0.0f, bottom = 0.0f; };
    Twist limbTwist[LimbCount];
    int limbTop(int l) const
    {
        const int n[LimbCount] = {rig.upperArmL, rig.lowerArmL, rig.thighL, rig.calfL, rig.upperArmR, rig.lowerArmR, rig.thighR, rig.calfR};
        return n[l];
    }
    int limbBottom(int l) const
    {
        const int n[LimbCount] = {rig.lowerArmL, rig.handL, rig.calfL, rig.footL, rig.lowerArmR, rig.handR, rig.calfR, rig.footR};
        return n[l];
    }

    template <typename RotFn>
    void applyJoints(const PoseParams &pp, RotFn &rotateAroundPivot, int from, int to)
    {
        for (int j = from; j < to; ++j) {
            jointValid[j] = false;
            QVector<int> bones;
            int tip = -1;
            jointBones(j, bones, tip);
            QVector3D bax[3];
            if (bones.isEmpty() || !jointBindAxes(j, bax)) continue;
            const int n0 = bones.first();
            // Eixos acompanham o que já girou acima desta articulação (pais, IK, tronco)
            const QMatrix4x4 delta = nodes[n0].worldPosed * nodes[n0].worldBind.inverted();
            QVector3D ax[3];
            for (int a = 0; a < 3; ++a) ax[a] = delta.mapVector(bax[a]).normalized();
            const QVector3D r = isFingerJoint(j) ? clampJoint(pp, j, pp.joint[j], pp.limitFingers) : pp.joint[j];
            if (!r.isNull()) {
                // Girar o antebraço vira a mão e torce a carne aos poucos até o punho; o cotovelo fica
                const bool elbow = j == JElbowL || j == JElbowR;
                const float share = 1.0f / float(bones.size());
                const QQuaternion q = QQuaternion::fromAxisAndAngle(ax[0], r.x() * share)
                                    * QQuaternion::fromAxisAndAngle(ax[1], r.y() * share)
                                    * QQuaternion::fromAxisAndAngle(ax[2], elbow ? 0.0f : r.z() * share);
                for (int bn : bones) rotateAroundPivot(bn, q);
                // Eixo que cada controle gira de verdade agora: Dobrar no eixo original,
                // Abrir depois de Dobrar, Girar depois dos dois (é assim que os anéis devem aparecer)
                const QQuaternion q0 = QQuaternion::fromAxisAndAngle(ax[0], r.x());
                const QQuaternion q1 = QQuaternion::fromAxisAndAngle(ax[1], r.y());
                ax[1] = q0.rotatedVector(ax[1]);
                ax[2] = (q0 * q1).rotatedVector(ax[2]);
                if (r.z() != 0.0f && tip >= 0) {
                    if (elbow) rotateAroundPivot(tip, QQuaternion::fromAxisAndAngle(ax[2], r.z()));
                    for (int l = 0; l < LimbCount; ++l) {
                        if (limbTop(l) != n0) continue;
                        const float turn = QVector3D::dotProduct(ax[2], nodeWorldPos(limbBottom(l)) - nodeWorldPos(n0)) < 0.0f ? -r.z() : r.z();
                        if (elbow) limbTwist[l].bottom += turn; // a mão gira, o cotovelo fica
                        else limbTwist[l].top -= turn;          // o membro gira, a raiz dele fica
                    }
                }
            }
            jointNode[j] = n0;
            for (int a = 0; a < 3; ++a) jointAxis[j][a] = ax[a];
            jointValid[j] = true;
        }
    }

    void writeCuts(int i, VertexGpu &g) const
    {
        const bool hasCuts = (vCutD.size() == bindPos.size() * kCutChannels);
        for (int c = 0; c < kCutChannels; ++c) {
            g.cutD[c] = hasCuts ? vCutD[i * kCutChannels + c] : 1.0f;
            g.cutA[c] = hasCuts ? vCutA[i * kCutChannels + c] : 0.0f;
        }
    }

    QVector3D nodeWorldPos(int nid) const
    {
        if (nid < 0 || nid >= nodes.size()) return QVector3D();
        return nodes[nid].worldPosed.column(3).toVector3D();
    }

    QVector3D nodeBindPos(int nid) const
    {
        if (nid < 0 || nid >= nodes.size()) return QVector3D();
        return nodes[nid].worldBind.column(3).toVector3D();
    }

    // Aplica pose (tronco + IK de 2 ossos em espaço-mundo + dedos + proporções) e recalcula skinning CPU
    void applyPose(const PoseParams &pp)
    {
        if (!valid || !skinned || !rig.hasBodyRig()) return;

        // 1. Reseta todos os nós para a bind-pose
        for (NodeData &nd : nodes) {
            nd.worldPosed = nd.worldBind;
            nd.turned = QQuaternion();
        }
        for (Twist &t : limbTwist) t = Twist();

        // Helper: aplica rotação/translação em espaço-mundo num osso e propaga para todos os descendentes
        std::function<void(int, const QMatrix4x4&)> applyDeltaSubtree = [&](int nid, const QMatrix4x4 &delta) {
            if (nid < 0 || nid >= nodes.size()) return;
            nodes[nid].worldPosed = delta * nodes[nid].worldPosed;
            for (int c : nodes[nid].children) applyDeltaSubtree(c, delta);
        };

        std::function<void(int, const QQuaternion&)> turnSubtree = [&](int nid, const QQuaternion &q) {
            nodes[nid].turned = q * nodes[nid].turned;
            for (int c : nodes[nid].children) turnSubtree(c, q);
        };

        auto rotateAroundPivot = [&](int nid, const QQuaternion &q) {
            if (nid < 0 || nid >= nodes.size()) return;
            const QVector3D p = nodeWorldPos(nid);
            QMatrix4x4 d;
            d.translate(p);
            d.rotate(q);
            d.translate(-p);
            applyDeltaSubtree(nid, d);
            turnSubtree(nid, q);
        };

        auto scaleAroundPivot = [&](int nid, const QVector3D &sc) {
            if (nid < 0 || nid >= nodes.size()) return;
            const QVector3D p = nodeWorldPos(nid);
            QMatrix4x4 d;
            d.translate(p);
            d.scale(sc);
            d.translate(-p);
            applyDeltaSubtree(nid, d);
        };

        // Físico: recalcula a escala de carne só quando os controles mudam
        updateFlesh(pp);

        // 2. Proporções simples (antes de posar, direto sobre a bind-pose)
        if (std::abs(pp.hip - 1.0f) > 0.005f) {
            const float hx = (pp.hip - 1.0f) * 0.09f;
            QMatrix4x4 ml, mr;
            ml.translate(hx, 0.0f, 0.0f);
            mr.translate(-hx, 0.0f, 0.0f);
            if (rig.thighL >= 0) applyDeltaSubtree(rig.thighL, ml);
            if (rig.thighR >= 0) applyDeltaSubtree(rig.thighR, mr);
        }
        if (std::abs(pp.headScale - 1.0f) > 0.005f && rig.head >= 0) {
            scaleAroundPivot(rig.head, QVector3D(pp.headScale, pp.headScale, pp.headScale));
        }
        if (std::abs(pp.shoulderScale - 1.0f) > 0.005f) {
            const float dx = (pp.shoulderScale - 1.0f) * 0.14f;
            QMatrix4x4 ml, mr;
            ml.translate(dx, 0.0f, 0.0f);
            mr.translate(-dx, 0.0f, 0.0f);
            if (rig.upperArmL >= 0) applyDeltaSubtree(rig.upperArmL, ml);
            if (rig.upperArmR >= 0) applyDeltaSubtree(rig.upperArmR, mr);
        }
        if (std::abs(pp.legScale - 1.0f) > 0.005f) {
            if (rig.thighL >= 0) scaleAroundPivot(rig.thighL, QVector3D(1.0f, pp.legScale, 1.0f));
            if (rig.thighR >= 0) scaleAroundPivot(rig.thighR, QVector3D(1.0f, pp.legScale, 1.0f));
        }

        // Guarda alvos de bind-pose dos membros (já com proporções aplicadas)
        const QVector3D bindHandL = nodeWorldPos(rig.handL);
        const QVector3D bindHandR = nodeWorldPos(rig.handR);
        const QVector3D bindFootL = nodeWorldPos(rig.footL);
        const QVector3D bindFootR = nodeWorldPos(rig.footR);

        // 3. Deslocamento e rotação do quadril, coluna e cabeça
        if (!pp.pelvisShift.isNull()) {
            QMatrix4x4 t;
            t.translate(pp.pelvisShift);
            applyDeltaSubtree(rig.pelvis, t);
        }
        auto eulerWorld = [](const QVector3D &deg) {
            return QQuaternion::fromAxisAndAngle(0, 1, 0, deg.x())
                 * QQuaternion::fromAxisAndAngle(1, 0, 0, deg.y())
                 * QQuaternion::fromAxisAndAngle(0, 0, 1, deg.z());
        };
        if (!pp.pelvisRot.isNull()) {
            rotateAroundPivot(rig.pelvis, eulerWorld(pp.pelvisRot));
        }
        if (!pp.chestRot.isNull() && !rig.spines.isEmpty()) {
            const float invN = 1.0f / float(rig.spines.size());
            const QQuaternion stepQ = eulerWorld(pp.chestRot * invN);
            for (int sp : rig.spines) rotateAroundPivot(sp, stepQ);
        }
        if (!pp.headRot.isNull()) {
            if (rig.neck >= 0) rotateAroundPivot(rig.neck, eulerWorld(pp.headRot * 0.45f));
            if (rig.head >= 0) rotateAroundPivot(rig.head, eulerWorld(pp.headRot * 0.55f));
        }

        // 4. IK analítico de 2 ossos em espaço-mundo (braços e pernas)
        auto solve2BoneIK = [&](int nUpper, int nLower, int nEnd, const QVector3D &target, const QVector3D &poleDir) {
            if (nUpper < 0 || nLower < 0 || nEnd < 0) return;
            const QVector3D A = nodeWorldPos(nUpper);
            const QVector3D B = nodeWorldPos(nLower);
            const QVector3D C = nodeWorldPos(nEnd);
            const float L1 = (B - A).length();
            const float L2 = (C - B).length();
            if (L1 < 1e-4f || L2 < 1e-4f) return;

            QVector3D toT = target - A;
            float dist = toT.length();
            const float minD = std::abs(L1 - L2) + 0.015f;
            const float maxD = (L1 + L2) - 0.004f;
            if (dist < 1e-4f) {
                toT = QVector3D(0.0f, -1.0f, 0.0f);
                dist = minD;
            }
            const QVector3D dir = toT / dist;
            dist = qBound(minD, dist, maxD);

            // Eixo perpendicular ao plano do braço/perna apontando para o pole vector (cotovelo/joelho)
            QVector3D bendDir = poleDir - dir * QVector3D::dotProduct(poleDir, dir);
            if (bendDir.lengthSquared() < 1e-5f) {
                bendDir = QVector3D::crossProduct(dir, QVector3D(0, 1, 0));
                if (bendDir.lengthSquared() < 1e-5f) bendDir = QVector3D(0, 0, 1);
            }
            bendDir.normalize();

            const float cosA = qBound(-1.0f, (L1 * L1 + dist * dist - L2 * L2) / (2.0f * L1 * dist), 1.0f);
            const float sinA = std::sqrt(qMax(0.0f, 1.0f - cosA * cosA));
            const QVector3D newB = A + dir * (L1 * cosA) + bendDir * (L1 * sinA);
            const QVector3D newC = A + dir * dist;

            const QVector3D oldU = (B - A).normalized();
            const QVector3D newU = (newB - A).normalized();
            const QQuaternion qU = QQuaternion::rotationTo(oldU, newU);
            rotateAroundPivot(nUpper, qU);

            const QVector3D curB = nodeWorldPos(nLower);
            const QVector3D curC = nodeWorldPos(nEnd);
            const QVector3D oldL = (curC - curB).normalized();
            const QVector3D newL = (newC - curB).normalized();
            const QQuaternion qL = QQuaternion::rotationTo(oldL, newL);
            rotateAroundPivot(nLower, qL);
        };

        // Braços: cotovelo dobra naturalmente para trás e levemente para fora
        if (!pp.handOffsetL.isNull()) {
            solve2BoneIK(rig.upperArmL, rig.lowerArmL, rig.handL,
                         bindHandL + pp.handOffsetL, QVector3D(0.35f, -0.25f, -1.0f));
        }
        if (!pp.handOffsetR.isNull()) {
            solve2BoneIK(rig.upperArmR, rig.lowerArmR, rig.handR,
                         bindHandR + pp.handOffsetR, QVector3D(-0.35f, -0.25f, -1.0f));
        }
        // Pernas: joelho dobra naturalmente para a frente (+Z)
        if (!pp.footOffsetL.isNull() || !pp.pelvisShift.isNull() || !pp.pelvisRot.isNull()) {
            solve2BoneIK(rig.thighL, rig.calfL, rig.footL,
                         bindFootL + pp.footOffsetL, QVector3D(0.12f, 0.10f, 1.0f));
        }
        if (!pp.footOffsetR.isNull() || !pp.pelvisShift.isNull() || !pp.pelvisRot.isNull()) {
            solve2BoneIK(rig.thighR, rig.calfR, rig.footR,
                         bindFootR + pp.footOffsetR, QVector3D(-0.12f, 0.10f, 1.0f));
        }

        // 4b. Articulações à mão (FK), do centro para as pontas
        applyJoints(pp, rotateAroundPivot, 0, JBodyCount);

        // 5. Sistema anatômico das mãos: giro do punho, base ortonormal da palma, 4 dedos (leque + dobra) e polegar (oposição + dobra)
        auto applyHand = [&](int lowerArmNode, int handNode, const int fingers[5][3], const HandState &hs, float sideSign) {
            if (handNode < 0) return;

            // 5a. Pronação / supinação do punho ao redor do eixo real do antebraço
            if (lowerArmNode >= 0 && std::abs(hs.wristTwistDeg) > 0.2f) {
                QVector3D forearmAxis = nodeWorldPos(handNode) - nodeWorldPos(lowerArmNode);
                if (forearmAxis.lengthSquared() > 1e-6f) {
                    forearmAxis.normalize();
                    limbTwist[sideSign > 0.0f ? ForeArm : LimbSide + ForeArm].bottom += hs.wristTwistDeg * sideSign;
                    rotateAroundPivot(handNode, QQuaternion::fromAxisAndAngle(forearmAxis, hs.wristTwistDeg * sideSign));
                }
            }

            // 5b. Base ortonormal real da palma em espaço-mundo (calculada a partir dos ossos posados)
            const QVector3D pHand = nodeWorldPos(handNode);
            const QMatrix4x4 handDelta = nodes[handNode].worldPosed * nodes[handNode].worldBind.inverted();

            QVector3D palmDir;
            if (fingers[2][0] >= 0) {
                palmDir = nodeWorldPos(fingers[2][0]) - pHand;
            } else if (fingers[1][0] >= 0) {
                palmDir = nodeWorldPos(fingers[1][0]) - pHand;
            } else {
                palmDir = handDelta.mapVector(QVector3D(0.0f, -1.0f, 0.0f));
            }
            if (palmDir.lengthSquared() < 1e-6f) return;
            palmDir.normalize();

            QVector3D across; // aponta do mínimo (pinky) para o indicador (index)
            if (fingers[1][0] >= 0 && fingers[4][0] >= 0) {
                across = nodeWorldPos(fingers[1][0]) - nodeWorldPos(fingers[4][0]);
            } else {
                across = handDelta.mapVector(QVector3D(0.0f, 0.0f, 1.0f));
            }
            if (across.lengthSquared() < 1e-6f) return;
            across.normalize();

            // Normal apontando para DENTRO da palma (verificada para mão esq. e dir.)
            QVector3D palmIn = (sideSign > 0.0f)
                ? QVector3D::crossProduct(palmDir, across)
                : QVector3D::crossProduct(across, palmDir);
            if (palmIn.lengthSquared() < 1e-6f) return;
            palmIn.normalize();

            // Re-ortogonaliza 'across' para formar base perfeita {palmDir, across, palmIn}
            across = (sideSign > 0.0f)
                ? QVector3D::crossProduct(palmIn, palmDir)
                : QVector3D::crossProduct(palmDir, palmIn);
            across.normalize();

            // 5c. Os 4 dedos (index=1, middle=2, ring=3, pinky=4)
            const float spreadWeights[4] = { +1.00f, +0.20f, -0.45f, -1.15f };
            const bool isPeaceV = (hs.fingerCurl[0] < 0.25f && hs.fingerCurl[1] < 0.25f
                                   && hs.fingerCurl[2] > 0.65f && hs.fingerCurl[3] > 0.65f);
            for (int i = 0; i < 4; ++i) {
                const int f = i + 1;
                const int n0 = fingers[f][0];
                if (n0 < 0) continue;

                // Abertura em leque (abdução/adução) apenas na junta base (MCP)
                float spreadDeg = hs.spread * 16.0f * spreadWeights[i];
                if (isPeaceV) {
                    if (i == 0) spreadDeg += 13.0f;
                    else if (i == 1) spreadDeg -= 9.0f;
                }
                if (std::abs(spreadDeg) > 0.2f) {
                    rotateAroundPivot(n0, QQuaternion::fromAxisAndAngle(palmIn * sideSign, spreadDeg));
                }

                // Eixo de dobradiça (flexão) fixo por dedo após o spread — nunca degenera em k=1,2!
                QVector3D fDir0 = palmDir;
                if (fingers[f][1] >= 0) {
                    const QVector3D d = nodeWorldPos(fingers[f][1]) - nodeWorldPos(n0);
                    if (d.lengthSquared() > 1e-6f) fDir0 = d.normalized();
                }
                QVector3D flexAxis = QVector3D::crossProduct(fDir0, palmIn);
                if (flexAxis.lengthSquared() < 1e-6f) continue;
                flexAxis.normalize();

                const float curl = qBound(0.0f, hs.fingerCurl[i], 1.15f);
                if (curl < 0.005f) continue;
                // Ângulos anatômicos de flexão (MCP=86°, PIP=102°, DIP=74° em 100% -> punho cerrado limpo)
                const float phalanxDeg[3] = { curl * 86.0f, curl * 102.0f, curl * 74.0f };
                for (int k = 0; k < 3; ++k) {
                    const int fn = fingers[f][k];
                    if (fn < 0) continue;
                    rotateAroundPivot(fn, QQuaternion::fromAxisAndAngle(flexAxis, phalanxDeg[k]));
                }
            }

            // 5d. Polegar anatômico (f = 0): oposição na base (CMC) + flexão limpa (MCP/IP) sobre a frente do punho
            const int t0 = fingers[0][0];
            const int t1 = fingers[0][1];
            const int t2 = fingers[0][2];
            if (t0 >= 0) {
                const float opp = qBound(0.0f, hs.thumbOppose, 1.15f);
                const float tCurl = qBound(0.0f, hs.thumbCurl, 1.15f);

                // Base (CMC): gira o polegar da lateral (+across) para frente da palma (oposição)
                // e inclina levemente para o lado palmar para apoiar sobre os dedos dobrados
                if (opp > 0.005f) {
                    const QQuaternion qOpp = QQuaternion::fromAxisAndAngle(palmDir * sideSign, opp * 62.0f);
                    const QQuaternion qPalmar = QQuaternion::fromAxisAndAngle(across * (-sideSign), opp * 22.0f);
                    rotateAroundPivot(t0, qOpp * qPalmar);
                }

                // Falanges (MCP e IP): dobram na direção da frente dos dedos dobrados (-across + palmIn)
                if (tCurl > 0.005f && t1 >= 0) {
                    QVector3D thumbDir = (t2 >= 0)
                        ? (nodeWorldPos(t2) - nodeWorldPos(t1))
                        : (nodeWorldPos(t1) - nodeWorldPos(t0));
                    if (thumbDir.lengthSquared() > 1e-6f) {
                        thumbDir.normalize();
                        const QVector3D thumbTarget = (-across * 0.85f + palmIn * 0.52f).normalized();
                        QVector3D thumbFlexAxis = QVector3D::crossProduct(thumbDir, thumbTarget);
                        if (thumbFlexAxis.lengthSquared() > 1e-6f) {
                            thumbFlexAxis.normalize();
                            rotateAroundPivot(t1, QQuaternion::fromAxisAndAngle(thumbFlexAxis, tCurl * 48.0f));
                            if (t2 >= 0) {
                                rotateAroundPivot(t2, QQuaternion::fromAxisAndAngle(thumbFlexAxis, tCurl * 62.0f));
                            }
                        }
                    }
                }
            }
        };
        applyHand(rig.lowerArmL, rig.handL, rig.fingersL, pp.handL, +1.0f);
        applyHand(rig.lowerArmR, rig.handR, rig.fingersR, pp.handR, -1.0f);
        // 5e. Ajuste de cada dedo, por cima da pose da mão
        applyJoints(pp, rotateAroundPivot, JFingerL, JCount);

        // 6. Auto-aterramento: pousa o pé mais baixo em Y = 0
        const float minFootY = qMin(nodeWorldPos(rig.footL).y(), nodeWorldPos(rig.footR).y()) - 0.085f;
        if (std::abs(minFootY) > 0.002f) {
            QMatrix4x4 lift;
            lift.translate(0.0f, -minFootY, 0.0f);
            for (NodeData &nd : nodes) nd.worldPosed = lift * nd.worldPosed;
        }
        // Pontos das articulações já na posição final (o aterramento só translada)
        for (int j = 0; j < JCount; ++j) {
            if (jointValid[j]) jointPivot[j] = nodeWorldPos(jointNode[j]);
        }

        // 7. Pele
        const float soft = qBound(0.0f, (1.0f - pp.muscle) / 0.30f, 1.0f) * 0.85f;
        deformSkin(soft);
        const int nVerts = gpuVerts.size();

        if (groundByMesh && nVerts > 0) {
            float lowest = 1e9f;
            for (int i = 0; i < nVerts; ++i) lowest = qMin(lowest, gpuVerts[i].py);
            const float dy = bindMinY - lowest;
            if (std::abs(dy) > 1e-4f) {
                for (int i = 0; i < nVerts; ++i) gpuVerts[i].py += dy;
                QMatrix4x4 lift;
                lift.translate(0.0f, dy, 0.0f);
                for (NodeData &nd : nodes) nd.worldPosed = lift * nd.worldPosed;
                for (int j = 0; j < JCount; ++j) {
                    if (jointValid[j]) jointPivot[j].setY(jointPivot[j].y() + dy);
                }
            }
        }
    }

private:
    // Reparte um trabalho por vértice entre os núcleos (a tela espera por ele a cada quadro)
    template <typename Fn>
    static void forRange(int n, const Fn &fn)
    {
        const int parts = n < 12000 ? 1 : qBound(1, QThread::idealThreadCount() - 1, 4);
        std::vector<std::thread> crew;
        for (int t = 1; t < parts; ++t) {
            crew.emplace_back([&fn, n, t, parts]() { fn(int(qint64(n) * t / parts), int(qint64(n) * (t + 1) / parts)); });
        }
        fn(0, n / parts);
        for (std::thread &t : crew) t.join();
    }

    // Peso que muda de repente entre dois vértices vizinhos vira um degrau quando a junta dobra.
    // Espalha a passagem por uns 2,5 cm, só no corpo: dedos, pés e cabeça ficam como vieram.
    void softenWeights()
    {
        const int nV = bindPos.size(), nJ = skinJointNodes.size();
        const int nI = useU16Indices ? indices16.size() : indices32.size();
        if (jointGroup.size() != nJ || nI < 3) return;
        const auto index = [this](int i) { return useU16Indices ? int(indices16[i]) : int(indices32[i]); };
        // vértices repetidos nas emendas da textura são o mesmo ponto
        QHash<QByteArray, int> at;
        at.reserve(nV);
        QVector<int> same(nV);
        for (int i = 0; i < nV; ++i) {
            const float v[3] = {bindPos[i].x(), bindPos[i].y(), bindPos[i].z()};
            const QByteArray key(reinterpret_cast<const char*>(v), sizeof(v));
            const auto it = at.constFind(key);
            same[i] = it == at.constEnd() ? i : it.value();
            if (same[i] == i) at.insert(key, i);
        }
        QVector<int> first(nV + 2, 0);
        double length = 0.0;
        for (int i = 0; i < nI; ++i) first[same[index(i)] + 2] += 2;
        for (int i = 0; i < nV; ++i) first[i + 2] += first[i + 1];
        QVector<int> beside(nI * 2);
        for (int i = 0; i + 2 < nI; i += 3) {
            for (int k = 0; k < 3; ++k) {
                const int a = same[index(i + k)], b = same[index(i + (k + 1) % 3)], c = same[index(i + (k + 2) % 3)];
                beside[first[a + 1]++] = b;
                beside[first[a + 1]++] = c;
                length += (bindPos[a] - bindPos[b]).length();
            }
        }
        QVector<char> body(nV, 0);
        for (int i = 0; i < nV; ++i) {
            if (same[i] != i) continue;
            float keep = 0.0f;
            for (int k = 0; k < 4; ++k) {
                const int j = jointIdx[i * 4 + k];
                const int g = j < nJ ? jointGroup[j] : BgNone;
                if (g == BgNone || g == BgCabeca || g == BgMaoL || g == BgMaoR || g == BgPeL || g == BgPeR) keep += jointWeight[i * 4 + k];
            }
            body[i] = keep < 0.02f;
        }
        const float edge = float(length / nI);
        const int passes = qBound(1, qRound(std::pow(0.025f / qMax(edge, 1e-4f), 2.0f)), 24);
        QVector<uint16_t> nextIdx = jointIdx;
        QVector<float> nextWeight = jointWeight;
        for (int pass = 0; pass < passes; ++pass) {
            const uint16_t *inJ = jointIdx.constData();
            const float *inW = jointWeight.constData();
            uint16_t *outJ = nextIdx.data();
            float *outW = nextWeight.data();
            forRange(nV, [&](int from, int to) {
                for (int i = from; i < to; ++i) {
                    if (!body[i] || first[i + 1] == first[i]) continue;
                    int id[24];
                    float sum[24];
                    int n = 0;
                    const auto add = [&](int v, float share) {
                        for (int k = 0; k < 4; ++k) {
                            const float w = inW[v * 4 + k] * share;
                            if (w <= 0.0f) continue;
                            int s = 0;
                            while (s < n && id[s] != inJ[v * 4 + k]) ++s;
                            if (s == n) {
                                if (n == 24) continue;
                                id[n] = inJ[v * 4 + k];
                                sum[n++] = 0.0f;
                            }
                            sum[s] += w;
                        }
                    };
                    add(i, 0.5f);
                    const float share = 0.5f / float(first[i + 1] - first[i]);
                    for (int e = first[i]; e < first[i + 1]; ++e) add(beside[e], share);
                    float total = 0.0f;
                    for (int k = 0; k < 4; ++k) { // ficam os quatro mais fortes
                        int best = -1;
                        for (int s = 0; s < n; ++s) if (sum[s] > 0.0f && (best < 0 || sum[s] > sum[best])) best = s;
                        outJ[i * 4 + k] = best < 0 ? 0 : uint16_t(id[best]);
                        outW[i * 4 + k] = best < 0 ? 0.0f : sum[best];
                        total += outW[i * 4 + k];
                        if (best >= 0) sum[best] = 0.0f;
                    }
                    for (int k = 0; k < 4; ++k) outW[i * 4 + k] /= total;
                }
            });
            jointIdx.swap(nextIdx);
            jointWeight.swap(nextWeight);
        }
        for (int i = 0; i < nV; ++i) {
            if (same[i] == i) continue;
            for (int k = 0; k < 4; ++k) {
                jointIdx[i * 4 + k] = jointIdx[same[i] * 4 + k];
                jointWeight[i * 4 + k] = jointWeight[same[i] * 4 + k];
            }
        }
    }

    // Misturar as matrizes de dois ossos faz a carne murchar: a média de dois giros é menor que um
    // giro. Aqui mistura-se só o giro (quatérnio), e cada vértice gira em volta do centro da carne
    // que se mexe como ele, que fica no miolo do membro. É a ideia de "centros de rotação
    // otimizados" (Le e Hodgins, 2016). O centro sai dos próprios pesos: para cada par de ossos,
    // a média dos vértices com a mesma repartição entre os dois.
    void prepareTurnCenters()
    {
        const int nV = bindPos.size(), nJ = skinJointNodes.size();
        QVector<float> area(nV, 0.0f);
        const int nI = useU16Indices ? indices16.size() : indices32.size();
        for (int i = 0; i + 2 < nI; i += 3) {
            int t[3];
            for (int k = 0; k < 3; ++k) t[k] = useU16Indices ? int(indices16[i + k]) : int(indices32[i + k]);
            if (t[0] >= nV || t[1] >= nV || t[2] >= nV) continue;
            const float a = QVector3D::crossProduct(bindPos[t[1]] - bindPos[t[0]], bindPos[t[2]] - bindPos[t[0]]).length();
            for (int k = 0; k < 3; ++k) area[t[k]] += a;
        }
        const int kSteps = 25;
        QHash<int, int> pairAt;            // par de ossos -> primeira faixa dele
        QVector<QVector4D> sum;            // posição * peso, peso
        const auto eachPair = [&](int i, const std::function<void(int, float, float)> &fn) {
            for (int a = 0; a < 4; ++a) {
                for (int b = a + 1; b < 4; ++b) {
                    const float wa = jointWeight[i * 4 + a], wb = jointWeight[i * 4 + b];
                    const int ja = jointIdx[i * 4 + a], jb = jointIdx[i * 4 + b];
                    if (wa * wb < 1e-4f || ja == jb || ja >= nJ || jb >= nJ) continue;
                    const bool swap = ja > jb;
                    fn(swap ? jb * nJ + ja : ja * nJ + jb, (swap ? wb : wa) / (wa + wb), wa * wb);
                }
            }
        };
        for (int i = 0; i < nV; ++i) {
            eachPair(i, [&](int key, float share, float w) {
                auto it = pairAt.find(key);
                if (it == pairAt.end()) {
                    it = pairAt.insert(key, sum.size());
                    sum.resize(sum.size() + kSteps);
                }
                const float x = share * (kSteps - 1);
                const int lo = qMin(int(x), kSteps - 2);
                const QVector4D v(bindPos[i], 1.0f);
                sum[it.value() + lo] += v * (area[i] * w * (1.0f - (x - lo)));
                sum[it.value() + lo + 1] += v * (area[i] * w * (x - lo));
            });
        }
        QVector<QVector3D> center(sum.size());
        for (int base = 0; base < sum.size(); base += kSteps) {
            for (int k = 0; k < kSteps; ++k) {
                QVector4D v;
                for (int m = 0; m < kSteps; ++m) v += sum[base + m] * std::exp(-0.5f * (m - k) * (m - k) / (1.6f * 1.6f));
                if (v.w() < 1e-12f) { // faixa vazia: fica com a média do par
                    for (int m = 0; m < kSteps; ++m) v += sum[base + m];
                }
                center[base + k] = v.w() > 0.0f ? v.toVector3D() / v.w() : QVector3D();
            }
        }
        turnCenter = bindPos;
        for (int i = 0; i < nV; ++i) {
            QVector3D c;
            float total = 0.0f;
            eachPair(i, [&](int key, float share, float w) {
                const int at = pairAt.value(key);
                const float x = share * (kSteps - 1);
                const int lo = qMin(int(x), kSteps - 2);
                c += (center[at + lo] * (1.0f - (x - lo)) + center[at + lo + 1] * (x - lo)) * w;
                total += w;
            });
            if (total > 0.0f) turnCenter[i] = c / total;
        }
    }

    // Posa a malha: cada osso é um giro e um deslocamento, mais a escala das proporções (cabeça e
    // pernas), que é aplicada antes, com o corpo ainda parado.
    void deformSkin(float soft)
    {
        struct Bone {
            int limb = -1;     // membro com carne torcida a que ele pertence
            float q[4];        // giro: w, x, y, z
            float r[9], t[3];  // o mesmo giro em matriz (por linhas) e o deslocamento
            float s[12];       // proporções, por linhas
        };
        const int nJ = skinJointNodes.size();
        std::vector<Bone> bones(static_cast<size_t>(nJ));
        bool scaled = false;
        for (int j = 0; j < nJ; ++j) {
            Bone &b = bones[size_t(j)];
            const int nid = skinJointNodes[j];
            QQuaternion q;
            QVector3D p, P;
            QMatrix4x4 pose;
            if (nid >= 0 && nid < nodes.size()) {
                q = nodes[nid].turned.normalized();
                p = nodeBindPos(nid);
                P = nodeWorldPos(nid);
                pose = nodes[nid].worldPosed * invBindMats[j];
            }
            b.q[0] = q.scalar(); b.q[1] = q.x(); b.q[2] = q.y(); b.q[3] = q.z();
            const QMatrix3x3 m = q.toRotationMatrix();
            for (int k = 0; k < 9; ++k) b.r[k] = m(k / 3, k % 3);
            const QVector3D t = P - q.rotatedVector(p);
            b.t[0] = t.x(); b.t[1] = t.y(); b.t[2] = t.z();
            QMatrix4x4 still;  // o que sobra da pose sem o giro
            still.translate(p);
            still.rotate(q.conjugated());
            still.translate(-P);
            still = still * pose;
            for (int k = 0; k < 12; ++k) {
                b.s[k] = still(k / 4, k % 4);
                if (std::abs(b.s[k] - (k % 5 == 0 ? 1.0f : 0.0f)) > 5e-4f) scaled = true;
            }
        }

        struct LimbNow { QVector3D from, along, at, axis; float top, bottom; };
        LimbNow limbs[LimbCount];
        for (int l = 0; l < LimbCount; ++l) {
            const Twist &t = limbTwist[l];
            const int a = limbTop(l), b = limbBottom(l);
            if (a < 0 || b < 0 || (std::abs(t.top) < 0.05f && std::abs(t.bottom) < 0.05f)) continue;
            LimbNow &m = limbs[l];
            m.from = nodeBindPos(a);
            m.along = nodeBindPos(b) - m.from;
            if (m.along.lengthSquared() < 1e-8f) continue;
            m.along /= m.along.lengthSquared();
            m.at = nodeWorldPos(a);
            m.axis = (nodeWorldPos(b) - m.at).normalized();
            m.top = t.top * float(M_PI) / 360.0f;       // meio ângulo, em radianos
            m.bottom = t.bottom * float(M_PI) / 360.0f;
            for (int j = 0; j < nJ; ++j) {
                for (int n = skinJointNodes[j]; n >= 0 && n != b; n = nodes[n].parent) {
                    if (n == a) { bones[size_t(j)].limb = l; break; }
                }
            }
        }

        const int nV = bindPos.size();
        const QVector<QVector3D> &body = shapedBind.size() == nV ? shapedBind : bindPos;
        const QVector<QVector3D> &norm = shapedNorm.size() == nV ? shapedNorm : bindNorm;
        const bool useSoft = soft > 0.001f && smoothNorm.size() == nV && torsoWeight.size() == nV;
        const float *weights = jointWeight.constData();
        const uint16_t *joints = jointIdx.constData();
        VertexGpu *out = gpuVerts.data();
        const Bone *bone = bones.data();
        forRange(nV, [&](int from, int to) {
            for (int i = from; i < to; ++i) {
                QVector3D n = norm[i];
                // Corpo magro: amacia o abdômen esculpido misturando com as normais suavizadas
                if (useSoft && torsoWeight[i] > 0.01f) n += (smoothNorm[i] - bindNorm[i]) * (soft * torsoWeight[i]);
                const float x[3] = {body[i].x(), body[i].y(), body[i].z()};
                const float c[3] = {turnCenter[i].x(), turnCenter[i].y(), turnCenter[i].z()};
                float still[3] = {x[0], x[1], x[2]}, mid[3] = {c[0], c[1], c[2]};
                const float *w = weights + i * 4;
                const uint16_t *id = joints + i * 4;
                if (scaled) {
                    for (int a = 0; a < 3; ++a) still[a] = mid[a] = 0.0f;
                    for (int k = 0; k < 4; ++k) {
                        if (w[k] <= 1e-4f || id[k] >= nJ) continue;
                        const float *s = bone[id[k]].s;
                        for (int a = 0; a < 3; ++a) {
                            still[a] += w[k] * (s[a * 4] * x[0] + s[a * 4 + 1] * x[1] + s[a * 4 + 2] * x[2] + s[a * 4 + 3]);
                            mid[a] += w[k] * (s[a * 4] * c[0] + s[a * 4 + 1] * c[1] + s[a * 4 + 2] * c[2] + s[a * 4 + 3]);
                        }
                    }
                }
                float q[4] = {0.0f, 0.0f, 0.0f, 0.0f}, at[3] = {0.0f, 0.0f, 0.0f};
                for (int k = 0; k < 4; ++k) {
                    if (w[k] <= 1e-4f || id[k] >= nJ) continue;
                    const Bone &b = bone[id[k]];
                    float bq[4] = {b.q[0], b.q[1], b.q[2], b.q[3]}, bt[3];
                    for (int a = 0; a < 3; ++a) {
                        bt[a] = b.r[a * 3] * mid[0] + b.r[a * 3 + 1] * mid[1] + b.r[a * 3 + 2] * mid[2] + b.t[a];
                    }
                    if (b.limb >= 0) { // torce conforme a altura do vértice no membro
                        const LimbNow &m = limbs[b.limb];
                        const float h = qBound(0.0f, QVector3D::dotProduct(bindPos[i] - m.from, m.along), 1.0f);
                        const float half = m.top + (m.bottom - m.top) * h;
                        const QQuaternion tw(std::cos(half), m.axis * std::sin(half));
                        const QQuaternion all = tw * QQuaternion(bq[0], bq[1], bq[2], bq[3]);
                        const QVector3D p = m.at + tw.rotatedVector(QVector3D(bt[0], bt[1], bt[2]) - m.at);
                        bq[0] = all.scalar(); bq[1] = all.x(); bq[2] = all.y(); bq[3] = all.z();
                        bt[0] = p.x(); bt[1] = p.y(); bt[2] = p.z();
                    }
                    for (int a = 0; a < 4; ++a) q[a] += w[k] * bq[a];
                    for (int a = 0; a < 3; ++a) at[a] += w[k] * bt[a];
                }
                const float len = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
                const float inv = len > 1e-6f ? 1.0f / len : 0.0f;
                const float s = q[0] * inv, u[3] = {q[1] * inv, q[2] * inv, q[3] * inv};
                const auto turn = [&](const float v[3], float o[3]) {
                    const float h[3] = {2.0f * (u[1] * v[2] - u[2] * v[1]), 2.0f * (u[2] * v[0] - u[0] * v[2]), 2.0f * (u[0] * v[1] - u[1] * v[0])};
                    o[0] = v[0] + s * h[0] + u[1] * h[2] - u[2] * h[1];
                    o[1] = v[1] + s * h[1] + u[2] * h[0] - u[0] * h[2];
                    o[2] = v[2] + s * h[2] + u[0] * h[1] - u[1] * h[0];
                };
                const float arm[3] = {still[0] - mid[0], still[1] - mid[1], still[2] - mid[2]};
                const float nn[3] = {n.x(), n.y(), n.z()};
                float v[3], vn[3];
                turn(arm, v);
                turn(nn, vn);
                const float nl = std::sqrt(vn[0] * vn[0] + vn[1] * vn[1] + vn[2] * vn[2]);
                const float ni = nl > 1e-5f ? 1.0f / nl : 1.0f;
                VertexGpu &g = out[i];
                g.px = at[0] + v[0]; g.py = at[1] + v[1]; g.pz = at[2] + v[2];
                g.nx = vn[0] * ni; g.ny = vn[1] * ni; g.nz = vn[2] * ni;
            }
        });
    }

    void mapRigBones()
    {
        rig = RigBoneMap();
        auto findBone = [&](const QString &exactLower) -> int {
            for (int i = 0; i < nodes.size(); ++i) {
                if (nodes[i].name.toLower() == exactLower) return i;
            }
            return -1;
        };
        rig.pelvis = findBone(QStringLiteral("pelvis"));
        for (int s = 1; s <= 5; ++s) {
            const int id = findBone(QStringLiteral("spine_0%1").arg(s));
            if (id >= 0) rig.spines.push_back(id);
        }
        rig.neck = findBone(QStringLiteral("neck_01"));
        rig.head = findBone(QStringLiteral("head"));
        rig.clavL = findBone(QStringLiteral("clavicle_l"));
        rig.upperArmL = findBone(QStringLiteral("upperarm_l"));
        rig.lowerArmL = findBone(QStringLiteral("lowerarm_l"));
        rig.handL = findBone(QStringLiteral("hand_l"));
        rig.clavR = findBone(QStringLiteral("clavicle_r"));
        rig.upperArmR = findBone(QStringLiteral("upperarm_r"));
        rig.lowerArmR = findBone(QStringLiteral("lowerarm_r"));
        rig.handR = findBone(QStringLiteral("hand_r"));
        rig.thighL = findBone(QStringLiteral("thigh_l"));
        rig.calfL = findBone(QStringLiteral("calf_l"));
        rig.footL = findBone(QStringLiteral("foot_l"));
        rig.thighR = findBone(QStringLiteral("thigh_r"));
        rig.calfR = findBone(QStringLiteral("calf_r"));
        rig.footR = findBone(QStringLiteral("foot_r"));
        rig.ballL = findBone(QStringLiteral("ball_l"));
        rig.ballR = findBone(QStringLiteral("ball_r"));

        const char *fNames[5] = {"thumb", "index", "middle", "ring", "pinky"};
        for (int f = 0; f < 5; ++f) {
            for (int k = 0; k < 3; ++k) {
                rig.fingersL[f][k] = findBone(QStringLiteral("%1_0%2_l").arg(QLatin1String(fNames[f])).arg(k + 1));
                rig.fingersR[f][k] = findBone(QStringLiteral("%1_0%2_r").arg(QLatin1String(fNames[f])).arg(k + 1));
            }
        }
    }

    // ---------------------------------------------------------------------------------
    // Físico e boneco articulado
    // ---------------------------------------------------------------------------------

    bool hasLimbBones() const
    {
        return rig.hasBodyRig() && rig.thighL >= 0 && rig.calfL >= 0 && rig.footL >= 0
            && rig.thighR >= 0 && rig.calfR >= 0 && rig.footR >= 0
            && rig.neck >= 0 && rig.head >= 0 && rig.spines.size() >= 4;
    }

    static int mainBoneGroup(const QString &lowerName)
    {
        static const struct { const char *name; int group; } kMain[] = {
            {"pelvis", BgPelve}, {"spine_01", BgAbdomen}, {"spine_02", BgAbdomen},
            {"spine_03", BgPeito}, {"spine_04", BgPeito}, {"spine_05", BgPeito},
            {"clavicle_l", BgPeito}, {"clavicle_r", BgPeito},
            {"neck_01", BgPescoco}, {"neck_02", BgPescoco}, {"head", BgCabeca},
            {"upperarm_l", BgBracoL}, {"lowerarm_l", BgAntebracoL}, {"hand_l", BgMaoL},
            {"upperarm_r", BgBracoR}, {"lowerarm_r", BgAntebracoR}, {"hand_r", BgMaoR},
            {"thigh_l", BgCoxaL}, {"calf_l", BgCanelaL}, {"foot_l", BgPeL},
            {"thigh_r", BgCoxaR}, {"calf_r", BgCanelaR}, {"foot_r", BgPeR},
        };
        for (const auto &k : kMain) {
            if (lowerName == QLatin1String(k.name)) return k.group;
        }
        return BgNone;
    }

    // Escala ao redor da reta (p, eixo): t na direção perpendicular ao eixo.
    static void axisScale(const QVector3D &p, QVector3D axis, float t, QMatrix4x4 &out, QMatrix4x4 &outNorm)
    {
        axis.normalize();
        const float a[3] = {axis.x(), axis.y(), axis.z()};
        QMatrix4x4 S, Sn;
        const float it = 1.0f / t;
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) {
                const float aa = a[r] * a[c];
                S(r, c) = (r == c ? t : 0.0f) + (1.0f - t) * aa;
                Sn(r, c) = (r == c ? it : 0.0f) + (1.0f - it) * aa;
            }
        }
        QMatrix4x4 T, Ti;
        T.translate(p);
        Ti.translate(-p);
        out = T * S * Ti;
        outNorm = Sn;
    }

    // Escala do tronco: largura (x) e profundidade (z) separadas, ao redor do centro c.
    static void torsoScale(const QVector3D &c, float sx, float sz, QMatrix4x4 &out, QMatrix4x4 &outNorm)
    {
        QMatrix4x4 S;
        S.scale(sx, 1.0f, sz);
        QMatrix4x4 T, Ti;
        T.translate(c);
        Ti.translate(-c);
        out = T * S * Ti;
        outNorm = QMatrix4x4();
        outNorm.scale(1.0f / sx, 1.0f, 1.0f / sz);
    }

    void setupBody()
    {
        jointGroup.clear();
        torsoWeight.clear();
        smoothNorm.clear();
        vCutD.clear();
        vCutA.clear();
        fleshMats.clear();
        fleshNormMats.clear();
        shapedBind.clear();
        shapedNorm.clear();
        physKey[0] = physKey[1] = physKey[2] = physKey[3] = -1.0f;
        if (!skinned || !hasLimbBones()) return;

        // 1. Cada junta herda o grupo do osso principal mais próximo acima dela
        const int nJ = skinJointNodes.size();
        jointGroup.fill(BgNone, nJ);
        for (int j = 0; j < nJ; ++j) {
            int n = skinJointNodes[j];
            // Auxiliares do quadril (modelo feminino) ficam presos na coxa, mas a carne que
            // movem é a do quadril e da nádega: contam como pelve
            if (n >= 0 && n < nodes.size()) {
                const QString nm = nodes[n].name.toLower();
                if (nm.contains(QLatin1String("hip_fix")) || nm.contains(QLatin1String("buttscale"))) {
                    jointGroup[j] = BgPelve;
                    continue;
                }
            }
            while (n >= 0 && n < nodes.size()) {
                const int g = mainBoneGroup(nodes[n].name.toLower());
                if (g != BgNone) { jointGroup[j] = g; break; }
                n = nodes[n].parent;
            }
        }

        // 2. Grupo dominante e peso do tronco por vértice
        const int nV = bindPos.size();
        QVector<int> dom(nV, BgNone);
        torsoWeight.fill(0.0f, nV);
        for (int i = 0; i < nV; ++i) {
            float gw[BgCount] = {};
            for (int k = 0; k < 4; ++k) {
                const int j = jointIdx[i * 4 + k];
                if (j < 0 || j >= nJ) continue;
                const int g = jointGroup[j];
                if (g >= 0) gw[g] += jointWeight[i * 4 + k];
            }
            int best = BgNone;
            float bw = 0.0f;
            for (int g = 0; g < BgCount; ++g) {
                if (gw[g] > bw) { bw = gw[g]; best = g; }
            }
            dom[i] = best;
            torsoWeight[i] = qBound(0.0f, gw[BgPeito] + gw[BgAbdomen], 1.0f);
        }

        // 3. Normais suavizadas (4 passadas de média pelos triângulos)
        smoothNorm = bindNorm;
        const int nIdx = indices32.size();
        QVector<QVector3D> acc(nV);
        for (int it = 0; it < 4; ++it) {
            acc.fill(QVector3D());
            for (int t = 0; t + 2 < nIdx; t += 3) {
                const uint32_t a = indices32[t], b = indices32[t + 1], c = indices32[t + 2];
                if (int(a) >= nV || int(b) >= nV || int(c) >= nV) continue;
                const QVector3D sum = smoothNorm[a] + smoothNorm[b] + smoothNorm[c];
                acc[a] += sum;
                acc[b] += sum;
                acc[c] += sum;
            }
            for (int i = 0; i < nV; ++i) {
                if (acc[i].lengthSquared() > 1e-10f) smoothNorm[i] = acc[i].normalized();
            }
        }

        // 4. Planos de corte do boneco articulado (presos aos ossos, no espaço da bind)
        struct Cut { QVector3D P, N; uint32_t mask; float rad; float side; int ch; };
        QVector<Cut> cuts;
        auto bit = [](int g) { return uint32_t(1u) << g; };
        auto add = [&](const QVector3D &P, QVector3D N, uint32_t mask, float rad, float side) {
            N.normalize();
            cuts.push_back({P, N, mask, rad, side, 0});
        };
        for (int sd = 0; sd < 2; ++sd) {
            const bool L = (sd == 0);
            const int off = L ? 0 : BgSideOffset;
            const float side = L ? 1.0f : -1.0f;
            const QVector3D ua = nodeBindPos(L ? rig.upperArmL : rig.upperArmR);
            const QVector3D la = nodeBindPos(L ? rig.lowerArmL : rig.lowerArmR);
            const QVector3D ha = nodeBindPos(L ? rig.handL : rig.handR);
            const QVector3D arm = (la - ua).normalized();
            const QVector3D fore = (ha - la).normalized();
            add(ua + arm * 0.035f, arm, bit(BgPeito) | bit(BgBracoL + off), 0.12f, side);              // ombro
            add(ua + (la - ua) * 0.45f, arm, bit(BgBracoL + off), 0.10f, side);                        // giro do bíceps
            add(la, arm * 0.5f + fore * 0.5f, bit(BgBracoL + off) | bit(BgAntebracoL + off), 0.09f, side); // cotovelo
            add(ha - fore * 0.012f, fore, bit(BgAntebracoL + off) | bit(BgMaoL + off), 0.06f, side);   // punho

            const QVector3D th = nodeBindPos(L ? rig.thighL : rig.thighR);
            const QVector3D ca = nodeBindPos(L ? rig.calfL : rig.calfR);
            const QVector3D fo = nodeBindPos(L ? rig.footL : rig.footR);
            const QVector3D leg = (ca - th).normalized();
            const QVector3D shin = (fo - ca).normalized();
            const QVector3D out(side, 0.0f, 0.0f);
            add(th + leg * 0.05f, leg * 0.75f - out * 0.45f, bit(BgPelve) | bit(BgCoxaL + off), 0.16f, side);  // quadril
            add(th + (ca - th) * 0.42f, leg, bit(BgCoxaL + off), 0.17f, side);                                   // giro da coxa
            add(ca, leg * 0.5f + shin * 0.5f, bit(BgCoxaL + off) | bit(BgCanelaL + off), 0.10f, side);          // joelho
            add(fo + QVector3D(0.0f, 0.035f, 0.0f), shin, bit(BgCanelaL + off) | bit(BgPeL + off), 0.08f, side); // tornozelo
        }
        {
            const QVector3D n1 = nodeBindPos(rig.neck);
            const QVector3D up = (nodeBindPos(rig.head) - n1).normalized();
            add(n1 + up * 0.01f, up, bit(BgPescoco) | bit(BgPeito), 0.10f, 0.0f);                          // base do pescoço
            const QVector3D s3 = nodeBindPos(rig.spines[2]);
            const QVector3D s1 = nodeBindPos(rig.spines[0]);
            add(s3 + QVector3D(0.0f, -0.03f, 0.0f), QVector3D(0.0f, 1.0f, 0.18f), bit(BgPeito) | bit(BgAbdomen), 0.22f, 0.0f); // abaixo do peito
            add(s1 + QVector3D(0.0f, -0.01f, 0.0f), QVector3D(0.0f, 1.0f, 0.0f), bit(BgAbdomen) | bit(BgPelve), 0.26f, 0.0f);  // cintura
        }

        // Canais: dois cortes que podem pegar o mesmo vértice (mesmo grupo e regiões que se
        // tocam) vão para canais diferentes. Assim, dentro de um canal, vizinhos de malha
        // nunca guardam distâncias de cortes diferentes, e a linha não quebra.
        for (int a = 0; a < cuts.size(); ++a) {
            bool used[kCutChannels] = {};
            for (int b = 0; b < a; ++b) {
                const bool sameSide = cuts[a].side == 0.0f || cuts[b].side == 0.0f || cuts[a].side == cuts[b].side;
                if (sameSide && (cuts[a].mask & cuts[b].mask)
                    && (cuts[a].P - cuts[b].P).length() < cuts[a].rad + cuts[b].rad) {
                    used[cuts[b].ch] = true;
                }
            }
            int ch = 0;
            while (ch < kCutChannels - 1 && used[ch]) ++ch;
            cuts[a].ch = ch;
        }

        // Cada vértice guarda, por canal, a distância com sinal ao corte daquele canal.
        // A GPU interpola essa distância: a linha cai exatamente onde ela passa por zero.
        vCutD.fill(1.0f, nV * kCutChannels);
        vCutA.fill(0.0f, nV * kCutChannels);
        for (int i = 0; i < nV; ++i) {
            if (dom[i] < 0) continue;
            const QVector3D &v = bindPos[i];
            float bestAbs[kCutChannels] = {1e9f, 1e9f, 1e9f, 1e9f};
            for (const Cut &c : cuts) {
                if (!(c.mask & bit(dom[i]))) continue;
                if (c.side != 0.0f && v.x() * c.side <= 0.006f) continue;
                if ((v - c.P).lengthSquared() >= c.rad * c.rad) continue;
                const float dd = QVector3D::dotProduct(v - c.P, c.N);
                if (std::abs(dd) < bestAbs[c.ch]) {
                    bestAbs[c.ch] = std::abs(dd);
                    vCutD[i * kCutChannels + c.ch] = dd;
                }
            }
            for (int ch = 0; ch < kCutChannels; ++ch) {
                if (bestAbs[ch] > 1e8f) continue;
                // Some longe do plano: a borda da região do corte não vira linha falsa
                const float x = qBound(0.0f, (bestAbs[ch] - 0.015f) / 0.015f, 1.0f);
                vCutA[i * kCutChannels + ch] = 1.0f - x * x * (3.0f - 2.0f * x);
            }
        }
    }

    void updateFlesh(const PoseParams &pp)
    {
        if (jointGroup.isEmpty()) return;
        const float key[4] = {pp.muscle, pp.chest, pp.waist, pp.hip};
        if (std::abs(key[0] - physKey[0]) < 1e-4f && std::abs(key[1] - physKey[1]) < 1e-4f
            && std::abs(key[2] - physKey[2]) < 1e-4f && std::abs(key[3] - physKey[3]) < 1e-4f) {
            return;
        }
        for (int k = 0; k < 4; ++k) physKey[k] = key[k];

        const float m = pp.muscle;
        const QVector3D sp4 = nodeBindPos(rig.spines[3]);
        const QVector3D sp2 = nodeBindPos(rig.spines[1]);
        const QVector3D pel = nodeBindPos(rig.pelvis);
        const QVector3D nk = nodeBindPos(rig.neck);
        const int nJ = skinJointNodes.size();
        fleshMats.fill(QMatrix4x4(), nJ);
        fleshNormMats.fill(QMatrix4x4(), nJ);

        for (int j = 0; j < nJ; ++j) {
            const int g = jointGroup[j];
            if (g == BgNone || g == BgCabeca) continue;
            QMatrix4x4 &S = fleshMats[j];
            QMatrix4x4 &Sn = fleshNormMats[j];
            if (g >= BgBracoL) {
                const bool L = (g < BgBracoR);
                const int base = L ? g : g - BgSideOffset;
                int a = -1, b = -1;
                bool mainPart = false;
                if (base == BgBracoL) { a = L ? rig.upperArmL : rig.upperArmR; b = L ? rig.lowerArmL : rig.lowerArmR; mainPart = true; }
                else if (base == BgAntebracoL) { a = L ? rig.lowerArmL : rig.lowerArmR; b = L ? rig.handL : rig.handR; }
                else if (base == BgCoxaL) { a = L ? rig.thighL : rig.thighR; b = L ? rig.calfL : rig.calfR; mainPart = true; }
                else if (base == BgCanelaL) { a = L ? rig.calfL : rig.calfR; b = L ? rig.footL : rig.footR; }
                if (a < 0 || b < 0) continue; // mãos e pés não mudam
                const float t = mainPart ? m : 1.0f + (m - 1.0f) * 0.85f;
                const QVector3D p = nodeBindPos(a);
                axisScale(p, nodeBindPos(b) - p, t, S, Sn);
            } else if (g == BgPeito) {
                const float kx = std::pow(pp.chest, 0.6f) * (1.0f + (m - 1.0f) * 0.22f);
                const float kz = pp.chest * (1.0f + (m - 1.0f) * 0.45f);
                torsoScale(QVector3D(0.0f, sp4.y(), sp4.z()), kx, kz, S, Sn);
            } else if (g == BgAbdomen) {
                torsoScale(QVector3D(0.0f, sp2.y(), sp2.z()), pp.waist, 1.0f + (pp.waist - 1.0f) * 1.08f, S, Sn);
            } else if (g == BgPelve) {
                torsoScale(QVector3D(0.0f, pel.y(), pel.z()),
                           pp.hip * (0.5f + 0.5f * std::sqrt(pp.waist)), 1.0f + (pp.waist - 1.0f) * 0.6f, S, Sn);
            } else if (g == BgPescoco) {
                axisScale(nk, nodeBindPos(rig.head) - nk, 1.0f + (m - 1.0f) * 0.8f, S, Sn);
            }
        }

        // Bind com o físico (sem pose): as guias de anatomia medem o corpo novo aqui
        const int nV = bindPos.size();
        shapedBind.resize(nV);
        shapedNorm.resize(nV);
        for (int i = 0; i < nV; ++i) {
            const QVector3D &bp = bindPos[i];
            QVector3D r, rn;
            for (int k = 0; k < 4; ++k) {
                const float w = jointWeight[i * 4 + k];
                if (w <= 1e-4f) continue;
                const int j = jointIdx[i * 4 + k];
                if (j < 0 || j >= nJ) continue;
                r += w * fleshMats[j].map(bp);
                rn += w * fleshNormMats[j].mapVector(bindNorm[i]); // transposta inversa da escala
            }
            shapedBind[i] = r;
            shapedNorm[i] = rn.normalized();
        }
        shapeChanged = true;
    }
};

// Esfera de luz interativa 360° (arraste para girar a luz principal, borda = contraluz)
class LightSphereWidget : public QWidget
{
public:
    explicit LightSphereWidget(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedSize(112, 112);
        setFocusPolicy(Qt::NoFocus);
    }

    QVector3D lightDir = QVector3D(-0.45f, 0.60f, 0.66f).normalized();
    std::function<void(const QVector3D &)> onLightChanged;

protected:
    void updateFromPos(const QPoint &pt)
    {
        const float r = width() * 0.40f;
        const float nx = (pt.x() - width() * 0.5f) / r;
        const float ny = -(pt.y() - height() * 0.5f) / r;
        const float d2 = nx * nx + ny * ny;
        if (d2 <= 1.0f) {
            lightDir = QVector3D(nx, ny, std::sqrt(qMax(0.0f, 1.0f - d2))).normalized();
        } else {
            const float len = std::sqrt(d2);
            const float back = qMin(len - 1.0f, 1.0f);
            lightDir = QVector3D(nx / len, ny / len, -back).normalized();
        }
        update();
        if (onLightChanged) onLightChanged(lightDir);
    }

    void mousePressEvent(QMouseEvent *e) override { m_drag = true; updateFromPos(e->pos()); e->accept(); }
    void mouseMoveEvent(QMouseEvent *e) override { if (m_drag) { updateFromPos(e->pos()); e->accept(); } }
    void mouseReleaseEvent(QMouseEvent *e) override { m_drag = false; e->accept(); }

    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);
        const NanquimTheme::Palette &pal = NanquimTheme::palette();
        const QPointF c(width() * 0.5, height() * 0.5);
        const qreal R = width() * 0.40;

        g.setPen(QPen(pal.line, 1.0));
        g.setBrush(pal.bg);
        g.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);

        // Esfera sombreada
        QRadialGradient rg(c + QPointF(lightDir.x() * R * 0.55, -lightDir.y() * R * 0.55), R * 1.45);
        rg.setColorAt(0.0, QColor(0xf6, 0xf3, 0xea));
        rg.setColorAt(0.55, QColor(0x9a, 0x97, 0x90));
        rg.setColorAt(1.0, QColor(0x36, 0x35, 0x32));
        g.setPen(QPen(pal.border2, 1.2));
        g.setBrush(rg);
        g.drawEllipse(c, R, R);

        // Indicador da direção da luz (dourado na frente, ciano em contraluz)
        const bool back = (lightDir.z() < 0.0f);
        const qreal mult = back ? 1.08 : 0.92;
        const QPointF lp(c.x() + lightDir.x() * R * mult, c.y() - lightDir.y() * R * mult);
        g.setPen(QPen(QColor(0x1f, 0x1e, 0x1b), 2.0));
        g.setBrush(back ? pal.accentLight : QColor(0xff, 0xd4, 0x60));
        g.drawEllipse(lp, 6.5, 6.5);
    }

private:
    bool m_drag = false;
};

// ============================================================================================
// Guias de anatomia (protótipo aprovado): linha de ação, volumes de construção (crânio +
// mandíbula, caixa torácica, pelve), inclinação de ombros e quadril, eixos dos membros, régua
// de proporção em cabeças e, no busto, o método Loomis com cortes reais da malha.
// Os marcos são medidos uma vez no carregamento (bind-pose) e seguem os ossos posados.
// ============================================================================================
enum GuideFlag {
    GuideAction = 1,
    GuideVolumes = 2,
    GuideTilt = 4,
    GuideSkeleton = 8,
    GuideRuler = 16,
    GuideFace = 32,
    GuideAll = 63
};

// A lente da câmera. O shader do corpo, as guias, as alças e a grade usam esta mesma conta,
// senão a guia sai do lugar assim que a imagem curva. fish 0 = lente reta; 1 = olho de peixe
// (a distância ao centro cresce com o ângulo, não com a tangente: 5 pontos de fuga).
// Os números 4.2 e 1.12 são os mesmos do Cenário 3D (NanquimScene3dGeometry.h).
struct Lens
{
    QMatrix4x4 view;    // mundo -> câmera (olha para -Z)
    QMatrix4x4 mvp;     // só vale com a lente reta
    QVector3D camPos;
    float scale = 1.0f; // quanto uma tangente de 1 ocupa da meia altura do quadro
    float aspect = 1.0f;
    float fish = 0.0f;
    float punch = 0.0f; // exagero mangá: quanto o que está perto cresce além do que a lente faria
    float focus = 1.0f; // distância que não muda de tamanho com o exagero (o alvo da câmera)

    bool curved() const { return fish > 0.005f; }
    float grow(float depth) const
    {
        return punch < 0.005f ? 1.0f : std::pow(qBound(0.15f, focus / qMax(depth, 0.02f), 6.0f), punch);
    }
    QVector3D right() const { return view.row(0).toVector3D(); }
    QVector3D up() const { return view.row(1).toVector3D(); }
    QVector3D ahead() const { return -view.row(2).toVector3D(); }
    // quantos metros vale um pixel na altura desse ponto, num quadro de altura h
    float metersPerPixel(const QVector3D &world, qreal h) const
    {
        const QVector3D c = view.map(world);
        const float depth = qMax(0.05f, curved() ? c.length() : -c.z());
        return 2.0f * depth / (scale * float(qMax(1.0, h)) * grow(depth));
    }

    // distância ao centro, para um raio que sai a theta radianos do eixo da lente
    float radius(float theta) const
    {
        const float straight = theta < 1.55f ? qMin(std::tan(theta), 4.2f) : 4.2f;
        return straight * (1.0f - fish) + 1.12f * theta * fish;
    }

    // ponto já no espaço da câmera -> pixel do quadro w x h
    QPointF camToPixel(const QVector3D &c, qreal w, qreal h, bool &ok) const
    {
        const float z = -c.z();
        const float r = std::hypot(c.x(), c.y());
        float k; // multiplica x e y
        if (!curved()) {
            ok = z > 0.02f;
            if (!ok) return QPointF();
            k = grow(z) / z;
        } else {
            const float theta = std::atan2(r, z);
            ok = theta < 2.6f; // atrás da câmera a imagem abre num anel
            if (!ok) return QPointF();
            k = r > 1e-6f ? radius(theta) / r * grow(c.length()) : 0.0f;
        }
        return QPointF((c.x() * k * scale / aspect * 0.5 + 0.5) * w, (0.5 - c.y() * k * scale * 0.5) * h);
    }
    QPointF toPixel(const QVector3D &world, qreal w, qreal h, bool &ok) const { return camToPixel(view.map(world), w, h, ok); }
};

// Grade de perspectiva: uma sala quadriculada em volta do modelo, o horizonte (altura do
// olho) e os pontos de fuga. Com a lente reta sai a perspectiva comum; com o olho de peixe
// as mesmas linhas saem curvas, e é nelas que o desenho se apoia.
struct LensGrid
{
    QVector3D center;     // no chão, embaixo do modelo
    float cell = 0.45f;   // lado do quadrado (1/4 da altura do modelo: duas cabeças)

    static void worldLine(QPainter &g, const Lens &lens, const QVector3D &a, const QVector3D &b, qreal w, qreal h)
    {
        QVector3D ca = lens.view.map(a), cb = lens.view.map(b);
        bool ok0 = false, ok1 = false;
        if (!lens.curved()) {
            const float zNear = -0.05f; // corta o pedaço que passa para trás da câmera
            if (ca.z() > zNear && cb.z() > zNear) return;
            if (ca.z() > zNear) ca += (cb - ca) * ((zNear - ca.z()) / (cb.z() - ca.z()));
            else if (cb.z() > zNear) cb += (ca - cb) * ((zNear - cb.z()) / (ca.z() - cb.z()));
            const QPointF p0 = lens.camToPixel(ca, w, h, ok0), p1 = lens.camToPixel(cb, w, h, ok1);
            if (ok0 && ok1) g.drawLine(p0, p1);
            return;
        }
        QPolygonF run;
        const int n = 40;
        for (int i = 0; i <= n; ++i) {
            const QPointF p = lens.camToPixel(ca + (cb - ca) * (float(i) / n), w, h, ok0);
            if (ok0) { run << p; continue; }
            if (run.size() > 1) g.drawPolyline(run);
            run.clear();
        }
        if (run.size() > 1) g.drawPolyline(run);
    }

    // w, h: tamanho do quadro. strong: cor das linhas mestras; o resto sai mais claro.
    // pen: engrossa ou afina tudo (no papel a grade fica mais fina que o corpo)
    void paint(QPainter &g, const Lens &camera, qreal w, qreal h, const QColor &strong, qreal pen = 1.0) const
    {
        Lens lens = camera;
        lens.punch = 0.0f; // o exagero é do corpo; a sala continua com a perspectiva certa
        const int half = 5, tall = 7;
        const float R = half * cell, H = tall * cell;
        const QVector3D o = center;
        const QVector3D cam = lens.camPos - o;
        QColor thin = strong, room = strong;
        thin.setAlphaF(strong.alphaF() * 0.42);
        room.setAlphaF(strong.alphaF() * 0.80);
        const QPen thinPen(thin, 1.1 * pen, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        const QPen roomPen(room, 1.9 * pen, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        g.setBrush(Qt::NoBrush);

        // Uma face: origem + dois lados, em quadrados. Só entra a que mostra o lado de dentro.
        auto face = [&](const QVector3D &p, const QVector3D &u, int nu, const QVector3D &v, int nv) {
            for (int i = 0; i <= nu; ++i) {
                g.setPen(i == 0 || i == nu ? roomPen : thinPen);
                worldLine(g, lens, o + p + u * (cell * i), o + p + u * (cell * i) + v * (cell * nv), w, h);
            }
            for (int j = 0; j <= nv; ++j) {
                g.setPen(j == 0 || j == nv ? roomPen : thinPen);
                worldLine(g, lens, o + p + v * (cell * j), o + p + v * (cell * j) + u * (cell * nu), w, h);
            }
        };
        const QVector3D X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
        if (cam.y() > 0.0f) face(QVector3D(-R, 0, -R), X, 2 * half, Z, 2 * half);   // chão
        if (cam.y() < H && lens.curved()) face(QVector3D(-R, H, -R), X, 2 * half, Z, 2 * half); // teto
        if (cam.z() > -R) face(QVector3D(-R, 0, -R), X, 2 * half, Y, tall);
        if (cam.z() < R)  face(QVector3D(-R, 0, R),  X, 2 * half, Y, tall);
        if (cam.x() > -R) face(QVector3D(-R, 0, -R), Z, 2 * half, Y, tall);
        if (cam.x() < R)  face(QVector3D(R, 0, -R),  Z, 2 * half, Y, tall);

        // Horizonte: todas as direções na altura do olho
        g.setPen(QPen(strong, 2.6 * pen, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const float distant = 1000.0f;
        const int n = 96;
        QPolygonF run;
        for (int i = 0; i <= n; ++i) {
            const float t = float(i) * 6.2831853f / n;
            bool ok = false;
            const QPointF p = lens.toPixel(lens.camPos + QVector3D(std::cos(t), 0.0f, std::sin(t)) * distant, w, h, ok);
            if (ok) { run << p; continue; }
            if (run.size() > 1) g.drawPolyline(run);
            run.clear();
        }
        if (run.size() > 1) g.drawPolyline(run);

        // Pontos de fuga: para onde correm a largura, a altura e a profundidade
        const QVector3D axes[6] = {X, -X, Y, -Y, Z, -Z};
        g.setPen(QPen(strong, 2.0 * pen, Qt::SolidLine, Qt::RoundCap));
        for (const QVector3D &a : axes) {
            bool ok = false;
            const QPointF p = lens.toPixel(lens.camPos + a * distant, w, h, ok);
            if (!ok || p.x() < 0 || p.y() < 0 || p.x() > w || p.y() > h) continue;
            g.drawEllipse(p, 7.0, 7.0);
            g.drawLine(p - QPointF(12, 0), p + QPointF(12, 0));
            g.drawLine(p - QPointF(0, 12), p + QPointF(0, 12));
        }

        // Borda da lente: o que está exatamente ao lado da câmera (90 graus)
        if (lens.fish > 0.1f) {
            const qreal r = lens.radius(1.5707963f) * lens.scale * 0.5 * h;
            g.setPen(roomPen);
            g.drawEllipse(QPointF(w * 0.5, h * 0.5), r, r);
        }
    }
};

struct AnatomyGuides
{
    bool bodyOk = false;
    bool headOk = false;
    bool bustOk = false;

    // Cabeça (bind-pose, metros)
    float hX = 0.0f, top = 0.0f, chin = 0.0f, chinZ = 0.0f, H = 0.0f;
    float brow = 0.0f, nose = 0.0f, eyes = 0.0f, hair = 0.0f;
    float back = 0.0f, R = 0.0f, sideX = 0.0f, centerZ = 0.0f;
    float floorY = 0.0f;
    // Caixa torácica e pelve (bind-pose)
    int ribBone = -1;
    float ribRx = 0.0f, ribZ0 = 0.0f, ribZ1 = 0.0f, ribTop = 0.0f, ribBot = 0.0f;
    float pelRx = 0.0f, pelZ0 = 0.0f, pelZ1 = 0.0f, pelTop = 0.0f, pelBot = 0.0f;

    struct Seg {
        QVector3D a, b, n;
        int line; // 0 = linha central, 1..5 = cabelo, sobrancelha, olhos, base do nariz, queixo
    };
    QVector<Seg> faceSegs;

    static float percentile(QVector<float> v, float p)
    {
        if (v.isEmpty()) return 0.0f;
        const int k = qBound(0, int(std::round(p * (v.size() - 1))), v.size() - 1);
        std::nth_element(v.begin(), v.begin() + k, v.end());
        return v[k];
    }

    void measure(const GltfModel &m)
    {
        *this = AnatomyGuides();
        if (!m.valid || m.bindPos.size() < 100) return;
        const QVector<QVector3D> &V = (m.shapedBind.size() == m.bindPos.size()) ? m.shapedBind : m.bindPos;
        const RigBoneMap &rig = m.rig;
        const bool body = m.skinned && rig.hasBodyRig() && rig.head >= 0 && rig.neck >= 0
            && rig.pelvis >= 0 && rig.spines.size() >= 3 && rig.thighL >= 0 && rig.thighR >= 0;

        float minY = 1e9f;
        for (const QVector3D &v : V) minY = qMin(minY, v.y());
        floorY = minY;
        float neckY = 0.0f;
        if (body) {
            hX = m.nodeBindPos(rig.head).x();
            neckY = m.nodeBindPos(rig.neck).y();
        }

        // ---- Cabeça: topo, queixo (maior "degrau" no perfil da frente), demais alturas por proporção
        top = -1e9f;
        for (const QVector3D &v : V) {
            if (std::abs(v.x() - hX) < 0.06f && (!body || v.y() > neckY)) top = qMax(top, v.y());
        }
        if (top > -1e8f) {
            const float est = body ? top - 0.77f * (top - neckY) : top - 0.627f * (top - minY);
            float zMin = 1e9f, zMax = -1e9f;
            for (const QVector3D &v : V) {
                if (std::abs(v.x() - hX) < 0.06f && v.y() > est) {
                    zMin = qMin(zMin, v.z());
                    zMax = qMax(zMax, v.z());
                }
            }
            const float zMid = (zMin + zMax) * 0.5f;
            QVector<QVector3D> prof;
            for (const QVector3D &v : V) {
                if (std::abs(v.x() - hX) < 0.008f && v.z() > zMid && std::abs(v.y() - est) < 0.04f) prof.push_back(v);
            }
            auto binMax = [&](float y0, float y1) -> float {
                float r = -1e9f;
                for (const QVector3D &v : prof) if (v.y() > y0 && v.y() <= y1) r = qMax(r, v.z());
                return r;
            };
            const float step = 0.005f;
            float bestDrop = -1.0f;
            for (int k = 0; k < 12; ++k) {
                const float y = est + 0.03f - k * step;
                const float a = binMax(y, y + step);
                const float b = binMax(y - step, y);
                if (a < -1e8f || b < -1e8f) continue;
                if (a - b > bestDrop) {
                    bestDrop = a - b;
                    chin = y;
                    chinZ = a;
                }
            }
            H = top - chin;
            brow = chin + 0.565f * H;
            nose = chin + 0.263f * H;
            eyes = chin + 0.5f * H;
            hair = brow + (brow - nose);
            R = top - brow;
            back = 1e9f;
            for (const QVector3D &v : V) {
                if (std::abs(v.x() - hX) < 0.008f && std::abs(v.y() - brow) < 0.01f) back = qMin(back, v.z());
            }
            sideX = 0.0f;
            for (const QVector3D &v : V) {
                if (std::abs(v.y() - (brow + 0.25f * R)) < 0.006f && std::abs(v.x() - hX) < R * 1.2f) {
                    sideX = qMax(sideX, std::abs(v.x() - hX));
                }
            }
            centerZ = back + R;
            headOk = bestDrop > 0.015f && H > 0.05f && H < 0.6f && back < 1e8f && sideX > 0.02f && sideX < R;
        }

        // ---- Corpo: caixa torácica e pelve (fatias da malha, sem os braços)
        if (body && headOk) {
            ribBone = rig.spines[qMin(3, rig.spines.size() - 1)];
            const QVector3D sp4 = m.nodeBindPos(ribBone);
            const float sx = std::abs(m.nodeBindPos(rig.upperArmL).x() - hX) * 1.05f;
            QVector<float> ax, az;
            for (const QVector3D &v : V) {
                if (std::abs(v.y() - sp4.y()) < 0.012f && std::abs(v.x() - hX) < sx) {
                    ax.push_back(std::abs(v.x() - hX));
                    az.push_back(v.z());
                }
            }
            const QVector3D th = m.nodeBindPos(rig.thighL);
            QVector<float> px, pz;
            for (const QVector3D &v : V) {
                if (std::abs(v.y() - th.y()) < 0.012f && std::abs(v.x() - hX) < 0.24f) {
                    px.push_back(std::abs(v.x() - hX));
                    pz.push_back(v.z());
                }
            }
            if (ax.size() > 20 && px.size() > 20) {
                ribRx = percentile(ax, 0.98f) * 0.92f;
                ribZ0 = percentile(az, 0.02f);
                ribZ1 = percentile(az, 0.98f);
                ribTop = neckY - 0.02f;
                ribBot = m.nodeBindPos(rig.spines[1]).y() - 0.03f;
                pelRx = percentile(px, 0.98f) * 0.95f;
                pelZ0 = percentile(pz, 0.02f);
                pelZ1 = percentile(pz, 0.98f);
                pelTop = m.nodeBindPos(rig.spines[0]).y() + 0.02f;
                pelBot = th.y() - 0.075f;
                bodyOk = ribTop > ribBot && pelTop > pelBot;
            }
        }

        // ---- Busto (sem rig): cortes reais da malha nas alturas de Loomis
        if (!m.skinned && headOk) {
            const int triCount = (m.useU16Indices ? m.indices16.size() : m.indices32.size()) / 3;
            auto idx = [&](int i) -> int { return m.useU16Indices ? int(m.indices16[i]) : int(m.indices32[i]); };
            const float planeY[6] = {0.0f, hair, brow, eyes, nose, chin + 0.002f};
            for (int t = 0; t < triCount; ++t) {
                const int i0 = idx(3 * t), i1 = idx(3 * t + 1), i2 = idx(3 * t + 2);
                if (i0 >= V.size() || i1 >= V.size() || i2 >= V.size()) continue;
                const QVector3D p[3] = {V[i0], V[i1], V[i2]};
                const QVector3D n = (m.bindNorm[i0] + m.bindNorm[i1] + m.bindNorm[i2]).normalized();
                for (int line = 0; line < 6; ++line) {
                    float d[3];
                    for (int k = 0; k < 3; ++k) d[k] = (line == 0) ? (p[k].x() - hX) : (p[k].y() - planeY[line]);
                    QVector3D hit[2];
                    int nh = 0;
                    for (int k = 0; k < 3 && nh < 2; ++k) {
                        const int k2 = (k + 1) % 3;
                        if ((d[k] < 0.0f) != (d[k2] < 0.0f)) {
                            const float tt = d[k] / (d[k] - d[k2]);
                            hit[nh++] = p[k] + (p[k2] - p[k]) * tt;
                        }
                    }
                    if (nh != 2) continue;
                    const QVector3D mid = (hit[0] + hit[1]) * 0.5f;
                    if (mid.y() < chin - 0.03f) continue;
                    if (line > 0 && mid.z() < centerZ - 0.02f) continue; // só a frente do rosto
                    faceSegs.push_back({hit[0], hit[1], n, line});
                }
            }
            bustOk = !faceSegs.isEmpty();
        }
    }

    // --------------------------------------------------------------------------------------
    void paint(QPainter &g, const GltfModel &m, const Lens &lens,
               int w, int h, int flags, bool lightBg, bool ink) const
    {
        const QVector3D camPos = lens.camPos;
        if (!m.valid || !headOk) return;
        const bool body = bodyOk && m.skinned && m.rig.hasBodyRig();
        if (!body && !bustOk) return;

        // Cores do Nanquim (docs/CORES.md); no rascunho tudo sai num traço escuro que vira azul
        QColor cAction = lightBg ? accentDark() : accentColor();
        QColor cVolume = lightBg ? accentColor() : accentLight();
        QColor cTilt(0xe6, 0xb4, 0x5a);
        QColor cBone = lightBg ? QColor(0x4a, 0x48, 0x42) : QColor(0xf3, 0xee, 0xe3);
        QColor cText = lightBg ? QColor(0x24, 0x23, 0x1f) : QColor(0xee, 0xea, 0xe0);
        QColor cSoft = lightBg ? QColor(0x4a, 0x48, 0x42) : QColor(0xa8, 0xa3, 0x98);
        if (ink) cAction = cVolume = cTilt = cBone = cText = cSoft = QColor(0x22, 0x22, 0x22);
        const qreal wk = ink ? 0.8 : 1.0;

        auto proj = [&](const QVector3D &wp, bool &ok) -> QPointF { return lens.toPixel(wp, w, h, ok); };
        auto withAlpha = [](QColor c, qreal a) { c.setAlphaF(qBound(0.0, a, 1.0)); return c; };
        // Polilinha 3D: trechos visíveis cheios, escondidos em tracejado fino
        auto polyVis = [&](const QVector<QVector3D> &P, const QVector<bool> &vis, const QColor &col,
                           qreal pw, qreal a, qreal ha, bool closed) {
            const int n = P.size();
            if (n < 2) return;
            QVector<QPointF> sp(n);
            QVector<bool> ok(n);
            for (int i = 0; i < n; ++i) { bool o = false; sp[i] = proj(P[i], o); ok[i] = o; }
            const int segs = closed ? n : n - 1;
            QPen penV(withAlpha(col, a), pw * wk, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            QPen penH(withAlpha(col, ha), qMax<qreal>(1.0, pw * 0.6) * wk, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            penH.setDashPattern({4.0, 5.0});
            // agrupa trechos seguidos com a mesma visibilidade numa só polilinha (menos chamadas de desenho)
            QPolygonF run;
            int runVis = -1;
            auto flush = [&]() {
                if (run.size() >= 2 && (runVis == 1 || ha > 0.0)) {
                    g.setPen(runVis == 1 ? penV : penH);
                    g.drawPolyline(run);
                }
                run.clear();
                runVis = -1;
            };
            for (int i = 0; i < segs; ++i) {
                const int j = (i + 1) % n;
                if (!ok[i] || !ok[j]) { flush(); continue; }
                const int v = (vis[i] && vis[j]) ? 1 : 0;
                if (v != runVis) {
                    flush();
                    runVis = v;
                    run << sp[i];
                }
                run << sp[j];
            }
            flush();
        };
        auto dot = [&](const QVector3D &p, const QColor &col, qreal r) {
            bool o = false;
            const QPointF s = proj(p, o);
            if (!o) return;
            g.setPen(QPen(QColor(0x24, 0x23, 0x1f, ink ? 0 : 200), 2.4));
            g.setBrush(col);
            g.drawEllipse(s, r, r);
        };
        QFont fNormal = g.font();
        fNormal.setPixelSize(12);
        fNormal.setWeight(QFont::Normal);
        QFont fBold = fNormal;
        fBold.setWeight(QFont::DemiBold);
        const QFontMetrics fmNormal(fNormal), fmBold(fBold);
        auto label = [&](const QPointF &at, const QString &t, const QColor &col, bool bold, bool pill) {
            if (ink) return;
            g.setFont(bold ? fBold : fNormal);
            const QFontMetrics &fm = bold ? fmBold : fmNormal;
            const QRectF r(at.x(), at.y() - fm.ascent(), fm.horizontalAdvance(t), fm.height());
            if (pill) {
                g.setPen(Qt::NoPen);
                g.setBrush(lightBg ? QColor(0xf3, 0xee, 0xe3, 220) : QColor(0x2e, 0x2d, 0x29, 220));
                g.drawRoundedRect(r.adjusted(-5, -2, 5, 2), 5, 5);
            }
            g.setPen(col);
            g.drawText(QPointF(r.left(), at.y()), t);
        };
        // Contorno (casco convexo) de uma nuvem de pontos projetada
        auto hull = [&](const QVector<QVector3D> &cloud, const QColor &col, qreal pw, qreal a) {
            QVector<QPointF> pts;
            pts.reserve(cloud.size());
            for (const QVector3D &p : cloud) { bool o = false; const QPointF s = proj(p, o); if (o) pts.push_back(s); }
            if (pts.size() < 3) return;
            std::sort(pts.begin(), pts.end(), [](const QPointF &x, const QPointF &y) {
                return x.x() < y.x() || (x.x() == y.x() && x.y() < y.y());
            });
            auto cross = [](const QPointF &o, const QPointF &a2, const QPointF &b2) {
                return (a2.x() - o.x()) * (b2.y() - o.y()) - (a2.y() - o.y()) * (b2.x() - o.x());
            };
            QVector<QPointF> H2(2 * pts.size());
            int k = 0;
            for (int i = 0; i < pts.size(); ++i) {
                while (k >= 2 && cross(H2[k - 2], H2[k - 1], pts[i]) <= 0) --k;
                H2[k++] = pts[i];
            }
            for (int i = pts.size() - 2, t = k + 1; i >= 0; --i) {
                while (k >= t && cross(H2[k - 2], H2[k - 1], pts[i]) <= 0) --k;
                H2[k++] = pts[i];
            }
            H2.resize(qMax(0, k - 1));
            g.setPen(QPen(withAlpha(col, a), pw * wk, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            g.setBrush(Qt::NoBrush);
            g.drawPolygon(H2.constData(), H2.size());
        };
        // Elipsoide de construção levado por um osso: silhueta + 3 anéis (lado de trás tracejado)
        auto ellipsoid = [&](const QVector3D &c, float a, float b, float d, const QMatrix4x4 &D, qreal pw, qreal ringA) {
            constexpr int N = 72;
            for (int ring = 0; ring < 3; ++ring) {
                QVector<QVector3D> P(N);  // anéis com 72 pontos: suaves mesmo em close
                QVector<bool> vis(N);
                for (int i = 0; i < N; ++i) {
                    const float t = float(2.0 * M_PI * i / N);
                    QVector3D L;
                    if (ring == 0) L = QVector3D(std::cos(t) * a, 0.0f, std::sin(t) * d);
                    else if (ring == 1) L = QVector3D(std::cos(t) * a, std::sin(t) * b, 0.0f);
                    else L = QVector3D(0.0f, std::sin(t) * b, std::cos(t) * d);
                    const QVector3D Ln(L.x() / (a * a), L.y() / (b * b), L.z() / (d * d));
                    P[i] = D.map(c + L);
                    vis[i] = QVector3D::dotProduct(D.mapVector(Ln), camPos - P[i]) > 0.0f;
                }
                polyVis(P, vis, cVolume, pw * 0.7, ringA, ringA * 0.4, true);
            }
            QVector<QVector3D> cloud;
            cloud.reserve(36 * 16);
            for (int i = 0; i < 36; ++i) {
                const float u = float(2.0 * M_PI * i / 36);
                for (int j = 0; j < 16; ++j) {
                    const float v = float(-M_PI / 2 + M_PI * j / 15);
                    cloud.push_back(D.map(c + QVector3D(std::cos(v) * std::cos(u) * a, std::sin(v) * b, std::cos(v) * std::sin(u) * d)));
                }
            }
            hull(cloud, cVolume, pw, 0.95);
        };
        auto catmull = [](const QVector<QVector3D> &P, int n) {
            QVector<QVector3D> out;
            if (P.size() < 2) return P;
            QVector<QVector3D> Q;
            Q << P[0] * 2.0f - P[1];
            Q << P;
            Q << P.last() * 2.0f - P[P.size() - 2];
            for (int i = 1; i < Q.size() - 2; ++i) {
                const QVector3D &p0 = Q[i - 1], &p1 = Q[i], &p2 = Q[i + 1], &p3 = Q[i + 2];
                for (int s = 0; s < n; ++s) {
                    const float t = float(s) / n, t2 = t * t, t3 = t2 * t;
                    out << 0.5f * ((2.0f * p1) + (-p0 + p2) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2
                                   + (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
                }
            }
            out << P.last();
            return out;
        };
        auto delta = [&](int nid) -> QMatrix4x4 {
            if (nid < 0 || nid >= m.nodes.size()) return QMatrix4x4();
            return m.nodes[nid].worldPosed * m.nodes[nid].worldBind.inverted();
        };

        g.save();
        g.setRenderHint(QPainter::Antialiasing, true);
        const QMatrix4x4 Dh = body ? delta(m.rig.head) : QMatrix4x4();
        const QVector3D hc(hX, brow, centerZ);
        const QVector3D hcW = Dh.map(hc);

        // ---- Crânio (esfera de Loomis) + mandíbula: corpo (Volumes) e busto (Rosto)
        const bool drawHead = body ? (flags & GuideVolumes) : (flags & GuideFace);
        if (drawHead) {
            ellipsoid(hc, R, R, R, Dh, body ? 2.2 : 2.0, body ? 0.75 : 0.55);
            const float earX = body ? sideX * 1.07f : sideX;
            for (int sgn = -1; sgn <= 1; sgn += 2) {
                QVector<QVector3D> jaw = catmull({
                    QVector3D(hX + sgn * earX, nose + 0.01f * (H / 0.21f), centerZ - 0.01f),
                    QVector3D(hX + sgn * earX * 0.84f, chin + 0.12f * H, centerZ + 0.02f),
                    QVector3D(hX + sgn * 0.11f * H, chin + 0.015f * H, chinZ - 0.03f * H),
                    QVector3D(hX, chin, chinZ)}, 10);
                QVector<bool> vis(jaw.size());
                for (int i = 0; i < jaw.size(); ++i) {
                    jaw[i] = Dh.map(jaw[i]);
                    vis[i] = QVector3D::dotProduct(jaw[i] - hcW, camPos - jaw[i]) > 0.0f;
                }
                polyVis(jaw, vis, cVolume, 2.0, 0.9, 0.3, false);
            }
        }

        if (body) {
            const RigBoneMap &rig = m.rig;
            auto P = [&](int nid) { return m.nodeWorldPos(nid); };

            // ---- Volumes: caixa torácica (ovo) e pelve (balde)
            if (flags & GuideVolumes) {
                const QVector3D rc(hX, (ribTop + ribBot) * 0.5f, (ribZ0 + ribZ1) * 0.5f);
                ellipsoid(rc, ribRx, (ribTop - ribBot) * 0.5f, (ribZ1 - ribZ0) * 0.5f * 0.92f, delta(ribBone), 2.4, 0.8);

                const QMatrix4x4 Dp = delta(rig.pelvis);
                const QVector3D pc(hX, (pelTop + pelBot) * 0.5f, (pelZ0 + pelZ1) * 0.5f);
                const float ph = (pelTop - pelBot) * 0.5f, pd = (pelZ1 - pelZ0) * 0.5f * 0.9f;
                QVector3D C[8];
                for (int i = 0; i < 8; ++i) {
                    const int sx = (i & 4) ? 1 : -1, sy = (i & 2) ? 1 : -1, sz = (i & 1) ? 1 : -1;
                    C[i] = Dp.map(QVector3D(hX + sx * pelRx * (sy > 0 ? 1.0f : 0.74f), pc.y() + sy * ph, pc.z() + sz * pd));
                }
                const int F6[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
                QVector3D ctr;
                for (const QVector3D &c : C) ctr += c / 8.0f;
                bool front[6];
                for (int fi = 0; fi < 6; ++fi) {
                    QVector3D fn = QVector3D::crossProduct(C[F6[fi][1]] - C[F6[fi][0]], C[F6[fi][2]] - C[F6[fi][0]]);
                    const QVector3D fc = (C[F6[fi][0]] + C[F6[fi][1]] + C[F6[fi][2]] + C[F6[fi][3]]) / 4.0f;
                    if (QVector3D::dotProduct(fn, fc - ctr) < 0.0f) fn = -fn;
                    front[fi] = QVector3D::dotProduct(fn, camPos - fc) > 0.0f;
                }
                for (int a = 0; a < 8; ++a) {
                    for (int b = a + 1; b < 8; ++b) {
                        const int diff = a ^ b;
                        if (diff != 1 && diff != 2 && diff != 4) continue; // só as 12 arestas
                        bool vis = false;
                        for (int fi = 0; fi < 6; ++fi) {
                            int has = 0;
                            for (int k = 0; k < 4; ++k) has += (F6[fi][k] == a || F6[fi][k] == b);
                            if (has == 2 && front[fi]) vis = true;
                        }
                        polyVis({C[a], C[b]}, {vis, vis}, cVolume, 2.2, 0.95, 0.32, false);
                    }
                }
            }

            // ---- Eixos dos membros e articulações
            if (flags & GuideSkeleton) {
                const QVector<QVector<int>> chains = {
                    {rig.upperArmL, rig.lowerArmL, rig.handL}, {rig.upperArmR, rig.lowerArmR, rig.handR},
                    {rig.thighL, rig.calfL, rig.footL}, {rig.thighR, rig.calfR, rig.footR},
                    {rig.clavL, rig.upperArmL}, {rig.clavR, rig.upperArmR}};
                for (const QVector<int> &ch : chains) {
                    QVector<QVector3D> pts;
                    for (int nid : ch) if (nid >= 0) pts << P(nid);
                    polyVis(pts, QVector<bool>(pts.size(), true), cBone, 1.6, 0.75, 0.0, false);
                }
                for (int nid : {rig.lowerArmL, rig.lowerArmR, rig.handL, rig.handR, rig.calfL, rig.calfR, rig.footL, rig.footR}) {
                    if (nid >= 0) dot(P(nid), withAlpha(cBone, 0.9), 3.6);
                }
            }

            // ---- Inclinação de ombros e quadril
            if (flags & GuideTilt) {
                auto tilt = [&](int nr, int nl, float ext, const QString &name) {
                    const QVector3D A = P(nr), B = P(nl), dv = B - A;
                    const QVector3D a = A - dv * ext, b = B + dv * ext;
                    polyVis({a, b}, {true, true}, cTilt, 2.6, 0.95, 0.0, false);
                    dot(A, cTilt, 4.5);
                    dot(B, cTilt, 4.5);
                    bool o1 = false, o2 = false;
                    const QPointF sa = proj(a, o1), sb = proj(b, o2);
                    if (!o1 || !o2) return;
                    double ang = std::abs(qRadiansToDegrees(std::atan2(sb.y() - sa.y(), sb.x() - sa.x())));
                    if (ang > 90.0) ang = 180.0 - ang;
                    const QPointF right = (sa.x() > sb.x()) ? sa : sb;
                    label(right + QPointF(10, 5), QStringLiteral("%1 %2°").arg(name).arg(qRound(ang)), cTilt, true, true);
                };
                tilt(rig.upperArmR, rig.upperArmL, 0.35f, QStringLiteral("ombros"));
                tilt(rig.thighR, rig.thighL, 0.55f, QStringLiteral("quadril"));
            }

            // ---- Linha de ação: topo da cabeça → coluna → pelve → pé de apoio
            if (flags & GuideAction) {
                QVector<QVector3D> sp;
                sp << Dh.map(QVector3D(hX, top, centerZ)) << P(rig.head) << P(rig.neck);
                for (int i = rig.spines.size() - 1; i >= 0; --i) sp << P(rig.spines[i]);
                const QVector3D pel = P(rig.pelvis);
                sp << pel;
                const QVector3D fl = P(rig.footL), fr = P(rig.footR);
                auto hd = [&](const QVector3D &q) { return std::hypot(q.x() - pel.x(), q.z() - pel.z()); };
                QVector3D support = (fl + fr) * 0.5f;
                if (std::abs(hd(fl) - hd(fr)) > 0.02f) support = (hd(fl) < hd(fr)) ? fl : fr;
                sp << (pel + support) * 0.5f << support;
                const QVector<QVector3D> curve = catmull(sp, 10);
                polyVis(curve, QVector<bool>(curve.size(), true), cAction, 4.0, 0.9, 0.0, false);
            }

            // ---- Régua de proporção em cabeças (segue o slider "Cabeças")
            if ((flags & GuideRuler) && !m.gpuVerts.isEmpty()) {
                const float topW = Dh.map(QVector3D(hX, top, centerZ)).y();
                // tamanho da cabeça pela distância real topo-queixo: não muda se a cabeça inclina
                const float Hw = (Dh.map(QVector3D(hX, top, centerZ)) - Dh.map(QVector3D(hX, chin, centerZ))).length();
                if (Hw > 0.02f) {
                    qreal minX = 1e9, maxX = -1e9;
                    for (int i = 0; i < m.gpuVerts.size(); i += 7) {
                        bool o = false;
                        const QPointF s = proj(QVector3D(m.gpuVerts[i].px, m.gpuVerts[i].py, m.gpuVerts[i].pz), o);
                        if (o) { minX = qMin(minX, s.x()); maxX = qMax(maxX, s.x()); }
                    }
                    const qreal xr = qMin<qreal>(maxX + 36.0, w - 150.0);
                    const QVector3D base(hX, floorY, 0.0f);
                    bool o1 = false, o2 = false;
                    const QPointF st = proj(QVector3D(hX, topW, 0.0f), o1), sf = proj(base, o2);
                    if (o1 && o2) {
                        g.setPen(QPen(withAlpha(cTilt, 0.9), 2.0 * wk));
                        g.drawLine(QPointF(xr, st.y()), QPointF(xr, sf.y()));
                        const QStringList marks = {QStringLiteral("queixo"), QStringLiteral("mamilos"), QStringLiteral("umbigo"), QStringLiteral("virilha"),
                                                   QStringLiteral("meio da coxa"), QStringLiteral("abaixo do joelho"), QStringLiteral("canela"), QStringLiteral("pés")};
                        const float heads = (topW - floorY) / Hw;
                        for (int k = 0; k <= int(heads); ++k) {
                            bool o = false;
                            const QPointF s = proj(QVector3D(hX, topW - k * Hw, 0.0f), o);
                            if (!o) continue;
                            QPen dash(withAlpha(cTilt, 0.28), 1.0 * wk);
                            dash.setDashPattern({3.0, 6.0});
                            g.setPen(dash);
                            g.drawLine(QPointF(minX - 20.0, s.y()), QPointF(xr, s.y()));
                            g.setPen(QPen(withAlpha(cTilt, 0.95), 2.0 * wk));
                            g.drawLine(QPointF(xr - 8.0, s.y()), QPointF(xr + 8.0, s.y()));
                            if (k >= 1) {
                                label(QPointF(xr + 12.0, s.y() + 4.0), QString::number(k), cTilt, true, false);
                                if (k - 1 < marks.size()) label(QPointF(xr + 28.0, s.y() + 4.0), marks[k - 1], cSoft, false, false);
                            }
                        }
                        label(QPointF(xr + 12.0, sf.y() + 20.0),
                              QStringLiteral("%1 cabeças de altura nesta pose").arg(QLocale().toString(heads, 'f', 1)), cText, true, true);
                    }
                }
            }
        } else if (bustOk && (flags & GuideFace)) {
            // ---- Busto (Loomis): cortes laterais, orelha, linha central e alturas reais
            const float rs = std::sqrt(qMax(0.0f, R * R - sideX * sideX));
            for (int sgn = -1; sgn <= 1; sgn += 2) {
                const QVector3D sc(hX + sgn * sideX, brow, centerZ);
                const bool facing = QVector3D::dotProduct(QVector3D(sgn, 0, 0), camPos - sc) > 0.0f;
                QVector<QVector3D> ring;
                for (int i = 0; i < 72; ++i) {
                    const float t = float(2.0 * M_PI * i / 72);
                    ring << sc + QVector3D(0.0f, std::sin(t) * rs, std::cos(t) * rs);
                }
                polyVis(ring, QVector<bool>(ring.size(), facing), cVolume, 2.0, 0.9, 0.25, true);
                polyVis({sc + QVector3D(0, 0, -rs), sc + QVector3D(0, 0, rs)}, {facing, facing}, cVolume, 1.2, 0.7, 0.2, false);
                polyVis({sc + QVector3D(0, rs, 0), QVector3D(sc.x(), nose, sc.z())}, {facing, facing}, cVolume, 1.2, 0.7, 0.2, false);
                const float ex = hX + sgn * sideX * 1.16f, ez0 = centerZ - 0.3f * R, ez1 = centerZ - 0.04f * R;
                const float ey1 = nose + 0.055f * H;
                polyVis({QVector3D(ex, brow, ez0), QVector3D(ex, brow, ez1), QVector3D(ex, ey1, ez1), QVector3D(ex, ey1, ez0)},
                        QVector<bool>(4, facing), cTilt, 1.6, 0.85, 0.15, true);
            }
            const QColor lineCol[6] = {cAction, cSoft, cTilt, cBone, cTilt, cTilt};
            const qreal lineW[6] = {2.6, 1.6, 2.4, 1.6, 2.4, 2.4};
            QVector<QLineF> vis[6], hid[6];
            for (const Seg &s : faceSegs) {
                bool o1 = false, o2 = false;
                const QPointF a = proj(s.a, o1), b = proj(s.b, o2);
                if (!o1 || !o2) continue;
                const bool v = QVector3D::dotProduct(s.n, camPos - (s.a + s.b) * 0.5f) > 0.0f;
                (v ? vis[s.line] : hid[s.line]).push_back(QLineF(a, b));
            }
            for (int line = 0; line < 6; ++line) {
                QPen ph(withAlpha(lineCol[line], 0.2), 1.0 * wk);
                ph.setDashPattern({3.0, 4.0});
                g.setPen(ph);
                if (!hid[line].isEmpty()) g.drawLines(hid[line]);
                g.setPen(QPen(withAlpha(lineCol[line], 0.95), lineW[line] * wk, Qt::SolidLine, Qt::RoundCap));
                if (!vis[line].isEmpty()) g.drawLines(vis[line]);
            }
            // Rótulos e os três terços iguais ao lado do rosto
            bool okR = false;
            const QPointF sideP = proj(QVector3D(hX + R * 1.25f, brow, centerZ), okR);
            if (okR && !ink) {
                QFont lf = g.font();
                lf.setPixelSize(12);
                const qreal maxLabel = QFontMetrics(lf).horizontalAdvance(QStringLiteral("olhos (metade da cabeça)")) + 16.0;
                const qreal xr = qMin<qreal>(sideP.x() + 10.0, w - maxLabel);
                const float ys[5] = {hair, brow, eyes, nose, chin};
                const QString names[5] = {QStringLiteral("cabelo"), QStringLiteral("sobrancelha"), QStringLiteral("olhos (metade da cabeça)"),
                                          QStringLiteral("base do nariz"), QStringLiteral("queixo")};
                const QColor cols[5] = {cText, cTilt, cText, cTilt, cTilt};
                qreal sy[5];
                for (int i = 0; i < 5; ++i) {
                    bool o = false;
                    sy[i] = proj(QVector3D(hX, ys[i], centerZ), o).y();
                    g.setPen(QPen(withAlpha(cols[i], 0.95), 2.0));
                    g.drawLine(QPointF(xr - 14, sy[i]), QPointF(xr, sy[i]));
                    label(QPointF(xr + 8, sy[i] + 4), names[i], cols[i], i != 2, false);
                }
                const int idx3[4] = {0, 1, 3, 4};
                for (int k = 0; k < 3; ++k) {
                    const qreal a = sy[idx3[k]], b = sy[idx3[k + 1]];
                    g.setPen(QPen(withAlpha(cTilt, 0.9), 2.0));
                    g.drawLine(QPointF(xr - 30, a + 3), QPointF(xr - 30, b - 3));
                    label(QPointF(xr - 46, (a + b) * 0.5 + 4), QStringLiteral("⅓"), cTilt, true, false);
                }
            }
        }
        g.restore();
    }
};

class Model3dViewport : public QOpenGLWidget, protected QOpenGLFunctions
{
public:
    explicit Model3dViewport(QWidget *parent = nullptr)
        : QOpenGLWidget(parent)
    {
        setMinimumSize(460, 240);   // tela baixa: a vista 3D encolhe, os botões não somem
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setAttribute(Qt::WA_AcceptTouchEvents, true);
        setFocusPolicy(Qt::StrongFocus);
        for (int i = 0; i < HCount; ++i) m_handleScreen[i] = QPointF(-9999, -9999);
    }

    ~Model3dViewport() override
    {
        makeCurrent();
        m_vbo.destroy();
        m_ebo.destroy();
        delete m_prog;
        m_prog = nullptr;
        doneCurrent();
    }

    GltfModel model;
    PoseParams pose;
    RenderStyle renderStyle = StyleClay;
    QVector3D lightDir = QVector3D(-0.45f, 0.60f, 0.66f).normalized();
    bool rimLight = true;
    bool showHandles = true;
    int selectedHandle = HHandR;

    // Guias de anatomia (botão "Guias" e grupos na aba Luz e Estilo)
    AnatomyGuides guides;
    bool showGuides = false;
    int guideFlags = GuideAll;
    bool guidesInDraft = false; // inclui as guias no carimbo do rascunho azul

    // Câmera orbital intuitiva
    float yawDeg = 22.0f;
    float pitchDeg = 8.0f;
    float dist = 3.2f;
    float focalMm = 40.0f;
    float fisheye = 0.0f;       // 0 = lente reta, 1 = olho de peixe
    float punch = 0.0f;         // exagero mangá: 0 a 1.5 (ver Lens::grow)
    float rollDeg = 0.0f;       // câmera inclinada
    static constexpr float kMinFocal = 2.5f, kMaxFocal = 3000.0f;
    QVector3D target = QVector3D(0.0f, 0.92f, 0.0f);

    // Grade de perspectiva em volta do modelo e o desenho da página por cima dele. A moldura
    // mostra a página: o que está dentro dela é o que vai para o papel.
    bool showGrid = false;
    bool showDrawing = false;
    float pageAspect = 0.0f;    // largura / altura da página (ou da seleção)
    QImage drawingInk;          // só o traço da página, com o papel transparente
    qreal drawingOpacity = 1.0; // página pintada ou escura fica translúcida, senão tapa o modelo

    bool framed() const { return pageAspect > 0.0f; }
    qreal closeUp = 1.0;        // janela pequena: a moldura passa da tela para o corpo aparecer maior
    QRectF frameRect() const
    {
        const QRectF all(0, 0, width(), height());
        if (!framed()) return all;
        const QRectF room = all.adjusted(10, 10, -10, -10);
        const QSizeF s = QSizeF(pageAspect * 1000.0, 1000.0).scaled(room.size(), Qt::KeepAspectRatio) * closeUp;
        return QRectF(room.center() - QPointF(s.width(), s.height()) * 0.5, s);
    }

    // Tira o papel branco do desenho. Por cima do branco o resultado é igual ao original.
    void setDrawing(const QImage &page)
    {
        QImage out = page.convertToFormat(QImage::Format_ARGB32);
        qint64 ink = 0;
        for (int y = 0; y < out.height(); ++y) {
            QRgb *row = reinterpret_cast<QRgb*>(out.scanLine(y));
            for (int x = 0; x < out.width(); ++x) {
                const int a0 = qAlpha(row[x]);
                const int r = 255 - (255 - qRed(row[x])) * a0 / 255;
                const int g = 255 - (255 - qGreen(row[x])) * a0 / 255;
                const int b = 255 - (255 - qBlue(row[x])) * a0 / 255;
                const int a = 255 - qMin(r, qMin(g, b));
                ink += a;
                row[x] = a == 0 ? qRgba(0, 0, 0, 0)
                                : qRgba((r - 255 + a) * 255 / a, (g - 255 + a) * 255 / a, (b - 255 + a) * 255 / a, a);
            }
        }
        const bool covered = ink > qint64(255 * 0.25) * out.width() * out.height();
        drawingOpacity = covered ? 0.5 : 1.0;
        drawingInk = out.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    std::function<void()> onPoseChanged;
    std::function<void()> onSettled; // o dedo, a caneta ou o mouse soltou: hora de levar à página
    bool busy() const { return m_dragging || m_panning || m_twoFinger; }
    bool compact = false;            // janela pequena ao lado do desenho: sem legenda nem etiqueta
    QString modelPath;               // arquivo do modelo que está na tela

    // ---- Girar articulações (estilo Revoltech)
    int poseMode = 0;              // 0 = Puxar mãos e pés (alças), 1 = Girar articulações
    int selectedJoint = JShoulderR;
    bool jointLimits = true;       // limites anatômicos
    std::function<void()> onJointChanged; // o painel acompanha a junta escolhida e os valores

    // Desfazer / refazer da pose (o físico não entra: desfazer não desmancha o corpo)
    void pushUndo()
    {
        m_undo.push_back(pose);
        if (m_undo.size() > 60) m_undo.removeFirst();
        m_redo.clear();
    }
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    void undo()
    {
        if (m_undo.isEmpty()) return;
        m_redo.push_back(pose);
        PoseParams prev = m_undo.takeLast();
        prev.copyBodyFrom(pose);
        pose = prev;
        applyPoseAndUpload();
        notifyPose();
    }
    void redo()
    {
        if (m_redo.isEmpty()) return;
        m_undo.push_back(pose);
        PoseParams next = m_redo.takeLast();
        next.copyBodyFrom(pose);
        pose = next;
        applyPoseAndUpload();
        notifyPose();
    }
    void notifyPose()
    {
        if (onPoseChanged) onPoseChanged();
        if (onJointChanged) onJointChanged();
    }
    void selectJoint(int j)
    {
        if (j < 0 || j >= JCount) return;
        selectedJoint = j;
        update();
        if (onJointChanged) onJointChanged();
    }

    bool loadModel(const QString &path, const QString &displayTitle)
    {
        if (!model.loadFromGlb(path, displayTitle)) return false;
        modelPath = path;
        PoseParams fresh;
        fresh.copyBodyFrom(pose); // o físico escolhido vale para o modelo novo também
        pose = fresh;
        // Do masculino para o feminino a câmera e a lente ficam; do corpo para o busto, não
        const float h = model.bboxMax.y() - model.bboxMin.y();
        if (m_framedHeight < h * 0.75f || m_framedHeight > h * 1.33f) frameModel();
        if (model.skinned) model.applyPose(pose);
        guides.measure(model); // marcos medidos na bind-pose (com o físico), antes de posar
        model.shapeChanged = false;
        m_buffersDirty = true;
        m_vertsDirty = true;
        update();
        return true;
    }

    void frameModel()
    {
        m_handView = -1;
        const QVector3D center = (model.bboxMin + model.bboxMax) * 0.5f;
        const float h = qMax(0.2f, model.bboxMax.y() - model.bboxMin.y());
        target = QVector3D(center.x(), center.y(), center.z());
        dist = h * 1.95f * roomFor(h);
        yawDeg = 22.0f;
        pitchDeg = 8.0f;
        focalMm = 40.0f;
        fisheye = punch = rollDeg = 0.0f;
        m_framedHeight = h;
        update();
    }

    // Página estreita: a câmera se afasta até os braços abertos caberem na moldura
    float roomFor(float h) const
    {
        const float wide = qMax(model.bboxMax.x() - model.bboxMin.x(), h * 0.4f);
        return framed() ? qBound(1.0f, wide * 1.06f / (h * 1.17f * qMax(0.1f, pageAspect)), 2.5f) : 1.0f;
    }

    // Vira a câmera sem sair do lugar até o corpo ficar no meio, e depois muda só o corte, até ele
    // ocupar 'fill' da moldura. A perspectiva não muda: ela depende só de onde a câmera está.
    void fitToPage(float fill)
    {
        const float aspect = framed() ? pageAspect : float(width()) / qMax(1, height());
        const int step = qMax(1, model.gpuVerts.size() / 12000);
        for (int turn = 0; turn < 8; ++turn) {
            const Lens lens = makeLens(aspect);
            float left = 9.0f, right = -9.0f, low = 9.0f, high = -9.0f;
            for (int i = 0; i < model.gpuVerts.size(); i += step) {
                const VertexGpu &v = model.gpuVerts.at(i);
                const QVector3D c = lens.view.map(QVector3D(v.px, v.py, v.pz));
                const float ax = std::atan2(c.x(), -c.z()), ay = std::atan2(c.y(), std::hypot(c.x(), c.z()));
                left = qMin(left, ax); right = qMax(right, ax);
                low = qMin(low, ay); high = qMax(high, ay);
            }
            if (right < left) return;
            const float dx = std::tan(qBound(-1.2f, (left + right) * 0.5f, 1.2f)), dy = std::tan(qBound(-1.2f, (low + high) * 0.5f, 1.2f));
            const QVector3D look = (lens.ahead() + lens.right() * dx + lens.up() * dy).normalized();
            if (std::abs(look.y()) > 0.999f) break;
            yawDeg = qRadiansToDegrees(std::atan2(-look.x(), -look.z()));
            pitchDeg = qBound(-89.0f, float(qRadiansToDegrees(std::asin(-look.y()))), 89.0f);
            target = lens.camPos + look * dist;
        }
        const Lens lens = makeLens(aspect);
        const qreal w = 1000.0 * aspect, h = 1000.0;
        qreal reach = 0.001; // o quanto o corpo chega perto da borda: 1 = encosta
        for (const VertexGpu &v : model.gpuVerts) {
            bool ok = false;
            const QPointF px = lens.toPixel(QVector3D(v.px, v.py, v.pz), w, h, ok);
            if (ok) reach = qMax(reach, qMax(qAbs(px.x() / w - 0.5), qAbs(px.y() / h - 0.5)) * 2.0);
        }
        focalMm = qBound(kMinFocal, focalMm * float(fill / reach), kMaxFocal);
        update();
    }

    // Enquadramentos prontos, sempre na pose que está na tela
    enum Shot { ShotHero = 0, ShotGiant, ShotAbove, ShotDive, ShotFist, ShotHand, ShotFoot, ShotFace, ShotCount };
    void takeShot(Shot shot)
    {
        if (!model.valid) return;
        const float h = modelHeight();
        m_handView = -1;
        fisheye = punch = rollDeg = 0.0f;
        target = (model.bboxMin + model.bboxMax) * 0.5f;
        float half = h * 0.60f * roomFor(h);  // meia altura da moldura, na distância do alvo
        const bool body = model.skinned && model.rig.hasBodyRig();
        const QVector3D head = body ? model.nodeWorldPos(model.rig.head) : target + QVector3D(0.0f, h * 0.2f, 0.0f);
        const QVector3D pelvis = body ? model.nodeWorldPos(model.rig.pelvis) : target;
        const QVector3D chest = pelvis + (head - pelvis) * 0.62f;
        const auto aim = [&](float yaw, float pitch, float how, float hug) {
            yawDeg = yaw;
            pitchDeg = pitch;
            dist = h * 2.0f;
            focalMm = 12.0f * dist / half;
            punch = hug;
            setPerspective(how);
        };
        // Lente logo depois da mão ou do pé, um pouco fora da linha que sai do peito para não
        // esconder o rosto. O quadro fecha na ponta e na cabeça; o resto pode sair da página.
        const auto toward = [&](int node, int end, const QVector3D &from, float beyond, float size) {
            // o osso fica no punho ou no tornozelo; o meio da mão ou do pé, a caminho da ponta
            const QVector3D root = model.nodeWorldPos(node);
            const QVector3D tip = model.jointValid[end] ? (root + model.jointPivot[end]) * 0.5f : root, v = (tip - from).normalized();
            const float yr = std::atan2(v.x(), v.z()) + 0.14f;
            const float pr = qBound(-1.4f, std::asin(qBound(-1.0f, v.y(), 1.0f)) + 0.08f, 1.4f);
            const QVector3D eye = tip + QVector3D(std::sin(yr) * std::cos(pr), std::sin(pr), std::cos(yr) * std::cos(pr)) * h * beyond;
            const QVector3D toTip = (tip - eye).normalized(), toHead = (head - eye).normalized();
            const QVector3D look = (toTip + toHead).normalized();
            const float apart = std::acos(qBound(-1.0f, QVector3D::dotProduct(look, toTip), 1.0f));
            const float open = apart + qMax(std::atan(size / beyond), std::atan(h * 0.09f / qMax(0.01f, (head - eye).length())));
            dist = (from - eye).length();
            target = eye + look * dist;
            yawDeg = qRadiansToDegrees(std::atan2(-look.x(), -look.z()));
            pitchDeg = qBound(-89.0f, float(qRadiansToDegrees(std::asin(-look.y()))), 89.0f);
            focalMm = 12.0f * qBound(0.4f, framed() ? pageAspect : 1.0f, 1.0f) / std::tan(qBound(0.45f, open, 1.05f));
            punch = 0.15f;
            update();
        };
        const auto front = [&](int a, int b) { // o que estiver mais para a frente do corpo
            return model.nodeWorldPos(a).z() >= model.nodeWorldPos(b).z() ? a : b;
        };
        switch (shot) {
        case ShotHero: target = pelvis; aim(24.0f, -28.0f, 0.84f, 0.0f); fitToPage(0.95f); break;
        case ShotGiant: target = pelvis; aim(18.0f, -54.0f, 0.90f, 0.15f); fitToPage(0.97f); break;
        case ShotAbove: target = pelvis + (head - pelvis) * 0.5f; aim(26.0f, 44.0f, 0.86f, 0.0f); fitToPage(0.95f); break;
        case ShotDive: target = chest; aim(-20.0f, 66.0f, 0.88f, 0.2f); rollDeg = 14.0f; fitToPage(0.95f); break;
        case ShotFist:
        case ShotHand:
            if (body) {
                const bool left = shot == ShotHand && front(model.rig.handL, model.rig.handR) == model.rig.handL;
                toward(left ? model.rig.handL : model.rig.handR, fingerJoint(left, 2, 1), chest, 0.18f, 0.075f);
            }
            break;
        case ShotFoot:
            if (body) {
                const bool left = front(model.rig.footL, model.rig.footR) == model.rig.footL;
                toward(left ? model.rig.footL : model.rig.footR, left ? JToesL : JToesR, pelvis + (head - pelvis) * 0.3f, 0.27f, 0.12f);
            }
            break;
        case ShotFace:
        default:
            target = body ? head + QVector3D(0.0f, h * 0.035f, 0.0f) : target;
            half = body ? h * 0.115f : h * 0.55f;
            aim(16.0f, 6.0f, 0.95f, 0.0f);
            break;
        }
        update();
    }

    // Enquadramentos de olho de peixe: a lente só exagera o corpo com a câmera bem perto.
    enum FishShot { FishAbove = 0, FishBelow, FishFist, FishFace };
    void fishShot(FishShot shot)
    {
        if (!model.valid) return;
        const float h = qMax(0.2f, model.bboxMax.y() - model.bboxMin.y());
        const QVector3D mid = (model.bboxMin + model.bboxMax) * 0.5f;
        m_handView = -1;
        fisheye = 1.0f;
        punch = rollDeg = 0.0f;
        if (!model.skinned || !model.rig.hasBodyRig()) { // busto
            target = mid;
            yawDeg = shot == FishAbove ? 24.0f : 14.0f;
            pitchDeg = shot == FishAbove ? 50.0f : (shot == FishBelow ? -46.0f : 4.0f);
            focalMm = 12.0f;
            dist = h * 1.15f;
            update();
            return;
        }
        const QVector3D head = model.nodeWorldPos(model.rig.head);
        const QVector3D pelvis = model.nodeWorldPos(model.rig.pelvis);
        const QVector3D chest = pelvis + (head - pelvis) * 0.62f;
        if (shot == FishAbove) {
            target = pelvis + (head - pelvis) * 0.42f; yawDeg = 22.0f; pitchDeg = 56.0f; dist = h * 0.50f; focalMm = 14.0f;
        } else if (shot == FishBelow) {
            target = pelvis - QVector3D(0.0f, h * 0.07f, 0.0f); yawDeg = -24.0f; pitchDeg = -40.0f; dist = h * 0.56f; focalMm = 9.0f;
        } else if (shot == FishFace) {
            target = head + QVector3D(0.0f, h * 0.03f, 0.0f); yawDeg = 16.0f; pitchDeg = 14.0f; dist = h * 0.165f; focalMm = 9.0f;
        } else {
            // na linha do punho, um palmo à frente dele
            const QVector3D fist = model.nodeWorldPos(model.rig.handR);
            const QVector3D v = fist - chest;
            target = chest;
            yawDeg = qRadiansToDegrees(std::atan2(v.x(), v.z())) + 9.0f;
            pitchDeg = qBound(-60.0f, float(qRadiansToDegrees(std::asin(v.y() / qMax(0.01f, v.length())))) + 4.0f, 60.0f);
            dist = v.length() + h * 0.13f;
            focalMm = 11.0f;
        }
        update();
    }

    // Chega perto de uma mão, vista pelas costas e um pouco do lado do polegar (os dedos não se
    // tapam); showBody volta como estava
    bool closeOnHand() const { return m_handView >= 0; }
    int handView() const { return m_handView; }   // 0 = esquerda, 1 = direita, -1 = corpo
    bool showHand(bool left)
    {
        QVector3D along, across, inward;
        if (!model.valid || !model.skinned || !model.palmFrame(left, true, along, across, inward)) return false;
        if (m_handView < 0) m_bodyView = {yawDeg, pitchDeg, dist, focalMm, fisheye, punch, rollDeg, target};
        m_handView = left ? 0 : 1;
        const QVector3D wrist = model.nodeWorldPos(left ? model.rig.handL : model.rig.handR);
        const QVector3D knuckle = model.nodeWorldPos(left ? model.rig.fingersL[2][0] : model.rig.fingersR[2][0]);
        const float palm = qMax(0.04f, (knuckle - wrist).length());
        target = knuckle + along * palm * 0.1f;
        QVector3D from = across * 0.5f - inward * 0.8f;
        // costas da mão viradas para o corpo: olha pela palma, senão o corpo fica na frente
        QVector3D out = wrist - model.nodeWorldPos(model.rig.pelvis);
        out.setY(0.0f);
        if (QVector3D::dotProduct(from, out.normalized()) < -0.35f) from = across * 0.5f + inward * 0.8f;
        from.normalize();
        yawDeg = qRadiansToDegrees(std::atan2(from.x(), from.z()));
        pitchDeg = qBound(-70.0f, float(qRadiansToDegrees(std::asin(qBound(-1.0f, from.y(), 1.0f)))), 70.0f);
        fisheye = punch = rollDeg = 0.0f;
        focalMm = 50.0f;
        dist = qBound(0.25f, palm * 5.6f, 1.2f);
        update();
        return true;
    }
    void showBody()
    {
        if (m_handView < 0) return;
        m_handView = -1;
        yawDeg = m_bodyView.yaw; pitchDeg = m_bodyView.pitch; dist = m_bodyView.dist;
        focalMm = m_bodyView.focal; fisheye = m_bodyView.fisheye; target = m_bodyView.target;
        punch = m_bodyView.punch; rollDeg = m_bodyView.roll;
        update();
    }

    void applyPoseAndUpload()
    {
        pose.limitFingers = jointLimits;
        if (model.valid && model.skinned) {
            model.applyPose(pose);
            if (model.shapeChanged) {
                guides.measure(model); // as guias acompanham o físico novo
                model.shapeChanged = false;
            }
            m_vertsDirty = true;
        }
        update();
    }

    // Captura imagem limpa (sem alças IK) para mandar à Janela de Referência
    QImage captureCleanReference()
    {
        const bool prevHandles = showHandles, prevDrawing = showDrawing;
        const QRectF frame = frameRect();
        const bool crop = framed() && (showGrid || showDrawing);
        showHandles = false;
        showDrawing = false; // a página já está na tela; a referência é o modelo
        m_capturing = true;
        repaint();
        QImage img = grabFramebuffer();
        showHandles = prevHandles;
        showDrawing = prevDrawing;
        m_capturing = false;
        update();
        if (crop && !img.isNull()) {
            const qreal k = qreal(img.width()) / qMax(1, width());
            img = img.copy(QRectF(frame.topLeft() * k, frame.size() * k).toRect());
        }
        return img;
    }

    // Contorno de espessura igual, tirado da distância que o shader deixou no alfa: a borda do
    // corpo e onde um membro passa na frente do outro (dedos, braço sobre o tronco). Deixa o
    // alfa do corpo cheio.
    static QImage contours(QImage &body, qreal radius)
    {
        const int w = body.width(), h = body.height();
        QImage out(w, h, QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::transparent);
        const int step = 3; // dos 204 níveis da faixa: cerca de 3 cm num corpo inteiro
        const int r = qMax(0, qRound(radius));
        QVector<QRgb*> rows(h);
        for (int y = 0; y < h; ++y) rows[y] = reinterpret_cast<QRgb*>(out.scanLine(y));
        auto mark = [&](int cx, int cy) {
            for (int y = qMax(0, cy - r); y <= qMin(h - 1, cy + r); ++y)
                for (int x = qMax(0, cx - r); x <= qMin(w - 1, cx + r); ++x)
                    if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r + r) rows[y][x] = qRgb(0x24, 0x72, 0xd6);
        };
        for (int y = 0; y + 1 < h; ++y) {
            const QRgb *a = reinterpret_cast<const QRgb*>(body.constScanLine(y));
            const QRgb *b = reinterpret_cast<const QRgb*>(body.constScanLine(y + 1));
            for (int x = 0; x + 1 < w; ++x) {
                const int d = qAlpha(a[x]);
                if (qAbs(d - qAlpha(a[x + 1])) >= step || qAbs(d - qAlpha(b[x])) >= step) mark(x, y);
            }
        }
        for (int y = 0; y < h; ++y) {
            QRgb *row = reinterpret_cast<QRgb*>(body.scanLine(y));
            for (int x = 0; x < w; ++x) if (qAlpha(row[x])) row[x] |= 0xff000000u;
        }
        return out;
    }

    // ---- O modelo na página, igual ao que está na tela (cinza, tons, boneco), com o fundo
    // transparente e a borda lisa. Vem em pedaços já no tamanho do papel, só onde há corpo:
    // uma página de 7000 px não passa inteira pela memória nem perde nitidez.
    struct Piece {
        QPoint at;
        QImage image;
    };

    // Grade, guias e contorno têm traço de tela. No papel a grossura segue a altura da página, e
    // não o tamanho da vista: o estúdio e a janelinha fazem o mesmo desenho.
    static qreal paperZoom(int pageHeight) { return pageHeight / 480.0; }

    // retângulo da página que o corpo ocupa
    QRect bodyRect(const Lens &lens, const QSize &page) const
    {
        const QRect whole(QPoint(0, 0), page);
        qreal x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
        for (const VertexGpu &v : model.gpuVerts) {
            bool ok = false;
            const QPointF px = lens.toPixel(QVector3D(v.px, v.py, v.pz), page.width(), page.height(), ok);
            if (!ok) {
                if (lens.curved()) continue;
                return whole; // parte do corpo passa por trás da câmera
            }
            x0 = qMin(x0, px.x()); x1 = qMax(x1, px.x());
            y0 = qMin(y0, px.y()); y1 = qMax(y1, px.y());
        }
        if (x1 < x0) return QRect();
        const QRectF box(QPointF(qBound(-1e6, x0, 1e6), qBound(-1e6, y0, 1e6)), QPointF(qBound(-1e6, x1, 1e6), qBound(-1e6, y1, 1e6)));
        return box.toAlignedRect().adjusted(-3, -3, 3, 3) & whole;
    }

    QVector<Piece> captureModel(const QSize &page)
    {
        QVector<Piece> out;
        if (!m_glReady || !m_prog || !model.valid || page.isEmpty()) return out;
        if (renderStyle == StyleBlueLine) {
            const QImage draft = captureBlueDraft(page);
            if (!draft.isNull()) out.push_back({QPoint(0, 0), draft});
            return out;
        }
        const Lens lens = makeLens(float(page.width()) / page.height());
        const bool withGuides = showGuides && guidesInDraft;
        QRect box = bodyRect(lens, page);
        if (withGuides) {
            const int more = page.height() / 20;
            box = box.adjusted(-more, -more, more, more) & QRect(QPoint(0, 0), page);
        }
        if (box.isEmpty()) return out;

        makeCurrent();
        const int side = 1024;
        QOpenGLFramebufferObjectFormat many;
        many.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
        many.setSamples(4);
        std::unique_ptr<QOpenGLFramebufferObject> fbo(new QOpenGLFramebufferObject(QSize(side, side), many));
        // sem suavização na placa: desenha com o dobro do tamanho e reduz
        const int over = fbo->isValid() && fbo->format().samples() > 1 ? 1 : 2;
        if (over == 2) {
            fbo.reset(new QOpenGLFramebufferObject(QSize(side * 2, side * 2), QOpenGLFramebufferObject::CombinedDepthStencil));
        }
        std::unique_ptr<QOpenGLFramebufferObject> flat(over == 1 ? new QOpenGLFramebufferObject(QSize(side, side)) : nullptr);
        bool good = fbo->isValid() && (!flat || flat->isValid());
        for (int y = box.top(); good && y <= box.bottom(); y += side) {
            for (int x = box.left(); good && x <= box.right(); x += side) {
                const QSize part(qMin(side, box.right() + 1 - x), qMin(side, box.bottom() + 1 - y));
                good = fbo->bind();
                glViewport(0, 0, side * over, side * over);
                glDisable(GL_SCISSOR_TEST);
                glDisable(GL_BLEND);
                glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                const float sx = float(page.width()) / side, sy = float(page.height()) / side;
                drawMesh(lens, renderStyle, false, QVector2D(),
                         QVector4D(sx, sy, -1.0f + sx * (1.0f - 2.0f * x / page.width()),
                                   -1.0f + sy * (2.0f * (y + side) / page.height() - 1.0f)));
                if (flat) {
                    QOpenGLFramebufferObject::blitFramebuffer(flat.get(), fbo.get());
                    good = good && flat->bind();
                }
                QImage raw(side * over, side * over, QImage::Format_RGBA8888_Premultiplied);
                glPixelStorei(GL_PACK_ALIGNMENT, 4);
                glReadPixels(0, 0, raw.width(), raw.height(), GL_RGBA, GL_UNSIGNED_BYTE, raw.bits());
                QImage img = raw.mirrored();
                if (over == 2) img = img.scaled(side, side, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
                img = img.copy(QRect(QPoint(0, 0), part));
                if (withGuides) {
                    const qreal zoom = paperZoom(page.height());
                    QPainter p(&img);
                    p.setRenderHint(QPainter::Antialiasing, true);
                    p.translate(-x, -y);
                    p.scale(zoom, zoom);
                    p.setFont(font());
                    guides.paint(p, model, lens, qRound(page.width() / zoom), qRound(page.height() / zoom), guideFlags, true, true);
                }
                out.push_back({QPoint(x, y), img.convertToFormat(QImage::Format_ARGB32)});
            }
        }
        fbo.reset();
        flat.reset();
        glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());
        glViewport(0, 0, int(width() * devicePixelRatioF()), int(height() * devicePixelRatioF()));
        doneCurrent();
        update();
        if (!good) out.clear();
        return out;
    }

    // A grade de perspectiva sozinha, para a camada dela, também em pedaços
    QVector<Piece> captureGrid(const QSize &page) const
    {
        QVector<Piece> out;
        const int side = 1024;
        const Lens lens = makeLens(float(page.width()) / qMax(1, page.height()));
        const qreal zoom = paperZoom(page.height());
        for (int y = 0; y < page.height(); y += side) {
            for (int x = 0; x < page.width(); x += side) {
                QImage part(qMin(side, page.width() - x), qMin(side, page.height() - y), QImage::Format_ARGB32_Premultiplied);
                part.fill(Qt::transparent);
                QPainter p(&part);
                p.setRenderHint(QPainter::Antialiasing, true);
                p.translate(-x, -y);
                p.scale(zoom, zoom);
                m_grid.paint(p, lens, page.width() / zoom, page.height() / zoom, QColor(0x24, 0x72, 0xd6, 190), 0.55);
                p.end();
                out.push_back({QPoint(x, y), part.convertToFormat(QImage::Format_ARGB32)});
            }
        }
        return out;
    }

    // ---- Estado do estúdio: a camada 3D guarda isto no arquivo da página e abre de novo igual
    QJsonObject sceneToJson() const
    {
        const View v = {yawDeg, pitchDeg, dist, focalMm, fisheye, punch, rollDeg, target};
        QJsonObject cam;
        cam[QStringLiteral("giro")] = v.yaw;
        cam[QStringLiteral("altura")] = v.pitch;
        cam[QStringLiteral("distancia")] = v.dist;
        cam[QStringLiteral("lente")] = v.focal;
        cam[QStringLiteral("peixe")] = v.fisheye;
        cam[QStringLiteral("exagero")] = v.punch;
        cam[QStringLiteral("inclinacao")] = v.roll;
        cam[QStringLiteral("alvo")] = vec3Json(v.target);
        QJsonObject body;
        body[QStringLiteral("cabeca")] = pose.headScale;
        body[QStringLiteral("ombros")] = pose.shoulderScale;
        body[QStringLiteral("pernas")] = pose.legScale;
        body[QStringLiteral("musculo")] = pose.muscle;
        body[QStringLiteral("peito")] = pose.chest;
        body[QStringLiteral("cintura")] = pose.waist;
        body[QStringLiteral("quadril")] = pose.hip;
        QJsonObject o;
        o[QStringLiteral("versao")] = 1;
        o[QStringLiteral("camera")] = cam;
        o[QStringLiteral("pose")] = poseToJson(pose);
        o[QStringLiteral("corpo")] = body;
        o[QStringLiteral("luz")] = vec3Json(lightDir);
        o[QStringLiteral("contraluz")] = rimLight;
        o[QStringLiteral("estilo")] = int(renderStyle);
        o[QStringLiteral("limites")] = jointLimits;
        o[QStringLiteral("guias")] = showGuides;
        o[QStringLiteral("tiposDeGuia")] = guideFlags;
        o[QStringLiteral("guiasNaPagina")] = guidesInDraft;
        return o;
    }
    // O modelo já tem de estar carregado
    void sceneFromJson(const QJsonObject &o)
    {
        const QJsonObject cam = o.value(QStringLiteral("camera")).toObject();
        const auto num = [](const QJsonObject &from, const char *key, float def, float lo, float hi) {
            return qBound(lo, float(from.value(QLatin1String(key)).toDouble(def)), hi);
        };
        const QJsonObject body = o.value(QStringLiteral("corpo")).toObject();
        poseFromJson(o.value(QStringLiteral("pose")).toObject(), pose);
        pose.headScale = num(body, "cabeca", 1.0f, 0.5f, 2.0f);
        pose.shoulderScale = num(body, "ombros", 1.0f, 0.5f, 2.0f);
        pose.legScale = num(body, "pernas", 1.0f, 0.5f, 2.0f);
        pose.muscle = num(body, "musculo", 1.0f, 0.4f, 2.0f);
        pose.chest = num(body, "peito", 1.0f, 0.4f, 2.0f);
        pose.waist = num(body, "cintura", 1.0f, 0.4f, 2.0f);
        pose.hip = num(body, "quadril", 1.0f, 0.4f, 2.0f);
        m_undo.clear();
        m_redo.clear();
        jointLimits = o.value(QStringLiteral("limites")).toBool(true);
        applyPoseAndUpload();
        m_handView = -1;
        yawDeg = num(cam, "giro", 22.0f, -1e6f, 1e6f);
        pitchDeg = num(cam, "altura", 8.0f, -89.0f, 89.0f);
        dist = num(cam, "distancia", 3.2f, 0.12f, 60.0f);
        focalMm = num(cam, "lente", 40.0f, kMinFocal, kMaxFocal);
        fisheye = num(cam, "peixe", 0.0f, 0.0f, 1.0f);
        punch = num(cam, "exagero", 0.0f, 0.0f, 1.5f);
        rollDeg = num(cam, "inclinacao", 0.0f, -180.0f, 180.0f);
        target = jsonVec3(cam.value(QStringLiteral("alvo")));
        const QVector3D light = jsonVec3(o.value(QStringLiteral("luz")));
        if (light.length() > 0.1f) lightDir = light.normalized();
        rimLight = o.value(QStringLiteral("contraluz")).toBool(true);
        renderStyle = RenderStyle(qBound(0, o.value(QStringLiteral("estilo")).toInt(), 3));
        showGuides = o.value(QStringLiteral("guias")).toBool();
        guideFlags = o.value(QStringLiteral("tiposDeGuia")).toInt(GuideAll);
        guidesInDraft = o.value(QStringLiteral("guiasNaPagina")).toBool();
        update();
        notifyPose();
    }

    // Carimbo do rascunho azul, com fundo transparente. O corpo é desenhado de novo no tamanho
    // do papel (até 2600 px), não ampliado da tela.
    QImage captureBlueDraft(const QSize &targetSize)
    {
        if (!m_glReady || !m_prog || !targetSize.isValid()) return QImage();
        const Lens lens = pageLens();
        const float aspect = lens.aspect;
        const QSize fit = QSizeF(aspect * 1000.0, 1000.0).scaled(targetSize, Qt::KeepAspectRatio).toSize();
        QSize px = fit;
        if (qMax(px.width(), px.height()) > 2600) px.scale(2600, 2600, Qt::KeepAspectRatio);

        const float reach = (model.bboxMax - model.bboxMin).length() * 0.6f;
        const float middle = (lens.camPos - (model.bboxMin + model.bboxMax) * 0.5f).length();
        const float nearest = qMax(0.0f, middle - reach);
        const QVector2D depth(nearest, 1.0f / qMax(0.01f, middle + reach - nearest));

        makeCurrent();
        QImage body;
        while (body.isNull() && qMin(px.width(), px.height()) >= 64) {
            QOpenGLFramebufferObject fbo(px, QOpenGLFramebufferObject::CombinedDepthStencil);
            if (fbo.isValid() && fbo.bind()) {
                glViewport(0, 0, px.width(), px.height());
                glDisable(GL_SCISSOR_TEST);
                glDisable(GL_BLEND);
                glClearColor(0.985f, 0.98f, 0.965f, 0.0f); // alfa 0 onde não há corpo
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                // no estilo Boneco o rascunho leva as linhas de corte
                drawMesh(lens, StyleBlueLine, renderStyle == StyleDoll, depth);
                QImage raw(px, QImage::Format_RGBA8888);
                glPixelStorei(GL_PACK_ALIGNMENT, 4);
                glReadPixels(0, 0, px.width(), px.height(), GL_RGBA, GL_UNSIGNED_BYTE, raw.bits());
                fbo.release();
                body = raw.mirrored().convertToFormat(QImage::Format_ARGB32);
            } else {
                px /= 2; // placa sem memória para esse tamanho
            }
        }
        glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());
        glViewport(0, 0, int(width() * devicePixelRatioF()), int(height() * devicePixelRatioF()));
        doneCurrent();
        update();
        if (body.isNull()) return QImage();

        // As guias têm traço de tela; a escala engrossa na proporção do papel
        const qreal zoom = paperZoom(px.height());
        const QImage outline = contours(body, 0.42 * zoom);
        const QSizeF viewSize(px.width() / zoom, px.height() / zoom);
        auto toPage = [&](const QImage &img) {
            if (px == targetSize) return img;
            QImage out(targetSize, QImage::Format_ARGB32);
            out.fill(Qt::transparent);
            QPainter p(&out);
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            p.drawImage(QRect(QPoint((targetSize.width() - fit.width()) / 2, (targetSize.height() - fit.height()) / 2), fit), img);
            return out;
        };
        QImage fb(px, QImage::Format_ARGB32);
        fb.fill(QColor(251, 250, 246));
        {
            QPainter p(&fb);
            p.drawImage(0, 0, body);
            p.drawImage(0, 0, outline);
            if (showGuides && guidesInDraft && model.valid) {
                p.setRenderHint(QPainter::Antialiasing, true);
                p.scale(zoom, zoom);
                p.setFont(font());
                guides.paint(p, model, lens, qRound(viewSize.width()), qRound(viewSize.height()), guideFlags, true, true);
            }
        }
        // Converte fundo branco em transparência limpa (Non-Photo Blue #2472d6)
        for (int y = 0; y < fb.height(); ++y) {
            QRgb *row = reinterpret_cast<QRgb*>(fb.scanLine(y));
            for (int x = 0; x < fb.width(); ++x) {
                const int r = qRed(row[x]);
                const int g = qGreen(row[x]);
                const int b = qBlue(row[x]);
                const int darkness = 255 - qMin(r, qMin(g, b));
                const int alpha = qBound(0, (darkness - 12) * 2, 245);
                row[x] = (alpha < 6) ? qRgba(0, 0, 0, 0) : qRgba(0x24, 0x72, 0xd6, alpha);
            }
        }
        return toPage(fb);
    }

    // zoom: tamanho da moldura da página dentro do quadro pedido (a lente vale para a página)
    Lens makeLens(float aspect, float zoom = 1.0f) const
    {
        const float yr = qDegreesToRadians(yawDeg);
        const float pr = qDegreesToRadians(pitchDeg);
        Lens lens;
        lens.camPos = target + QVector3D(
            dist * std::sin(yr) * std::cos(pr),
            dist * std::sin(pr),
            dist * std::cos(yr) * std::cos(pr));
        lens.view.rotate(rollDeg, 0.0f, 0.0f, 1.0f);
        lens.view.lookAt(lens.camPos, target, QVector3D(0.0f, 1.0f, 0.0f));
        lens.scale = qBound(kMinFocal, focalMm, kMaxFocal) / 12.0f * zoom;
        lens.punch = qBound(0.0f, punch, 1.5f);
        lens.focus = dist;
        lens.aspect = aspect;
        lens.fish = qBound(0.0f, fisheye, 1.0f);
        QMatrix4x4 proj;
        proj.perspective(float(qRadiansToDegrees(2.0 * std::atan(1.0 / lens.scale))), aspect, qBound(0.005f, dist * 0.04f, 0.05f), dist + 30.0f);
        lens.mvp = proj * lens.view;
        return lens;
    }
    Lens viewLens() const
    {
        return makeLens(float(width()) / qMax(1.0f, float(height())), float(frameRect().height() / qMax(1, height())));
    }
    Lens pageLens() const { return framed() ? makeLens(pageAspect) : viewLens(); }

    // ---- Perspectiva: a câmera chega perto e a lente abre junto, então o modelo fica do mesmo
    // tamanho na página e só a perspectiva muda. 0 = de muito longe (quase sem perspectiva);
    // 1 = a lente encosta no que estiver mais perto dela.
    float nearestDist() const
    {
        const float yr = qDegreesToRadians(yawDeg), pr = qDegreesToRadians(pitchDeg);
        const QVector3D dir(std::sin(yr) * std::cos(pr), std::sin(pr), std::cos(yr) * std::cos(pr));
        float reach = 0.0f;
        for (const VertexGpu &v : model.gpuVerts) {
            reach = qMax(reach, QVector3D::dotProduct(QVector3D(v.px, v.py, v.pz) - target, dir));
        }
        return qMax(0.12f, reach + modelHeight() * 0.05f);
    }
    float modelHeight() const { return qMax(0.2f, model.bboxMax.y() - model.bboxMin.y()); }
    float farthestDist() const { return modelHeight() * 14.0f; }
    float perspective() const
    {
        const float a = farthestDist(), b = qMin(nearestDist(), a * 0.5f);
        return qBound(0.0f, std::log(a / qMax(0.01f, dist)) / std::log(a / b), 1.0f);
    }
    void setPerspective(float t)
    {
        const float a = farthestDist(), b = qMin(nearestDist(), a * 0.5f);
        moveCamera(a * std::pow(b / a, qBound(0.0f, t, 1.0f)));
    }
    // Numa janela pequena, chega perto do corpo em vez de mostrar a página inteira. Só a tela
    // muda: a câmera e o que vai para o papel são os mesmos.
    void lookCloser()
    {
        closeUp = 1.0;
        const QSizeF frame = frameRect().size();
        const QRectF body = bodyRect(makeLens(framed() ? pageAspect : float(frame.width() / frame.height())), QSize(1000, qMax(1, qRound(1000.0 * frame.height() / frame.width()))));
        const qreal k = 1000.0 / frame.width();
        const qreal halfW = qMax(qAbs(body.left() - 500.0), qAbs(body.right() - 500.0)) / k;
        const qreal halfH = qMax(qAbs(body.top() - 500.0 / frame.width() * frame.height()), qAbs(body.bottom() - 500.0 / frame.width() * frame.height())) / k;
        if (!body.isEmpty()) closeUp = qBound(1.0, qMin(width() * 0.46 / qMax(1.0, halfW), height() * 0.46 / qMax(1.0, halfH)), 5.0);
        update();
    }
    // Aproximar com os dedos ou a roda muda só o tamanho na página; a perspectiva é do controle dela
    void zoomBy(float factor)
    {
        focalMm = qBound(kMinFocal, focalMm * factor, kMaxFocal);
        update();
    }
    // muda a distância sem mudar o tamanho do que está na altura do alvo
    void moveCamera(float newDist)
    {
        const float perMeter = focalMm / qMax(0.01f, dist);
        dist = newDist;
        focalMm = qBound(kMinFocal, perMeter * dist, kMaxFocal);
        update();
    }

protected:
    void initializeGL() override
    {
        initializeOpenGLFunctions();
        glEnable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);

        const char *vsSrc =
            "#ifdef GL_ES\nprecision highp float;\n#endif\n"
            "attribute vec3 aPos;\n"
            "attribute vec3 aNorm;\n"
            "attribute vec4 aCutD;\n"
            "attribute vec4 aCutA;\n"
            "uniform mat4 uMvp;\n"
            "uniform mat4 uView;\n"
            "uniform vec3 uLens;\n" // escala, proporção do quadro, olho de peixe
            "uniform vec3 uCamPos;\n"
            "uniform vec2 uPunch;\n" // exagero mangá e a distância do alvo
            "uniform vec4 uTile;\n"  // pedaço da página: escala e deslocamento do quadro
            "float grow(float depth) {\n"
            "  return uPunch.x < 0.005 ? 1.0 : pow(clamp(uPunch.y / max(depth, 0.02), 0.15, 6.0), uPunch.x);\n"
            "}\n"
            "varying float vBehind;\n"
            "varying float vDist;\n"
            "varying vec3 vNorm;\n"
            "varying vec3 vView;\n"
            "varying vec4 vCutD;\n"
            "varying vec4 vCutA;\n"
            "void main() {\n"
            "  vBehind = 0.0;\n"
            "  vDist = length(uCamPos - aPos);\n"
            "  if (uLens.z > 0.005) {\n"
            "    // Olho de peixe: a mesma conta de Lens::camToPixel\n"
            "    vec3 c = (uView * vec4(aPos, 1.0)).xyz;\n"
            "    float r = max(length(c.xy), 1e-6);\n"
            "    float theta = atan(r, -c.z);\n"
            "    float straight = theta < 1.55 ? min(tan(theta), 4.2) : 4.2;\n"
            "    vec2 p = c.xy * (mix(straight, 1.12 * theta, uLens.z) / r * uLens.x * grow(length(c)));\n"
            "    gl_Position = vec4(p.x / uLens.y, p.y, length(c) / 40.0 - 1.0, 1.0);\n"
            "    vBehind = theta - 2.6;\n"
            "  } else {\n"
            "    gl_Position = uMvp * vec4(aPos, 1.0);\n"
            "    gl_Position.xy *= grow(gl_Position.w);\n"
            "  }\n"
            "  gl_Position.xy = gl_Position.xy * uTile.xy + uTile.zw * gl_Position.w;\n"
            "  vNorm = normalize(aNorm);\n"
            "  vView = normalize(uCamPos - aPos);\n"
            "  vCutD = aCutD;\n"
            "  vCutA = aCutA;\n"
            "}\n";

        const char *fsSrc =
            "#ifdef GL_ES\nprecision mediump float;\n#endif\n"
            "varying vec3 vNorm;\n"
            "varying vec3 vView;\n"
            "varying vec4 vCutD;\n"
            "varying vec4 vCutA;\n"
            "uniform vec3 uLight;\n"
            "uniform float uRim;\n"
            "uniform int uStyle;\n"
            "uniform float uCuts;\n"
            "uniform vec2 uDepth;\n" // carimbo: distância mínima e 1/faixa; 0 na tela
            "varying float vBehind;\n"
            "varying float vDist;\n"
            "void main() {\n"
            "  if (vBehind > 0.0) discard;\n"
            "  vec3 N = normalize(vNorm);\n"
            "  vec3 V = normalize(vView);\n"
            "  // Dentro de uma dobra apertada aparece o avesso da pele: fica na sombra, como um vinco\n"
            "  float inside = smoothstep(0.1, 0.4, -dot(N, V));\n"
            "  if (dot(N, V) < 0.0) N = -N;\n"
            "  vec3 L = normalize(uLight);\n"
            "  float ndl = max(dot(N, L), 0.0) * (1.0 - inside);\n"
            "  float ndv = clamp(dot(N, V), 0.0, 1.0);\n"
            "  float rim = uRim * pow(1.0 - ndv, 2.8) * max(0.25, -dot(N, L) * 0.5 + 0.5);\n"
            "  // Boneco articulado: sulco largo e linha fina onde a distância ao corte passa por zero\n"
            "  vec4 cd = vCutD * 1000.0;\n"
            "  vec4 ca = clamp(vCutA, 0.0, 1.0) * uCuts;\n"
            "  vec4 g4 = exp(-(cd / 4.5) * (cd / 4.5)) * ca;\n"
            "  vec4 s4 = exp(-(cd / 1.1) * (cd / 1.1)) * ca;\n"
            "  float groove = max(max(g4.x, g4.y), max(g4.z, g4.w));\n"
            "  float seam = max(max(s4.x, s4.y), max(s4.z, s4.w));\n"
            "  if (uStyle == 2) {\n"
            "    // Linha azul (silhueta + quebra de plano)\n"
            "    float edge = 1.0 - smoothstep(0.14, 0.34, ndv);\n"
            "    float crease = (1.0 - smoothstep(0.0, 0.12, abs(ndl - 0.18))) * 0.45;\n"
            "    float ink = clamp(edge + crease + seam * 0.85, 0.0, 1.0);\n"
            "    vec3 col = mix(vec3(0.985, 0.98, 0.965), vec3(0.14, 0.45, 0.84), ink);\n"
            "    gl_FragColor = vec4(col, uDepth.y > 0.0 ? clamp(0.2 + 0.8 * (vDist - uDepth.x) * uDepth.y, 0.2, 1.0) : 1.0);\n"
            "    return;\n"
            "  }\n"
            "  if (uStyle == 1) {\n"
            "    // 3 Tons de Mangá (cel-shading nítido)\n"
            "    float tone = (ndl > 0.52) ? 0.94 : ((ndl > 0.16) ? 0.66 : 0.36);\n"
            "    tone = clamp(tone + rim * 0.35, 0.0, 1.0);\n"
            "    float sil = 1.0 - smoothstep(0.12, 0.24, ndv);\n"
            "    vec3 col = mix(vec3(tone, tone * 0.99, tone * 0.96), vec3(0.14, 0.14, 0.16), sil * 0.78);\n"
            "    gl_FragColor = vec4(col, 1.0);\n"
            "    return;\n"
            "  }\n"
            "  // Argila suave (studio clay)\n"
            "  float hemi = 0.22 + 0.16 * (N.y * 0.5 + 0.5);\n"
            "  float diff = ndl * 0.76;\n"
            "  float val = clamp(hemi + diff + rim * 0.42, 0.0, 1.0);\n"
            "  vec3 col = vec3(val * 0.94, val * 0.92, val * 0.89);\n"
            "  col *= (1.0 - 0.55 * groove) * (1.0 - 0.5 * inside);\n"
            "  col = mix(col, vec3(0.10, 0.09, 0.08), seam * 0.85);\n"
            "  gl_FragColor = vec4(col, 1.0);\n"
            "}\n";

        m_prog = new QOpenGLShaderProgram(this);
        m_prog->addShaderFromSourceCode(QOpenGLShader::Vertex, vsSrc);
        m_prog->addShaderFromSourceCode(QOpenGLShader::Fragment, fsSrc);
        m_prog->link();

        m_vbo.create();
        m_ebo.create();
        m_glReady = true;
    }

    // depth: no carimbo, guarda a distância de cada ponto no alfa (ver contours)
    void drawMesh(const Lens &lens, RenderStyle style, bool draftCuts, const QVector2D &depth = QVector2D(),
                  const QVector4D &tile = QVector4D(1.0f, 1.0f, 0.0f, 0.0f))
    {
        if (!model.valid || model.gpuVerts.isEmpty()) return;
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        if (m_buffersDirty) {
            m_vbo.bind();
            m_vbo.allocate(model.gpuVerts.constData(), model.gpuVerts.size() * int(sizeof(VertexGpu)));
            m_ebo.bind();
            if (model.useU16Indices) {
                m_ebo.allocate(model.indices16.constData(), model.indices16.size() * int(sizeof(uint16_t)));
            } else {
                m_ebo.allocate(model.indices32.constData(), model.indices32.size() * int(sizeof(uint32_t)));
            }
            m_buffersDirty = false;
            m_vertsDirty = false;
        } else if (m_vertsDirty) {
            m_vbo.bind();
            m_vbo.write(0, model.gpuVerts.constData(), model.gpuVerts.size() * int(sizeof(VertexGpu)));
            m_vertsDirty = false;
        }

        m_prog->bind();
        m_vbo.bind();
        m_ebo.bind();

        const QVector3D camF = lens.ahead(), camR = lens.right(), camU = lens.up();
        const QVector3D worldLight = (camR * lightDir.x() + camU * lightDir.y() - camF * lightDir.z()).normalized();

        m_prog->setUniformValue("uMvp", lens.mvp);
        m_prog->setUniformValue("uView", lens.view);
        m_prog->setUniformValue("uLens", QVector3D(lens.scale, lens.aspect, lens.fish));
        m_prog->setUniformValue("uCamPos", lens.camPos);
        m_prog->setUniformValue("uPunch", QVector2D(lens.punch, lens.focus));
        m_prog->setUniformValue("uTile", tile);
        m_prog->setUniformValue("uDepth", depth);
        m_prog->setUniformValue("uLight", worldLight);
        m_prog->setUniformValue("uRim", rimLight ? 1.0f : 0.0f);
        // O shader trata o Boneco como Argila com os cortes ligados
        const bool doll = (style == StyleDoll);
        m_prog->setUniformValue("uStyle", doll ? int(StyleClay) : int(style));
        m_prog->setUniformValue("uCuts", (doll || draftCuts) ? 1.0f : 0.0f);

        const int posLoc = m_prog->attributeLocation("aPos");
        const int normLoc = m_prog->attributeLocation("aNorm");
        const int cutDLoc = m_prog->attributeLocation("aCutD");
        const int cutALoc = m_prog->attributeLocation("aCutA");
        m_prog->enableAttributeArray(posLoc);
        m_prog->enableAttributeArray(normLoc);
        m_prog->setAttributeBuffer(posLoc, GL_FLOAT, 0, 3, sizeof(VertexGpu));
        m_prog->setAttributeBuffer(normLoc, GL_FLOAT, 3 * sizeof(float), 3, sizeof(VertexGpu));
        if (cutDLoc >= 0) {
            m_prog->enableAttributeArray(cutDLoc);
            m_prog->setAttributeBuffer(cutDLoc, GL_FLOAT, 6 * sizeof(float), 4, sizeof(VertexGpu));
        }
        if (cutALoc >= 0) {
            m_prog->enableAttributeArray(cutALoc);
            m_prog->setAttributeBuffer(cutALoc, GL_FLOAT, 10 * sizeof(float), 4, sizeof(VertexGpu));
        }

        if (model.useU16Indices) {
            glDrawElements(GL_TRIANGLES, model.indices16.size(), GL_UNSIGNED_SHORT, nullptr);
        } else {
            glDrawElements(GL_TRIANGLES, model.indices32.size(), GL_UNSIGNED_INT, nullptr);
        }

        m_prog->disableAttributeArray(posLoc);
        m_prog->disableAttributeArray(normLoc);
        if (cutDLoc >= 0) m_prog->disableAttributeArray(cutDLoc);
        if (cutALoc >= 0) m_prog->disableAttributeArray(cutALoc);
        m_ebo.release();
        m_vbo.release();
        m_prog->release();
    }

    void resizeGL(int, int) override { if (compact) lookCloser(); }

    void paintGL() override
    {
        if (!m_glReady || !m_prog) return;
        const Lens lens = viewLens();
        const NanquimTheme::Palette &pal = NanquimTheme::palette();
        const bool lightBg = renderStyle == StyleBlueLine || showDrawing;
        const QRectF frame = frameRect();
        const QColor paper = QColor::fromRgbF(0.985, 0.98, 0.965);
        const QColor back = lightBg ? paper : pal.bg;
        glClearColor(float(back.redF()), float(back.greenF()), float(back.blueF()), 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        m_grid.center = QVector3D((model.bboxMin.x() + model.bboxMax.x()) * 0.5f, model.bboxMin.y(), (model.bboxMin.z() + model.bboxMax.z()) * 0.5f);
        m_grid.cell = qMax(0.02f, (model.bboxMax.y() - model.bboxMin.y()) * 0.25f);
        if (showGrid && model.valid) {
            QPainter under(this); // atrás do corpo
            under.setRenderHint(QPainter::Antialiasing, true);
            QColor line = lightBg ? QColor(0x24, 0x72, 0xd6) : accentLight();
            line.setAlpha(lightBg ? 200 : 135);
            m_grid.paint(under, lens, width(), height(), line);
            under.end();
            glDisable(GL_BLEND);
            glDisable(GL_SCISSOR_TEST);
            glDisable(GL_STENCIL_TEST);
            glClear(GL_DEPTH_BUFFER_BIT);
        }
        drawMesh(lens, renderStyle, false);

        // Desenha as 7 alças IK limpas e badge por cima com QPainter
        glDisable(GL_DEPTH_TEST);
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);

        if (showDrawing && !drawingInk.isNull()) {
            g.setRenderHint(QPainter::SmoothPixmapTransform, true);
            g.setOpacity(drawingOpacity);
            g.drawImage(frame, drawingInk);
            g.setOpacity(1.0);
        }
        if (showGuides && model.valid) {
            guides.paint(g, model, lens, width(), height(), guideFlags, lightBg, false);
        }
        if (framed() && !m_capturing) {
            // Moldura da página: fora dela nada vai para o papel
            QPainterPath out;
            out.addRect(QRectF(rect()));
            QPainterPath in;
            in.addRect(frame);
            QColor shade = pal.bg;
            shade.setAlpha(lightBg ? 235 : (showGrid ? 190 : 120));
            g.fillPath(out.subtracted(in), shade);
            g.setPen(QPen(pal.line, 1.5));
            g.setBrush(Qt::NoBrush);
            g.drawRect(frame);
        }

        for (int j = 0; j < JCount; ++j) m_jointScreen[j] = QPointF(-9999, -9999);
        for (int k = 0; k < 3; ++k) m_ringPts[k].clear();
        const bool jointsOn = showHandles && poseMode == 1 && model.valid && model.skinned
            && !model.jointGroup.isEmpty();
        if (jointsOn) paintJoints(g, lens);

        if (showHandles && poseMode == 0 && model.valid && model.skinned && model.rig.hasBodyRig()) {
            const int nodeIds[HCount] = {
                model.rig.head,
                model.rig.spines.isEmpty() ? model.rig.pelvis : model.rig.spines.last(),
                model.rig.pelvis,
                model.rig.handL,
                model.rig.handR,
                model.rig.footL,
                model.rig.footR
            };
            for (int i = 0; i < HCount; ++i) {
                bool ok = false;
                QVector3D wp = model.nodeWorldPos(nodeIds[i]);
                if (i == HHead) wp += QVector3D(0.0f, 0.14f, 0.0f);
                const QPointF sp = lens.toPixel(wp, width(), height(), ok);
                m_handleScreen[i] = ok ? sp : QPointF(-9999, -9999);
                if (!ok) continue;

                const bool sel = (i == selectedHandle);
                const qreal r = (sel ? 10.5 : 7.5) * (compact ? 0.7 : 1.0);
                g.setPen(QPen(QColor(0, 0, 0, 150), 3.0));
                g.setBrush(Qt::NoBrush);
                g.drawEllipse(sp, r + 1.5, r + 1.5);
                g.setPen(QPen(Qt::white, sel ? 2.4 : 1.6));
                g.setBrush(sel ? pal.accentLight : QColor(0x2e, 0x35, 0x42, 210));
                g.drawEllipse(sp, r, r);
            }
        }

        if (showHandles && jointsOn) {
            if (!closeOnHand() && !compact) paintJointLegend(g);
        } else if (showHandles && !compact) {
            const QString badge = model.valid
                ? QStringLiteral("%1 · Lente %2 mm%3%4")
                    .arg(model.title)
                    .arg(qRound(focalMm))
                    .arg((punch > 0.02f ? QStringLiteral(" · Exagero %1%").arg(qRound(punch / 1.5f * 100.0f)) : QString())
                         + (fisheye > 0.02f ? QStringLiteral(" · Peixe %1%").arg(qRound(fisheye * 100.0f)) : QString()))
                    .arg(fisheye > 0.02f || punch > 0.02f ? QString() : model.skinned ? QStringLiteral(" · Puxe uma alça ou gire fora") : QStringLiteral(" · Arraste para girar"))
                : QStringLiteral("Nenhum modelo carregado (toque em Abrir .glb)");
            QFont f = font();
            f.setPixelSize(12);
            f.setWeight(QFont::DemiBold);
            g.setFont(f);
            const int tw = QFontMetrics(f).horizontalAdvance(badge) + 22;
            const QRectF pill(12, height() - 36, qMin(tw, width() - 24), 26);
            QColor bg = pal.surface;
            bg.setAlpha(228);
            g.setPen(QPen(pal.line, 1.0));
            g.setBrush(bg);
            g.drawRoundedRect(pill, 6, 6);
            g.setPen(QColor(0xee, 0xea, 0xe0));
            g.drawText(pill, Qt::AlignCenter, badge);
        }
        g.end();
    }

    int hitTestHandle(const QPointF &pt) const
    {
        if (!showHandles || !model.skinned) return -1;
        int best = -1;
        double bestD = 28.0;
        for (int i = 0; i < HCount; ++i) {
            const double d = QLineF(pt, m_handleScreen[i]).length();
            if (d < bestD) { bestD = d; best = i; }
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
                    m_draggingHandle = -1;
                    m_lastTouchCenter = c0;
                    m_lastTouchSpan = qMax(12.0, span);
                } else {
                    const QPointF d = c0 - m_lastTouchCenter;
                    m_lastTouchCenter = c0;
                    if (span > 12.0 && m_lastTouchSpan > 12.0) {
                        zoomBy(float(span / m_lastTouchSpan));
                        m_lastTouchSpan = span;
                    }
                    pan(d);
                }
                if (e->type() == QEvent::TouchEnd) {
                    m_twoFinger = false;
                    if (onSettled) onSettled();
                }
                e->accept();
                return true;
            }
            if (e->type() == QEvent::TouchEnd) {
                const bool pinched = m_twoFinger;
                m_twoFinger = false;
                if (pinched && onSettled) onSettled();
            }
        }
        return QOpenGLWidget::event(e);
    }

    // Move o modelo no quadro: dois dedos no tablet, botão direito ou do meio no PC
    void pan(const QPointF &d)
    {
        const Lens lens = viewLens();
        const float panS = lens.metersPerPixel(target, height());
        target += -lens.right() * float(d.x() * panS) + lens.up() * float(d.y() * panS);
        update();
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (m_twoFinger) return;
        if (e->button() == Qt::RightButton || e->button() == Qt::MiddleButton) {
            m_lastPos = e->pos();
            m_panning = true;
            e->accept();
            return;
        }
        if (e->button() != Qt::LeftButton) return;
        m_lastPos = e->pos();
        m_dragging = true;
        m_draggingHandle = -1;
        m_draggingRing = -1;
        if (poseMode == 1) {
            // Ponto de junta tem prioridade quando o toque cai bem em cima dele
            const int jt = hitTestJoint(e->pos());
            const int ring = hitTestRing(e->pos());
            if (jt >= 0 && (ring < 0 || QLineF(e->pos(), m_jointScreen[jt]).length() < 13.0)) {
                if (jt != selectedJoint) selectJoint(jt);
                m_dragging = false; // tocar no ponto só escolhe
                e->accept();
                return;
            }
            if (ring >= 0) {
                pushUndo();
                m_draggingRing = ring;
                m_ringCenter = m_jointScreen[selectedJoint];
                m_ringLastAngle = std::atan2(-(e->pos().y() - m_ringCenter.y()), e->pos().x() - m_ringCenter.x());
                e->accept();
                return;
            }
        } else {
            m_draggingHandle = hitTestHandle(e->pos());
            if (m_draggingHandle >= 0) {
                pushUndo();
                selectedHandle = m_draggingHandle;
                update();
                if (onPoseChanged) onPoseChanged();
            }
        }
        e->accept();
    }

    int hitTestJoint(const QPointF &pt) const
    {
        int best = -1;
        double bestD = 24.0;
        for (int j = 0; j < JCount; ++j) {
            const double d = QLineF(pt, m_jointScreen[j]).length();
            if (d < bestD) { bestD = d; best = j; }
        }
        return best;
    }

    int hitTestRing(const QPointF &pt) const
    {
        int best = -1;
        double bestD = 16.0;
        for (int k = 0; k < 3; ++k) {
            const QVector<QPointF> &r = m_ringPts[k];
            for (int i = 0; i + 1 < r.size(); ++i) {
                // distância do ponto ao segmento
                const QPointF a = r[i], b = r[i + 1];
                const QPointF ab = b - a;
                const double len2 = ab.x() * ab.x() + ab.y() * ab.y();
                double t = len2 > 1e-9 ? ((pt.x() - a.x()) * ab.x() + (pt.y() - a.y()) * ab.y()) / len2 : 0.0;
                t = qBound(0.0, t, 1.0);
                const double d = QLineF(pt, a + ab * t).length();
                if (d < bestD) { bestD = d; best = k; }
            }
        }
        return best;
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_panning && !m_twoFinger) {
            pan(e->pos() - m_lastPos);
            m_lastPos = e->pos();
            e->accept();
            return;
        }
        if (!m_dragging || m_twoFinger) return;
        const QPointF d = e->pos() - m_lastPos;
        m_lastPos = e->pos();

        if (m_draggingRing >= 0 && model.skinned && selectedJoint >= 0) {
            dragRing(e->pos(), d);
            e->accept();
            return;
        }

        if (m_draggingHandle >= 0 && model.skinned) {
            // a alça anda junto com o dedo, em qualquer lente e distância
            const Lens lens = viewLens();
            const int limb[HCount] = {-1, -1, model.rig.pelvis, model.rig.handL, model.rig.handR, model.rig.footL, model.rig.footR};
            const int held = limb[m_draggingHandle];
            const float moveScale = lens.metersPerPixel(held >= 0 ? model.nodeWorldPos(held) : target, height());
            const QVector3D worldDelta = lens.right() * float(d.x() * moveScale) - lens.up() * float(d.y() * moveScale);

            if (m_draggingHandle == HHandL) {
                pose.handOffsetL += worldDelta;
            } else if (m_draggingHandle == HHandR) {
                pose.handOffsetR += worldDelta;
            } else if (m_draggingHandle == HFootL) {
                pose.footOffsetL += worldDelta;
            } else if (m_draggingHandle == HFootR) {
                pose.footOffsetR += worldDelta;
            } else if (m_draggingHandle == HHead) {
                pose.headRot.setX(qBound(-65.0f, pose.headRot.x() + float(d.x() * 0.45), 65.0f));
                pose.headRot.setY(qBound(-55.0f, pose.headRot.y() + float(d.y() * 0.45), 55.0f));
            } else if (m_draggingHandle == HChest) {
                pose.chestRot.setX(qBound(-65.0f, pose.chestRot.x() + float(d.x() * 0.40), 65.0f));
                pose.chestRot.setY(qBound(-45.0f, pose.chestRot.y() + float(d.y() * 0.35), 55.0f));
            } else if (m_draggingHandle == HPelvis) {
                pose.pelvisRot.setX(qBound(-75.0f, pose.pelvisRot.x() + float(d.x() * 0.45), 75.0f));
                pose.pelvisShift.setY(qBound(-0.55f, pose.pelvisShift.y() - float(d.y() * moveScale), 0.25f));
            }
            applyPoseAndUpload();
            if (onPoseChanged) onPoseChanged();
            e->accept();
            return;
        }

        // Fora das alças: gira a câmera ao redor do modelo
        yawDeg -= float(d.x() * 0.45);
        pitchDeg = qBound(-89.0f, pitchDeg + float(d.y() * 0.35), 89.0f);
        update();
        e->accept();
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        m_panning = false;
        m_dragging = false;
        m_draggingHandle = -1;
        m_draggingRing = -1;
        e->accept();
        if (onSettled) onSettled();
    }

    void wheelEvent(QWheelEvent *e) override
    {
        zoomBy(e->angleDelta().y() > 0 ? 1.12f : 0.89f);
        e->accept();
        if (onSettled) onSettled();
    }

private:
    // Cores dos três eixos (as mesmas dos controles do painel)
    static QColor axisColor(int k)
    {
        static const QColor c[3] = {QColor(0xe3, 0x70, 0x5f), QColor(0x86, 0xc6, 0x6f), QColor(0x5e, 0x9f, 0xe3)};
        return c[qBound(0, k, 2)];
    }
    static QColor jointColor(int j)
    {
        if (jointOnCenter(j)) return QColor(0xf1, 0xed, 0xe4); // centro
        if (jointOnLeft(j)) return leftSideColor();            // esquerdo
        return QColor(0xe6, 0xb4, 0x5a);                       // direito
    }

    void paintJoints(QPainter &g, const Lens &lens)
    {
        const QVector3D camPos = lens.camPos;
        bool ok = false;
        float depth[JCount];
        for (int j = 0; j < JCount; ++j) {
            depth[j] = 0.0f;
            if (!model.jointValid[j]) continue;
            const QPointF sp = lens.toPixel(model.jointPivot[j], width(), height(), ok);
            if (!ok) continue;
            m_jointScreen[j] = sp;
            depth[j] = (model.jointPivot[j] - camPos).length();
        }
        // De longe, os pontos dos dedos virariam um borrão em cima do punho: aparecem ao chegar perto
        for (int left = 0; left < 2; ++left) {
            const QPointF w = m_jointScreen[left ? JWristL : JWristR];
            const QPointF k = m_jointScreen[fingerJoint(left != 0, 2, 0)];
            const bool readable = w.x() > -9000 && k.x() > -9000 && QLineF(w, k).length() > 90.0;
            for (int i = 0; i < 15 && !readable; ++i) {
                const int j = fingerJoint(left != 0, 0, 0) + i;
                if (j != selectedJoint) m_jointScreen[j] = QPointF(-9999, -9999);
            }
            // de perto, só a mão escolhida: os pontos do corpo atrás dela atrapalham o toque
            for (int j = 0; j < JCount && readable && m_handView == 1 - left; ++j) {
                const bool mine = isFingerJoint(j) ? jointOnLeft(j) == (left != 0) : j == (left ? JWristL : JWristR);
                if (!mine) m_jointScreen[j] = QPointF(-9999, -9999);
            }
        }

        // Esqueleto fino ligando as juntas (ajuda a ler a pose)
        QColor bone = accentMix(QColor(255, 255, 255), 0.72);
        bone.setAlpha(90);
        g.setPen(QPen(bone, 2.0));
        for (int j = 0; j < JCount; ++j) {
            const int pj = jointParent(j);
            if (pj < 0 || m_jointScreen[j].x() < -9000 || m_jointScreen[pj].x() < -9000) continue;
            g.drawLine(m_jointScreen[pj], m_jointScreen[j]);
        }

        // Anéis de giro da junta escolhida: metade de trás mais apagada
        const int sj = selectedJoint;
        if (sj >= 0 && sj < JCount && model.jointValid[sj] && m_jointScreen[sj].x() > -9000) {
            const QVector3D P = model.jointPivot[sj];
            const float rad = jointRingRadius(sj);
            const float pivotDepth = (P - camPos).length();
            const PoseJointInfo &ji = kPoseJoints[sj];
            for (int k = 0; k < 3; ++k) {
                if (ji.lim[k][0] == 0.0f && ji.lim[k][1] == 0.0f) continue; // eixo travado
                const QVector3D ax = model.jointAxis[sj][k];
                QVector3D a = QVector3D::crossProduct(ax, std::abs(ax.y()) < 0.9f ? QVector3D(0, 1, 0) : QVector3D(1, 0, 0)).normalized();
                const QVector3D b = QVector3D::crossProduct(ax, a);
                QVector<QPointF> pts;
                QVector<bool> front;
                const int N = 72;
                for (int i = 0; i <= N; ++i) {
                    const float t = float(i) * 6.2831853f / N;
                    const QVector3D w = P + (a * std::cos(t) + b * std::sin(t)) * rad;
                    const QPointF sp = lens.toPixel(w, width(), height(), ok);
                    if (!ok) { pts.clear(); break; }
                    pts.push_back(sp);
                    front.push_back((w - camPos).length() <= pivotDepth);
                }
                if (pts.size() < 2) continue;
                m_ringPts[k] = pts;
                const QColor col = axisColor(k);
                for (int i = 0; i + 1 < pts.size(); ++i) {
                    const bool f = front[i] && front[i + 1];
                    QColor c = col;
                    c.setAlpha(f ? 245 : 95);
                    g.setPen(QPen(c, (m_draggingRing == k) ? 6.0 : (f ? 4.2 : 2.4), Qt::SolidLine, Qt::RoundCap));
                    g.drawLine(pts[i], pts[i + 1]);
                }
                // alça redonda no anel
                const QPointF hp = pts[pts.size() / 8];
                g.setPen(QPen(QColor(0x1b, 0x1a, 0x17), 2.0));
                g.setBrush(col);
                const qreal hr = isFingerJoint(sj) ? 7.0 : 8.0;
                g.drawEllipse(hp, hr, hr);
            }
        }

        // Pontos: os mais distantes primeiro
        int order[JCount];
        for (int j = 0; j < JCount; ++j) order[j] = j;
        std::sort(order, order + JCount, [&](int x, int y) { return depth[x] > depth[y]; });
        for (int oi = 0; oi < JCount; ++oi) {
            const int j = order[oi];
            const QPointF sp = m_jointScreen[j];
            if (sp.x() < -9000) continue;
            const bool sel = (j == sj);
            const qreal r = isFingerJoint(j) ? (sel ? 8.0 : 5.5) : (sel ? 12.0 : 8.0);
            g.setPen(Qt::NoPen);
            g.setBrush(QColor(0x1b, 0x1a, 0x17));
            g.drawEllipse(sp, r + 2.5, r + 2.5);
            g.setBrush(jointColor(j));
            g.drawEllipse(sp, r, r);
            if (sel) {
                g.setBrush(Qt::NoBrush);
                g.setPen(QPen(QColor(255, 255, 255, 230), 2.0));
                g.drawEllipse(sp, r + 7, r + 7);
            }
        }

        // Etiqueta com o nome e o valor do eixo que está sendo girado
        // (de perto ela taparia os outros dedos: nos dedos só aparece durante o giro)
        if (sj >= 0 && m_jointScreen[sj].x() > -9000 && (m_draggingRing >= 0 || !isFingerJoint(sj))) {
            QFont f = font();
            f.setPixelSize(14);
            f.setWeight(QFont::DemiBold);
            g.setFont(f);
            const QString name = QString::fromUtf8(kPoseJoints[sj].name);
            QString val;
            QColor valCol(0xcd, 0xe9, 0xe1);
            if (m_draggingRing >= 0) {
                const QVector3D r = pose.joint[sj];
                val = QStringLiteral("%1°").arg(qRound(r[m_draggingRing]));
                valCol = axisColor(m_draggingRing);
            }
            const QFontMetrics fm(f);
            const int w = fm.horizontalAdvance(name) + (val.isEmpty() ? 0 : fm.horizontalAdvance(val) + 14) + 28;
            QRectF pill(m_jointScreen[sj].x() + 22, m_jointScreen[sj].y() - 58, w, 32);
            if (pill.right() > width() - 8) pill.moveRight(m_jointScreen[sj].x() - 22);
            if (pill.top() < 8) pill.moveTop(m_jointScreen[sj].y() + 24);
            g.setPen(Qt::NoPen);
            g.setBrush(QColor(0x1b, 0x1a, 0x17, 225));
            g.drawRoundedRect(pill, 16, 16); // pílula
            g.setPen(QColor(0xf4, 0xf1, 0xea));
            g.drawText(pill.adjusted(14, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, name);
            if (!val.isEmpty()) {
                g.setPen(valCol);
                g.drawText(pill.adjusted(0, 0, -14, 0), Qt::AlignVCenter | Qt::AlignRight, val);
            }
        }
    }

    void paintJointLegend(QPainter &g)
    {
        QFont f = font();
        f.setPixelSize(12);
        g.setFont(f);
        const QRectF box(12, height() - 96, 316, 84);
        const NanquimTheme::Palette &pal = NanquimTheme::palette();
        QColor bg = pal.surface;
        bg.setAlpha(232);
        g.setPen(QPen(pal.line, 1.0));
        g.setBrush(bg);
        g.drawRoundedRect(box, 14, 14);
        const char *labels[3] = {"Centro do corpo", "Lado esquerdo", "Lado direito"};
        const int sample[3] = {JPelvis, JClavL, JClavR};
        for (int i = 0; i < 3; ++i) {
            const QPointF c(box.left() + 18, box.top() + 20 + i * 23);
            g.setPen(Qt::NoPen);
            g.setBrush(jointColor(sample[i]));
            g.drawEllipse(c, 6.0, 6.0);
            g.setPen(QColor(0xd8, 0xd3, 0xc8));
            g.drawText(QPointF(c.x() + 14, c.y() + 4.5), QString::fromUtf8(labels[i]));
        }
        f.setPixelSize(11);
        g.setFont(f);
        g.setPen(QColor(0x9c, 0x96, 0x8a));
        g.drawText(QRectF(box.left() + 150, box.top() + 8, 158, box.height() - 16), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                   QStringLiteral("Toque num ponto para escolher. Arraste um anel para girar naquele eixo."));
    }

    void dragRing(const QPointF &pos, const QPointF &d)
    {
        const int sj = selectedJoint;
        const int k = m_draggingRing;
        const QVector3D camPos = viewLens().camPos;
        const QVector3D ax = model.jointAxis[sj][k];
        const QVector3D toCam = (camPos - model.jointPivot[sj]).normalized();
        const float facing = QVector3D::dotProduct(ax, toCam);
        float deltaDeg = 0.0f;
        const float ang = std::atan2(-(pos.y() - m_ringCenter.y()), pos.x() - m_ringCenter.x());
        if (std::abs(facing) > 0.22f) {
            // Anel de frente: o ângulo varrido em volta da junta é o giro (anti-horário = positivo
            // quando o eixo aponta para a câmera)
            float da = ang - m_ringLastAngle;
            while (da > float(M_PI)) da -= float(2.0 * M_PI);
            while (da < -float(M_PI)) da += float(2.0 * M_PI);
            deltaDeg = qRadiansToDegrees(da) * (facing > 0.0f ? 1.0f : -1.0f);
        } else {
            // Anel de lado (quase uma linha): o arrasto ao longo dele gira
            const Lens lens = viewLens();
            const QVector3D drag3 = lens.right() * float(d.x()) - lens.up() * float(d.y());
            const QVector3D tangent = QVector3D::crossProduct(ax, toCam).normalized();
            deltaDeg = QVector3D::dotProduct(drag3, tangent) * 0.6f;
        }
        m_ringLastAngle = ang;
        QVector3D r = pose.joint[sj];
        r[k] = r[k] + deltaDeg;
        pose.joint[sj] = clampJoint(pose, sj, r, jointLimits);
        applyPoseAndUpload();
        if (onJointChanged) onJointChanged();
    }

    QOpenGLShaderProgram *m_prog = nullptr;
    QOpenGLBuffer m_vbo = QOpenGLBuffer(QOpenGLBuffer::VertexBuffer);
    QOpenGLBuffer m_ebo = QOpenGLBuffer(QOpenGLBuffer::IndexBuffer);
    LensGrid m_grid;
    struct View { float yaw, pitch, dist, focal, fisheye, punch, roll; QVector3D target; };
    View m_bodyView = {22.0f, 8.0f, 3.2f, 40.0f, 0.0f, 0.0f, 0.0f, QVector3D(0.0f, 0.92f, 0.0f)};
    int m_handView = -1;
    float m_framedHeight = 0.0f; // altura do modelo que a câmera enquadrou por último
    bool m_capturing = false;    // sem a moldura da página na imagem da referência
    bool m_glReady = false;
    bool m_buffersDirty = false;
    bool m_vertsDirty = false;

    QPointF m_handleScreen[HCount];
    QPointF m_lastPos;
    bool m_dragging = false;
    bool m_panning = false;
    int m_draggingHandle = -1;
    int m_draggingRing = -1;
    QPointF m_ringCenter;
    float m_ringLastAngle = 0.0f;
    QPointF m_jointScreen[JCount];
    QVector<QPointF> m_ringPts[3];
    QVector<PoseParams> m_undo, m_redo;
    bool m_twoFinger = false;
    QPointF m_lastTouchCenter;
    double m_lastTouchSpan = 0.0;
};

inline QString resolveBundledModelPath(const QString &fileName)
{
    const QStringList candidates = {
        QStringLiteral("assets:/modelos-3d/") + fileName,
        QCoreApplication::applicationDirPath() + QStringLiteral("/modelos-3d/") + fileName,
        QCoreApplication::applicationDirPath() + QStringLiteral("/../share/nanquim/modelos-3d/") + fileName,
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/modelos-3d/") + fileName,
        QStringLiteral("assets/modelos-3d/") + fileName
    };
    for (const QString &p : candidates) {
        if (QFile::exists(p)) return p;
    }
    return QString();
}

} // namespace NanquimModel3d

#endif
