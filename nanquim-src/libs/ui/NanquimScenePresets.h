/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_SCENE_PRESETS_H
#define NANQUIM_SCENE_PRESETS_H

#include <initializer_list>

#include "NanquimCityBuildings.h"
#include "NanquimSceneInterior.h"
#include "NanquimSceneStreet.h"
#include "NanquimSceneVehicles.h"

/**
 * Cenas prontas do Cenário 3D e o quarteirão de Nova York.
 */
namespace NanquimScene3d
{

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

// Medidas de fábrica de um tipo (veículo, árvore, móvel ou peça de rua)
inline const ObjectSpec *specOf(ObjectKind kind, int variant)
{
    switch (kind) {
    case KindVehicle:   return &vehicleSpec(variant);
    case KindTree:      return &treeSpec(variant);
    case KindFurniture: return &furnitureSpec(variant);
    case KindProp:      return &propSpec(variant);
    default:            return nullptr;
    }
}

// Tipos em que "Sortear detalhes" muda alguma coisa
inline bool hasRandomLook(ObjectKind kind)
{
    return kind == KindBuilding || kind == KindVehicle || kind == KindTree || kind == KindFurniture || kind == KindProp
        || kind == KindCrosswalk || kind == KindViaduct;
}

// Ficha do painel que corresponde ao objeto. A partir de 100 são tamanhos especiais: van comprida é
// ônibus, e a peça de asfalto comprida é rua (a curta é faixa de pedestre)
constexpr int CHIP_SPECIAL = 100;
inline int variantChip(const SceneObject &o)
{
    if (o.kind == KindVehicle && o.variant == 1 && o.d > 7.0) return CHIP_SPECIAL;
    if (o.kind == KindCrosswalk && o.variant == 0 && o.d > 5.5) return CHIP_SPECIAL;
    if (o.kind == KindStreetLamp && o.variant == 0) return o.w >= 1.8 ? 3 : 1; // cena antiga: decidido pela largura
    return o.variant;
}

// Muda o tipo do objeto. Quem tem medida de fábrica passa para a do tipo novo
inline void applyVariant(SceneObject &o, int chip)
{
    const int was = variantChip(o);
    o.variant = chip == CHIP_SPECIAL ? (o.kind == KindVehicle ? 1 : 0) : chip;
    if (const ObjectSpec *s = specOf(o.kind, o.variant)) {
        o.name = QString::fromUtf8(s->name);
        o.w = s->w;
        o.h = s->h;
        o.d = s->d;
        if (o.kind == KindVehicle && chip == CHIP_SPECIAL) {
            o.name = QStringLiteral("Ônibus");
            o.w = 2.55;
            o.h = 3.1;
            o.d = 11.0;
        }
        return;
    }
    if (chip == was) return;
    if (o.kind == KindCrosswalk) {
        static const struct { int chip; const char *name; double w, d; } sizes[] = {
            {CHIP_SPECIAL, "Rua", 9.0, 24.0}, {0, "Faixa de pedestre", 9.0, 3.2}, {3, "Asfalto", 9.0, 9.0}, {1, "Trilho", 3.3, 24.0}, {2, "Linha amarela", 0.5, 24.0}};
        for (const auto &z : sizes) if (z.chip == chip) {
            o.name = QString::fromUtf8(z.name);
            o.w = z.w;
            o.d = z.d;
        }
    } else if (o.kind == KindStreetLamp) {
        o.name = chip == 3 ? QStringLiteral("Semáforo") : QStringLiteral("Poste");
        o.w = chip == 3 ? 4.2 : chip == 2 ? 1.1 : 1.6;
        o.h = chip == 2 ? 5.0 : 6.2;
    }
}

// Gera as cenas prontas: 0..8 cotidianas, 9..13 e 18..19 cenários de Nova York, 14 o mostruário de prédios,
// 15..17 metrô, rua com fiação e viaduto
inline void loadPreset(int presetId, QVector<SceneObject> &objs, Camera &cam)
{
    objs.clear();
    cam.rollDeg = 0.0;
    cam.fisheye = 0.0;

    auto add = [&](ObjectKind kind, const char *name, double x, double y, double z, double w, double h, double d,
                   double rotY = 0.0, int variant = 0, int look = 0) -> SceneObject & {
        objs.push_back(makeObj(kind, QString::fromUtf8(name), x, y, z, w, h, d, rotY, variant));
        objs.last().look = look;
        return objs.last();
    };
    // peça com as medidas de fábrica
    auto put = [&](ObjectKind kind, int variant, double x, double y, double z, double rotY = 0.0, int look = 1, double k = 1.0) -> SceneObject & {
        const ObjectSpec &s = *specOf(kind, variant);
        return add(kind, s.name, x, y, z, s.w * k, s.h * k, s.d * k, rotY, variant, look);
    };
    auto car = [&](int type, double x, double z, double rotY, int look) { put(KindVehicle, type, x, 0.04, z, rotY, look); };
    auto bus = [&](double x, double z, double rotY, int look) { add(KindVehicle, "Ônibus", x, 0.04, z, 2.55, 3.1, 11.0, rotY, 1, look); };
    auto prop = [&](int type, double x, double z, double rotY = 0.0, int look = 1, double y = 0.18) { put(KindProp, type, x, y, z, rotY, look); };
    auto tree = [&](double x, double z, double w, double h, int look, double y = 0.18) { add(KindTree, "Árvore de rua", x, y, z, w, h, w, 0.0, 0, look); };
    auto lamp = [&](int kind, double x, double z, double rotY, double arm = 1.6, double h = 6.4, double y = 0.18) {
        add(KindStreetLamp, kind == 3 ? "Semáforo" : "Poste", x, y, z, arm, h, 0.22, rotY, kind, int(std::abs(x * 3 + z)) + 1);
    };
    auto person = [&](const char *name, double x, double y, double z, double rotY, int pose, double h = 1.70) -> SceneObject & {
        return add(KindHuman, name, x, y, z, 0.45, h, 0.28, rotY, pose);
    };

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
    auto ground = [&](double road, double walk, double zNear, int parts, double len = 40.0) {
        for (int i = 0; i < parts; ++i) {
            const double z = zNear - len * (0.5 + i);
            add(KindCrosswalk, "Pista", 0.0, 0.0, z, road, 0.04, len, 0.0, 0, i + 1);
            for (double sd : {-1.0, 1.0}) add(KindBox, "Calçada", sd * (road + walk) * 0.5, 0.0, z, walk, 0.18, len, 0.0, 0, i + 3);
        }
    };
    // cruzamento: miolo de asfalto liso, quatro braços, quatro faixas e as quinas de calçada
    auto crossing = [&](double road, double arm, double corner) {
        const double e = road * 0.5;
        add(KindCrosswalk, "Cruzamento", 0.0, 0.0, 0.0, road, 0.04, road, 0.0, 3, 2);
        add(KindCrosswalk, "Rua norte", 0.0, 0.0, -e - arm * 0.5, road, 0.04, arm, 0.0, 0, 1);
        add(KindCrosswalk, "Rua sul", 0.0, 0.0, e + arm * 0.5, road, 0.04, arm, 0.0, 0, 4);
        add(KindCrosswalk, "Rua oeste", -e - arm * 0.5, 0.0, 0.0, road, 0.04, arm, 90.0, 0, 5);
        add(KindCrosswalk, "Rua leste", e + arm * 0.5, 0.0, 0.0, road, 0.04, arm, 90.0, 0, 7);
        for (double s : {-1.0, 1.0}) {
            add(KindCrosswalk, s < 0 ? "Faixa norte" : "Faixa sul", 0.0, 0.03, s * (e + 1.7), road - 0.4, 0.04, 2.8);
            add(KindCrosswalk, s < 0 ? "Faixa oeste" : "Faixa leste", s * (e + 1.7), 0.03, 0.0, road - 0.4, 0.04, 2.8, 90.0);
        }
        for (double sx : {-1.0, 1.0}) for (double sz : {-1.0, 1.0}) {
            add(KindBox, "Quina de calçada", sx * (e + corner * 0.5), 0.0, sz * (e + corner * 0.5), corner, 0.18, corner, 0.0, 0, int(3 + sx + sz * 2));
        }
    };
    // cômodo: piso com o topo no nível do chão
    auto floor = [&](const char *name, double x, double z, double w, double d, int finish) { add(KindBox, name, x, -0.06, z, w, 0.06, d, 0.0, finish, 1); };
    auto wall = [&](const char *name, double x, double z, double w, double h, double rotY, int openings, int finish = 0, double y = 0.0) {
        add(KindWallOpen, name, x, y, z, w, h, 0.18, rotY, openings).subParam = finish;
    };

    switch (presetId) {
    case 0: { // Quarto
        cam.yawDeg = 36.0; cam.pitchDeg = 18.0; cam.dist = 6.4; cam.focalMm = 26.0;
        cam.target = {0.0, 1.05, 0.0};
        floor("Piso de tábuas", 0.0, 0.0, 4.6, 4.6, 3);
        wall("Parede do fundo", 0.0, -2.3, 4.6, 2.7, 0.0, 0);
        wall("Parede esquerda", -2.3, 0.0, 4.6, 2.7, 90.0, 2);
        put(KindFurniture, FurBed, -1.14, 0.0, 1.35, 90.0, 3);
        add(KindFurniture, "Criado-mudo", -1.96, 0.0, 0.28, 0.48, 0.52, 0.42, 90.0, FurDresser, 1);
        put(KindFurniture, FurDesk, 1.02, 0.0, -1.86, 0.0, 1);
        put(KindFurniture, FurChair, 0.92, 0.0, -1.18, 172.0, 1);
        add(KindFurniture, "Estante", -2.02, 0.0, -1.36, 1.00, 1.95, 0.34, 90.0, FurShelf, 4);
        add(KindFurniture, "Tapete", 0.55, 0.0, 0.55, 2.0, 0.02, 1.4, 0.0, FurRug, 3);
        put(KindFurniture, FurFloorLamp, 2.02, 0.0, -1.95, 0.0, 1);
        add(KindFurniture, "Cortina", 1.01, 0.72, -2.08, 1.75, 1.74, 0.14, 0.0, FurCurtain, 2);
        add(KindFurniture, "Pôster", -0.14, 1.28, -2.18, 0.50, 0.72, 0.04, 0.0, FurPicture, 2);
        person("Personagem", 0.45, 0.02, 0.35, -18.0, 0);
        return;
    }
    case 1: { // Rua estreita de bairro
        cam.yawDeg = 18.0; cam.pitchDeg = 6.0; cam.dist = 11.5; cam.focalMm = 24.0;
        cam.target = {0.0, 2.20, -1.5};
        ground(4.8, 2.5, 12.0, 1);
        street(-1, 4.9, 9.0, {{2, 2, 1, 2, 9, 10}, {8, 5, 5, 3, 7.6, 14}, {10, 5, 1, 1, 10, 14}});
        street(1, 4.9, 6.0, {{8, 4, 1, 7, 7.6, 14}, {3, 4, 1, 2, 11.6, 12}, {8, 6, 5, 1, 7.6, 14}});
        lamp(1, -2.7, 1.8, 0.0, 1.5, 5.6);
        car(0, -1.35, -3.6, 0.0, 2);
        car(4, -1.35, -9.4, 0.0, 5);
        car(8, 1.9, 1.4, 12.0, 3);
        tree(3.1, -3.4, 2.8, 5.6, 2);
        tree(-3.1, -7.0, 2.8, 5.8, 4);
        tree(3.1, -11.5, 3.0, 6.0, 6);
        prop(PropHydrant, 2.75, 0.4);
        prop(PropBags, 3.1, -1.0, 90.0, 2);
        prop(PropBasket, -2.8, 3.8);
        prop(PropSign, 2.65, -6.4, 0.0, 2);
        prop(PropMeter, -2.62, -2.0, 90.0);
        person("Pedestre", -3.3, 0.18, 2.6, 12.0, 1);
        return;
    }
    case 2: { // Corredor da escola
        cam.yawDeg = 4.0; cam.pitchDeg = 4.0; cam.dist = 6.4; cam.focalMm = 24.0;
        cam.target = {0.0, 1.50, -1.5};
        floor("Piso xadrez", 0.0, -3.0, 3.4, 12.6, 6);
        wall("Parede das salas", -1.7, -3.0, 12.6, 2.9, 90.0, 1);
        wall("Parede das janelas", 1.7, -3.0, 12.6, 2.9, -90.0, 2);
        wall("Fim do corredor", 0.0, -9.3, 3.4, 2.9, 0.0, 2);
        add(KindBox, "Teto", 0.0, 2.9, -3.0, 3.6, 0.14, 12.6, 0.0, 4, 1);
        for (double z : {-0.9, -5.1}) add(KindFurniture, "Armários", -1.40, 0.0, z, 2.56, 1.90, 0.42, 90.0, FurLockers, 1);
        add(KindFurniture, "Banco", 1.36, 0.0, -3.0, 2.2, 0.46, 0.40, -90.0, FurBenchSeat, 1);
        add(KindFurniture, "Mural", 1.58, 1.15, 0.12, 1.15, 0.95, 0.06, -90.0, FurBoard, 1);
        prop(PropBasket, 1.30, -5.0, 0.0, 1, 0.0);
        person("Estudante", 0.25, 0.0, 0.5, 0.0, 1);
        person("Aluna ao fundo", -0.7, 0.0, -5.6, 120.0, 0, 1.62);
        return;
    }
    case 3: { // Escadaria de rua
        cam.yawDeg = -28.0; cam.pitchDeg = 14.0; cam.dist = 8.6; cam.focalMm = 25.0;
        cam.target = {0.0, 1.45, -0.2};
        add(KindBox, "Calçada", 0.0, 0.0, 2.6, 8.4, 0.10, 5.2, 0.0, 0, 2);
        add(KindBox, "Patamar", 0.0, 0.0, -2.6, 8.4, 2.2, 2.6, 0.0, 4, 1);
        add(KindStairs, "Escadaria", 0.0, 0.0, 0.4, 2.6, 2.2, 3.4, 180.0, 0, 1);
        for (double s : {-1.0, 1.0}) {
            add(KindBox, s < 0 ? "Muro esq." : "Muro dir.", s * 2.85, 0.0, -0.75, 2.7, 1.55, 1.1, 0.0, 1, 2);
            add(KindTree, "Canteiro", s * 2.85, 1.55, -0.75, 2.4, 0.85, 0.9, 0.0, 2, int(4 + s));
            add(KindBox, s < 0 ? "Mureta esq." : "Mureta dir.", s * 2.85, 2.2, -1.42, 2.7, 0.92, 0.24, 0.0, 7, 1);
        }
        lamp(2, -3.4, 1.6, 0.0, 1.1, 4.2, 0.10);
        prop(PropBench, 2.7, 1.0, 0.0, 1, 0.10);
        prop(PropBasket, 1.75, 2.3, 0.0, 1, 0.10);
        tree(-3.3, -3.0, 3.0, 4.6, 5, 2.2);
        person("Personagem", 0.0, 2.2, -1.9, 0.0, 0);
        return;
    }
    case 4: { // Formas para treinar volume e luz
        cam.yawDeg = 32.0; cam.pitchDeg = 16.0; cam.dist = 9.6; cam.focalMm = 28.0;
        cam.target = {0.1, 1.25, -0.2};
        add(KindBox, "Cubo 1 m", -2.5, 0.0, 1.0, 1.0, 1.0, 1.0, 14.0);
        add(KindCylinder, "Cilindro", -0.85, 0.0, 1.5, 0.9, 1.5, 0.9);
        add(KindDome, "Esfera", 0.65, 0.0, 1.9, 1.0, 1.0, 1.0);
        add(KindRamp, "Rampa", 2.4, 0.0, 1.2, 1.4, 1.1, 1.8);
        add(KindArch, "Arco", -2.0, 0.0, -2.2, 2.8, 3.0, 0.7);
        add(KindCylinder, "Coluna", 0.35, 0.0, -2.2, 0.70, 3.0, 0.70, 0.0, 1);
        add(KindStairs, "Escada", 2.3, 0.0, -2.0, 1.5, 1.6, 2.2, 180.0, 1);
        person("Manequim", 0.15, 0.0, -0.2, 12.0, 0);
        return;
    }
    case 5: { // Sala de aula
        cam.yawDeg = 32.0; cam.pitchDeg = 13.0; cam.dist = 7.6; cam.focalMm = 26.0;
        cam.target = {0.0, 1.10, -0.3};
        floor("Piso de tábuas", 0.0, 0.2, 6.6, 6.8, 3);
        wall("Parede do quadro", -0.80, -3.2, 5.0, 3.0, 0.0, 4);
        wall("Parede da porta", 2.50, -3.2, 1.6, 3.0, 0.0, 1);
        wall("Parede das janelas", -3.3, 0.2, 6.8, 3.0, 90.0, 2);
        put(KindFurniture, FurBoard, -1.10, 0.92, -3.05, 0.0, 1);
        add(KindFurniture, "Mapa", 1.13, 1.10, -3.08, 1.0, 0.86, 0.04, 0.0, FurPicture, 1);
        put(KindFurniture, FurDesk, 1.35, 0.0, -2.1, 180.0, 2);
        put(KindFurniture, FurChair, 1.45, 0.0, -2.72, 0.0, 2);
        for (int row = 0; row < 3; ++row) for (int col = -1; col <= 1; ++col) {
            put(KindFurniture, FurSchoolDesk, col * 1.45 - 0.25, 0.0, -0.55 + row * 1.30, 0.0, row * 3 + col + 2);
        }
        add(KindFurniture, "Estante baixa", -3.02, 0.0, -2.2, 1.3, 1.05, 0.34, 90.0, FurShelf, 2);
        person("Aluno sentado", -1.70, 0.0, -0.24, 180.0, 3, 1.65);
        person("Professor", 0.05, 0.0, -2.05, 0.0, 5, 1.75);
        return;
    }
    case 6: { // Terraço da escola
        cam.yawDeg = -34.0; cam.pitchDeg = 9.0; cam.dist = 8.8; cam.focalMm = 24.0;
        cam.target = {0.0, 1.50, -0.5};
        add(KindBox, "Piso do terraço", 0.0, 0.0, 0.0, 8.4, 0.20, 7.4, 0.0, 4, 1);
        add(KindBox, "Mureta fundo", 0.0, 0.20, -3.55, 8.4, 1.15, 0.26, 0.0, 7, 1);
        add(KindBox, "Mureta esquerda", -4.07, 0.20, 0.0, 0.26, 1.15, 7.1, 0.0, 7, 1);
        add(KindProp, "Guarita da escada", 2.6, 0.20, 1.5, 2.6, 2.7, 2.4, 0.0, PropBulkhead, 2);
        prop(PropRoofUnit, 2.7, -2.2, 0.0, 1, 0.20);
        prop(PropVent, 0.9, -2.7, 0.0, 1, 0.20);
        prop(PropBench, -3.2, 0.9, 90.0, 1, 0.20);
        put(KindTree, 2, -3.2, 0.20, -1.6, 90.0, 3);
        prop(PropAntenna, 3.3, 1.2, 0.0, 1, 2.90);
        objs.push_back(city(0,  -16.0, -20.0, 0.0,  8, 2, 2, 18.0, 14.0, -14.0));
        objs.push_back(city(8,    1.0, -18.0, 0.0,  5, 5, 3,  7.6, 14.0, -14.0));
        objs.push_back(city(12,  14.0, -26.0, 0.0, 10, 5, 1, 18.0, 16.0, -14.0));
        objs.push_back(city(1,   -6.0, -46.0, 0.0, 16, 2, 3, 22.0, 18.0, -14.0));
        person("Personagem", -0.8, 0.20, -2.7, 165.0, 0);
        return;
    }
    case 7: { // Cruzamento de bairro
        cam.yawDeg = 42.0; cam.pitchDeg = -7.0; cam.dist = 14.0; cam.focalMm = 20.0;
        cam.target = {-0.5, 4.2, 0.0};
        crossing(8.4, 30.0, 30.0);
        objs.push_back(city(4,  -18.0, -18.0, 90.0, 24, 3, 6, 22.0, 22.0));
        objs.push_back(city(5,   15.5, -21.5,-20.0, 13, 1, 2, 14.0, 26.0));
        objs.push_back(city(2,  -15.0,  15.5, 90.0,  3, 1, 8, 16.0, 16.0));
        lamp(3, -4.7, -4.7, 0.0, 3.6, 6.0);
        lamp(3, -4.7, 4.7, 90.0, 3.6, 6.0);
        lamp(2, 5.0, -8.0, 180.0, 1.1, 5.0);
        car(0, -2.0, 1.0, 0.0, 3);
        bus(7.6, -2.1, -90.0, 1);
        car(3, 2.0, -12.0, 180.0, 1);
        car(2, -11.0, 2.0, 90.0, 2);
        prop(PropHydrant, -5.0, -7.6);
        prop(PropMailbox, -5.2, -9.4, 90.0);
        prop(PropNewsBoxes, -8.6, -4.9, 0.0, 2);
        prop(PropBasket, -5.0, 6.2);
        prop(PropBags, -5.4, 8.6, 90.0, 3);
        tree(-5.6, -13.0, 3.6, 6.6, 3);
        tree(-13.6, -5.6, 3.6, 6.4, 5);
        person("Pedestre", -6.2, 0.07, -1.5, 35.0, 1);
        person("Pedestre na quina", -5.8, 0.18, -5.6, 60.0, 0, 1.64);
        return;
    }
    case 9: { // Avenida de Midtown: paredão de prédios dos dois lados, do sobrado de lojas ao arranha-céu
        cam.yawDeg = 7.0; cam.pitchDeg = -9.0; cam.dist = 17.0; cam.focalMm = 21.0;
        cam.target = {0.6, 4.3, -6.0};
        ground(14.0, 4.5, 20.0, 2);
        add(KindCrosswalk, "Faixa de pedestre", 0.0, 0.03, 4.6, 13.6, 0.04, 3.2);
        street(-1, 11.5, 16.0, {{8, 5, 5, 1, 7.6, 16}, {10, 6, 5, 3, 12.8, 18}, {12, 13, 5, 1, 18, 18}, {4, 28, 3, 2, 24, 22}, {13, 32, 2, 1, 12, 12}});
        street(1, 11.5, 17.0, {{2, 3, 1, 4, 14, 14}, {15, 5, 1, 1, 17, 24}, {0, 14, 2, 2, 18, 16}, {1, 26, 2, 2, 24, 20}, {4, 30, 3, 5, 22, 22}});
        lamp(3, -7.6, 2.2, 0.0, 4.2, 6.2);
        lamp(1, 7.6, -6.0, 180.0);
        lamp(1, -7.6, -16.0, 0.0);
        lamp(1, 7.6, -28.0, 180.0);
        car(3, -1.8, -1.6, 1.5, 1);
        car(3, 5.2, -5.4, 180.0, 2);
        car(4, -5.2, -7.4, 0.0, 2);
        car(0, 1.8, -8.6, 180.0, 4);
        bus(1.8, -19.0, 180.0, 1);
        car(9, -1.8, -13.0, 0.0, 1);
        car(3, -5.2, -19.0, 0.0, 3);
        car(6, 5.2, -17.0, 180.0, 1);
        prop(PropHydrant, 7.5, 0.8);
        prop(PropNewsBoxes, 7.8, -2.4, -90.0, 1);
        prop(PropBasket, -7.8, 0.4);
        prop(PropMailbox, -7.9, -2.0, 90.0);
        prop(PropSubwayEntrance, -8.6, -9.0, 0.0, 1);
        prop(PropFoodCart, 8.3, -8.6, -90.0, 1);
        prop(PropPhone, 8.2, -13.4, -90.0, 1);
        tree(8.2, -18.0, 3.4, 6.6, 3);
        tree(-8.2, -20.5, 3.4, 6.8, 4);
        person("Pedestre na faixa", -0.6, 0.07, 4.7, 82.0, 1);
        person("Pedestre na calçada", 8.8, 0.18, 1.8, -20.0, 0);
        person("Pedestre ao fundo", 9.4, 0.18, -5.0, 170.0, 1, 1.66);
        return;
    }
    case 10: { // Beco: armazém de um lado, fundos de cortiço com escadas de incêndio do outro
        cam.yawDeg = 5.0; cam.pitchDeg = -10.0; cam.dist = 11.5; cam.focalMm = 19.0; cam.fisheye = 0.14;
        cam.target = {0.2, 3.2, -4.0};
        add(KindCrosswalk, "Asfalto do beco", 0.0, 0.0, -8.0, 7.0, 0.04, 38.0, 0.0, 3, 3);
        street(-1, 3.4, 9.0, {{6, 5, 5, 3, 20, 12}, {10, 6, 1, 2, 12, 12}});
        objs.push_back(city(8, 3.4 + 7.0,  5.2, 90.0, 6, 5, 2, 7.6, 14.0, 0.0));
        objs.push_back(city(8, 3.4 + 7.0, -2.4, 90.0, 5, 1, 5, 7.6, 14.0, 0.0));
        objs.push_back(city(8, 3.4 + 7.0,-10.0, 90.0, 6, 1, 4, 7.6, 14.0, 0.0));
        objs.push_back(city(10, 3.4 + 7.0,-19.0, -90.0, 6, 5, 6, 10.0, 14.0, 0.0));
        objs.push_back(city(12, 0.0, -44.0, 0.0, 14, 5, 3, 24.0, 16.0, 0.0));
        add(KindFireEscape, "Escada de incêndio 1", 2.88, 3.3, 3.4, 3.0, 15.0, 1.00, -90.0);
        add(KindFireEscape, "Escada de incêndio 2", 2.88, 3.3, -10.0, 3.0, 15.0, 1.00, -90.0);
        prop(PropDumpster, 2.55, -2.6, -90.0, 2, 0.04);
        prop(PropDumpster, 2.55, -12.6, -90.0, 5, 0.04);
        prop(PropBags, 2.45, -0.4, -90.0, 1, 0.04);
        prop(PropBags, 2.5, -6.2, -80.0, 4, 0.04);
        prop(PropBarrel, 2.9, -7.6, 0.0, 1, 0.04);
        prop(PropBarrel, 2.3, -8.0, 0.0, 2, 0.04);
        add(KindProp, "Caixote", -2.60, 1.00, -2.2, 0.95, 0.85, 0.95, 14.0, PropCrate);
        add(KindProp, "Caixote menor", -2.62, 1.85, -2.2, 0.65, 0.58, 0.65, -8.0, PropCrate);
        add(KindProp, "Caixote", -2.55, 1.00, -4.4, 0.85, 0.75, 0.85, -6.0, PropCrate);
        add(KindProp, "Varal", 0.0, 9.4, -7.0, 6.6, 1.95, 0.3, 0.0, PropClothesline, 2);
        add(KindProp, "Varal", 0.0, 12.6, -15.0, 6.6, 1.95, 0.3, 0.0, PropClothesline, 5);
        person("Personagem", 0.30, 0.04, -0.6, -8.0, 1);
        return;
    }
    case 11: { // Cobertura: caixa d'água, guarita, máquinas, outdoor e o vigilante na mureta
        cam.yawDeg = 28.0; cam.pitchDeg = 6.0; cam.dist = 11.8; cam.focalMm = 22.0;
        cam.target = {0.0, 2.1, -1.2};
        add(KindBox, "Piso da cobertura", 0.0, 0.0, 0.0, 11.4, 0.18, 11.4, 0.0, 4, 1);
        add(KindBox, "Mureta norte", 0.0, 0.18, -5.52, 11.4, 1.08, 0.36, 0.0, 7, 1);
        add(KindBox, "Mureta oeste", -5.52, 0.18, 0.18, 0.36, 1.08, 11.04, 0.0, 7, 2);
        add(KindBox, "Mureta leste", 5.52, 0.18, 0.18, 0.36, 1.08, 11.04, 0.0, 7, 3);
        add(KindWaterTower, "Caixa d'água", -3.1, 0.18, -2.6, 2.7, 5.8, 2.7, 15.0);
        add(KindProp, "Guarita da escada", -4.0, 0.18, 2.5, 2.8, 2.9, 2.5, 90.0, PropBulkhead, 1);
        prop(PropRoofUnit, 3.3, -2.3, 0.0, 1);
        add(KindProp, "Ar-condicionado", 1.0, 0.18, -2.9, 1.25, 1.0, 1.1, 0.0, PropRoofUnit, 2);
        prop(PropVent, -0.8, 2.9);
        prop(PropVent, 0.2, 3.6);
        prop(PropSkylight, 1.6, 1.2, 90.0);
        prop(PropDuct, 4.1, 1.4, 90.0);
        prop(PropAntenna, -4.4, 2.1, 0.0, 1, 3.08);
        add(KindBillboard, "Outdoor", 3.0, 0.18, -4.7, 4.2, 3.8, 0.24, -12.0);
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
        person("Vigilante", -0.8, 1.26, -5.45, 180.0, 4);
        return;
    }
    case 12: { // Esquina de Midtown: quatro faixas, lojas na quina, outdoors, teatro e torres atrás
        cam.yawDeg = 24.0; cam.pitchDeg = -9.0; cam.dist = 15.0; cam.focalMm = 20.0;
        cam.target = {-1.0, 4.2, -1.5};
        crossing(14.0, 40.0, 38.0);
        street(-1, 11.5, -11.5, {{4, 27, 3, 4, 24, 24}, {15, 5, 1, 3, 17, 22}, {13, 32, 2, 2, 12, 12}});
        street(1, 11.5, -11.5, {{2, 3, 1, 3, 15, 15}, {1, 25, 2, 1, 24, 20}, {12, 14, 5, 2, 20, 18}});
        objs.push_back(city(12, -21.0, 22.0, 90.0, 12, 5, 4, 20.0, 18.0));
        add(KindBillboard, "Outdoor da quina", -11.0, 7.0, -11.0, 6.4, 4.2, 0.26, 45.0);
        add(KindBillboard, "Painel alto", -11.0, 13.5, -11.0, 5.8, 5.0, 0.26, 45.0);
        lamp(3, -7.6, -7.6, 0.0, 4.2, 6.0);
        lamp(3, 7.6, -7.6, -90.0, 3.8, 6.0);
        lamp(1, -7.7, -22.0, 0.0);
        lamp(1, 7.7, -30.0, 180.0);
        car(3, -1.8, -3.0, 0.0, 1);
        car(3, 3.6, -2.0, -90.0, 2);
        car(2, 5.4, 1.8, 90.0, 1);
        bus(-5.2, -19.0, 0.0, 2);
        car(4, 1.8, -13.6, 180.0, 3);
        car(9, 5.2, -21.0, 180.0, 1);
        car(1, -16.0, 1.8, 90.0, 1);
        car(5, -14.0, -5.2, -90.0, 3);
        prop(PropNewsBoxes, -10.4, -8.0, 0.0, 1);
        prop(PropHydrant, -13.0, -7.6);
        prop(PropBasket, -7.9, -9.4);
        prop(PropSubwayEntrance, 9.0, -12.4, 0.0, 1);
        prop(PropMailbox, 8.2, -8.4, -90.0);
        prop(PropFoodCart, -15.6, -8.4, 0.0, 1);
        tree(-19.5, -8.6, 3.6, 6.8, 2);
        tree(-8.4, -15.4, 3.2, 6.4, 5);
        person("Pedestre 1", -8.7, 0.07, 1.4, 10.0, 1);
        person("Pedestre 2", 2.4, 0.07, -8.7, -90.0, 1);
        person("Na esquina", -8.6, 0.18, -8.4, 40.0, 0, 1.74);
        return;
    }
    case 13: { // Queda entre os prédios: olho de peixe e ângulo holandês olhando o cânion
        cam.yawDeg = 18.0; cam.pitchDeg = 66.0; cam.rollDeg = -14.0; cam.dist = 25.0; cam.focalMm = 18.0; cam.fisheye = 0.82;
        cam.target = {0.0, 5.0, 0.0};
        ground(11.0, 2.5, 18.0, 2, 28.0);
        add(KindCrosswalk, "Faixa norte", 0.0, 0.03, -7.6, 10.6, 0.04, 3.0);
        add(KindCrosswalk, "Faixa sul", 0.0, 0.03, 7.6, 10.6, 0.04, 3.0);
        street(-1, 8.0, 22.0, {{12, 9, 5, 5, 18, 16}, {4, 26, 3, 3, 24, 22}, {10, 6, 5, 2, 12.8, 18}});
        street(1, 8.0, 25.0, {{1, 22, 2, 4, 22, 20}, {8, 6, 5, 2, 7.6, 16}, {0, 14, 2, 1, 18, 16}, {13, 30, 2, 4, 12, 12}});
        objs.push_back(city(12, 0.0, -48.0, 0.0, 15, 5, 6, 24.0, 16.0, 0.0));
        car(3, -1.5, -1.0, 0.0, 1);
        car(3, 1.5, 2.8, 180.0, 2);
        car(0, -4.2, -2.8, 0.0, 2);
        car(4, 4.2, -3.4, 180.0, 4);
        bus(1.5, -17.0, 180.0, 1);
        car(9, -1.5, -13.6, 0.0, 1);
        tree(-6.6, 2.0, 2.4, 5.4, 2);
        tree(6.6, -11.0, 2.4, 5.6, 3);
        person("Pedestre", -2.4, 0.07, -7.6, 90.0, 1);
        person("Herói no ar", 0.2, 17.0, 0.2, 25.0, 2).armRaise = 65.0;
        return;
    }
    case 14: { // Mostruário: um prédio de cada tipo, em três fileiras, para treinar silhueta e copiar para outra cena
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
        tree(0.8, 18.5, 3.6, 6.6, 2, 0.0);
        tree(-14.0, 18.5, 3.6, 6.4, 3, 0.0);
        car(3, -6.0, 20.5, 90.0, 1);
        person("Escala 1,70 m", -2.0, 0.0, 18.2, 0.0, 0);
        return;
    }
    case 15: { // Estação de metrô
        cam.yawDeg = -4.0; cam.pitchDeg = 3.0; cam.dist = 9.2; cam.focalMm = 20.0;
        cam.target = {-1.9, 2.55, -3.0};
        add(KindBox, "Plataforma", -3.0, 0.0, -3.5, 5.2, 1.05, 25.0, 0.0, 4, 1);
        add(KindCrosswalk, "Faixa amarela", -0.72, 1.05, -3.5, 0.55, 0.012, 25.0, 0.0, 2);
        add(KindCrosswalk, "Leito do trilho", 1.25, 0.0, -3.5, 3.3, 0.05, 25.0, 0.0, 1);
        add(KindBox, "Parede de azulejo", -5.7, 0.0, -3.5, 0.28, 4.5, 25.0, 0.0, 2, 1);
        add(KindBox, "Parede do trilho", 3.05, 0.0, -3.5, 0.28, 4.5, 25.0, 0.0, 4, 1);
        add(KindBox, "Fundo da estação", -1.4, 0.0, -16.1, 9.2, 4.5, 0.28, 0.0, 2, 1);
        add(KindBox, "Teto da estação", -1.32, 4.5, -3.5, 9.04, 0.35, 25.0, 0.0, 4, 2);
        for (int p = -3; p <= 0; ++p) add(KindCylinder, "Pilar de aço", -1.55, 1.05, p * 4.2 + 1.2, 0.36, 3.45, 0.36, 0.0, 2);
        put(KindVehicle, 7, 1.25, 0.20, -4.2, 0.0, 1);
        put(KindVehicle, 7, 1.25, 0.20, -17.0, 0.0, 1);
        for (double z : {0.4, -7.0}) add(KindFurniture, "Banco de espera", -5.15, 1.05, z, 2.2, 0.46, 0.42, 90.0, FurBenchSeat, 1);
        for (double z : {-3.2, -10.6}) add(KindFurniture, "Cartaz", -5.53, 2.0, z, 1.3, 1.75, 0.05, 90.0, FurPicture, 2);
        add(KindStairs, "Saída", -4.0, 1.05, -13.4, 2.4, 3.4, 5.0, 180.0, 0);
        prop(PropBasket, -5.2, 2.2, 0.0, 1, 1.05);
        person("Passageiro 1", -2.6, 1.05, 0.6, 70.0, 0, 1.72);
        person("Passageiro 2", -3.4, 1.05, -4.4, 10.0, 1, 1.66);
        person("Passageira sentada", -5.02, 1.05, 0.2, 90.0, 3, 1.62);
        return;
    }
    case 16: { // Rua com fiação, estilo mangá de bairro
        cam.yawDeg = 14.0; cam.pitchDeg = -6.0; cam.dist = 12.8; cam.focalMm = 24.0;
        cam.target = {0.0, 2.6, -2.0};
        ground(6.4, 2.4, 12.0, 1);
        street(-1, 5.6, 9.0, {{9, 2, 4, 1, 7.6, 10}, {2, 2, 1, 5, 9, 10}, {9, 2, 1, 4, 7.0, 10}, {9, 2, 4, 6, 7.6, 10}, {2, 3, 5, 1, 9, 10}}, 0.8);
        street(1, 5.6, 8.0, {{2, 2, 1, 7, 10, 10}, {9, 2, 4, 3, 7.6, 10}, {9, 3, 4, 8, 8.0, 10}, {9, 2, 1, 2, 7.0, 10}}, 0.8);
        for (double z : {5.5, -3.5, -12.5}) add(KindPowerPole, "Poste", -3.55, 0.18, z, 2.0, 7.6, 0.28);
        add(KindPowerPole, "Poste dir.", 3.55, 0.18, -1.0, 1.8, 7.4, 0.28);
        tree(4.6, 3.6, 2.6, 5.0, 3);
        tree(4.6, -8.5, 3.0, 5.6, 4);
        put(KindTree, 5, -5.0, 0.18, 0.4, 0.0, 2);
        put(KindTree, 5, -5.0, 0.18, -0.9, 0.0, 3);
        car(0, 1.6, -3.4, 180.0, 7);
        car(2, -2.6, -1.2, 8.0, 3);
        car(8, 3.9, 0.9, 84.0, 1);
        prop(PropSign, -3.45, 2.4, 0.0, 1);
        prop(PropBags, -3.8, 4.3, 90.0, 2);
        prop(PropCone, 2.7, 2.6, 0.0, 1, 0.04);
        person("Estudante", -4.3, 0.18, 3.0, 5.0, 1, 1.68);
        return;
    }
    case 17: { // Sob os trilhos elevados
        cam.yawDeg = 6.0; cam.pitchDeg = -7.0; cam.dist = 13.0; cam.focalMm = 20.0;
        cam.target = {-0.9, 3.0, -2.0};
        ground(9.6, 3.6, 12.0, 1, 34.0);
        add(KindCrosswalk, "Faixa de pedestre", 0.0, 0.03, 5.8, 9.2, 0.04, 3.0);
        add(KindViaduct, "Metrô elevado", 0.0, 0.04, -5.0, 7.6, 6.2, 28.0, 0.0, 0, 1);
        add(KindVehicle, "Vagão de metrô", 1.9, 5.79, -7.0, 2.75, 3.4, 12.5, 180.0, 7, 1);
        street(-1, 8.4, 9.0, {{8, 5, 5, 4, 7.6, 14}, {2, 3, 1, 1, 12, 14}, {8, 6, 1, 6, 7.6, 14}, {14, 14, 5, 2, 20, 20}});
        street(1, 8.4, 9.0, {{2, 3, 1, 6, 13, 14}, {8, 5, 5, 9, 7.6, 14}, {6, 6, 5, 4, 16.5, 16}, {0, 14, 2, 3, 18, 16}});
        car(3, -1.45, 1.0, 0.0, 1);
        car(3, 1.45, -5.2, 180.0, 2);
        car(1, -1.45, -8.0, 0.0, 2);
        lamp(3, -5.1, 4.0, 0.0, 2.6, 5.2);
        prop(PropBasket, 5.4, 4.4);
        prop(PropHydrant, -5.2, 0.6);
        prop(PropNewsBoxes, 5.6, 1.4, -90.0, 3);
        prop(PropBikeRack, -5.4, -3.0, 90.0);
        car(8, -5.6, -3.4, 4.0, 5);
        prop(PropBags, 5.6, -3.0, 90.0, 5);
        person("Pedestre", -5.8, 0.18, 5.4, 40.0, 1);
        return;
    }
    case 18: { // Rua de brownstones: escadarias, árvores e carros estacionados (Harlem, Park Slope)
        cam.yawDeg = 13.0; cam.pitchDeg = -4.0; cam.dist = 13.0; cam.focalMm = 22.0;
        cam.target = {-1.2, 2.9, -5.0};
        ground(9.0, 5.0, 22.0, 2);
        street(-1, 9.5, 14.0, {{3, 4, 1, 3, 17.4, 13}, {3, 4, 1, 8, 23.2, 13}, {3, 5, 1, 5, 17.4, 13}});
        street(1, 9.5, 12.0, {{3, 4, 1, 6, 23.2, 13}, {3, 4, 1, 11, 17.4, 13}, {12, 8, 5, 5, 18, 16}});
        for (int i = 0; i < 4; ++i) {
            tree(-5.4, 3.0 - i * 12.0, 4.4, 7.4 + (i % 2), 2 + i);
            tree(5.4, -4.0 - i * 12.0, 4.6, 8.0 - (i % 2), 7 + i);
        }
        car(0, -3.4, -1.6, 0.0, 6);
        car(4, -3.4, -7.4, 0.0, 1);
        car(5, -3.4, -14.0, 0.0, 2);
        car(0, 3.4, -9.0, 180.0, 3);
        car(4, 3.4, -15.0, 180.0, 6);
        car(3, 0.2, -20.0, 0.0, 1);
        car(8, 5.0, 0.2, 86.0, 2);
        lamp(2, 5.0, 2.4, 180.0, 1.1, 5.0);
        lamp(2, -5.0, -9.4, 0.0, 1.1, 5.0);
        prop(PropHydrant, -4.9, 0.9);
        prop(PropBags, 5.4, -6.4, 90.0, 3);
        prop(PropBasket, -5.0, 5.0);
        person("Morador", -6.8, 0.18, -0.6, 12.0, 1);
        return;
    }
    case 19: { // SoHo: ferro fundido dos dois lados e um prédio em cunha fechando a rua
        cam.yawDeg = -6.0; cam.pitchDeg = -8.0; cam.dist = 14.0; cam.focalMm = 23.0;
        cam.target = {0.2, 4.4, -6.0};
        ground(8.4, 3.2, 20.0, 2);
        street(-1, 7.4, 14.0, {{10, 5, 5, 1, 12.8, 18}, {10, 6, 1, 4, 10.4, 18}, {6, 6, 5, 2, 16.5, 18}, {10, 6, 5, 9, 15.2, 18}});
        street(1, 7.4, 13.0, {{10, 6, 5, 7, 15.2, 18}, {8, 5, 5, 3, 7.6, 16}, {10, 5, 1, 5, 12.8, 18}, {10, 6, 5, 12, 15.2, 18}});
        objs.push_back(city(5, 0.0, -62.0, 0.0, 17, 1, 1, 17.0, 26.0, 0.0));
        car(6, -2.9, -9.0, 0.0, 2);
        car(3, 1.9, -13.0, 180.0, 1);
        car(0, -2.9, -17.0, 0.0, 9);
        lamp(1, 4.6, -2.0, 180.0, 1.5, 6.0);
        lamp(1, -4.6, -20.0, 0.0, 1.5, 6.0);
        prop(PropHydrant, 4.6, 1.8);
        prop(PropBasket, -4.7, 1.0);
        prop(PropBarrier, 2.6, -3.0, 20.0, 1, 0.04);
        prop(PropCone, 1.6, -1.6, 0.0, 1, 0.04);
        prop(PropCone, 3.4, -5.4, 0.0, 1, 0.04);
        prop(PropBikeRack, -4.8, -4.4, 90.0);
        car(8, -4.95, -4.7, 3.0, 4);
        prop(PropNewsBoxes, 4.9, -8.0, -90.0, 2);
        person("Pedestre 1", -5.6, 0.18, -1.2, 8.0, 1, 1.72);
        person("Pedestre 2", 0.4, 0.04, -4.6, -60.0, 1, 1.68);
        return;
    }
    default: break;
    }

    // 8: Café
    cam.yawDeg = 30.0; cam.pitchDeg = 14.0; cam.dist = 6.6; cam.focalMm = 27.0;
    cam.target = {0.0, 1.10, -0.3};
    floor("Piso de ladrilho", 0.0, 0.0, 5.4, 5.4, 2);
    wall("Vitrine da rua", -2.7, 0.0, 5.4, 2.8, 90.0, 3);
    wall("Parede do fundo", 0.0, -2.7, 5.4, 2.8, 0.0, 1, 1);
    add(KindFurniture, "Balcão", 0.75, 0.0, -1.05, 2.9, 1.05, 0.65, 0.0, FurCounter, 1);
    put(KindFurniture, FurCoffee, 1.55, 1.05, -1.12, 0.0, 1);
    add(KindFurniture, "Prateleira", 1.72, 1.35, -2.47, 1.7, 0.95, 0.26, 0.0, FurWallShelf, 3);
    add(KindFurniture, "Lousa do cardápio", -1.55, 1.15, -2.56, 1.15, 1.10, 0.06, 0.0, FurBoard, 1);
    for (double x : {-0.15, 0.65, 1.45}) put(KindFurniture, FurStool, x, 0.0, -0.32, 0.0, 1);
    for (double x : {0.0, 1.4}) add(KindFurniture, "Luminária", x, 2.05, -1.05, 0.44, 0.75, 0.44, 0.0, FurPendant, 2);
    put(KindFurniture, FurBistro, -1.75, 0.0, 0.35, 0.0, 1);
    put(KindFurniture, FurChair, -1.75, 0.0, 1.05, 180.0, 2);
    put(KindFurniture, FurChair, -1.75, 0.0, -0.38, 0.0, 2);
    put(KindFurniture, FurBistro, -0.35, 0.0, 1.65, 0.0, 2);
    put(KindFurniture, FurChair, 0.38, 0.0, 1.65, -90.0, 2);
    put(KindTree, 5, -2.25, 0.0, -2.2, 0.0, 1, 1.15);
    person("Atendente", 0.55, 0.0, -1.80, 0.0, 0);
    person("Cliente", -1.75, 0.0, 1.02, 180.0, 3, 1.68);
}

} // namespace NanquimScene3d

#endif // NANQUIM_SCENE_PRESETS_H
