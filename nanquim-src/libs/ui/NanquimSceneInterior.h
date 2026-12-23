/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_SCENE_INTERIOR_H
#define NANQUIM_SCENE_INTERIOR_H

#include "NanquimSceneParts.h"
#include "NanquimSceneVehicles.h"

/**
 * Interiores e formas básicas da Cena 3D: blocos com acabamento, paredes com porta e janela,
 * escadas, colunas, arcos, telhado e móveis.
 *
 * Móvel em que alguém se senta, deita ou se apoia é montado em vários grupos (assento, encosto,
 * tampo, pés), para o manequim ficar na frente de uns e atrás de outros.
 */
namespace NanquimScene3d
{

enum FurnitureType {
    FurTable = 0, FurChair, FurBed, FurShelf, FurCounter, FurSofa, FurDesk, FurSchoolDesk, FurLockers, FurWardrobe, FurBoard,
    FurFridge, FurKitchen, FurStool, FurFloorLamp, FurPendant, FurDresser, FurRug, FurPicture, FurTv, FurBistro, FurArmchair,
    FurCoffee, FurWallShelf, FurBenchSeat, FurCurtain
};
constexpr int FURNITURE_TYPES = 26;
inline const ObjectSpec &furnitureSpec(int type)
{
    static const ObjectSpec specs[FURNITURE_TYPES] = {
        {"Mesa", 1.40, 0.76, 0.80},        {"Cadeira", 0.46, 0.90, 0.50},       {"Cama", 1.40, 1.00, 2.05},
        {"Estante", 1.10, 1.95, 0.34},     {"Balcão", 2.60, 1.06, 0.66},        {"Sofá", 2.05, 0.82, 0.92},
        {"Escrivaninha", 1.35, 0.76, 0.62}, {"Carteira escolar", 0.62, 0.80, 0.92}, {"Armários de corredor", 2.40, 1.90, 0.42},
        {"Guarda-roupa", 1.50, 2.10, 0.60}, {"Quadro-negro", 3.20, 1.25, 0.08}, {"Geladeira", 0.76, 1.76, 0.72},
        {"Pia e fogão", 2.40, 0.92, 0.64}, {"Banqueta", 0.38, 0.72, 0.38},      {"Abajur de pé", 0.46, 1.62, 0.46},
        {"Luminária de teto", 0.46, 0.95, 0.46}, {"Cômoda", 1.05, 0.86, 0.48},  {"Tapete", 2.30, 0.02, 1.60},
        {"Quadro", 0.72, 0.94, 0.04},      {"Televisão", 1.25, 0.80, 0.24},     {"Mesa de bar", 0.70, 0.75, 0.70},
        {"Poltrona", 0.86, 0.92, 0.88},    {"Máquina de café", 0.72, 0.52, 0.50}, {"Prateleira", 2.00, 0.95, 0.26},
        {"Banco comprido", 1.80, 0.46, 0.42}, {"Cortina", 1.80, 2.20, 0.14},
    };
    return specs[qBound(0, type, FURNITURE_TYPES - 1)];
}

class SceneInterior : public PartBuilder
{
public:
    using PartBuilder::PartBuilder;

    // ============================================================================================
    // BLOCO: liso ou com acabamento (variant)
    //   0 liso, 1 tijolo, 2 azulejo, 3 madeira, 4 placas de concreto, 5 chapa ondulada, 6 xadrez, 7 mureta com pingadeira
    // ============================================================================================
    void block()
    {
        const double hx = W * 0.5, hz = D * 0.5;
        const int v = qBound(0, obj.variant, 7);
        const bool slab = H <= 0.28 && (W >= 1.8 || D >= 1.8);
        solo();
        if (slab) {
            if (v == 0) {
                sidewalk();
                return;
            }
            const FaceTone t = v == 3 ? ToneFloorWood : v == 2 ? ToneTile : v == 6 ? ToneBillboard : v == 5 ? ToneChrome : v == 1 ? ToneBrickRed : TonePavement;
            const int f = box(-hx, hx, 0, H, -hz, hz, t);
            if (v == 3) finish(f + 4, FinBoards, 2.4, 0.16);
            else if (v == 6) finish(f + 4, FinCheck, 0.40, 0.40, ToneSteelDark);
            else if (v == 2) finish(f + 4, FinTiles, 0.40, 0.40);
            else if (v == 1) finish(f + 4, FinBond, 0.22, 0.11);
            else if (v == 5) finish(f + 4, FinRibs, 0.20, 1);
            else for (int k : {4, 5}) finish(f + k, FinTiles, 2.4, 2.4);
            return;
        }
        if (v == 7) { // mureta: tijolo, reboco por dentro e pedra por cima
            const double c = qMin(0.09, H * 0.12);
            const int f = box(-hx, hx, 0, H - c, -hz, hz, ToneBrickWarm);
            finishAll(f, FinBricks, 0.24, 0.08, ToneHole, 4);
            const double o = 0.05;
            const bool along = W >= D;
            const int n = qBound(1, qRound((along ? W : D) / 1.5), 24);
            const int g = box(-hx - (along ? 0 : o), hx + (along ? 0 : o), H - c, H, -hz - (along ? o : 0), hz + (along ? o : 0), ToneLimestone);
            for (int k = 0; k < 5; ++k) for (int i = 1; i < n; ++i) {
                const double w = F[g + k].ww;
                if (w > 1.2) lineUv(g + k, w * i / n, 0, w * i / n, F[g + k].wh, true);
                else if (F[g + k].wh > 1.2) lineUv(g + k, 0, F[g + k].wh * i / n, w, F[g + k].wh * i / n, true);
            }
            return;
        }
        // caixa pequena é uma peça só; bloco grande entra na ordenação parede por parede
        const bool small = qMax(W, qMax(H, D)) < 1.6;
        if (small) group(0.8);
        const FaceTone tones[7] = {ToneNeutral, ToneBrickRed, ToneTile, ToneWoodCedar, TonePavement, ToneChrome, ToneBillboard};
        const int f = box(-hx, hx, 0, H, -hz, hz, tones[v]);
        for (int k = 0; k < 6; ++k) {
            switch (v) {
            case 1: finish(f + k, FinBricks, 0.24, 0.08); break;
            case 2: finish(f + k, FinBond, 0.15, 0.075); break;
            case 3: finish(f + k, FinBoards, 1.8, 0.14); break;
            case 4:
                finish(f + k, FinTiles, 1.2, 1.2);
                if (F[f + k].ww < 0.8 || F[f + k].wh < 0.8) finish(f + k, FinNone, 1, 1);
                break;
            case 5: finish(f + k, FinRibs, 0.09, 1); break;
            case 6: finish(f + k, FinCheck, 0.25, 0.25, ToneSteelDark); break;
            default: break;
            }
        }
    }

private:
    // friso comprido: sai em pedaços nas divisas da parede, para cada trecho ser pintado na sua vez
    void strip(int fi, double u0, double u1, double v0, double v1, double depth, FaceTone tone)
    {
        QVector<double> at{u0};
        for (float c : qAsConst(F[fi].cutsU)) if (c > u0 + 0.02 && c < u1 - 0.02) at.push_back(c);
        at.push_back(u1);
        std::sort(at.begin(), at.end());
        for (int i = 0; i + 1 < at.size(); ++i) if (at[i + 1] - at[i] > 1e-3) rel(fi, at[i], at[i + 1], v0, v1, depth, tone, ReBox, true);
    }

    void sidewalk() // placas de cimento e meio-fio de granito
    {
        const double hx = W * 0.5, hz = D * 0.5;
        const int f = box(-hx, hx, 0, H, -hz, hz, ToneSidewalk);
        finish(f + 4, FinTiles, W / qMax(1, qRound(W / 1.5)), D / qMax(1, qRound(D / 1.5)));
        for (int k = 0; k < 4; ++k) {
            F[f + k].tone = ToneLimestone;
            const double w = F[f + k].ww;
            const int n = qBound(1, qRound(w / 2.4), 30);
            for (int i = 1; i < n; ++i) lineUv(f + k, w * i / n, 0, w * i / n, F[f + k].wh);
        }
        const double c = 0.16;
        if (qMin(W, D) > 1.0) {
            for (int s : {-1, 1}) { // só nas bordas compridas, que são as que dão para a rua
                if (D >= W) lineUv(f + 4, s > 0 ? W - c : c, 0, s > 0 ? W - c : c, D, false);
                else lineUv(f + 4, 0, s > 0 ? D - c : c, W, s > 0 ? D - c : c, false);
            }
        }
        if (!det) return;
        for (int i = 0; i < qBound(1, int(W * D / 26.0), 14); ++i) { // trincas e chiclete
            const double u = rnd(20 + i) * W, v = rnd(50 + i) * D;
            double pu = u, pv = v;
            for (int k = 0; k < 3; ++k) {
                const double qu = qBound(0.0, pu + (rnd(80 + i * 4 + k) - 0.5) * 0.9, W), qv = qBound(0.0, pv + 0.15 + rnd(120 + i * 4 + k) * 0.4, D);
                lineUv(f + 4, pu, pv, qu, qv);
                pu = qu;
                pv = qv;
            }
        }
    }

public:
    // ============================================================================================
    // PAREDE COM VÃO: 0 = porta e janela, 1 = porta, 2 = janela, 3 = vitrine, 4 = lisa
    // Acabamento em subParam: 0 reboco, 1 tijolo aparente, 2 azulejo até o teto, 3 lambri
    // ============================================================================================
    void wallOpen()
    {
        const double hx = W * 0.5, hz = D * 0.5;
        const int v = qBound(0, obj.variant, 4), fin = qBound(0, obj.subParam, 3);
        solo();
        const FaceTone tone = fin == 1 ? ToneBrickRed : fin == 2 ? ToneTile : fin == 3 ? ToneWoodCedar : TonePlaster;
        const int f = box(-hx, hx, 0, H, -hz, hz, tone);
        const FaceTone trim = fin == 3 ? ToneWoodDark : ToneBillboard;
        const double depth = qMax(0.03, D * 0.5 - 0.02);
        // vãos em x (medidos do meio), iguais dos dois lados
        struct Bay {
            double c, w;
            int kind; // 0 = porta, 1 = janela
        };
        QVector<Bay> bays;
        const double doorW = qMin(0.92, W * 0.44), winW = v == 2 && W < 4.6 ? qMin(W * 0.52, 2.0) : qMin(W * 0.36, 1.35);
        if (v == 0) {
            const int n = qMax(1, qRound(W / 4.2));
            for (int i = 0; i < n; ++i) {
                const double c = -hx + W * (i + 0.5) / n, s = W / n;
                bays.push_back({c - s * 0.24, doorW, 0});
                if (W >= 2.2) bays.push_back({c + s * 0.22, winW, 1});
            }
        } else if (v == 1) {
            const int n = qMax(1, qRound(W / 4.4));
            for (int i = 0; i < n; ++i) bays.push_back({-hx + W * (i + 0.5) / n, doorW, 0});
        } else if (v == 2) {
            const int n = qMax(1, qRound(W / 3.1));
            for (int i = 0; i < n; ++i) bays.push_back({-hx + W * (i + 0.5) / n, n > 1 ? qMin(1.5, W / n * 0.58) : winW, 1});
        }
        const double doorH = qMin(H * 0.84, 2.10), sill = qMin(H * 0.34, 0.92), winH = qMin(H - sill - 0.28, 1.42);
        for (int side = 0; side < 2; ++side) {
            const int fi = f + side;
            auto U = [&](double x) { return side ? hx - x : x + hx; };
            if (fin == 1) finish(fi, FinBricks, 0.24, 0.08);
            if (fin == 2) finish(fi, FinBond, 0.15, 0.075);
            if (fin == 3) finish(fi, FinRibs, 0.14, 1);
            QVector<QPair<double, double>> solid; // vão e guarnição não podem ser cortados
            for (const Bay &b : qAsConst(bays)) solid.push_back({U(b.c) - b.w * 0.5 - 0.15, U(b.c) + b.w * 0.5 + 0.15});
            if (v != 3) for (double u = 0.5; u < W - 0.3; u += 0.5) {
                bool ok = true;
                for (const auto &q : qAsConst(solid)) ok = ok && (u < q.first - 0.35 || u > q.second + 0.35);
                if (ok) F[fi].cutsU.push_back(float(u));
            }
            for (const Bay &b : qAsConst(bays)) { F[fi].cutsU.push_back(float(U(b.c - b.w * 0.5 - 0.14))); F[fi].cutsU.push_back(float(U(b.c + b.w * 0.5 + 0.14))); }
            if (v == 3) {
                const double m = W * 0.05, top = qMin(H * 0.88, 2.75);
                const int cols = qBound(3, qRound((W - 2 * m) / 1.15), 12);
                open(fi, m, W - m, 0.02, top, OpShop, depth, side ? ToneDayGlass : ToneDayGlass, cols);
                rel(fi, m - 0.10, m, 0, top + 0.10, 0.03, trim);
                rel(fi, W - m, W - m + 0.10, 0, top + 0.10, 0.03, trim);
                rel(fi, m, W - m, top, top + 0.10, 0.03, trim);
                continue;
            }
            // rodapé entre as portas
            double from = 0.0;
            QVector<QPair<double, double>> doors;
            for (const Bay &b : qAsConst(bays)) if (b.kind == 0) doors.push_back({U(b.c) - b.w * 0.5 - 0.09, U(b.c) + b.w * 0.5 + 0.09});
            std::sort(doors.begin(), doors.end());
            doors.push_back({W, W});
            const double base = fin == 2 ? 0.0 : qMin(0.14, H * 0.06);
            for (const auto &d : qAsConst(doors)) {
                if (base > 0.03 && d.first - from > 0.02) strip(fi, from, d.first, 0, base, 0.016, trim);
                from = d.second;
            }
            for (const Bay &b : qAsConst(bays)) {
                const double u0 = U(b.c) - b.w * 0.5, u1 = U(b.c) + b.w * 0.5, c = 0.085;
                if (b.kind == 0) {
                    open(fi, u0, u1, 0, doorH, OpDoor, depth, fin == 3 ? ToneWoodDark : ToneWoodCedar);
                    rel(fi, u0 - c, u0, 0, doorH + c, 0.022, trim);
                    rel(fi, u1, u1 + c, 0, doorH + c, 0.022, trim);
                    rel(fi, u0, u1, doorH, doorH + c, 0.022, trim);
                } else {
                    Opening &o = open(fi, u0, u1, sill, sill + winH, OpSash2, depth, ToneDayGlass);
                    o.kind = b.w > 1.45 ? OpTriple : OpSash2;
                    rel(fi, u0 - c, u0, sill, sill + winH, 0.022, trim);
                    rel(fi, u1, u1 + c, sill, sill + winH, 0.022, trim);
                    rel(fi, u0 - c, u1 + c, sill + winH, sill + winH + c, 0.022, trim);
                    rel(fi, u0 - c - 0.05, u1 + c + 0.05, sill - 0.04, sill, 0.07, trim);
                    rel(fi, u0 - c, u1 + c, sill - 0.12, sill - 0.04, 0.02, trim);
                }
            }
            if (fin == 0 && H > 2.3 && det) strip(fi, 0, W, H - 0.10, H, 0.03, trim); // moldura do teto
        }
        for (int k : {2, 3}) F[f + k].tone = fin ? tone : TonePlaster;
    }

    // ============================================================================================
    // ESCADA: 0 = concreto com corrimão de cano, 1 = madeira com balaústres, 2 = metálica vazada
    // ============================================================================================
    void stairs()
    {
        const int v = qBound(0, obj.variant, 2);
        const int n = obj.subParam > 0 ? qBound(3, obj.subParam, 30) : qBound(3, qRound(H / 0.18), 24);
        const double sh = H / n, sd = D / n, hx = W * 0.5, hz = D * 0.5;
        const FaceTone tone = v == 1 ? ToneWoodCedar : v == 2 ? ToneSteelDark : TonePavement;
        for (int i = 0; i < n; ++i) { // cada degrau é um grupo: quem sobe fica na frente de uns e atrás de outros
            const double z0 = -hz + sd * i, y = sh * (i + 1);
            group(v == 2 ? 0.8 : -1.1);
            if (v == 2) {
                part();
                const int f = box(-hx, hx, y - 0.04, y, z0 - 0.02, z0 + sd, tone);
                finish(f + 4, FinRibs, 0.06, 1);
                done();
                continue;
            }
            const double nose = v == 1 ? 0.03 : 0.0, yt = y - 0.04, z1 = z0 + sd + (i + 1 < n ? 0.012 : 0.0), low = i ? y - sh - 0.04 : 0.0;
            const FaceTone body = v == 1 ? ToneBillboard : tone;
            // o corpo é um maciço só: a lateral não leva risco entre um degrau e outro
            part();
            const Vec3 in(0, yt * 0.5, z0 + sd * 0.5);
            face({{-hx, low, z0}, {hx, low, z0}, {hx, yt, z0}, {-hx, yt, z0}}, in, body);
            if (i + 1 == n) face({{-hx, 0, z1}, {hx, 0, z1}, {hx, yt, z1}, {-hx, yt, z1}}, in, body);
            F[face({{-hx, 0, z0}, {hx, 0, z0}, {hx, 0, z1}, {-hx, 0, z1}}, in, body, false)].nb.fill(Vec3(0, 2, 0), 4);
            for (int s : {-1, 1}) {
                const int f = face({{s * hx, 0, z0}, {s * hx, 0, z1}, {s * hx, yt, z1}, {s * hx, yt, z0}}, in, body, false);
                const QVector<Vec3> q = F[f].verts;
                F[f].nb.fill(Vec3(0, 0, 0), 4);
                for (int k = 0; k < 4; ++k) {
                    const Vec3 &p = q[k], &r = q[(k + 1) % 4];
                    if (std::abs(p.y - r.y) > 1e-6) F[f].nb[k] = Vec3(0, 2, 0);
                }
                line(f, {s * hx, low, z0}, {s * hx, yt, z0}, false);
                if (i + 1 == n) line(f, {s * hx, 0, z1}, {s * hx, yt, z1}, false);
            }
            done();
            box(-hx - nose, hx + nose, y - 0.04, y, z0 - 0.025, z0 + sd, tone);
        }
        const double slope = H / D, rh = 0.90;
        for (int s : {-1, 1}) {
            const double x = s * (hx - 0.05);
            const Vec3 a(x, sh, -hz + sd * 0.5), b(x, H, hz - sd * 0.5), up(0, rh, 0);
            if (v == 2) { // banzo
                group(0.8);
                part();
                loft({{{x - 0.02, -0.02, -hz - 0.05}, {x + 0.02, -0.02, -hz - 0.05}, {x + 0.02, sh + 0.05, -hz - 0.05}, {x - 0.02, sh + 0.05, -hz - 0.05}},
                      {{x - 0.02, H - 0.24, hz}, {x + 0.02, H - 0.24, hz}, {x + 0.02, H + 0.05, hz}, {x - 0.02, H + 0.05, hz}}}, true, tone);
                done();
            }
            group(0.8);
            part();
            if (v == 1) {
                for (int i = 0; i < n; ++i) for (double q : {0.25, 0.75}) {
                    const double z = -hz + sd * (i + q);
                    limb({x, sh * (i + 1), z}, {x, sh + (z - a.z) * slope + rh - 0.02, z}, 0.016, 0.016, ToneBillboard);
                }
                limb(a + up, b + up, 0.034, 0.034, ToneWoodDark, true, true);
            } else {
                limb(a + up, b + up, 0.024, 0.024, ToneChrome, true, true);
                limb(a + up * 0.52, b + up * 0.52, 0.018, 0.018, ToneChrome, true, true);
                const int posts = qMax(1, qRound(D / 1.3));
                for (int i = 0; i <= posts; ++i) {
                    const Vec3 p = a + (b - a) * (double(i) / posts);
                    limb({p.x, p.y - 0.02, p.z}, p + up, 0.022, 0.022, ToneChrome, false, true);
                }
            }
            done();
            if (v == 1) for (double e : {0.0, 1.0}) { // pilar com bola
                group(0.8);
                const Vec3 p = a + (b - a) * e;
                box(x - 0.05, x + 0.05, e > 0.5 ? H : 0.0, p.y + rh + 0.06, p.z - 0.05 - (e < 0.5 ? sd * 0.5 : -sd * 0.4), p.z + 0.05 - (e < 0.5 ? sd * 0.5 : -sd * 0.4), ToneBillboard);
                ball({x, p.y + rh + 0.11, p.z - (e < 0.5 ? sd * 0.5 : -sd * 0.4)}, 0.055, 0.055, 0.055, ToneWoodDark, 10);
            }
        }
    }

    // ============================================================================================
    // FORMAS: cilindro (0 liso, 1 coluna clássica, 2 pilar de aço), telhado, rampa, arco e esfera
    // ============================================================================================
    void cylinder()
    {
        const double r = qMax(W, D) * 0.5;
        const int v = qBound(0, obj.variant, 2);
        scale = {W * 0.5 / r, 1.0, D * 0.5 / r};
        group(0.8);
        if (v == 0) {
            const bool pole = r < 0.16;
            const int f = lathe({0, 0, 0}, AxY, {{r, 0}, {r, H}}, pole ? ToneSteelDark : ToneLimestone, pole ? 12 : 22);
            Q_UNUSED(f);
            return;
        }
        if (v == 1) {
            const double b = qMin(H * 0.10, r * 1.2), c = qMin(H * 0.12, r * 1.5);
            box(-r, r, 0, b * 0.35, -r, r, ToneLimestone);
            lathe({0, b * 0.35, 0}, AxY, {{r * 0.96, 0}, {r * 0.98, b * 0.20}, {r * 0.82, b * 0.34}, {r * 0.86, b * 0.50}, {r * 0.76, b * 0.65}}, ToneLimestone, 22, true, 0.85);
            const int n = 20, f = lathe({0, b, 0}, AxY, {{r * 0.75, 0}, {r * 0.74, (H - b - c) * 0.4}, {r * 0.64, H - b - c}}, ToneLimestone, n, true, 0.4);
            for (int j = 0; j < 2; ++j) for (int i = 0; i < n; ++i) { // caneluras
                const QVector<Vec3> &q = F[f + j * n + i].verts;
                if (q.size() == 4) F[f + j * n + i].details.push_back({q[0], q[3], false, false});
            }
            lathe({0, H - c, 0}, AxY, {{r * 0.70, 0}, {r * 0.70, c * 0.10}, {r * 0.64, c * 0.14}, {r * 0.66, c * 0.42}, {r * 0.90, c * 0.68}}, ToneLimestone, 22, true, 0.85);
            box(-r, r, H - c * 0.32, H, -r, r, ToneLimestone);
            return;
        }
        // pilar rebitado das estações: perfil H com chapas de base e de topo
        const double h = r, t = qMax(0.02, r * 0.14);
        box(-h, h, 0, t * 1.4, -h, h, ToneCarBlue);
        part();
        box(-t * 0.5, t * 0.5, t * 1.4, H, -h + t, h - t, ToneCarBlue);
        done();
        for (int s : {-1, 1}) {
            part();
            const int f = box(-h * 0.92, h * 0.92, t * 1.4, H, s > 0 ? h - t : -h, s > 0 ? h : -h + t, ToneCarBlue);
            const int n = qBound(4, qRound(H / 0.22), 24);
            for (int i = 0; i < n; ++i) for (double u : {0.14, 0.86}) {
                const double w = F[f].ww, y = F[f].wh * (i + 0.5) / n, q = 0.012;
                const int k = s > 0 ? 0 : 1;
                decalUv(f + k, {{w * u - q, y}, {w * u, y - q}, {w * u + q, y}, {w * u, y + q}}, ToneCarBlue, 1);
            }
            done();
        }
    }

    void roof() // duas águas com fiadas de telha, cumeeira e beiral
    {
        const double hx = W * 0.5, hz = D * 0.5, t = qMin(0.10, H * 0.12);
        group(0.8);
        part();
        const Vec3 in(0, H * 0.3, 0);
        const int l = panel({-hx, 0, -hz}, {0, 0, D}, {hx, H, 0}, ToneBrickRed), r = panel({hx, 0, hz}, {0, 0, -D}, {-hx, H, 0}, ToneBrickRed);
        for (int f : {l, r}) finish(f, FinBond, 0.30, 0.26);
        for (int s : {-1, 1}) {
            const int g = face({{-hx, 0, s * hz}, {hx, 0, s * hz}, {0, H, s * hz}}, in, ToneWoodCedar);
            line(g, {-hx + t * 2, t * 0.4, s * (hz + 0.003)}, {0, H - t * 1.4, s * (hz + 0.003)}, false);
            line(g, {hx - t * 2, t * 0.4, s * (hz + 0.003)}, {0, H - t * 1.4, s * (hz + 0.003)}, false);
            for (int i = 1; i < qBound(2, int(H / 0.22), 14); ++i) {
                const double y = H * i / qBound(2, int(H / 0.22), 14), w = hx * (1 - y / H) - t * 2;
                if (w > 0.05) line(g, {-w, y, s * (hz + 0.003)}, {w, y, s * (hz + 0.003)});
            }
        }
        face({{-hx, 0, -hz}, {hx, 0, -hz}, {hx, 0, hz}, {-hx, 0, hz}}, in, ToneWoodCedar);
        done();
        part();
        limb({0, H, -hz - 0.02}, {0, H, hz + 0.02}, t * 0.7, t * 0.7, ToneBrickRed);
        done();
        for (int s : {-1, 1}) { // calha
            part();
            limb({s * (hx + 0.03), 0.02, -hz}, {s * (hx + 0.03), 0.02, hz}, 0.05, 0.05, ToneChrome);
            done();
        }
    }

    void ramp()
    {
        const double hx = W * 0.5, hz = D * 0.5;
        group(0.8);
        part();
        const Vec3 in(0, H * 0.25, -hz * 0.4);
        panel({-hx, 0, hz}, {W, 0, 0}, {0, H, -D}, TonePavement);
        panel({hx, 0, -hz}, {-W, 0, 0}, {0, H, 0}, TonePavement);
        for (int s : {-1, 1}) face({{s * hx, 0, hz}, {s * hx, 0, -hz}, {s * hx, H, -hz}}, in, TonePavement);
        face({{-hx, 0, -hz}, {hx, 0, -hz}, {hx, 0, hz}, {-hx, 0, hz}}, in, TonePavement);
        done();
    }

    void arch() // arco de verdade, com aduelas e pedra-chave
    {
        const double hx = W * 0.5, hz = D * 0.5, pil = qMax(0.16, W * 0.19), r = hx - pil, spring = qMax(H * 0.25, H - r - qMax(0.22, H * 0.13));
        const double rise = qMin(r, H - spring - 0.12);
        for (int s : {-1, 1}) {
            group(0.8);
            const double x0 = s > 0 ? r : -hx, x1 = s > 0 ? hx : -r;
            box(x0 - 0.03, x1 + 0.03, 0, 0.16, -hz - 0.03, hz + 0.03, ToneLimestone);
            part();
            const int f = box(x0, x1, 0.16, spring - 0.10, -hz, hz, ToneLimestone);
            for (int k = 0; k < 4; ++k) finish(f + k, FinBond, 0.62, 0.36);
            done();
            box(x0 - 0.04, x1 + 0.04, spring - 0.10, spring, -hz - 0.04, hz + 0.04, ToneLimestone);
        }
        group(0.8);
        part(false);
        const int first = F.size(), n = 14;
        const Vec3 in(0, (spring + rise + H) * 0.5, 0);
        auto A = [&](int i) { const double a = M_PI * (1.0 - double(i) / n); return XY{std::cos(a) * r, spring + std::sin(a) * rise}; };
        auto O = [&](int i) { const XY p = A(i); return XY{qBound(-hx, -hx + 2 * hx * i / n, hx), i == 0 || i == n ? H : H + 0.0 * p.y}; };
        for (int s : {-1, 1}) {
            const double z = s * hz;
            face({{-hx, spring, z}, {-r, spring, z}, {-hx, H, z}}, {0, H * 0.8, 0}, ToneLimestone, false);
            face({{hx, spring, z}, {r, spring, z}, {hx, H, z}}, {0, H * 0.8, 0}, ToneLimestone, false);
            for (int i = 0; i < n; ++i) {
                const XY a = A(i), b = A(i + 1), c = O(i), d = O(i + 1);
                face({{a.x, a.y, z}, {b.x, b.y, z}, {d.x, d.y, z}, {c.x, c.y, z}}, {0, H * 0.8, 0}, ToneLimestone, false);
            }
        }
        for (int i = 0; i < n; ++i) { // intradorso: visto por baixo
            const XY a = A(i), b = A(i + 1);
            const Vec3 m((a.x + b.x) * 0.5, (a.y + b.y) * 0.5, 0);
            face({{a.x, a.y, -hz}, {b.x, b.y, -hz}, {b.x, b.y, hz}, {a.x, a.y, hz}}, m + (m - Vec3(0, spring, 0)) * 0.5, ToneLimestone, false);
        }
        face({{-hx, H, -hz}, {hx, H, -hz}, {hx, H, hz}, {-hx, H, hz}}, in, ToneLimestone, false);
        for (int s : {-1, 1}) face({{s * hx, spring, -hz}, {s * hx, spring, hz}, {s * hx, H, hz}, {s * hx, H, -hz}}, in, ToneLimestone, false);
        weld(first, F.size(), 0.55);
        done();
        // aduelas, em folhas na frente e atrás
        const double ring = qMin(0.32, (H - spring - rise) * 0.72 + 0.06);
        for (int s : {-1, 1}) {
            part();
            const double z = s * (hz + 0.004);
            const int f = sheet({{-hx, spring, z}, {hx, spring, z}, {hx, H, z}, {-hx, H, z}}, {0, H * 0.8, 0});
            const int k = 11;
            for (int i = 0; i < k; ++i) {
                QVector<Vec3> p;
                const double e = i == k / 2 ? ring * 1.18 : ring;
                for (double t : {0.0, 0.5, 1.0}) { const double a = M_PI * (1 - (i + t) / k); p.push_back({std::cos(a) * r, spring + std::sin(a) * rise, z}); }
                for (double t : {1.0, 0.5, 0.0}) { const double a = M_PI * (1 - (i + t) / k); p.push_back({std::cos(a) * (r + e), qMin(H, spring + std::sin(a) * (rise + e)), z}); }
                decal(f, p, ToneLimestone, 2);
            }
            done();
            sortBox(-hx, hx, spring, H, s > 0 ? hz : -hz - 0.01, s > 0 ? hz + 0.01 : -hz);
        }
        box(-hx - 0.05, hx + 0.05, H, H + 0.09, -hz - 0.05, hz + 0.05, ToneLimestone);
    }

    void sphere()
    {
        group(0.8);
        const int f = ball({0, H * 0.5, 0}, W * 0.5, H * 0.5, D * 0.5, ToneLimestone, 24);
        for (int i = f; i < F.size(); ++i) { // equador e dois meridianos, para estudar a forma
            const int ring = (i - f) / 24, slice = (i - f) % 24;
            const QVector<Vec3> &v = F[i].verts;
            if (v.size() == 4 && ring == 6) F[i].details.push_back({v[0], v[1], true, false});
            if (v.size() == 4 && (slice == 0 || slice == 12 || slice == 6 || slice == 18)) F[i].details.push_back({v[0], v[3], true, false});
        }
    }

    // ============================================================================================
    // MÓVEIS
    // ============================================================================================
    void furniture()
    {
        switch (qBound(0, obj.variant, FURNITURE_TYPES - 1)) {
        case FurTable: table(oneOf(1, {ToneWoodCedar, ToneWoodDark, ToneWoodCedar})); break;
        case FurChair: chair(W, H, D, oneOf(1, {ToneWoodCedar, ToneWoodDark})); break;
        case FurBed: bed(); break;
        case FurShelf: shelf(); break;
        case FurCounter: counter(); break;
        case FurSofa: sofa(W, qMax(1, qRound((W - 0.4) / 0.75))); break;
        case FurDesk: desk(); break;
        case FurSchoolDesk: schoolDesk(); break;
        case FurLockers: lockers(); break;
        case FurWardrobe: wardrobe(); break;
        case FurBoard: board(); break;
        case FurFridge: fridge(); break;
        case FurKitchen: kitchen(); break;
        case FurStool: stool(); break;
        case FurFloorLamp: floorLamp(); break;
        case FurPendant: pendant(); break;
        case FurDresser: dresser(); break;
        case FurRug: rug(); break;
        case FurPicture: picture(); break;
        case FurTv: tv(); break;
        case FurBistro: bistro(); break;
        case FurArmchair: sofa(W, 1); break;
        case FurCoffee: coffee(); break;
        case FurWallShelf: wallShelf(); break;
        case FurBenchSeat: benchSeat(); break;
        default: curtain(); break;
        }
    }

private:
    void leg(double x, double z, double y, double t0, double t1, FaceTone tone) // pé que afina para baixo
    {
        group(0.8);
        part();
        const double a = t0 * 0.5, b = t1 * 0.5;
        loft({{{x - b, 0, z - b}, {x + b, 0, z - b}, {x + b, 0, z + b}, {x - b, 0, z + b}}, {{x - a, y, z - a}, {x + a, y, z - a}, {x + a, y, z + a}, {x - a, y, z + a}}}, true, tone);
        done();
    }

    void table(FaceTone tone)
    {
        const double hx = W * 0.5, hz = D * 0.5, t = 0.035, ap = qMin(0.10, H * 0.14);
        for (int s : {-1, 1}) for (int z : {-1, 1}) leg(s * (hx - 0.07), z * (hz - 0.07), H - t, 0.065, 0.045, tone);
        group(0.8);
        part();
        const int a = box(-hx + 0.05, hx - 0.05, H - t - ap, H - t, -hz + 0.05, hz - 0.05, tone);
        Q_UNUSED(a);
        done();
        part();
        const int f = box(-hx, hx, H - t, H, -hz, hz, tone);
        finish(f + 4, FinBoards, 40, qMax(0.10, D / 5.0));
        done();
    }

    void chair(double w, double h, double d, FaceTone tone)
    {
        const double hx = w * 0.5, hz = d * 0.5, sy = qMin(0.46, h * 0.52);
        group(0.8);
        for (int s : {-1, 1}) {
            for (int z : {-1, 1}) { part(); limb({s * (hx - 0.025), 0, z * (hz - 0.025)}, {s * (hx - 0.03), sy - 0.03, z * (hz - 0.03)}, 0.018, 0.021, tone); done(); }
            part();
            limb({s * (hx - 0.027), sy * 0.42, -hz + 0.03}, {s * (hx - 0.027), sy * 0.42, hz - 0.03}, 0.012, 0.012, tone);
            done();
        }
        part();
        limb({-hx + 0.03, sy * 0.52, hz - 0.03}, {hx - 0.03, sy * 0.52, hz - 0.03}, 0.012, 0.012, tone);
        done();
        part();
        const int f = box(-hx, hx, sy - 0.035, sy, -hz, hz, tone);
        lineUv(f + 4, 0.03, 0.03, w - 0.03, 0.03);
        done();
        group(0.8); // encosto levemente inclinado
        const double lean = 0.07, yb = sy, yt = h;
        for (int s : {-1, 1}) { part(); limb({s * (hx - 0.022), yb, -hz + 0.02}, {s * (hx - 0.022), yt, -hz + 0.02 - lean}, 0.020, 0.016, tone, false, true); done(); }
        for (double t : {0.42, 0.68, 0.93}) {
            const double y = yb + (yt - yb) * t, z = -hz + 0.02 - lean * t;
            box(-hx + 0.03, hx - 0.03, y - (t > 0.9 ? 0.045 : 0.026), y + (t > 0.9 ? 0.035 : 0.026), z - 0.010, z + 0.010, tone);
        }
    }

    void cushion(double x0, double x1, double y0, double y1, double z0, double z1, FaceTone tone, double r = 0.05) // almofada de cantos moles
    {
        if (x1 < x0) std::swap(x0, x1);
        if (y1 < y0) std::swap(y0, y1);
        if (z1 < z0) std::swap(z0, z1);
        r = qMin(r, qMin((y1 - y0) * 0.45, qMin(x1 - x0, z1 - z0) * 0.28));
        QVector<QVector<Vec3>> sec;
        auto ring = [&](double y, double in) {
            QVector<Vec3> v;
            const double a = in + r * 0.7;
            for (const XY &p : {XY{x0 + a, z0 + in}, XY{x1 - a, z0 + in}, XY{x1 - in, z0 + a}, XY{x1 - in, z1 - a}, XY{x1 - a, z1 - in}, XY{x0 + a, z1 - in}, XY{x0 + in, z1 - a}, XY{x0 + in, z0 + a}}) v.push_back({p.x, y, p.y});
            return v;
        };
        sec << ring(y0, r * 0.5) << ring(y0 + r, 0) << ring(y1 - r, 0) << ring(y1 - r * 0.3, r * 0.35) << ring(y1, r);
        loft(sec, true, tone, true, true, true, 0.45);
    }

    void bed()
    {
        const double hx = W * 0.5, hz = D * 0.5, base = qMin(0.30, H * 0.32), mat = base + qMin(0.24, H * 0.25);
        const FaceTone wood = oneOf(2, {ToneWoodCedar, ToneWoodDark}), quilt = oneOf(3, {ToneFabric, ToneAwningGreen, ToneFabricWarm, ToneCarBlue});
        group(0.8);
        for (int s : {-1, 1}) for (int z : {-1, 1}) box(s * (hx - 0.05) - 0.035, s * (hx - 0.05) + 0.035, 0, base * 0.45, z * (hz - 0.06) - 0.035, z * (hz - 0.06) + 0.035, wood);
        part();
        const int b = box(-hx, hx, base * 0.45, base, -hz, hz, wood);
        for (int k : {0, 2, 3}) lineUv(b + k, 0.04, 0.03, F[b + k].ww - 0.04, 0.03);
        done();
        cushion(-hx + 0.03, hx - 0.03, base, mat, -hz + 0.05, hz - 0.02, ToneLinen, 0.06);
        // colcha: cobre dois terços e cai pelos lados
        const double qz = -hz + D * 0.34;
        part();
        const int q = box(-hx - 0.012, hx + 0.012, base * 0.72, mat + 0.022, qz, hz + 0.012, quilt);
        for (int i = 1; i < 5; ++i) lineUv(q + 4, W * i / 5.0, 0, W * i / 5.0, D * 0.62);
        for (int k : {2, 3}) for (int i = 0; i < 6; ++i) { const double u = F[q + k].ww * (i + 0.5) / 6; lineUv(q + k, u, 0, u + 0.03, F[q + k].wh * (0.45 + 0.3 * (i % 2))); }
        for (int i = 0; i < 5; ++i) { const double u = W * (i + 0.6) / 5.4; lineUv(q, u, 0, u - 0.02, F[q].wh * (0.5 + 0.25 * (i % 2))); }
        rectUv(q + 4, 0, W + 0.024, F[q + 4].wh - 0.20, F[q + 4].wh, ToneLinen, 1); // dobra do lençol
        done();
        group(0.8); // travesseiros
        const int n = W >= 1.2 ? 2 : 1;
        for (int i = 0; i < n; ++i) {
            const double c = n == 1 ? 0 : (i ? 1 : -1) * W * 0.24, w = n == 1 ? W * 0.66 : W * 0.42;
            cushion(c - w * 0.5, c + w * 0.5, mat, mat + 0.13, -hz + 0.12, -hz + 0.12 + 0.40, ToneBillboard, 0.06);
        }
        group(0.8); // cabeceira
        part();
        const int h = box(-hx - 0.02, hx + 0.02, 0, H, -hz - 0.05, -hz, wood);
        const double w = F[h].ww;
        for (int i = 0; i < 3; ++i) rel(h, w * (0.05 + 0.31 * i), w * (0.05 + 0.31 * i) + w * 0.27, mat + 0.04, H - 0.09, 0.012, wood);
        done();
        box(-hx - 0.05, hx + 0.05, H, H + 0.03, -hz - 0.07, -hz + 0.02, wood);
    }

    void books(double x0, double x1, double y, double h, double z0, double z1, quint32 k) // fileira de livros como uma peça com lombadas
    {
        const FaceTone cover[8] = {ToneCarRed, ToneCarBlue, ToneCarGreen, ToneCarSand, ToneFabric, ToneWoodDark, ToneLinen, ToneFabricWarm};
        double x = x0;
        for (int i = 0; x < x1 - 0.05 && i < 30; ++i) {
            const double r = rnd(k + i * 3), w = qMin(x1 - x, 0.05 + r * 0.16), bh = h * (0.66 + 0.30 * rnd(k + i * 3 + 1));
            if (rnd(k + i * 3 + 2) < 0.14 && i > 1) { x += w * 0.8; continue; } // falha na fileira
            part();
            const int f = box(x, x + w, y, y + bh, z0, z1 - 0.01 - 0.02 * rnd(k + i), cover[pick(k + i * 5 + 40, 8)]);
            const int vols = qBound(1, qRound(w / 0.045), 5);
            for (int v = 1; v < vols; ++v) lineUv(f, w * v / vols, 0, w * v / vols, bh, false);
            if (det) for (double q : {0.14, 0.80}) lineUv(f, 0.005, bh * q, w - 0.005, bh * q);
            done();
            x += w + 0.002;
        }
    }

    void shelf()
    {
        const double hx = W * 0.5, hz = D * 0.5, t = 0.028;
        const FaceTone tone = oneOf(4, {ToneWoodCedar, ToneWoodDark, ToneBillboard});
        group(0.8);
        box(-hx + t, hx - t, 0.02, H - t, -hz, -hz + 0.012, tone);
        const int n = qBound(2, qRound(H / 0.36), 9);
        for (int i = 0; i <= n; ++i) {
            const double y = i == 0 ? 0.06 : (H - t) * i / n;
            box(-hx + t, hx - t, y, y + 0.022, -hz + 0.012, hz - 0.005, tone);
            if (i == n) break;
            const double gap = (H - t) * (i + 1) / n - y - 0.03;
            const quint32 k = 100 + i * 60;
            const int what = pick(k, 4);
            const double x0 = -hx + t + 0.01, x1 = hx - t - 0.01, w = x1 - x0;
            if (what < 3) books(x0, what == 1 ? x0 + w * 0.62 : x1, y + 0.022, gap, -hz + 0.05, hz - 0.03, k);
            if (what == 1) { lathe({x0 + w * 0.80, y + 0.022, 0}, AxY, {{0.030, 0}, {0.055, gap * 0.25}, {0.025, gap * 0.52}, {0.035, gap * 0.62}}, ToneFabricWarm, 12, false); }
            if (what == 3) { // caixas e um porta-retrato
                box(x0 + 0.02, x0 + w * 0.40, y + 0.022, y + gap * 0.62, -hz + 0.05, hz - 0.03, ToneCarSand);
                part();
                const int f = box(x0 + w * 0.55, x0 + w * 0.55 + gap * 0.55, y + 0.022, y + gap * 0.80, -hz + 0.10, -hz + 0.125, ToneWoodDark);
                rectUv(f, 0.018, F[f].ww - 0.018, 0.018, F[f].wh - 0.018, ToneBillboard, 1);
                done();
            }
        }
        for (int s : {-1, 1}) box(s > 0 ? hx - t : -hx, s > 0 ? hx : -hx + t, 0, H, -hz, hz, tone);
        box(-hx + t, hx - t, 0, 0.06, -hz + 0.012, hz - 0.03, tone);
    }

    void counter()
    {
        const double hx = W * 0.5, hz = D * 0.5, t = 0.05;
        group(0.8);
        box(-hx + 0.03, hx - 0.03, 0, 0.12, -hz + 0.06, hz - 0.08, ToneHole);
        part();
        const int f = box(-hx + 0.01, hx - 0.01, 0.12, H - t, -hz + 0.03, hz - 0.04, ToneWoodCedar);
        for (int k = 0; k < 4; ++k) {
            const double w = F[f + k].ww, h = F[f + k].wh;
            const int n = qMax(1, qRound(w / 0.62));
            for (int i = 0; i < n; ++i) rel(f + k, w * i / n + 0.05, w * (i + 1) / n - 0.05, 0.08, h - 0.10, 0.016, ToneWoodCedar);
        }
        done();
        part();
        box(-hx - 0.02, hx + 0.02, H - t, H, -hz, hz, ToneLimestone);
        done();
        part(); // apoio de pés
        limb({-hx + 0.05, 0.22, hz + 0.05}, {hx - 0.05, 0.22, hz + 0.05}, 0.022, 0.022, ToneRoadYellow, true, true);
        for (int i = 0; i < qMax(2, qRound(W / 1.1)); ++i) { const double x = -hx + 0.2 + (W - 0.4) * i / (qMax(2, qRound(W / 1.1)) - 1); limb({x, 0.22, hz - 0.05}, {x, 0.22, hz + 0.05}, 0.014, 0.014, ToneRoadYellow); }
        done();
        sortBox(-hx, hx, 0.18, 0.26, hz, hz + 0.08);
    }

    void sofa(double w, int seats)
    {
        const double hx = w * 0.5, hz = D * 0.5, arm = qMin(0.18, w * 0.16), sy = qMin(0.44, H * 0.55);
        const FaceTone c = oneOf(5, {ToneFabric, ToneFabricWarm, ToneAwningGreen, ToneCarGraphite});
        for (int s : {-1, 1}) for (int z : {-1, 1}) leg(s * (hx - 0.08), z * (hz - 0.08), 0.12, 0.05, 0.035, ToneWoodDark);
        group(0.8);
        box(-hx + arm * 0.6, hx - arm * 0.6, 0.12, sy - 0.14, -hz + 0.05, hz - 0.03, c);
        for (int i = 0; i < seats; ++i) {
            const double a = -hx + arm + (w - 2 * arm) * i / seats, b = -hx + arm + (w - 2 * arm) * (i + 1) / seats;
            cushion(a + 0.005, b - 0.005, sy - 0.14, sy, -hz + 0.22, hz, c, 0.05);
        }
        group(0.8); // encosto
        cushion(-hx + arm * 0.5, hx - arm * 0.5, 0.14, H, -hz, -hz + 0.20, c, 0.06);
        group(0.8);
        for (int i = 0; i < seats; ++i) {
            const double a = -hx + arm + (w - 2 * arm) * i / seats, b = -hx + arm + (w - 2 * arm) * (i + 1) / seats;
            cushion(a + 0.01, b - 0.01, sy, H - 0.02, -hz + 0.20, -hz + 0.36, c, 0.06);
        }
        for (int s : {-1, 1}) {
            group(0.8);
            cushion(s > 0 ? hx - arm : -hx, s > 0 ? hx : -hx + arm, 0.12, sy + 0.18, -hz + 0.02, hz - 0.01, c, 0.05);
        }
    }

    int drawers(int f, double u0, double u1, double v0, double v1, int rows, FaceTone tone, int cols = 1) // gavetas com puxador
    {
        for (int c = 0; c < cols; ++c) for (int r = 0; r < rows; ++r) {
            const double a = u0 + (u1 - u0) * c / cols + 0.012, b = u0 + (u1 - u0) * (c + 1) / cols - 0.012;
            const double y0 = v0 + (v1 - v0) * r / rows + 0.012, y1 = v0 + (v1 - v0) * (r + 1) / rows - 0.012, m = (a + b) * 0.5, y = (y0 + y1) * 0.5;
            rel(f, a, b, y0, y1, 0.014, tone);
            rel(f, m - 0.05, m + 0.05, y - 0.010, y + 0.010, 0.034, ToneChrome);
        }
        return f;
    }

    void desk()
    {
        const double hx = W * 0.5, hz = D * 0.5, t = 0.03, pw = qMin(0.42, W * 0.34);
        const FaceTone tone = oneOf(6, {ToneWoodCedar, ToneWoodDark, ToneWoodCedar});
        group(0.8);
        part();
        const int f = box(hx - pw, hx - 0.02, 0.06, H - t, -hz + 0.03, hz - 0.03, tone);
        drawers(f, 0.02, pw - 0.04, 0.02, F[f].wh - 0.02, 3, tone);
        done();
        box(hx - pw + 0.02, hx - 0.04, 0, 0.06, -hz + 0.05, hz - 0.06, ToneHole);
        for (int z : {-1, 1}) leg(-hx + 0.05, z * (hz - 0.05), H - t, 0.05, 0.035, tone);
        group(0.8);
        box(-hx + 0.05, hx - pw, H - t - 0.24, H - t, -hz + 0.05, -hz + 0.07, tone);
        group(0.8);
        part();
        const int g = box(-hx, hx, H - t, H, -hz, hz, tone);
        finish(g + 4, FinBoards, 40, 0.16);
        done();
        if (!det) return;
        group(0.8); // o que fica em cima
        box(-hx + 0.12, -hx + 0.34, H, H + 0.035, -hz + 0.12, -hz + 0.40, ToneCarRed);
        box(-hx + 0.14, -hx + 0.33, H + 0.035, H + 0.065, -hz + 0.13, -hz + 0.38, ToneLinen);
        group(0.8);
        lathe({hx - 0.16, H, -hz + 0.16}, AxY, {{0.036, 0}, {0.040, 0.10}}, ToneCarBlue, 12, false);
        part();
        for (int i = 0; i < 4; ++i) limb({hx - 0.16, H + 0.08, -hz + 0.16}, {hx - 0.19 + 0.022 * i, H + 0.19 + 0.01 * (i % 2), -hz + 0.13 + 0.02 * (i % 3)}, 0.004, 0.004, i % 2 ? ToneRoadYellow : ToneAwningRed);
        done();
        group(0.8);
        part();
        const int p = box(-0.12, 0.10, H, H + 0.004, 0.0 - 0.02, 0.28 - 0.02, ToneBillboard);
        for (int i = 1; i < 7; ++i) lineUv(p + 4, 0.02, 0.035 * i, 0.20, 0.035 * i);
        done();
    }

    void schoolDesk() // mesinha com porta-livros, e a cadeira junto
    {
        const double hx = W * 0.5, hz = D * 0.5, dd = qMin(0.46, D * 0.5), z0 = -hz, z1 = -hz + dd, sy = 0.44;
        group(0.8);
        for (int s : {-1, 1}) {
            pipe({{s * (hx - 0.04), 0.0, z0 + 0.05}, {s * (hx - 0.04), H - 0.13, z0 + 0.05}, {s * (hx - 0.04), H - 0.13, z1 - 0.05}, {s * (hx - 0.04), 0.0, z1 - 0.05}}, 0.013, ToneChrome);
            part();
            limb({s * (hx - 0.04), 0.12, z0 + 0.05}, {s * (hx - 0.04), 0.12, z1 - 0.05}, 0.010, 0.010, ToneChrome);
            done();
        }
        group(0.8);
        part();
        const int b = box(-hx + 0.02, hx - 0.02, H - 0.13, H - 0.025, z0 + 0.02, z1 - 0.02, ToneChrome);
        open(b, 0.03, F[b].ww - 0.03, 0.015, F[b].wh - 0.01, OpDark, 0.10, ToneHole);
        done();
        part();
        const int f = box(-hx, hx, H - 0.025, H, z0, z1, ToneWoodCedar);
        lineUv(f + 4, 0.08, dd - 0.05, W - 0.08, dd - 0.05);
        if (det && rnd(7) < 0.7) { decalUv(f + 4, {{0.12, 0.08}, {0.32, 0.06}, {0.34, 0.30}, {0.14, 0.32}}, ToneBillboard, 1); for (int i = 1; i < 5; ++i) lineUv(f + 4, 0.15, 0.08 + 0.045 * i, 0.31, 0.065 + 0.045 * i); }
        done();
        if (D < 0.75) return;
        // cadeira voltada para a mesa (para -z)
        const double cz = hz - 0.20, cw = qMin(0.40, W * 0.66) * 0.5;
        group(0.8);
        for (int s : {-1, 1}) {
            pipe({{s * cw, 0, cz - 0.17}, {s * cw, sy - 0.02, cz - 0.15}, {s * cw, sy - 0.02, cz + 0.15}, {s * cw, 0, cz + 0.19}}, 0.011, ToneChrome);
        }
        cushion(-cw - 0.01, cw + 0.01, sy - 0.02, sy + 0.012, cz - 0.19, cz + 0.17, ToneWoodCedar, 0.015);
        group(0.8);
        for (int s : {-1, 1}) { part(); limb({s * cw * 0.92, sy, cz + 0.17}, {s * cw * 0.92, H - 0.02, cz + 0.22}, 0.010, 0.010, ToneChrome, false, true); done(); }
        box(-cw, cw, H - 0.20, H - 0.01, cz + 0.185, cz + 0.20, ToneWoodCedar);
    }

    void lockers()
    {
        const double hx = W * 0.5, hz = D * 0.5;
        const FaceTone c = oneOf(8, {ToneCarBlue, ToneCarGreen, ToneFabric, ToneCarRed});
        group(0.8);
        box(-hx, hx, 0, 0.09, -hz, hz - 0.03, ToneHole);
        part();
        const int f = box(-hx, hx, 0.09, H, -hz, hz, c);
        const int n = qMax(1, qRound(W / 0.32));
        const double w = F[f].ww / n, h = F[f].wh;
        for (int k : {0, 1}) for (int i = 0; i < n; ++i) {
            const double u = w * i;
            rel(f + k, u + 0.012, u + w - 0.012, 0.02, h - 0.03, 0.012, c);
            for (int s = 0; s < 4; ++s) { // venezianas em cima e embaixo
                rel(f + k, u + w * 0.28, u + w * 0.72, h - 0.145 - s * 0.035, h - 0.135 - s * 0.035, 0.016, ToneHole);
                rel(f + k, u + w * 0.28, u + w * 0.72, 0.135 + s * 0.035, 0.145 + s * 0.035, 0.016, ToneHole);
            }
            rel(f + k, u + w * 0.76, u + w * 0.86, h * 0.48, h * 0.57, 0.035, ToneChrome);
            rel(f + k, u + w * 0.30, u + w * 0.62, h * 0.70, h * 0.735, 0.016, ToneBillboard);
        }
        done();
    }

    void wardrobe()
    {
        const double hx = W * 0.5, hz = D * 0.5;
        const FaceTone c = oneOf(9, {ToneWoodCedar, ToneWoodDark, ToneBillboard});
        group(0.8);
        box(-hx + 0.03, hx - 0.03, 0, 0.09, -hz + 0.02, hz - 0.04, c);
        part();
        const int f = box(-hx, hx, 0.09, H - 0.06, -hz, hz, c);
        const int n = qMax(2, qRound(W / 0.60));
        const double w = F[f].ww / n, h = F[f].wh, dr = W > 1.0 ? 0.30 : 0.0;
        for (int i = 0; i < n; ++i) {
            const double u = w * i;
            rel(f, u + 0.012, u + w - 0.012, dr + 0.02, h - 0.02, 0.016, c);
            for (const QPointF &q : {QPointF(0.07, 0.42), QPointF(0.50, 0.93)}) {
                const double a = dr + (h - dr) * q.x(), b = dr + (h - dr) * q.y();
                rel(f, u + 0.09, u + w - 0.09, a, b, 0.024, c);
            }
            const double hx0 = i & 1 ? u + 0.045 : u + w - 0.055;
            rel(f, hx0, hx0 + 0.014, h * 0.48, h * 0.57, 0.040, ToneChrome);
        }
        if (dr > 0) drawers(f, 0, F[f].ww, 0.01, dr, 1, c, 2);
        done();
        box(-hx - 0.03, hx + 0.03, H - 0.06, H, -hz, hz + 0.03, c);
    }

    void board()
    {
        const double hx = W * 0.5, hz = D * 0.5, m = 0.05;
        group(0.8);
        part();
        const int f = box(-hx, hx, 0, H, -hz, hz, ToneWoodCedar);
        rectUv(f, m, W - m, m, H - m, ToneBoard, 2);
        done();
        part();
        box(-hx + 0.04, hx - 0.04, 0.0, 0.03, hz, hz + 0.09, ToneWoodCedar); // canaleta
        done();
        part();
        for (int i = 0; i < 3; ++i) limb({-hx * 0.5 + i * 0.13, 0.04, hz + 0.05}, {-hx * 0.5 + i * 0.13 + 0.07, 0.04, hz + 0.05}, 0.007, 0.007, ToneBillboard);
        done();
        box(hx * 0.45, hx * 0.45 + 0.14, 0.03, 0.075, hz + 0.02, hz + 0.07, ToneWoodDark); // apagador
    }

    void fridge()
    {
        const double hx = W * 0.5, hz = D * 0.5, sp = H * 0.68;
        const FaceTone c = oneOf(10, {ToneBillboard, ToneChrome, ToneBillboard});
        group(0.8);
        box(-hx + 0.02, hx - 0.02, 0, 0.06, -hz + 0.03, hz - 0.07, ToneHole);
        cushion(-hx, hx, 0.06, H, -hz, hz - 0.055, c, 0.03);
        for (int k : {0, 1}) {
            const double y0 = k ? sp + 0.008 : 0.075, y1 = k ? H - 0.01 : sp - 0.008;
            cushion(-hx, hx, y0, y1, hz - 0.05, hz, c, 0.02);
            sortBox(-hx, hx, y0, y1, hz - 0.054, hz);
            part();
            limb({-hx + 0.06, k ? y0 + 0.05 : y1 - 0.42, hz + 0.045}, {-hx + 0.06, k ? y0 + 0.30 : y1 - 0.05, hz + 0.045}, 0.012, 0.012, ToneChrome, true, true);
            done();
            sortBox(-hx, 0, y0, y1, hz, hz + 0.05);
        }
        if (det) { // ímãs e um bilhete
            part();
            const int s = sheet({{-hx, sp, hz + 0.003}, {hx, sp, hz + 0.003}, {hx, H, hz + 0.003}, {-hx, H, hz + 0.003}}, {0, H, 0});
            const double y = sp + (H - sp) * 0.45;
            decal(s, {{0.02, y - 0.10, hz + 0.004}, {0.17, y - 0.08, hz + 0.004}, {0.15, y + 0.12, hz + 0.004}, {0.0, y + 0.10, hz + 0.004}}, ToneRoadYellow, 1);
            decal(s, disc({0.09, y + 0.10, hz + 0.005}, AxZ, 0.014, 8), ToneAwningRed, 1);
            decal(s, disc({0.24, y - 0.02, hz + 0.005}, AxZ, 0.022, 8), ToneCarBlue, 1);
            for (int i = 0; i < 3; ++i) line(s, {0.035, y - 0.04 + 0.04 * i, hz + 0.006}, {0.14, y - 0.03 + 0.04 * i, hz + 0.006});
            done();
            sortBox(-hx, hx, sp, H, hz + 0.001, hz + 0.002);
        }
    }

    void kitchen() // armário, pia com torneira e fogão de quatro bocas
    {
        const double hx = W * 0.5, hz = D * 0.5, t = 0.04, stove = W > 1.6 ? 0.62 : 0.0, x1 = hx - stove;
        const FaceTone c = oneOf(11, {ToneBillboard, ToneWoodCedar, ToneAwningGreen});
        group(0.8);
        box(-hx + 0.01, x1 - 0.01, 0, 0.10, -hz + 0.02, hz - 0.08, ToneHole);
        part();
        const int f = box(-hx, x1, 0.10, H - t, -hz, hz - 0.03, c);
        const double w = F[f].ww, h = F[f].wh;
        const int n = qMax(1, qRound(w / 0.48));
        drawers(f, 0, w, h - 0.17, h, 1, c, n);
        for (int i = 0; i < n; ++i) {
            const double a = w * i / n + 0.012, b = w * (i + 1) / n - 0.012;
            rel(f, a, b, 0.012, h - 0.18, 0.014, c);
            const double u = i & 1 ? a + 0.03 : b - 0.05;
            rel(f, u, u + 0.018, h - 0.34, h - 0.22, 0.034, ToneChrome);
        }
        done();
        part();
        const int g = box(-hx - 0.01, x1, H - t, H, -hz, hz, ToneLimestone);
        const double sx = w * 0.45, y = 0.0;
        Q_UNUSED(y);
        rectUv(g + 4, sx - 0.27, sx + 0.27, D * 0.18, D * 0.78, ToneChrome, 2); // cuba
        rectUv(g + 4, sx - 0.24, sx + 0.24, D * 0.22, D * 0.74, ToneSteelDark, 1);
        decalUv(g + 4, {{sx - 0.02, D * 0.46}, {sx, D * 0.44}, {sx + 0.02, D * 0.46}, {sx + 0.02, D * 0.50}, {sx, D * 0.52}, {sx - 0.02, D * 0.50}}, ToneHole, 1);
        done();
        const double fx = -hx + sx;
        pipe({{fx, H, -hz + 0.07}, {fx, H + 0.24, -hz + 0.07}, {fx, H + 0.30, -hz + 0.12}, {fx, H + 0.29, -hz + 0.20}, {fx, H + 0.23, -hz + 0.23}}, 0.012, ToneChrome);
        if (stove <= 0) return;
        group(0.8);
        box(x1 + 0.02, hx - 0.01, 0, 0.08, -hz + 0.02, hz - 0.08, ToneHole);
        part();
        const int s = box(x1 + 0.005, hx, 0.08, H, -hz, hz - 0.02, ToneChrome);
        const double sw = F[s].ww, shh = F[s].wh;
        open(s, sw * 0.12, sw * 0.88, shh * 0.24, shh * 0.68, OpPlate, 0.02, ToneWindow);
        rel(s, sw * 0.10, sw * 0.90, shh * 0.73, shh * 0.76, 0.045, ToneChrome);
        for (int i = 0; i < 5; ++i) rel(s, sw * (0.14 + 0.17 * i), sw * (0.14 + 0.17 * i) + 0.034, shh * 0.88, shh * 0.88 + 0.034, 0.024, ToneSteelDark, ReStar);
        rectUv(s + 4, 0.02, sw - 0.02, 0.03, D - 0.06, ToneSteelDark, 1);
        for (double u : {0.27, 0.73}) for (double v : {0.28, 0.72}) {
            QVector<XY> r1, r2;
            for (int i = 0; i < 14; ++i) { const double a = 2 * M_PI * i / 14; r1.push_back({sw * u + std::cos(a) * 0.095, D * v + std::sin(a) * 0.095}); r2.push_back({sw * u + std::cos(a) * 0.045, D * v + std::sin(a) * 0.045}); }
            decalUv(s + 4, r1, ToneHole, 1);
            decalUv(s + 4, r2, ToneChrome, 1);
            lineUv(s + 4, sw * u - 0.11, D * v, sw * u + 0.11, D * v, false);
            lineUv(s + 4, sw * u, D * v - 0.11, sw * u, D * v + 0.11, false);
        }
        done();
        if (det) { // panela
            group(0.8);
            const double px = x1 + stove * 0.28, pz = -D * 0.20;
            lathe({px, H + 0.01, pz}, AxY, {{0.10, 0}, {0.105, 0.13}}, ToneCarRed, 16);
            lathe({px, H + 0.14, pz}, AxY, {{0.11, 0}, {0.09, 0.025}, {0.02, 0.035}, {0.02, 0.055}}, ToneChrome, 16, false);
            for (int q : {-1, 1}) pipe({{px + q * 0.10, H + 0.10, pz - 0.03}, {px + q * 0.135, H + 0.10, pz - 0.02}, {px + q * 0.135, H + 0.10, pz + 0.02}, {px + q * 0.10, H + 0.10, pz + 0.03}}, 0.007, ToneHole);
        }
    }

    void stool()
    {
        const double r = qMin(W, D) * 0.5;
        group(0.8);
        for (int i = 0; i < 4; ++i) {
            const double a = M_PI * (i + 0.5) / 2;
            part();
            limb({std::cos(a) * r * 0.98, 0, std::sin(a) * r * 0.98}, {std::cos(a) * r * 0.62, H - 0.05, std::sin(a) * r * 0.62}, 0.014, 0.014, ToneSteelDark);
            done();
        }
        for (int i = 0; i < 4; ++i) {
            const double a = M_PI * (i + 0.5) / 2, b = M_PI * (i + 1.5) / 2, k = r * 0.86;
            part();
            limb({std::cos(a) * k, H * 0.34, std::sin(a) * k}, {std::cos(b) * k, H * 0.34, std::sin(b) * k}, 0.010, 0.010, ToneSteelDark);
            done();
        }
        group(0.8);
        lathe({0, H - 0.05, 0}, AxY, {{r * 0.84, 0}, {r * 0.92, 0.015}, {r * 0.92, 0.038}, {r * 0.80, 0.05}}, oneOf(12, {ToneAwningRed, ToneWoodCedar, ToneRubber}), 18, true, 0.6);
    }

    void shade(const Vec3 &c, double r0, double r1, double h, FaceTone tone) // cúpula aberta, com a luz por dentro
    {
        lathe(c, AxY, {{r0, 0}, {r1, h}}, tone, 18, true, 0.5);
        for (int i = F.size() - 2; i < F.size(); ++i) if (F[i].normal.y < -0.5) decal(i, disc({c.x, c.y - 0.003, c.z}, AxY, r0 * 0.94, 18), ToneGlow, 1);
    }
    void floorLamp()
    {
        const double r = qMin(W, D) * 0.5, sh = qMin(0.30, H * 0.22);
        group(0.8);
        lathe({0, 0, 0}, AxY, {{r * 0.62, 0}, {r * 0.62, 0.018}, {0.03, 0.045}}, ToneSteelDark, 16, true, 0.8);
        part();
        limb({0, 0.04, 0}, {0, H - 0.02, 0}, 0.011, 0.011, ToneSteelDark, false, true);
        done();
        group(0.8);
        shade({0, H - sh - 0.03, 0}, r, r * 0.66, sh, ToneCurtain);
        part();
        limb({r * 0.35, H - sh - 0.03, 0}, {r * 0.35, H - sh - 0.20, 0}, 0.003, 0.003, ToneSteelDark);
        limb({r * 0.35, H - sh - 0.20, 0}, {r * 0.35, H - sh - 0.21, 0}, 0.010, 0.010, ToneSteelDark, true, true);
        done();
    }
    void pendant() // pendurada: o objeto vai do teto (H) até a lâmpada (0)
    {
        const double r = qMin(W, D) * 0.5, sh = r * 0.82;
        group(0.8);
        part();
        limb({0, sh + 0.05, 0}, {0, H, 0}, 0.005, 0.005, ToneHole);
        done();
        lathe({0, H - 0.03, 0}, AxY, {{0.05, 0}, {0.05, 0.03}}, ToneSteelDark, 10);
        const FaceTone c = oneOf(13, {ToneAwningGreen, ToneSteelDark, ToneAwningRed});
        lathe({0, 0.02, 0}, AxY, {{r, 0}, {r * 0.92, sh * 0.30}, {r * 0.55, sh * 0.72}, {r * 0.20, sh * 0.92}, {0.028, sh + 0.05}}, c, 18, false, 0.4);
        for (int i = F.size() - 2; i < F.size(); ++i) if (F[i].normal.y < -0.5) decal(i, disc({0, 0.017, 0}, AxY, r * 0.94, 18), ToneGlow, 1);
        ball({0, 0.0, 0}, 0.045, 0.05, 0.045, ToneGlow, 10);
        sortBox(-0.05, 0.05, -0.05, 0.0, -0.05, 0.05);
    }

    void dresser()
    {
        const double hx = W * 0.5, hz = D * 0.5;
        const FaceTone c = oneOf(14, {ToneWoodCedar, ToneWoodDark, ToneBillboard});
        for (int s : {-1, 1}) for (int z : {-1, 1}) leg(s * (hx - 0.06), z * (hz - 0.06), 0.12, 0.055, 0.035, c);
        group(0.8);
        part();
        const int f = box(-hx, hx, 0.12, H - 0.025, -hz, hz - 0.01, c);
        const int rows = qBound(2, qRound((H - 0.15) / 0.22), 6);
        drawers(f, 0.01, F[f].ww - 0.01, 0.01, F[f].wh - 0.01, rows, c, W > 0.85 ? 2 : 1);
        done();
        box(-hx - 0.02, hx + 0.02, H - 0.025, H, -hz, hz + 0.01, c);
    }

    void rug()
    {
        const double hx = W * 0.5, hz = D * 0.5, h = qMax(0.012, qMin(H, 0.03));
        const FaceTone c = oneOf(15, {ToneAwningRed, ToneFabric, ToneFabricWarm, ToneCarGreen});
        solo();
        const int f = box(-hx, hx, 0, h, -hz, hz, c);
        rectUv(f + 4, 0.10, W - 0.10, 0.10, D - 0.10, ToneCurtain, 1);
        rectUv(f + 4, 0.17, W - 0.17, 0.17, D - 0.17, c, 1);
        const int n = qMax(1, qRound(W / 0.62));
        for (int i = 0; i < n; ++i) { const double u = 0.17 + (W - 0.34) * (i + 0.5) / n, r = qMin((W - 0.34) / n, D - 0.34) * 0.36; decalUv(f + 4, {{u - r, D * 0.5}, {u, D * 0.5 - r}, {u + r, D * 0.5}, {u, D * 0.5 + r}}, ToneCurtain, 1); }
        const int k = qBound(6, int(D / 0.05), 60); // franja
        for (int s : {-1, 1}) for (int i = 0; i <= k; ++i) line(f + 4, {s * hx, h + 0.002, -hz + D * i / k}, {s * (hx + 0.06), 0.004, -hz + D * i / k + 0.01});
    }

    void picture()
    {
        const double hx = W * 0.5, hz = D * 0.5, m = qMin(0.05, W * 0.08);
        group(0.8);
        part();
        const int f = box(-hx, hx, 0, H, -hz, hz, oneOf(16, {ToneWoodDark, ToneSteelDark, ToneRoadYellow}));
        rectUv(f, m, W - m, m, H - m, ToneBillboard, 2);
        const double a = m * 2.4;
        rectUv(f, a, W - a, a, H - a, ToneLinen, 1); // passe-partout: o desenho fica para o artista
        done();
    }

    void tv()
    {
        const double hx = W * 0.5, y0 = H * 0.10;
        group(0.8);
        box(-hx * 0.34, hx * 0.34, 0, 0.015, -D * 0.5, D * 0.5, ToneHole);
        box(-0.05, 0.05, 0.015, y0 + 0.02, -0.03, 0.0, ToneHole);
        part();
        const int f = box(-hx, hx, y0, H, -0.015, 0.03, ToneRubber);
        const double w = F[f].ww, h = F[f].wh;
        rectUv(f, 0.018, w - 0.018, 0.03, h - 0.018, ToneWindow, 1);
        lineUv(f, w * 0.12, h * 0.55, w * 0.24, h * 0.86);
        lineUv(f, w * 0.17, h * 0.52, w * 0.32, h * 0.88);
        done();
    }

    void bistro()
    {
        const double r = qMin(W, D) * 0.5;
        group(0.8);
        lathe({0, 0, 0}, AxY, {{r * 0.62, 0}, {r * 0.62, 0.015}, {0.04, 0.05}}, ToneSteelDark, 16, true, 0.8);
        part();
        limb({0, 0.04, 0}, {0, H - 0.03, 0}, 0.032, 0.032, ToneSteelDark);
        done();
        group(0.8);
        const int f = lathe({0, H - 0.03, 0}, AxY, {{r, 0}, {r, 0.03}}, ToneLimestone, 22);
        Q_UNUSED(f);
        decal(F.size() - 1, disc({0, H + 0.002, 0}, AxY, r * 0.92, 22), ToneLimestone, 1);
        if (!det) return;
        group(0.8);
        cup({r * 0.35, H, r * 0.20});
        group(0.8);
        box(-r * 0.40 - 0.03, -r * 0.40 + 0.03, H, H + 0.09, -r * 0.2 - 0.045, -r * 0.2 + 0.045, ToneChrome); // porta-guardanapo
    }
    void cup(const Vec3 &p)
    {
        lathe(p, AxY, {{0.045, 0}, {0.068, 0.012}}, ToneBillboard, 14);
        lathe(p + Vec3(0, 0.012, 0), AxY, {{0.022, 0}, {0.036, 0.055}}, ToneBillboard, 12);
        decal(F.size() - 1, disc(p + Vec3(0, 0.068, 0), AxY, 0.031, 12), ToneWoodDark, 1);
        pipe({p + Vec3(0.033, 0.055, 0), p + Vec3(0.055, 0.050, 0), p + Vec3(0.050, 0.028, 0), p + Vec3(0.028, 0.026, 0)}, 0.004, ToneBillboard);
    }

    void coffee() // máquina de expresso de dois grupos
    {
        const double hx = W * 0.5, hz = D * 0.5;
        group(0.8);
        for (int s : {-1, 1}) for (int z : {-1, 1}) box(s * (hx - 0.05) - 0.02, s * (hx - 0.05) + 0.02, 0, 0.04, z * (hz - 0.06) - 0.02, z * (hz - 0.06) + 0.02, ToneHole);
        part();
        const int b = box(-hx, hx, 0.04, H * 0.26, -hz, hz, ToneChrome);
        finish(b + 4, FinRibs, 0.04, 1);
        done();
        part();
        const int k = box(-hx, hx, H * 0.26, H * 0.62, -hz, -hz + D * 0.55, ToneChrome);
        rectUv(k, 0.04, W - 0.04, 0.02, H * 0.34, ToneSteelDark, 1);
        done();
        part();
        const int f = box(-hx, hx, H * 0.62, H, -hz, hz - 0.03, oneOf(17, {ToneAwningRed, ToneChrome, ToneCarBlue}));
        for (int i = 0; i < 6; ++i) rel(f, W * (0.16 + 0.13 * i), W * (0.16 + 0.13 * i) + 0.022, H * 0.10, H * 0.10 + 0.022, 0.012, ToneBillboard, ReStar);
        rectUv(f, W * 0.40, W * 0.60, H * 0.20, H * 0.31, ToneBillboard, 1);
        done();
        for (double x : {-hx * 0.45, hx * 0.45}) { // porta-filtros
            part();
            limb({x, H * 0.62, hz - 0.12}, {x, H * 0.50, hz - 0.12}, 0.035, 0.035, ToneChrome);
            limb({x, H * 0.54, hz - 0.12}, {x, H * 0.50, hz + 0.05}, 0.012, 0.016, ToneHole, false, true);
            done();
            sortBox(x - 0.04, x + 0.04, H * 0.45, H * 0.61, hz - 0.15, hz + 0.05);
        }
        for (int i = 0; i < 5; ++i) lathe({-hx + 0.08 + i * (W - 0.16) / 4, H, -hz + 0.12}, AxY, {{0.024, 0}, {0.036, 0.055}}, ToneBillboard, 10);
    }

    void bottle(double x, double y, double z, double h, quint32 k)
    {
        const FaceTone c = oneOf(k, {ToneAwningGreen, ToneWoodDark, ToneRoadYellow, ToneCarRed, ToneTaxiGlass});
        const double r = 0.032 + 0.012 * rnd(k + 1);
        lathe({x, y, z}, AxY, {{r, 0}, {r, h * 0.58}, {r * 0.36, h * 0.74}, {r * 0.36, h}}, c, 9, false, 0.6);
    }
    void wallShelf() // duas prateleiras com mão-francesa, garrafas e potes
    {
        const double hx = W * 0.5, hz = D * 0.5;
        const int rows = qBound(1, qRound(H / 0.45), 4);
        for (int r = 0; r < rows; ++r) {
            const double y = H * r / rows;
            group(0.8);
            for (double x : {-hx * 0.75, hx * 0.75}) {
                part();
                limb({x, y, -hz + 0.01}, {x, y - 0.0, hz - 0.03}, 0.010, 0.010, ToneSteelDark);
                limb({x, y - 0.15, -hz + 0.01}, {x, y - 0.01, hz - 0.05}, 0.008, 0.008, ToneSteelDark);
                done();
            }
            box(-hx, hx, y + 0.01, y + 0.04, -hz, hz, ToneWoodCedar);
            const int n = qBound(3, int(W / 0.14), 24);
            for (int i = 0; i < n; ++i) {
                const quint32 k = 300 + r * 40 + i;
                if (rnd(k + 5) < 0.22) continue;
                const double x = -hx + 0.08 + (W - 0.16) * i / (n - 1);
                if (rnd(k + 9) < 0.3) lathe({x, y + 0.04, 0}, AxY, {{0.045, 0}, {0.045, 0.11}, {0.038, 0.115}, {0.038, 0.135}}, i % 2 ? ToneBillboard : ToneFabricWarm, 10, false);
                else bottle(x, y + 0.04, 0, 0.24 + 0.07 * rnd(k + 11), k);
            }
        }
    }

    void benchSeat()
    {
        const double hx = W * 0.5, hz = D * 0.5;
        const int n = qMax(2, qRound(W / 1.2) + 1);
        for (int i = 0; i < n; ++i) {
            const double x = -hx + 0.12 + (W - 0.24) * i / (n - 1);
            group(0.8);
            box(x - 0.03, x + 0.03, 0, H - 0.05, -hz + 0.04, hz - 0.04, ToneWoodDark);
        }
        group(0.8);
        part();
        const int f = box(-hx, hx, H - 0.05, H, -hz, hz, ToneWoodCedar);
        finish(f + 4, FinBoards, 30, D / 3.0);
        const int seats = qMax(1, qRound(W / 0.6));
        for (int i = 1; i < seats; ++i) rel(f + 4, W * i / seats - 0.012, W * i / seats + 0.012, 0.03, D - 0.03, 0.03, ToneWoodDark);
        done();
    }

    void curtain() // duas folhas franzidas, presas no varão
    {
        const double hx = W * 0.5, y1 = H - 0.05;
        const FaceTone c = oneOf(18, {ToneFabric, ToneAwningRed, ToneCurtain, ToneFabricWarm});
        group(0.8);
        part();
        limb({-hx - 0.10, H - 0.03, 0}, {hx + 0.10, H - 0.03, 0}, 0.014, 0.014, ToneWoodDark, true, true);
        for (int s : {-1, 1}) limb({s * (hx + 0.10), H - 0.03, 0}, {s * (hx + 0.11), H - 0.03, 0}, 0.030, 0.030, ToneWoodDark, true, true);
        done();
        for (int s : {-1, 1}) {
            part(false);
            const int n = 12;
            const double w = W * 0.30, tie = H * 0.40;
            QVector<QVector<Vec3>> sec;
            for (double y : {0.02, tie, y1}) {
                QVector<Vec3> row;
                const double k = y == tie ? 0.62 : 1.0;
                for (int i = 0; i <= n; ++i) row.push_back({s * (hx - w * k * i / n), y, 0.012 + (i & 1 ? 0.035 : -0.012) * (y == tie ? 0.7 : 1.0)});
                sec.push_back(row);
            }
            for (int q : {-1, 1}) { // frente e avesso
                const int first = F.size();
                for (int j = 0; j < 2; ++j) for (int i = 0; i < n; ++i) { // em triângulos: a dobra torce na altura do laço
                    const Vec3 back = (sec[j][i] + sec[j + 1][i + 1]) * 0.5 - Vec3(0, 0, q * 1.0);
                    face({sec[j][i], sec[j][i + 1], sec[j + 1][i + 1]}, back, c, false);
                    face({sec[j][i], sec[j + 1][i + 1], sec[j + 1][i]}, back, c, false);
                }
                weld(first, F.size(), 0.55);
            }
            done();
        }
    }
};

} // namespace NanquimScene3d

#endif // NANQUIM_SCENE_INTERIOR_H
