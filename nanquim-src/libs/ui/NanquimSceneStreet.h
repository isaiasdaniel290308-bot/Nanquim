/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_SCENE_STREET_H
#define NANQUIM_SCENE_STREET_H

#include "NanquimSceneParts.h"
#include "NanquimSceneVehicles.h"

/**
 * O que fica na rua e no telhado: postes, semáforos, árvores, asfalto, viaduto e o mobiliário
 * miúdo (hidrante, lixeira, caçamba, entrada do metrô, ar-condicionado...).
 *
 * Peças pequenas esticam com o objeto. As que crescem por repetição (grade, dormente, vidro do
 * abrigo) usam a medida real e só ganham mais unidades.
 */
namespace NanquimScene3d
{

constexpr int TREE_TYPES = 6;
inline const ObjectSpec &treeSpec(int type)
{
    static const ObjectSpec specs[TREE_TYPES] = {
        {"Árvore de rua", 4.0, 7.0, 4.0}, {"Pinheiro", 3.4, 8.0, 3.4},   {"Canteiro", 1.6, 1.1, 1.0},
        {"Árvore no inverno", 4.2, 7.2, 4.2}, {"Cerca viva", 2.4, 1.1, 0.7}, {"Vaso de planta", 0.7, 1.3, 0.7},
    };
    return specs[qBound(0, type, TREE_TYPES - 1)];
}

enum PropType {
    PropHydrant = 0, PropBasket, PropMailbox, PropBench, PropBags, PropDumpster, PropCrate, PropCone, PropBarrier, PropMeter,
    PropNewsBoxes, PropSubwayEntrance, PropBusShelter, PropFoodCart, PropPhone, PropBikeRack, PropSign, PropRoofUnit, PropVent,
    PropBulkhead, PropSkylight, PropAntenna, PropDuct, PropClothesline, PropBarrel
};
constexpr int PROP_TYPES = 25;
inline const ObjectSpec &propSpec(int type)
{
    static const ObjectSpec specs[PROP_TYPES] = {
        {"Hidrante", 0.42, 0.80, 0.42},      {"Lixeira", 0.58, 0.88, 0.58},        {"Caixa de correio", 0.56, 1.28, 0.62},
        {"Banco de praça", 1.80, 0.84, 0.64}, {"Sacos de lixo", 1.50, 0.70, 1.00}, {"Caçamba de lixo", 1.95, 1.40, 1.40},
        {"Caixote", 0.80, 0.70, 0.80},       {"Cone", 0.40, 0.74, 0.40},           {"Cavalete de obra", 1.80, 1.06, 0.62},
        {"Parquímetro", 0.24, 1.48, 0.20},   {"Caixas de jornal", 1.50, 1.24, 0.46}, {"Entrada do metrô", 2.40, 3.00, 5.20},
        {"Ponto de ônibus", 4.20, 2.55, 1.50}, {"Carrinho de lanche", 1.90, 2.40, 1.10}, {"Cabine telefônica", 0.96, 2.45, 0.96},
        {"Bicicletário", 0.90, 0.92, 0.10},  {"Placa", 0.62, 2.70, 0.10},          {"Ar-condicionado", 1.80, 1.30, 1.40},
        {"Exaustor", 0.62, 1.40, 0.62},      {"Guarita da escada", 2.40, 2.90, 3.00}, {"Claraboia", 2.20, 0.90, 1.40},
        {"Antenas", 1.60, 2.80, 1.00},       {"Dutos", 3.20, 0.95, 1.00},          {"Varal", 3.40, 1.95, 0.30},
        {"Tambor", 0.60, 0.90, 0.60},
    };
    return specs[qBound(0, type, PROP_TYPES - 1)];
}

class SceneStreet : public PartBuilder
{
public:
    using PartBuilder::PartBuilder;

    // ============================================================================================
    // ÁRVORES
    // ============================================================================================
    void tree()
    {
        switch (qBound(0, obj.variant, TREE_TYPES - 1)) {
        case 0: broadleaf(); break;
        case 1: pine(); break;
        case 2: planter(); break;
        case 3: bareTree(); break;
        case 4: hedge(); break;
        default: pot(); break;
        }
    }

private:
    Vec3 crownC, crownR;

    void crownPuff(const Vec3 &dir, double reach, double r, int style, quint32 k)
    {
        const Vec3 c(crownC.x + dir.x * crownR.x * reach, crownC.y + dir.y * crownR.y * reach, crownC.z + dir.z * crownR.z * reach);
        puff(c, r, qBound(0.0, 0.48 + dir.y * 0.42 + (rnd(k + 900) - 0.5) * 0.22, 1.0), style, quint32(k * 131 + 17) ^ seed);
    }
    static Vec3 onSphere(int i, int n) // pontos bem espalhados em uma esfera
    {
        const double y = 1.0 - 2.0 * (i + 0.5) / n, a = i * 2.39996323, r = std::sqrt(qMax(0.0, 1.0 - y * y));
        return {std::cos(a) * r, y, std::sin(a) * r};
    }

    void broadleaf()
    {
        const int form = pick(1, 3); // redonda, alta, aberta em cima
        const double fork = H * (form == 1 ? 0.26 : 0.34), tr = qBound(0.05, qMin(W, D) * 0.036 + H * 0.006, 0.34);
        const double lean = (rnd(2) - 0.5) * 0.10 * W;
        const double low = H * (form == 1 ? 0.24 : form == 2 ? 0.44 : 0.36);
        crownC = {lean, (low + H) * 0.5, 0};
        crownR = {W * 0.5, (H - low) * 0.5, D * 0.5};
        // tronco e galhos, em um grupo que termina onde a copa começa
        group(0.9);
        part();
        const Vec3 base(0, 0, 0), knee(lean * 0.35, fork * 0.55, 0), top(lean * 0.7, fork, 0);
        for (int i = 0; i < 4; ++i) { // raiz
            const double a = i * 1.6 + rnd(3) * 3.0;
            limb({std::cos(a) * tr * 1.5, 0, std::sin(a) * tr * 1.5}, {0, tr * 3.2, 0}, tr * 0.42, tr * 0.8, ToneBark);
        }
        limb(base, knee, tr * 1.12, tr * 0.92, ToneBark, false, true);
        limb(knee, top, tr * 0.92, tr * 0.80, ToneBark, true, true);
        const int nb = 5;
        for (int i = 0; i < nb; ++i) {
            const double a = 2.0 * M_PI * (i + rnd(10 + i) * 0.6) / nb, sp = 0.40 + 0.25 * rnd(20 + i);
            const Vec3 e(crownC.x + std::cos(a) * crownR.x * sp, low + (H - low) * (0.22 + 0.22 * rnd(30 + i)), std::sin(a) * crownR.z * sp);
            const Vec3 m = (top + e) * 0.5 + Vec3(0, -0.04 * H, 0);
            limb(top, m, tr * 0.58, tr * 0.40, ToneBark, true, true);
            limb(m, e, tr * 0.40, tr * 0.20, ToneBark, true, true);
        }
        limb(top, {crownC.x, crownC.y, 0}, tr * 0.7, tr * 0.3, ToneBark, true, true);
        done();
        group(0.9);
        G[curGroup].overPrev = true;
        part();
        const double rm = qMin(qMin(crownR.x, crownR.z), crownR.y);
        const int n = 30;
        for (int i = 0; i < 6; ++i) crownPuff(onSphere(i, 6), 0.34, rm * 0.52, 0, 100 + i); // miolo
        for (int i = 0; i < n; ++i) {
            Vec3 d = onSphere(i, n);
            if (d.y < -0.80) continue;
            d.y = qMax(d.y, form == 2 ? -0.30 : -0.62);
            const double taper = form == 1 ? 1.0 - 0.34 * qMax(0.0, d.y) : form == 2 ? 0.80 + 0.22 * d.y : 1.0;
            const double r = rm * (0.27 + 0.11 * rnd(200 + i)) * (d.y < -0.3 ? 0.86 : 1.0);
            crownPuff({d.x * taper, d.y, d.z * taper}, 0.74 + 0.10 * rnd(300 + i), r, 0, 400 + i);
        }
        done();
    }

    void bareTree()
    {
        group(0.9);
        part();
        const double tr = qBound(0.05, qMin(W, D) * 0.034 + H * 0.006, 0.32);
        for (int i = 0; i < 4; ++i) {
            const double a = i * 1.6 + rnd(3) * 3.0;
            limb({std::cos(a) * tr * 1.5, 0, std::sin(a) * tr * 1.5}, {0, tr * 3.2, 0}, tr * 0.42, tr * 0.8, ToneBark);
        }
        branch({0, 0, 0}, {0.03, 1, 0.02}, H * 0.34, tr, 0, 1);
        done();
    }
    void branch(const Vec3 &a, const Vec3 &dir, double len, double r, int level, quint32 key)
    {
        const Vec3 u = norm3(dir);
        const Vec3 b = a + u * len;
        const double re = r * 0.72;
        const double lx = W * 0.5 / qMax(0.001, std::hypot(b.x, b.z));
        const Vec3 e = lx < 1.0 ? Vec3(b.x * lx, qMin(b.y, H), b.z * lx) : Vec3(b.x, qMin(b.y, H), b.z);
        limb(a, e, r, re, ToneBark, level > 0, true);
        if (level >= 5 || r < 0.008) return;
        const int kids = level == 0 ? 4 : level < 3 ? 3 : 2;
        for (int k = 0; k < kids; ++k) {
            const quint32 kk = key * 5 + k + 1;
            const double az = 2.0 * M_PI * (k + rnd(kk) * 0.7) / kids + level * 0.9, open = 0.38 + 0.42 * rnd(kk + 7000);
            Vec3 s = norm3(cross3(u, std::abs(u.y) < 0.9 ? Vec3(0, 1, 0) : Vec3(1, 0, 0)));
            const Vec3 t = cross3(u, s);
            const Vec3 d = u * std::cos(open) + (s * std::cos(az) + t * std::sin(az)) * std::sin(open) + Vec3(0, 0.16, 0);
            branch(e, d, len * (level == 0 ? 0.62 : 0.74) * (0.8 + 0.35 * rnd(kk + 9000)), re * (k == 0 ? 0.82 : 0.62), level + 1, kk);
        }
    }

    void pine()
    {
        const double tr = qBound(0.05, qMin(W, D) * 0.04, 0.30);
        group(0.9);
        part();
        limb({0, 0, 0}, {0, H * 0.30, 0}, tr * 1.15, tr * 0.85, ToneBark);
        done();
        group(0.9);
        G[curGroup].overPrev = true;
        part();
        limb({0, H * 0.18, 0}, {0, H * 0.94, 0}, tr * 0.8, tr * 0.12, ToneBark);
        done();
        part();
        const int tiers = 8;
        for (int t = 0; t < tiers; ++t) {
            const double f = double(t) / (tiers - 1), y = H * (0.19 + 0.71 * f), rad = (1.0 - f * 0.93);
            const int n = qMax(3, qRound(10 * rad) + 1);
            const double r = qMin(W, D) * (0.075 + 0.085 * rad);
            for (int i = 0; i < n; ++i) {
                const double a = 2.0 * M_PI * (i + 0.5 * (t & 1)) / n + rnd(50 + t);
                const double k = 0.5 * rad * 0.80;
                puff({std::cos(a) * W * k, y + (rnd(60 + t * 11 + i) - 0.5) * H * 0.02, std::sin(a) * D * k}, r, qBound(0.0, 0.22 + 0.55 * f + 0.25 * rnd(70 + t * 11 + i), 1.0), 1, quint32(t * 37 + i) ^ seed);
            }
            if (t < tiers - 2) puff({0, y + H * 0.03, 0}, r * 1.5, 0.35, 1, quint32(t * 91) ^ seed);
        }
        puff({0, H * 0.95, 0}, qMin(W, D) * 0.075, 0.9, 1, seed);
        done();
    }

    void planter()
    {
        const double b = qMin(0.55, H * 0.46), t = 0.10;
        group();
        part();
        box(-W * 0.5, W * 0.5, 0, b - 0.07, -D * 0.5, D * 0.5, ToneLimestone);
        done();
        part();
        const int f = box(-W * 0.5 - 0.03, W * 0.5 + 0.03, b - 0.07, b, -D * 0.5 - 0.03, D * 0.5 + 0.03, ToneLimestone);
        rectUv(f + 4, t + 0.03, W + 0.03 - t, t + 0.03, D + 0.03 - t, ToneSoil, 1);
        done();
        group(0.9);
        part();
        foliageBox(-W * 0.5 + 0.06, W * 0.5 - 0.06, b, H, -D * 0.5 + 0.06, D * 0.5 - 0.06, 0);
        done();
        if (det) { // flores
            for (int i = 0; i < qBound(3, int(W * 5), 12); ++i) {
                part();
                const Vec3 c((rnd(700 + i) - 0.5) * W * 0.8, H * (0.92 + 0.1 * rnd(720 + i)), (rnd(740 + i) - 0.5) * D * 0.8);
                limb(c, c + Vec3(0, 0.001, 0), 0.035, 0.035, i % 2 ? ToneAwningRed : ToneRoadYellow, true, true);
                done();
            }
        }
    }
    void foliageBox(double x0, double x1, double y0, double y1, double z0, double z1, int style)
    {
        const double r = qBound(0.10, qMin(y1 - y0, qMin(x1 - x0, z1 - z0)) * 0.34, 0.42);
        auto steps = [&](double a, double b) { return qBound(1, qRound((b - a - 2 * r) / (r * 1.05)) + 1, 14); };
        const int nx = steps(x0, x1), ny = steps(y0, y1), nz = steps(z0, z1);
        auto pos = [&](double a, double b, int i, int n) { return n == 1 ? (a + b) * 0.5 : a + r * 0.9 + (b - a - 1.8 * r) * i / (n - 1); };
        int k = 0;
        for (int j = 0; j < ny; ++j) for (int i = 0; i < nx; ++i) for (int q = 0; q < nz; ++q, ++k) {
            const double jit = style == 2 ? 0.05 : 0.30;
            puff({pos(x0, x1, i, nx) + (rnd(800 + k) - 0.5) * r * jit, pos(y0, y1, j, ny) + (rnd(860 + k) - 0.5) * r * jit, pos(z0, z1, q, nz) + (rnd(930 + k) - 0.5) * r * jit},
                 r * (0.92 + 0.22 * rnd(990 + k)), qBound(0.0, 0.18 + 0.66 * (ny == 1 ? 0.7 : double(j) / (ny - 1)) + 0.2 * rnd(1050 + k), 1.0), style, quint32(k * 57 + 5) ^ seed);
        }
    }
    void hedge()
    {
        group(0.9);
        part();
        foliageBox(-W * 0.5, W * 0.5, 0, H, -D * 0.5, D * 0.5, 2);
        done();
    }

    void pot()
    {
        const double b = H * 0.34, r = qMin(W, D) * 0.5;
        group();
        lathe({0, 0, 0}, AxY, {{r * 0.52, 0}, {r * 0.70, b * 0.84}, {r * 0.78, b * 0.84}, {r * 0.78, b}}, ToneFabricWarm, 16, false);
        decal(F.size() - 1, disc({0, b + 0.003, 0}, AxY, r * 0.66, 14), ToneSoil, 1);
        group(0.9);
        // folhas compridas em arco
        const int n = 13;
        for (int i = 0; i < n; ++i) {
            part();
            const double a = i * 2.39996 + rnd(4) * 6, sp = r * (0.35 + 0.75 * double(i % 5) / 4), h = b + (H - b) * (1.0 - 0.55 * double(i % 5) / 4);
            const Vec3 p0(std::cos(a) * r * 0.12, b, std::sin(a) * r * 0.12), p1(std::cos(a) * sp * 0.45, b + (h - b) * 0.62, std::sin(a) * sp * 0.45), p2(std::cos(a) * sp * 1.05, h, std::sin(a) * sp * 1.05);
            const FaceTone t = i % 3 == 0 ? ToneLeafLight : i % 3 == 1 ? ToneFoliage : ToneLeafDark;
            limb(p0, p1, 0.010, r * 0.10, t, true, true);
            limb(p1, p2, r * 0.10, 0.008, t, true, true);
            done();
        }
    }

public:
    // ============================================================================================
    // POSTES
    // ============================================================================================
    void lamp()
    {
        const int kind = obj.variant == 0 ? (W >= 1.8 ? 2 : 0) : qBound(0, obj.variant - 1, 2); // 0 = luminária, 1 = clássico, 2 = semáforo
        const double r = qBound(0.055, H * 0.012, 0.10);
        const FaceTone tone = kind == 1 ? ToneCarGreen : ToneSteelDark;
        group();
        // base de ferro fundido
        lathe({0, 0, 0}, AxY, {{r * 3.0, 0}, {r * 3.0, 0.10}, {r * 2.3, 0.16}, {r * 2.1, 0.62}, {r * 1.4, 0.78}, {r * 1.25, 0.86}}, tone, 8, false, 0.80);
        if (kind == 1) {
            crook(r, tone);
            return;
        }
        part();
        limb({0, 0.84, 0}, {0, H - 0.55, 0}, r * 1.15, r * 0.85, tone, false, true);
        done();
        const double span = qMax(1.0, W);
        if (kind == 0) {
            // braço curvo com a luminária
            pipe({{0, H - 0.60, 0}, {0.05, H - 0.30, 0}, {0.22, H - 0.10, 0}, {0.50, H - 0.02, 0}, {span - 0.35, H, 0}}, r * 0.55, tone);
            head(span - 0.40, H);
            lampExtras(r);
            return;
        }
        group();
        const double y = H - 0.55;
        part();
        limb({0, y, 0}, {span, y + 0.18, 0}, r * 0.75, r * 0.45, tone, true, true);
        done();
        part();
        limb({0, y + 0.55, 0}, {span * 0.62, y + 0.14, 0}, 0.014, 0.014, tone); // tirante
        limb({0, y - 0.05, 0}, {0, y + 0.62, 0}, r * 0.8, r * 0.6, tone, false, true);
        done();
        signalHead(span - 0.16, y - 0.02, 0.0);
        if (span > 3.2) signalHead(span * 0.52, y - 0.08, 0.0);
        // placas com o nome das ruas
        part();
        const int a = box(0.16, 1.02, y - 0.34, y - 0.12, 0.030, 0.050, ToneSignGreen);
        for (int k : {0, 1}) { rel(a + k, 0.025, F[a + k].ww - 0.025, 0.025, F[a + k].wh - 0.025, 0.002, ToneSignGreen); for (int i = 0; i < 6; ++i) lineUv(a + k, 0.12 + i * 0.11, 0.07, 0.18 + i * 0.11, 0.15); }
        done();
        group();
        part();
        const int b = box(0.055, 0.075, y - 0.60, y - 0.38, 0.10, 0.96, ToneSignGreen);
        for (int k : {2, 3}) { rel(b + k, 0.025, F[b + k].ww - 0.025, 0.025, F[b + k].wh - 0.025, 0.002, ToneSignGreen); for (int i = 0; i < 6; ++i) lineUv(b + k, 0.12 + i * 0.11, 0.07, 0.18 + i * 0.11, 0.15); }
        done();
        // sinal de pedestre
        group();
        part();
        const double py = qMin(2.75, H * 0.48);
        const int p = box(-0.16, 0.24, py, py + 0.42, r + 0.06, r + 0.24, ToneSteelDark);
        rectUv(p, 0.04, 0.36, 0.04, 0.38, ToneHole, 1);
        for (const QPointF &q : {QPointF(0.20, 0.30)}) decalUv(p, {{q.x() - 0.025, q.y()}, {q.x() + 0.025, q.y()}, {q.x() + 0.025, q.y() + 0.045}, {q.x() - 0.025, q.y() + 0.045}}, ToneBillboard, 1);
        decalUv(p, {{0.17, 0.18}, {0.23, 0.18}, {0.24, 0.29}, {0.16, 0.29}}, ToneBillboard, 1);
        decalUv(p, {{0.13, 0.08}, {0.165, 0.08}, {0.215, 0.18}, {0.18, 0.18}}, ToneBillboard, 1);
        decalUv(p, {{0.24, 0.08}, {0.275, 0.08}, {0.225, 0.18}, {0.19, 0.18}}, ToneBillboard, 1);
        limb({0, py + 0.32, 0}, {0, py + 0.32, r + 0.08}, 0.02, 0.02, tone);
        done();
        part();
        const int bt = box(-0.07, 0.07, 1.02, 1.24, r, r + 0.07, ToneRoadYellow); // botão
        decalUv(bt, {{0.045, 0.06}, {0.095, 0.06}, {0.095, 0.11}, {0.045, 0.11}}, ToneChrome, 1);
        done();
    }

private:
    void lampExtras(double r)
    {
        if (!det || rnd(5) < 0.35) return;
        part(); // aviso de estacionamento
        const int s = box(-0.17, 0.17, 2.15, 2.62, r + 0.01, r + 0.022, ToneBillboard);
        rectUv(s, 0.02, 0.32, 0.33, 0.45, ToneAwningRed, 1);
        for (int i = 0; i < 4; ++i) lineUv(s, 0.05, 0.07 + i * 0.06, 0.29, 0.07 + i * 0.06);
        done();
    }
    void head(double x, double y) // cabeça de cobra
    {
        part();
        loft({{{x - 0.05, y - 0.05, -0.05}, {x - 0.05, y - 0.05, 0.05}, {x - 0.05, y + 0.05, 0.05}, {x - 0.05, y + 0.05, -0.05}},
              {{x + 0.18, y - 0.09, -0.13}, {x + 0.18, y - 0.09, 0.13}, {x + 0.18, y + 0.08, 0.10}, {x + 0.18, y + 0.08, -0.10}},
              {{x + 0.50, y - 0.07, -0.12}, {x + 0.50, y - 0.07, 0.12}, {x + 0.50, y + 0.05, 0.08}, {x + 0.50, y + 0.05, -0.08}},
              {{x + 0.62, y - 0.05, -0.05}, {x + 0.62, y - 0.05, 0.05}, {x + 0.62, y + 0.01, 0.04}, {x + 0.62, y + 0.01, -0.04}}}, true, ToneChrome, true, true, true, 0.80);
        const int fi = sheet({{x + 0.14, y - 0.095, -0.10}, {x + 0.52, y - 0.08, -0.10}, {x + 0.52, y - 0.08, 0.10}, {x + 0.14, y - 0.095, 0.10}}, {x + 0.3, y + 0.3, 0});
        decal(fi, {{x + 0.16, y - 0.098, -0.09}, {x + 0.50, y - 0.083, -0.08}, {x + 0.50, y - 0.083, 0.08}, {x + 0.16, y - 0.098, 0.09}}, ToneGlow, 1);
        done();
    }
    void crook(double r, FaceTone tone) // poste antigo, de cajado
    {
        part();
        limb({0, 0.84, 0}, {0, H - 0.9, 0}, r * 1.05, r * 0.75, tone, false, true);
        done();
        for (double y : {0.95, H * 0.62, H - 0.95}) {
            part();
            limb({0, y - 0.03, 0}, {0, y + 0.03, 0}, r * 1.6, r * 1.6, tone);
            done();
        }
        const double R = qMin(0.52, qMax(0.35, W * 0.42)), cy = H - R;
        QVector<Vec3> p{{0, H - 0.95, 0}};
        for (int i = 0; i <= 9; ++i) {
            const double a = M_PI - (M_PI * 1.05) * i / 9.0;
            p.push_back({R + std::cos(a) * R, cy + std::sin(a) * R, 0});
        }
        pipe(p, r * 0.5, tone);
        pipe({{0.02, H - 1.15, 0}, {0.18, H - 1.02, 0}, {0.26, H - 0.82, 0}, {0.17, H - 0.70, 0}, {0.10, H - 0.80, 0}}, r * 0.28, tone); // voluta
        const Vec3 e = p.last();
        lathe({e.x, e.y - 0.42, 0}, AxY, {{0.05, 0.40}, {0.09, 0.32}, {0.24, 0.20}, {0.25, 0.17}}, tone, 14, true, 0.5);
        lathe({e.x, e.y - 0.62, 0}, AxY, {{0.02, 0.0}, {0.13, 0.05}, {0.19, 0.20}, {0.20, 0.37}}, ToneGlow, 14, true, 0.5);
    }
    void signalHead(double x, double top, double z)
    {
        const double h = 1.02, w = 0.34;
        part();
        const int f = box(x - w * 0.5, x + w * 0.5, top - h, top, z - 0.10, z + 0.10, ToneTaxiYellow);
        const FaceTone c[3] = {ToneSignGreen, ToneRoadYellow, ToneAwningRed};
        for (int k = 0; k < 2; ++k) {
            const double q = k ? -1 : 1;
            for (int i = 0; i < 3; ++i) {
                const Vec3 o(x, top - h + 0.17 + i * 0.34, z + q * 0.103);
                decal(f + k, disc(o, AxZ, 0.130, 14), ToneHole, 1);
                decal(f + k, disc(o + Vec3(0, 0, q * 0.002), AxZ, 0.105, 14), c[i], 1);
            }
            for (int i = 1; i < 3; ++i) lineUv(f + k, 0, 0.34 * i, w, 0.34 * i, false);
        }
        done();
        for (int q : {-1, 1}) { // palas
            part(false);
            for (int i = 0; i < 3; ++i) {
                const double cy = top - h + 0.17 + i * 0.34;
                QVector<Vec3> a, b;
                for (int s = 0; s <= 6; ++s) {
                    const double t = -0.25 + (M_PI + 0.5) * s / 6.0;
                    a.push_back({x + std::cos(t) * 0.135, cy + std::sin(t) * 0.135, z + q * 0.10});
                    b.push_back({x + std::cos(t) * 0.135, cy + std::sin(t) * 0.135 - 0.02, z + q * 0.27});
                }
                const int first = F.size();
                for (int s = 0; s < 6; ++s) {
                    face({a[s], a[s + 1], b[s + 1], b[s]}, {x, cy, z + q * 0.18}, ToneTaxiYellow, false);
                }
                weld(first, F.size(), 0.5);
                const int inner = F.size(); // por dentro da pala
                for (int s = 0; s < 6; ++s) {
                    const Vec3 m = (a[s] + a[s + 1]) * 0.5;
                    face({a[s], a[s + 1], b[s + 1], b[s]}, m + (m - Vec3(x, cy, m.z)) * 4.0, ToneHole, false);
                }
                weld(inner, F.size(), 0.3);
            }
            done();
            sortBox(x - 0.14, x + 0.14, top - h, top, q > 0 ? z + 0.10 : z - 0.27, q > 0 ? z + 0.27 : z - 0.10);
        }
        part();
        limb({x, top - 0.01, z}, {x, top + 0.16, z}, 0.025, 0.025, ToneSteelDark);
        done();
    }

public:
    void powerPole()
    {
        const double r = qBound(0.10, D * 0.45, 0.20), arm = qBound(1.2, W, 3.0);
        const double yTop = H - 0.35, yMid = H - 1.15;
        group();
        part();
        limb({0, 0, 0}, {0, H, 0}, r * 1.08, r * 0.72, ToneBark);
        done();
        for (double y : {1.2, 1.5}) { // cinta e etiqueta
            if (!det) break;
            part();
            const int f = box(-0.05, 0.05, y, y + 0.13, r + 0.01, r + 0.02, y > 1.3 ? ToneRoadYellow : ToneChrome);
            Q_UNUSED(f);
            done();
        }
        for (int i = 0; i < 6; ++i) { // degraus
            part();
            const double y = 2.4 + i * 0.42, s = i & 1 ? 1 : -1;
            if (y > yMid - 0.6) break;
            limb({0, y, 0}, {s * (r + 0.13), y, 0}, 0.012, 0.012, ToneSteelDark);
            done();
        }
        for (double y : {yTop, yMid}) {
            const double a = y == yTop ? arm : arm * 0.82;
            part();
            box(-a * 0.5, a * 0.5, y, y + 0.12, r * 0.75, r * 0.75 + 0.10, ToneWoodCedar);
            done();
            part();
            for (int s : {-1, 1}) limb({0, y - 0.45, r * 0.7}, {s * a * 0.32, y + 0.04, r * 0.8}, 0.014, 0.014, ToneChrome);
            done();
            for (double k : {-0.44, -0.16, 0.16, 0.44}) {
                part();
                const Vec3 c(a * k, y + 0.12, r * 0.75 + 0.05);
                limb(c, c + Vec3(0, 0.05, 0), 0.016, 0.016, ToneSteelDark);
                limb(c + Vec3(0, 0.05, 0), c + Vec3(0, 0.14, 0), 0.05, 0.034, ToneBillboard, false, true);
                done();
            }
        }
        // transformador
        const double ty = H - 2.35;
        lathe({r + 0.34, ty, 0}, AxY, {{0.20, 0}, {0.23, 0.03}, {0.23, 0.74}, {0.24, 0.76}, {0.10, 0.84}}, ToneChrome, 14, false, 0.80);
        part();
        for (double x : {0.24, 0.44}) limb({r + x, ty + 0.78, 0.05}, {r + x, ty + 0.98, 0.05}, 0.032, 0.022, ToneBillboard, false, true);
        limb({r + 0.24, ty + 0.98, 0.05}, {0.1 * arm, yMid + 0.10, r}, 0.008, 0.008, ToneSteelDark);
        limb({r + 0.44, ty + 0.98, 0.05}, {0.36 * arm, yMid + 0.10, r}, 0.008, 0.008, ToneSteelDark);
        done();
        part();
        for (double y : {ty + 0.16, ty + 0.56}) limb({0, y, 0}, {r + 0.12, y, 0}, 0.03, 0.03, ToneSteelDark);
        done();
        sortBox(0, r + 0.1, ty, ty + 0.7, -0.05, 0.05);
        part(); // eletroduto
        limb({-r * 0.9, 0, r * 0.5}, {-r * 0.72, H * 0.62, r * 0.5}, 0.025, 0.025, ToneChrome, false, true);
        done();
    }

    // ============================================================================================
    // ASFALTO, FAIXA E TRILHO
    // ============================================================================================
    void road()
    {
        const double h = qBound(0.03, H, 0.08), hx = W * 0.5, hz = D * 0.5, y = h + 0.004;
        solo();
        if (obj.variant == 1) {
            track(h);
            return;
        }
        if (obj.variant == 2) { // faixa pintada, como a amarela da beira da plataforma
            const int f = box(-hx, hx, 0, qMin(H, 0.05), -hz, hz, ToneRoadYellow);
            if (D > W) finish(f + 4, FinTiles, qMax(0.1, W), 0.60);
            return;
        }
        const bool stripes = D <= 5.5 && obj.variant == 0;
        const int f = stripes ? face({{-hx, h, hz}, {hx, h, hz}, {hx, h, -hz}, {-hx, h, -hz}}, {0, 0, 0}, ToneAsphalt, false) - 4 : box(-hx, hx, 0, h, -hz, hz, ToneAsphalt);
        const int top = f + 4;
        // a pista emenda na próxima e no cruzamento: só as bordas compridas levam traço
        auto bare = [&](int fi, bool all) {
            Face3D &q = F[fi];
            q.nb.fill(Vec3(0, 0, 0), q.verts.size());
            for (int k = 0; k < q.verts.size(); ++k) {
                const Vec3 e = q.verts[(k + 1) % q.verts.size()] - q.verts[k];
                const Vec3 ax = localToWorld(obj, 1, 0, 0) - localToWorld(obj, 0, 0, 0);
                if (all || std::abs(dot3(e, ax)) > 0.01) q.nb[k] = Vec3(0, 2, 0);
            }
        };
        if (stripes) bare(top, true);
        else for (int k = 0; k < 5; ++k) bare(f + k, k < 2 || obj.variant == 3);
        auto quad = [&](double x0, double x1, double z0, double z1, FaceTone t, int k = 1) { decal(top, {{x0, y, z1}, {x1, y, z1}, {x1, y, z0}, {x0, y, z0}}, t, k); };
        if (stripes) { // faixa de pedestre: barras de 60 cm a cada 1,20 m, e linha de retenção
            const int n = qBound(3, qRound(W * 0.95 / 1.20), 34);
            const double pitch = W * 0.95 / n;
            for (int i = 0; i < n; ++i) {
                const double c = -W * 0.475 + (i + 0.5) * pitch;
                quad(c - pitch * 0.25, c + pitch * 0.25, -hz + 0.10, hz - 0.10, ToneRoadWhite);
            }
            return;
        }
        // eixo amarelo duplo, faixas tracejadas e, nas bordas, a linha da sarjeta
        const bool plain = obj.variant == 3; // sem pintura: miolo de cruzamento, beco, pátio
        const bool lanes = W >= 9.0 && !plain;
        if (!plain) for (int s : {-1, 1}) quad(s * 0.14 - 0.055, s * 0.14 + 0.055, -hz, hz, ToneRoadYellow);
        const int dashes = qBound(2, int(D / 9.0), 40);
        const double step = D / dashes;
        if (lanes) {
            for (double x : {-hx * 0.5, hx * 0.5}) for (int i = 0; i < dashes; ++i) quad(x - 0.06, x + 0.06, -hz + step * (i + 0.18), -hz + step * (i + 0.18) + 3.0, ToneRoadWhite);
        }
        if (!plain) for (int s : {-1, 1}) line(top, {s * (hx - 0.42), y, -hz}, {s * (hx - 0.42), y, hz});
        // bueiros, remendos e rachaduras, sempre nos mesmos lugares
        const int holes = qBound(1, int(D / 14.0), 6);
        for (int i = 0; i < holes; ++i) {
            const Vec3 c((rnd(20 + i) - 0.5) * W * 0.62, y, -hz + D * (i + 0.3 + 0.4 * rnd(30 + i)) / holes);
            manhole(top, c);
        }
        const int patches = qBound(1, int(D / 11.0), 8);
        for (int i = 0; i < patches; ++i) {
            const double cx = (rnd(40 + i) - 0.5) * W * 0.8, cz = -hz + D * (i + rnd(50 + i)) / patches, w = 0.5 + rnd(60 + i) * 1.3, d = 0.8 + rnd(70 + i) * 2.2;
            if (std::abs(cx) < w * 0.5 + 0.3) continue;
            decal(top, {{cx - w * 0.5, y, cz + d * 0.5}, {cx + w * 0.5, y, cz + d * 0.48}, {cx + w * 0.48, y, cz - d * 0.5}, {cx - w * 0.5, y, cz - d * 0.47}}, ToneSteelDark, 1);
        }
        const int cracks = qBound(2, int(D / 6.0), 14);
        for (int i = 0; i < cracks; ++i) {
            Vec3 p((rnd(80 + i) - 0.5) * W * 0.86, y, -hz + D * rnd(100 + i));
            for (int k = 0; k < 4; ++k) {
                const Vec3 q = p + Vec3((rnd(120 + i * 5 + k) - 0.5) * 0.9, 0, 0.25 + 0.55 * rnd(200 + i * 5 + k));
                if (q.z > hz || std::abs(q.x) > hx) break;
                line(top, p, q);
                p = q;
            }
        }
        if (!plain) for (int s : {-1, 1}) { // bocas de lobo na sarjeta
            const double cz = (rnd(300 + s) - 0.5) * D * 0.6, cx = s * (hx - 0.30);
            quad(cx - 0.24, cx + 0.24, cz - 0.45, cz + 0.45, ToneHole);
            for (int i = 1; i < 6; ++i) line(top, {cx - 0.24, y + 0.001, cz - 0.45 + 0.15 * i}, {cx + 0.24, y + 0.001, cz - 0.45 + 0.15 * i}, false);
        }
    }

private:
    void manhole(int fi, const Vec3 &c)
    {
        decal(fi, disc(c, AxY, 0.42, 18), ToneSteelDark, 2);
        decal(fi, disc(c + Vec3(0, 0.001, 0), AxY, 0.34, 16), ToneSteelDark, 1);
        for (int i = -2; i <= 2; ++i) {
            const double w = std::sqrt(qMax(0.0, 0.33 * 0.33 - i * i * 0.0144)) * 0.95;
            line(fi, c + Vec3(-w, 0.002, i * 0.12), c + Vec3(w, 0.002, i * 0.12));
            line(fi, c + Vec3(i * 0.12, 0.002, -w), c + Vec3(i * 0.12, 0.002, w));
        }
    }

    void track(double h) // leito com dormentes e dois trilhos, mais o terceiro trilho do metrô
    {
        const double hx = W * 0.5, hz = D * 0.5, y = h + 0.004;
        const int f = box(-hx, hx, 0, h, -hz, hz, ToneTar);
        const int n = qBound(2, qRound(D / 0.62), 90);
        for (int i = 0; i < n; ++i) {
            const double z = -hz + D * (i + 0.5) / n;
            decal(f + 4, {{-1.25, y, z + 0.13}, {1.25, y, z + 0.13}, {1.25, y, z - 0.13}, {-1.25, y, z - 0.13}}, ToneWoodDark, 1);
        }
        for (int i = 0; i < n * 2; ++i) { // brita
            const Vec3 p((rnd(20 + i) - 0.5) * W * 0.96, y, -hz + D * rnd(300 + i));
            line(f + 4, p, p + Vec3(0.10, 0, 0.05));
        }
        // trilhos em trechos, para o vagão e a plataforma passarem na frente e atrás direito
        const int m = qBound(1, qRound(D / 5.0), 12);
        for (int s : {-1, 1}) for (int i = 0; i < m; ++i) {
            const double z0 = -hz + D * i / m, z1 = -hz + D * (i + 1) / m, x = s * 0.7175;
            group();
            box(x - 0.065, x + 0.065, h, h + 0.02, z0, z1, ToneRust);
            box(x - 0.012, x + 0.012, h + 0.02, h + 0.11, z0, z1, ToneRust);
            box(x - 0.035, x + 0.035, h + 0.11, h + 0.15, z0, z1, ToneChrome);
        }
        if (hx > 1.55) for (int i = 0; i < m; ++i) {
            const double z0 = -hz + D * i / m, z1 = -hz + D * (i + 1) / m;
            group();
            box(1.36, 1.44, h, h + 0.16, z0, z1, ToneRust);
            box(1.30, 1.54, h + 0.24, h + 0.28, z0, z1, ToneWoodDark);
        }
    }

public:
    // ============================================================================================
    // VIADUTO DO METRÔ
    // ============================================================================================
    void viaduct()
    {
        const FaceTone tone = obj.look % 3 == 1 ? ToneCarGreen : obj.look % 3 == 2 ? ToneRust : ToneSteelDark;
        const double hx = W * 0.5, hz = D * 0.5, deck = qMax(2.4, H - 0.75), px = hx * 0.78;
        const int bays = qBound(1, qRound(D / 6.6), 8);
        const double bay = D / bays, gd = 0.95; // altura da viga de chapa
        for (int i = 0; i <= bays; ++i) { // pórticos
            const double z = -hz + bay * i + (i == 0 ? 0.35 : i == bays ? -0.35 : 0.0);
            for (int s : {-1, 1}) {
                group();
                const double x = s * px, top = deck - gd - 0.62;
                box(x - 0.42, x + 0.42, 0, 0.34, z - 0.42, z + 0.42, ToneLimestone);
                part();
                const int f = box(x - 0.21, x + 0.21, 0.34, top, z - 0.21, z + 0.21, tone);
                for (int k = 0; k < 4; ++k) { // cantoneiras rebitadas e treliça de chapa
                    const double w = F[f + k].ww, h = F[f + k].wh;
                    rel(f + k, 0, 0.09, 0, h, 0.018, tone, ReBox, true);
                    rel(f + k, w - 0.09, w, 0, h, 0.018, tone, ReBox, true);
                    const int n = qBound(3, qRound(h / 0.42), 16);
                    for (int q = 0; q < n; ++q) lineUv(f + k, q & 1 ? w - 0.09 : 0.09, h * q / n, q & 1 ? 0.09 : w - 0.09, h * (q + 1) / n, false);
                }
                done();
                box(x - 0.28, x + 0.28, 0.34, 0.50, z - 0.28, z + 0.28, tone);
                sortBox(x - 0.28, x + 0.28, 0.34, 0.50, z - 0.28, z + 0.28);
                for (int q : {-1, 1}) { // mão francesa curva
                    part(false);
                    prismZ({{x + q * 0.21, top - 0.95}, {x + q * 0.30, top - 0.55}, {x + q * 0.52, top - 0.22}, {x + q * 0.95, top}, {x + q * 0.21, top}}, z - 0.05, z + 0.05, tone, false, 0.6);
                    done();
                }
            }
            group(); // travessa
            part();
            const int f = box(-hx, hx, deck - gd - 0.62, deck - gd, z - 0.17, z + 0.17, tone);
            girder(f, 0.62, 0.9);
            done();
        }
        for (int i = 0; i < bays; ++i) {
            const double z0 = -hz + bay * i, z1 = z0 + bay;
            for (double x : {-hx + 0.16, -0.72, 0.72, hx - 0.16}) { // longarinas
                group();
                part();
                const int f = box(x - 0.13, x + 0.13, deck - gd, deck, z0, z1, tone);
                girder(f + 2, gd, 1.1);
                girder(f + 3, gd, 1.1);
                done();
            }
            group(); // dormentes: de baixo se vê o céu entre eles
            const int n = qBound(4, qRound(bay / 0.55), 14);
            for (int k = 0; k < n; ++k) {
                const double z = z0 + bay * (k + 0.5) / n;
                box(-hx + 0.02, hx - 0.02, deck, deck + 0.17, z - 0.11, z + 0.11, ToneWoodDark);
            }
            for (double x : {-hx * 0.5 - 0.72, -hx * 0.5 + 0.72, hx * 0.5 - 0.72, hx * 0.5 + 0.72}) {
                if (W < 5.0 && x > 0) break;
                box((W < 5.0 ? x + hx * 0.5 : x) - 0.035, (W < 5.0 ? x + hx * 0.5 : x) + 0.035, deck + 0.17, deck + 0.30, z0, z1, ToneChrome);
            }
            for (int s : {-1, 1}) { // passarela e guarda-corpo
                group();
                const double x = s * hx;
                box(s > 0 ? x - 0.62 : x, s > 0 ? x : x + 0.62, deck + 0.18, deck + 0.23, z0, z1, ToneWoodCedar);
                part();
                for (double y : {0.62, 1.12}) limb({x, deck + 0.18 + y, z0}, {x, deck + 0.18 + y, z1}, 0.024, 0.024, tone, true, true);
                const int posts = qMax(2, qRound(bay / 1.6));
                for (int k = 0; k <= posts; ++k) limb({x, deck + 0.18, z0 + bay * k / posts}, {x, deck + 1.32, z0 + bay * k / posts}, 0.026, 0.026, tone, true, true);
                done();
            }
        }
    }

private:
    void girder(int fi, double h, double step) // viga de chapa: mesas, enrijecedores e rebites
    {
        const double w = F[fi].ww;
        rel(fi, 0, w, 0, 0.07, 0.07, F[fi].tone, ReBox, true);
        rel(fi, 0, w, h - 0.07, h, 0.07, F[fi].tone, ReBox, true);
        const int n = qBound(1, qRound(w / step), 24);
        for (int i = 0; i <= n; ++i) {
            const double u = qBound(0.03, w * i / n, w - 0.03);
            rel(fi, u - 0.03, u + 0.03, 0.07, h - 0.07, 0.055, F[fi].tone);
        }
    }

public:
    // ============================================================================================
    // CAIXA D'ÁGUA, OUTDOOR E ESCADA DE INCÊNDIO
    // ============================================================================================
    void waterTower()
    {
        const double leg = H * 0.42, tank = H * 0.38, cone = H * 0.20, r = qMin(W, D) * 0.45;
        const double kx = W / qMin(W, D), kz = D / qMin(W, D);
        const double q = r * 0.76;
        group();
        scale = {kx, 1.0, kz};
        const double t = qBound(0.045, r * 0.06, 0.10);
        part(); // pernas e travamento, vistos por fora
        for (int s : {-1, 1}) for (int z : {-1, 1}) limb({s * q * 1.12, 0, z * q * 1.12}, {s * q, leg, z * q}, t, t, ToneSteelDark);
        done();
        auto brace = [&](const Vec3 &a, const Vec3 &b, double y0, double y1) {
            limb({a.x, y0, a.z}, {b.x, y1, b.z}, t * 0.32, t * 0.32, ToneSteelDark);
            limb({b.x, y0, b.z}, {a.x, y1, a.z}, t * 0.32, t * 0.32, ToneSteelDark);
        };
        const Vec3 c[4] = {{-q * 1.06, 0, q * 1.06}, {q * 1.06, 0, q * 1.06}, {q * 1.06, 0, -q * 1.06}, {-q * 1.06, 0, -q * 1.06}};
        for (int i = 0; i < 4; ++i) {
            part();
            const Vec3 &a = c[i], &b = c[(i + 1) % 4];
            brace(a, b, leg * 0.04, leg * 0.50);
            brace(a, b, leg * 0.52, leg * 0.95);
            for (double y : {0.51, 0.96}) limb({a.x, leg * y, a.z}, {b.x, leg * y, b.z}, t * 0.6, t * 0.6, ToneSteelDark);
            done();
        }
        part(); // cano de descida
        limb({0, 0, 0}, {0, leg, 0}, t * 1.3, t * 1.3, ToneSteelDark);
        done();
        const int joists = det ? 7 : 5;
        for (int i = 0; i < joists; ++i) box(-r * 1.06, r * 1.06, leg, leg + 0.10, -r + 2 * r * i / (joists - 1) - 0.04, -r + 2 * r * i / (joists - 1) + 0.04, ToneWoodDark);
        const double y0 = leg + 0.10;
        const int n = 18;
        const int first = lathe({0, y0, 0}, AxY, {{r, 0}, {r * 0.965, tank}}, ToneWoodCedar, n, true, 0.5);
        const int bands = det ? 7 : 5;
        for (int i = 0; i < n; ++i) { // aduelas e aros
            const int fi = first + i;
            const double a0 = 2 * M_PI * (i + 0.5) / n, a1 = 2 * M_PI * (i + 1.5) / n, am = (a0 + a1) * 0.5;
            auto P = [&](double a, double f) { const double rr = (r + (r * 0.965 - r) * f) * (a == am ? std::cos(M_PI / n) : 1.0) + 0.004; return Vec3(std::cos(a) * rr, y0 + tank * f, std::sin(a) * rr); };
            line(fi, P(a0, 0), P(a0, 1));
            line(fi, P(am, 0), P(am, 1));
            for (int b = 0; b < bands; ++b) {
                const double f = 0.06 + 0.88 * std::pow(double(b) / (bands - 1), 1.25);
                line(fi, P(a0, f), P(a1, f), false);
            }
        }
        lathe({0, y0 + tank, 0}, AxY, {{r * 1.07, 0}, {r * 1.07, 0.03}, {0.0, cone}}, ToneSteelDark, n, true, 0.5);
        for (int i = 0; i < n; i += 1) { // costuras do chapéu
            const double a = 2 * M_PI * (i + 0.5) / n;
            line(F.size() - n + i, {std::cos(a) * r * 1.07, y0 + tank + 0.032, std::sin(a) * r * 1.07}, {0, y0 + tank + cone + 0.003, 0});
        }
        part();
        limb({0, y0 + tank + cone - 0.04, 0}, {0, y0 + tank + cone + 0.10, 0}, 0.05, 0.03, ToneSteelDark, false, true);
        done();
        part(); // escada
        for (double x : {-0.17, 0.17}) limb({x, 0.1, r * 1.10}, {x, y0 + tank + 0.12, r * 1.06}, 0.014, 0.014, ToneSteelDark);
        const int rungs = qBound(5, int((y0 + tank) / 0.34), 26);
        for (int i = 1; i < rungs; ++i) limb({-0.17, 0.1 + (y0 + tank) * i / rungs, r * 1.08}, {0.17, 0.1 + (y0 + tank) * i / rungs, r * 1.08}, 0.010, 0.010, ToneSteelDark);
        done();
        sortBox(-0.2, 0.2, 0, H, r * 1.07, r * 1.12);
        scale = {1, 1, 1};
    }

    void billboard()
    {
        const double leg = H * 0.36, bd = qMax(0.16, qMin(D, 0.35)), hx = W * 0.5;
        const int posts = qBound(2, qRound(W / 2.4) + 1, 7);
        group();
        for (int i = 0; i < posts; ++i) {
            const double x = -hx * 0.84 + W * 0.84 * i / (posts - 1);
            box(x - 0.07, x + 0.07, 0, H * 0.97, -bd * 0.5 - 0.15, -bd * 0.5 - 0.01, ToneSteelDark);
            part();
            limb({x, 0, -bd * 0.5 - 0.16 - H * 0.34}, {x, H * 0.80, -bd * 0.5 - 0.14}, 0.045, 0.045, ToneSteelDark); // escora
            limb({x, H * 0.30, -bd * 0.5 - 0.14 - H * 0.21}, {x, H * 0.30, -bd * 0.5 - 0.14}, 0.03, 0.03, ToneSteelDark);
            done();
            if (i + 1 < posts) {
                const double x2 = -hx * 0.84 + W * 0.84 * (i + 1) / (posts - 1);
                part();
                limb({x, 0.06, -bd * 0.5 - 0.08}, {x2, leg, -bd * 0.5 - 0.08}, 0.022, 0.022, ToneSteelDark);
                limb({x2, 0.06, -bd * 0.5 - 0.08}, {x, leg, -bd * 0.5 - 0.08}, 0.022, 0.022, ToneSteelDark);
                done();
            }
        }
        part();
        const int f = box(-hx, hx, leg, H, -bd * 0.5, bd * 0.5, ToneSteelDark);
        const double m = qMin(0.16, W * 0.03);
        rel(f, 0, W, 0, m, 0.05, ToneSteelDark);
        rel(f, 0, W, H - leg - m, H - leg, 0.05, ToneSteelDark);
        rel(f, 0, m, m, H - leg - m, 0.05, ToneSteelDark);
        rel(f, W - m, W, m, H - leg - m, 0.05, ToneSteelDark);
        rectUv(f, m, W - m, m, H - leg - m, ToneBillboard, 1);
        const int sheets = qBound(1, qRound(W / 1.6), 6);
        for (int i = 1; i < sheets; ++i) lineUv(f, W * i / sheets, m, W * i / sheets, H - leg - m);
        finish(f + 1, FinRibs, 0.6, 1);
        done();
        // passarela com guarda-corpo e refletores
        group();
        const double z0 = bd * 0.5 + 0.06, z1 = bd * 0.5 + 0.66, y = leg - 0.12;
        part();
        const int w = box(-hx, hx, y - 0.05, y, z0, z1, ToneSteelDark);
        finish(w + 4, FinRibs, 0.12, 1);
        finish(w + 5, FinRibs, 0.12, 1);
        done();
        part();
        for (double h : {0.45, 0.90}) limb({-hx, y + h, z1}, {hx, y + h, z1}, 0.018, 0.018, ToneSteelDark, true, true);
        const int np = qBound(2, qRound(W / 1.1), 12);
        for (int i = 0; i <= np; ++i) limb({-hx + W * i / np, y, z1}, {-hx + W * i / np, y + 0.90, z1}, 0.018, 0.018, ToneSteelDark, true, true);
        done();
        const int lamps = qBound(2, qRound(W / 1.5), 7);
        for (int i = 0; i < lamps; ++i) {
            const double x = -hx + W * (i + 0.5) / lamps;
            part();
            limb({x, y, z1 - 0.04}, {x, y - 0.02, z1 + 0.42}, 0.016, 0.016, ToneSteelDark);
            limb({x, y - 0.02, z1 + 0.42}, {x, y + 0.10, z1 + 0.50}, 0.016, 0.016, ToneSteelDark, true);
            done();
            part();
            const int l = box(x - 0.14, x + 0.14, y + 0.08, y + 0.22, z1 + 0.42, z1 + 0.60, ToneSteelDark);
            rectUv(l + 1, 0.03, 0.25, 0.02, 0.12, ToneGlow, 1);
            done();
        }
    }

    void fireEscape()
    {
        const int levels = qBound(2, qRound(H / 3.0), 10);
        const double fh = H / levels, hx = W * 0.5, hz = D * 0.5, rh = 0.92, r = 0.016;
        for (int lv = 0; lv < levels; ++lv) {
            const double y = lv * fh + 0.12;
            const bool flip = lv & 1;
            group();
            part(); // piso de barras chatas
            const int f = box(-hx, hx, y, y + 0.05, -hz, hz, ToneSteelDark);
            finish(f + 4, FinRibs, 0.10, 1);
            finish(f + 5, FinRibs, 0.10, 1);
            done();
            for (int s : {-1, 1}) { // mãos-francesas
                part();
                limb({s * hx * 0.86, y, hz * 0.9}, {s * hx * 0.86, y - 0.75, -hz}, r * 1.3, r * 1.3, ToneSteelDark);
                done();
            }
            // guarda-corpo: frente e lados, uma peça cada
            auto rail = [&](const Vec3 &a, const Vec3 &b) {
                const Vec3 d = b - a;
                const double len = std::sqrt(dot3(d, d));
                part();
                for (double h : {rh, rh * 0.12}) limb(a + Vec3(0, h, 0), b + Vec3(0, h, 0), r, r, ToneSteelDark, true, true);
                const int n = qBound(2, qRound(len / 0.15), 40);
                for (int i = 0; i <= n; ++i) {
                    const bool post = i == 0 || i == n || (n > 8 && i == n / 2);
                    limb(a + d * (double(i) / n), a + d * (double(i) / n) + Vec3(0, rh, 0), post ? r * 1.3 : r * 0.5, post ? r * 1.3 : r * 0.5, ToneSteelDark);
                }
                done();
            };
            rail({-hx, y + 0.05, -hz}, {-hx, y + 0.05, hz});
            rail({hx, y + 0.05, -hz}, {hx, y + 0.05, hz});
            rail({-hx, y + 0.05, hz}, {hx, y + 0.05, hz});
            if (lv + 1 < levels) { // lance até o piso de cima
                group();
                const double x0 = (flip ? 0.70 : -0.70) * hx, x1 = -x0, y0 = y + 0.05, y1 = y + fh, za = -hz * 0.10, zb = hz * 0.72;
                part();
                for (double z : {za, zb}) limb({x0, y0, z}, {x1, y1, z}, 0.035, 0.035, ToneSteelDark, true, true);
                done();
                const int n = qBound(6, qRound((y1 - y0) / 0.24), 14);
                for (int i = 1; i < n; ++i) {
                    const double x = x0 + (x1 - x0) * i / n, yy = y0 + (y1 - y0) * i / n;
                    box(x - 0.09, x + 0.09, yy - 0.012, yy + 0.012, za, zb, ToneSteelDark);
                }
                for (double z : {za, zb}) {
                    part();
                    limb({x0, y0 + 0.80, z}, {x1, y1 + 0.80, z}, r, r, ToneSteelDark, true, true);
                    for (double t : {0.02, 0.5, 0.98}) limb({x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, z}, {x0 + (x1 - x0) * t, y0 + (y1 - y0) * t + 0.80, z}, r, r, ToneSteelDark);
                    done();
                }
            } else { // escada de marinheiro para o telhado
                group();
                part();
                for (double x : {-hx * 0.75, -hx * 0.75 + 0.36}) limb({x, y, -hz + 0.05}, {x, H + 0.6, -hz + 0.05}, r, r, ToneSteelDark, true, true);
                for (int i = 0; i < 9; ++i) limb({-hx * 0.75, y + 0.3 + i * 0.32, -hz + 0.05}, {-hx * 0.75 + 0.36, y + 0.3 + i * 0.32, -hz + 0.05}, r * 0.7, r * 0.7, ToneSteelDark);
                done();
            }
        }
        group(); // escada retrátil
        part();
        const double x0 = hx * 0.30, x1 = hx * 0.30 + 0.42, lo = -qMin(1.3, qMax(0.0, obj.y - 0.4)), hi = 1.5;
        for (double x : {x0, x1}) limb({x, lo, hz + 0.07}, {x, hi, hz + 0.07}, r * 1.2, r * 1.2, ToneSteelDark, true, true);
        for (double yy = lo + 0.15; yy < hi; yy += 0.30) limb({x0, yy, hz + 0.07}, {x1, yy, hz + 0.07}, r * 0.8, r * 0.8, ToneSteelDark);
        done();
    }

    // ============================================================================================
    // MOBILIÁRIO MIÚDO
    // ============================================================================================
    void prop()
    {
        const int v = qBound(0, obj.variant, PROP_TYPES - 1);
        const ObjectSpec &n = propSpec(v);
        const bool fit = v != PropSubwayEntrance && v != PropBusShelter && v != PropDuct && v != PropBench && v != PropClothesline && v != PropBulkhead && v != PropRoofUnit && v != PropSkylight;
        if (fit) scale = {W / n.w, H / n.h, D / n.d};
        group();
        switch (v) {
        case PropHydrant: hydrant(); break;
        case PropBasket: basket(); break;
        case PropMailbox: mailbox(); break;
        case PropBench: bench(); break;
        case PropBags: bags(); break;
        case PropDumpster: dumpster(); break;
        case PropCrate: crate(); break;
        case PropCone: cone(); break;
        case PropBarrier: barrier(); break;
        case PropMeter: meter(); break;
        case PropNewsBoxes: newsBoxes(); break;
        case PropSubwayEntrance: subwayEntrance(); break;
        case PropBusShelter: busShelter(); break;
        case PropFoodCart: foodCart(); break;
        case PropPhone: phone(); break;
        case PropBikeRack: bikeRack(); break;
        case PropSign: sign(); break;
        case PropRoofUnit: roofUnit(); break;
        case PropVent: vent(); break;
        case PropBulkhead: bulkhead(); break;
        case PropSkylight: skylight(); break;
        case PropAntenna: antenna(); break;
        case PropDuct: duct(); break;
        case PropClothesline: clothesline(); break;
        default: barrel(); break;
        }
    }

private:
    void hydrant()
    {
        const FaceTone c = oneOf(1, {ToneCarRed, ToneCarRed, ToneSteelDark, ToneRoadYellow}), cap = c == ToneSteelDark ? ToneChrome : ToneSteelDark;
        lathe({0, 0, 0}, AxY, {{0.17, 0}, {0.17, 0.045}, {0.115, 0.055}, {0.105, 0.50}, {0.135, 0.505}, {0.135, 0.545}}, c, 14, false);
        lathe({0, 0.545, 0}, AxY, {{0.12, 0}, {0.115, 0.05}, {0.075, 0.12}, {0.03, 0.145}, {0.03, 0.20}}, cap, 14, false);
        sortBox(-0.13, 0.13, 0.545, 0.80, -0.13, 0.13);
        lathe({0, 0.40, 0.10}, AxZ, {{0.075, 0}, {0.075, 0.05}, {0.088, 0.05}, {0.088, 0.09}, {0.03, 0.10}, {0.03, 0.125}}, cap, 12, false);
        sortBox(-0.08, 0.08, 0.3, 0.5, 0.115, 0.23);
        for (int s : {-1, 1}) {
            lathe({s * 0.10, 0.42, 0}, AxX, {{0.052, 0}, {0.052, s * 0.05}, {0.062, s * 0.05}, {0.062, s * 0.085}, {0.022, s * 0.09}, {0.022, s * 0.11}}, cap, 10, false);
            sortBox(s > 0 ? 0.115 : -0.21, s > 0 ? 0.21 : -0.115, 0.36, 0.48, -0.06, 0.06);
        }
        for (int i = 0; i < 6; ++i) { // parafusos do flange
            const double a = 2 * M_PI * i / 6;
            part();
            limb({std::cos(a) * 0.145, 0.045, std::sin(a) * 0.145}, {std::cos(a) * 0.145, 0.065, std::sin(a) * 0.145}, 0.014, 0.014, cap, false, true);
            done();
        }
        part(); // corrente
        limb({0.09, 0.44, 0.07}, {0.05, 0.31, 0.15}, 0.005, 0.005, ToneSteelDark);
        limb({0.05, 0.31, 0.15}, {0.02, 0.38, 0.19}, 0.005, 0.005, ToneSteelDark);
        done();
    }

    void basket() // cesto de arame das calçadas de NY
    {
        const double R0 = 0.215, R1 = 0.285, h = 0.86;
        ball({0.01, 0.44, 0.0}, 0.205, 0.39, 0.205, ToneRubber, 12);
        sortBox(-0.05, 0.05, 0.1, 0.8, -0.05, 0.05);
        const int n = 20;
        for (int half = 0; half < 4; ++half) { // um quarto por peça, para o fundo ficar atrás do saco
            part();
            for (int i = half * n / 4; i <= (half + 1) * n / 4; ++i) {
                const double a = 2 * M_PI * i / n;
                limb({std::cos(a) * R0, 0.04, std::sin(a) * R0}, {std::cos(a) * R1, h, std::sin(a) * R1}, 0.0045, 0.0045, ToneCarGreen);
            }
            for (double y : {0.04, 0.24, 0.45, 0.66, h}) {
                const double rr = R0 + (R1 - R0) * (y - 0.04) / (h - 0.04), t = y == h || y < 0.05 ? 0.013 : 0.0055;
                for (int i = 0; i < n / 4; ++i) {
                    const double a = 2 * M_PI * (half * n / 4 + i) / n, b = a + 2 * M_PI / n;
                    limb({std::cos(a) * rr, y, std::sin(a) * rr}, {std::cos(b) * rr, y, std::sin(b) * rr}, t, t, ToneCarGreen, true, true);
                }
            }
            done();
            const double am = 2 * M_PI * (half + 0.5) / 4, cx = std::cos(am), cz = std::sin(am);
            sortBox(cx > 0 ? 0.06 : -0.29, cx > 0 ? 0.29 : -0.06, 0, h, cz > 0 ? 0.06 : -0.29, cz > 0 ? 0.29 : -0.06);
        }
        if (det) {
            lathe({0.05, 0.80, 0.02}, AxY, {{0.032, 0}, {0.042, 0.11}}, ToneBillboard, 10); // copo de café por cima
            sortBox(-0.05, 0.05, 0.81, 0.95, -0.05, 0.05);
        }
    }

    void mailbox()
    {
        const double hx = 0.27;
        for (int s : {-1, 1}) for (int z : {-1, 1}) box(s * 0.20 - 0.03, s * 0.20 + 0.03, 0, 0.17, z * 0.22 - 0.03, z * 0.22 + 0.03, ToneSteelDark);
        QVector<XY> pr{{0.30, 0.17}, {0.30, 0.94}}; // perfil (z, y): corpo reto e tampo em arco
        for (int i = 0; i <= 8; ++i) {
            const double a = M_PI * i / 8.0;
            pr.push_back({std::cos(a) * 0.30, 0.95 + std::sin(a) * 0.30});
        }
        pr.push_back({-0.30, 0.17});
        const int f = prismX(pr, -hx, hx, ToneMailBlue, true, 0.55);
        Q_UNUSED(f);
        part();
        const int s = sheet({{-hx, 0.17, 0.304}, {hx, 0.17, 0.304}, {hx, 1.2, 0.304}, {-hx, 1.2, 0.304}}, {0, 0.5, 0});
        decal(s, {{-0.21, 0.90, 0.305}, {0.21, 0.90, 0.305}, {0.21, 1.04, 0.297}, {-0.21, 1.04, 0.297}}, ToneMailBlue, 2);
        decal(s, {{-0.11, 0.95, 0.306}, {0.11, 0.95, 0.306}, {0.11, 0.975, 0.306}, {-0.11, 0.975, 0.306}}, ToneHole, 1);
        decal(s, {{-0.19, 0.56, 0.305}, {0.19, 0.56, 0.305}, {0.19, 0.80, 0.305}, {-0.19, 0.80, 0.305}}, ToneBillboard, 1);
        for (int i = 0; i < 3; ++i) line(s, {-0.14, 0.63 + i * 0.05, 0.307}, {0.14, 0.63 + i * 0.05, 0.307});
        decal(s, {{-0.19, 0.22, 0.305}, {0.19, 0.22, 0.305}, {0.19, 0.50, 0.305}, {-0.19, 0.50, 0.305}}, ToneMailBlue, 1);
        done();
        sortBox(-hx, hx, 0.17, 1.2, 0.30, 0.31);
    }

    void bench()
    {
        const double hx = W * 0.5, sy = 0.44, zb = -D * 0.5, zf = D * 0.5;
        const int feet = qMax(2, qRound(W / 1.0) + 1);
        for (int i = 0; i < feet; ++i) {
            const double x = -hx + 0.08 + (W - 0.16) * i / (feet - 1);
            part();
            limb({x, 0, zf - 0.06}, {x, sy, zf - 0.10}, 0.026, 0.026, ToneSteelDark, false, true);
            limb({x, 0, zb + 0.02}, {x, sy, zb + 0.13}, 0.026, 0.026, ToneSteelDark, false, true);
            limb({x, sy, zf - 0.06}, {x, sy - 0.02, zb + 0.13}, 0.026, 0.026, ToneSteelDark, true, true);
            limb({x, sy, zb + 0.13}, {x, H, zb + 0.03}, 0.024, 0.024, ToneSteelDark, true, true);
            done();
            if (i == 0 || i == feet - 1 || det) {
                pipe({{x, sy, zf - 0.09}, {x, sy + 0.21, zf - 0.05}, {x, sy + 0.235, zf - 0.12}, {x, sy + 0.23, zb + 0.10}}, 0.020, ToneSteelDark);
                sortBox(x - 0.02, x + 0.02, sy + 0.04, sy + 0.26, zb + 0.08, zf);
            }
        }
        const int slats = 5;
        for (int i = 0; i < slats; ++i) {
            const double z = zb + 0.17 + (D - 0.26) * i / (slats - 1);
            box(-hx, hx, sy + 0.005, sy + 0.04, z - 0.043, z + 0.043, ToneWoodCedar);
        }
        for (int i = 0; i < 4; ++i) { // encosto inclinado
            const double t = 0.22 + 0.24 * i, y = sy + (H - sy) * t, z = zb + 0.13 - 0.10 * t + 0.03;
            part();
            loft({{{-hx, y - 0.043, z + 0.008}, {-hx, y - 0.043, z + 0.038}, {-hx, y + 0.043, z + 0.028}, {-hx, y + 0.043, z - 0.002}},
                  {{hx, y - 0.043, z + 0.008}, {hx, y - 0.043, z + 0.038}, {hx, y + 0.043, z + 0.028}, {hx, y + 0.043, z - 0.002}}}, true, ToneWoodCedar);
            done();
        }
    }

    void bag(const Vec3 &c, double r, double h, quint32 k)
    {
        QVector<QVector<Vec3>> sec;
        const double pr[7][2] = {{0.55, 0.0}, {0.95, 0.10}, {1.0, 0.34}, {0.86, 0.60}, {0.50, 0.82}, {0.10, 0.90}, {0.20, 1.0}};
        for (int i = 0; i < 7; ++i) {
            QVector<Vec3> ring;
            for (int j = 0; j < 11; ++j) {
                const double a = 2 * M_PI * j / 11, w = pr[i][0] * r * (i > 4 ? 1.0 : 0.88 + 0.22 * rnd(k + j * 3 + i));
                ring.push_back({c.x + std::cos(a) * w, c.y + pr[i][1] * h, c.z + std::sin(a) * w});
            }
            sec.push_back(ring);
        }
        const int f = loft(sec, true, ToneRubber, true, true, false, 0.35);
        for (int j = 0; j < 11; j += 2) { // pregas saindo do nó
            const int fi = f + 4 * 11 + j;
            if (fi < F.size() && F[fi].verts.size() == 4) F[fi].details.push_back({F[fi].verts[0] + (F[fi].verts[1] - F[fi].verts[0]) * 0.5, F[fi].verts[3] + (F[fi].verts[2] - F[fi].verts[3]) * 0.5, false, false});
        }
    }
    void bags()
    {
        bag({-0.40, 0, -0.18}, 0.34, 0.66, 10);
        bag({0.32, 0, -0.22}, 0.36, 0.70, 60);
        bag({-0.05, 0, 0.22}, 0.31, 0.54, 110);
        if (det) box(0.46, 0.74, 0, 0.26, 0.14, 0.46, ToneFabricWarm);
    }

    void dumpster()
    {
        const FaceTone c = oneOf(2, {ToneCarGreen, ToneMailBlue, ToneRust});
        const double hx = 0.97;
        for (int s : {-1, 1}) for (int z : {-1, 1}) {
            part();
            limb({s * 0.78 - 0.03, 0.08, z * 0.48}, {s * 0.78 + 0.03, 0.08, z * 0.48}, 0.08, 0.08, ToneRubber);
            box(s * 0.78 - 0.05, s * 0.78 + 0.05, 0.10, 0.17, z * 0.48 - 0.05, z * 0.48 + 0.05, ToneSteelDark);
            done();
        }
        // corpo: perfil (z, y) com a frente mais baixa
        const QVector<XY> pr{{0.52, 0.17}, {0.68, 1.02}, {-0.68, 1.30}, {-0.68, 0.17}};
        const int f = prismX(pr, -hx, hx, c);
        Q_UNUSED(f);
        for (int s : {-1, 1}) {
            for (int i = 0; i < 2; ++i) { // bolsos para os garfos do caminhão e nervuras
                part();
                box(s > 0 ? hx : -hx - 0.09, s > 0 ? hx + 0.09 : -hx, 0.58 + i * 0.0, 0.74, -0.40, 0.40, c);
                done();
                break;
            }
        }
        part();
        const int sf = sheet({{-hx, 0.17, 0.523}, {hx, 0.17, 0.523}, {hx, 1.02, 0.683}, {-hx, 1.02, 0.683}}, {0, 0.6, 0});
        auto P = [&](double x, double y) { return Vec3(x, y, 0.52 + 0.16 * (y - 0.17) / 0.85 + 0.006); };
        for (double x : {-0.50, 0.0, 0.50}) { line(sf, P(x - 0.03, 0.17), P(x - 0.03, 1.0), false); line(sf, P(x + 0.03, 0.17), P(x + 0.03, 1.0), false); }
        decal(sf, {P(0.12, 0.62), P(0.40, 0.62), P(0.40, 0.84), P(0.12, 0.84)}, ToneBillboard, 1);
        line(sf, P(-hx, 0.94), P(hx, 0.94), false);
        for (int i = 0; i < 5; ++i) line(sf, P(-0.86 + 0.07 * i, 0.30 + 0.05 * (i % 2)), P(-0.80 + 0.07 * i, 0.42)); // amassados
        done();
        sortBox(-hx, hx, 0.17, 1.0, 0.69, 0.70);
        // duas tampas de plástico, uma meio aberta de vez em quando
        for (int s : {-1, 1}) {
            const bool ajar = s > 0 && rnd(3) < 0.45;
            const double a = ajar ? 0.42 : -0.205, y = 1.31, L = 1.40;
            const Vec3 h0(s > 0 ? 0.02 : -hx - 0.02, y, -0.70), w(hx, 0, 0), d(0, std::sin(a) * L, std::cos(a) * L), t(0, 0.05, 0);
            part();
            const int first = loft({{h0, h0 + d, h0 + d + t, h0 + t}, {h0 + w, h0 + w + d, h0 + w + d + t, h0 + w + t}}, true, ToneRubber);
            Q_UNUSED(first);
            const int lid = sheet({h0 + t, h0 + w + t, h0 + w + d + t, h0 + d + t}, h0 + d * 0.5 - Vec3(0, 1, 0));
            for (double q : {0.25, 0.5, 0.75}) line(lid, h0 + w * q + t + d * 0.08 + Vec3(0, 0.004, 0), h0 + w * q + t + d * 0.92 + Vec3(0, 0.004, 0), false);
            done();
            sortBox(s > 0 ? 0 : -hx, s > 0 ? hx : 0, 1.30, 1.4, -0.7, 0.7);
        }
        if (det) bag({-0.05, 0.0, 0.98}, 0.27, 0.46, 200);
    }

    void crate()
    {
        const double x = 0.40, z = 0.40, h = 0.70, t = 0.022;
        part();
        const int f = box(-x + t, x - t, 0.02, h - 0.02, -z + t, z - t, ToneWoodCedar);
        for (int k = 0; k < 6; ++k) {
            const double w = F[f + k].ww / qMax(1e-6, k == 2 || k == 3 ? scale.z : scale.x), v = F[f + k].wh;
            Q_UNUSED(w);
            finish(f + k, FinBoards, 50, v / 5.0, ToneHole);
        }
        done();
        for (int k = 0; k < 6; ++k) { // moldura e travessa em diagonal
            const double w = F[f + k].ww, v = F[f + k].wh, m = 0.085;
            rel(f + k, 0, m, 0, v, 0.022, ToneWoodCedar);
            rel(f + k, w - m, w, 0, v, 0.022, ToneWoodCedar);
            rel(f + k, m, w - m, 0, m, 0.022, ToneWoodCedar);
            rel(f + k, m, w - m, v - m, v, 0.022, ToneWoodCedar);
            if (k < 4) {
                decalUv(f + k, {{m, m}, {m + 0.09, m}, {w - m, v - m - 0.08}, {w - m, v - m}, {w - m - 0.09, v - m}, {m, m + 0.08}}, ToneWoodCedar, 2);
            }
        }
    }

    void cone()
    {
        box(-0.20, 0.20, 0, 0.035, -0.20, 0.20, ToneRubber);
        lathe({0, 0.035, 0}, AxY, {{0.145, 0}, {0.085, 0.27}}, ToneOrange, 16);
        lathe({0, 0.305, 0}, AxY, {{0.085, 0}, {0.063, 0.12}}, ToneBillboard, 16);
        lathe({0, 0.425, 0}, AxY, {{0.063, 0}, {0.050, 0.07}}, ToneOrange, 16);
        lathe({0, 0.495, 0}, AxY, {{0.050, 0}, {0.040, 0.06}}, ToneBillboard, 16);
        lathe({0, 0.555, 0}, AxY, {{0.040, 0}, {0.022, 0.17}}, ToneOrange, 16);
    }

    void barrier()
    {
        for (int s : {-1, 1}) for (int z : {-1, 1}) {
            part();
            limb({s * 0.74, 0, z * 0.28}, {s * 0.74, 1.05, z * 0.02}, 0.028, 0.028, ToneWoodCedar);
            done();
        }
        for (int z : {-1, 1}) for (double y : {0.44, 0.78}) {
            part();
            const double zc = z * (0.28 - 0.26 * y / 1.05 + 0.03);
            const int f = box(-0.90, 0.90, y - 0.10, y + 0.10, zc - 0.013, zc + 0.013, ToneBillboard);
            for (int k : {0, 1}) { // faixas inclinadas
                const double w = F[f + k].ww, h = F[f + k].wh, p = 0.20 * scale.x;
                for (double u = -h; u < w; u += p * 2) {
                    const double a = qMax(0.0, u), b = qMin(w, u + p), c = qMin(w, u + p + h), d = qMax(0.0, u + h);
                    if (b <= a || c <= d) continue;
                    decalUv(f + k, {{a, 0}, {b, 0}, {c, h}, {d, h}}, ToneOrange, 1);
                }
            }
            done();
        }
        part();
        const double y = 1.03;
        limb({-0.62, y, 0.02}, {-0.62, y + 0.05, 0.02}, 0.06, 0.06, ToneSteelDark);
        limb({-0.62, y + 0.05, 0.02}, {-0.62, y + 0.15, 0.02}, 0.055, 0.045, ToneOrange, false, true);
        done();
    }

    void meter()
    {
        part();
        limb({0, 0, 0}, {0, 1.02, 0}, 0.030, 0.030, ToneSteelDark);
        limb({0, 0, 0}, {0, 0.05, 0}, 0.07, 0.05, ToneSteelDark);
        done();
        const QVector<XY> pr{{0.09, 1.02}, {0.105, 1.10}, {0.105, 1.36}, {0.085, 1.42}, {0.045, 1.47}, {-0.045, 1.47}, {-0.085, 1.42}, {-0.105, 1.36}, {-0.105, 1.10}, {-0.09, 1.02}};
        prismZ(pr, -0.075, 0.075, ToneChrome, true, 0.5);
        part();
        const int f = sheet({{-0.1, 1.02, 0.078}, {0.1, 1.02, 0.078}, {0.1, 1.46, 0.078}, {-0.1, 1.46, 0.078}}, {0, 1.2, 0});
        decal(f, {{-0.075, 1.30, 0.079}, {0.075, 1.30, 0.079}, {0.07, 1.40, 0.079}, {-0.07, 1.40, 0.079}}, ToneTaxiGlass, 2);
        decal(f, {{-0.06, 1.08, 0.079}, {0.06, 1.08, 0.079}, {0.06, 1.22, 0.079}, {-0.06, 1.22, 0.079}}, ToneSteelDark, 1);
        line(f, {0.035, 1.255, 0.08}, {0.035, 1.285, 0.08}, false);
        done();
        sortBox(-0.1, 0.1, 1.02, 1.46, 0.076, 0.08);
    }

    void newsBoxes()
    {
        const FaceTone c[3] = {oneOf(4, {ToneCarRed, ToneOrange}), oneOf(5, {ToneMailBlue, ToneCarGreen}), oneOf(6, {ToneRoadYellow, ToneCarWhite, ToneChrome})};
        for (int i = 0; i < 3; ++i) {
            const double x = -0.50 + i * 0.50, top = 1.10 + 0.10 * rnd(7 + i);
            for (int s : {-1, 1}) box(x + s * 0.17 - 0.02, x + s * 0.17 + 0.02, 0, 0.36, -0.17, 0.17, ToneSteelDark);
            part();
            const int f = box(x - 0.21, x + 0.21, 0.36, top, -0.21, 0.21, c[i]);
            const double w = F[f].ww, h = F[f].wh;
            open(f, w * 0.12, w * 0.88, h * 0.36, h * 0.90, OpPlate, 0.03, ToneTaxiGlass);
            rel(f, w * 0.20, w * 0.80, h * 0.28, h * 0.32, 0.025, ToneChrome);
            rectUv(f, w * 0.14, w * 0.86, h * 0.06, h * 0.20, ToneBillboard, 1);
            for (int k : {2, 3}) rectUv(f + k, 0.05, F[f + k].ww - 0.05, h * 0.35, h * 0.85, ToneBillboard, 1);
            done();
            part();
            const double z = 0.12;
            const int cb = box(x + 0.05, x + 0.19, top, top + 0.10, -z, z, c[i]);
            lineUv(cb, 0.04 * scale.x, 0.05, 0.10 * scale.x, 0.05, false);
            done();
        }
    }

    void railing(const Vec3 &a, const Vec3 &b, double h, FaceTone tone, double gap = 0.13)
    {
        group();
        part();
        const Vec3 d = b - a;
        const double len = std::sqrt(dot3(d, d));
        for (double y : {h, h * 0.86, h * 0.08}) limb(a + Vec3(0, y, 0), b + Vec3(0, y, 0), 0.020, 0.020, tone, true, true);
        const int n = qBound(2, qRound(len / gap), 80), posts = qMax(1, qRound(len / 1.6));
        for (int i = 1; i < n; ++i) limb(a + d * (double(i) / n) + Vec3(0, h * 0.08, 0), a + d * (double(i) / n) + Vec3(0, h * 0.86, 0), 0.0085, 0.0085, tone);
        for (int i = 0; i <= posts; ++i) limb(a + d * (double(i) / posts), a + d * (double(i) / posts) + Vec3(0, h + 0.03, 0), 0.030, 0.030, tone, false, true);
        done();
    }

    void subwayEntrance() // escada para baixo com grade, placa e dois globos verdes
    {
        const double hx = W * 0.5, hz = D * 0.5, rh = 1.08;
        const FaceTone g = ToneCarGreen;
        // boca da escada: pintada no chão, com os degraus em perspectiva de verdade
        solo();
        const int f = box(-hx, hx, 0, 0.02, -hz, hz, TonePavement);
        const double x0 = -hx + 0.14, x1 = hx - 0.14, z0 = -hz + 0.14, z1 = hz;
        F[f + 4].decals.clear();
        const int hole = f + 4;
        open(hole, 0.14, W - 0.14, 0.0, D - 0.14, OpDark, 0.0, ToneHole);
        F[hole].openings.clear();
        decal(hole, {{x0, 0.024, z1}, {x1, 0.024, z1}, {x1, 0.024, z0}, {x0, 0.024, z0}}, ToneHole, 2);
        const int steps = qBound(6, qRound(D / 0.36), 16);
        for (int i = 0; i < steps; ++i) { // bordas dos degraus, cada vez mais juntas
            const double t = double(i) / steps, z = z1 - (z1 - z0) * (1.0 - std::pow(1.0 - t, 1.5));
            const double q = z1 - (z1 - z0) * (1.0 - std::pow(1.0 - (i + 0.55) / steps, 1.5));
            const double e = i + 1 < steps ? z1 - (z1 - z0) * (1.0 - std::pow(1.0 - double(i + 1) / steps, 1.5)) : z0;
            if (i < 8) decal(hole, {{x0 + 0.02, 0.0245, q}, {x1 - 0.02, 0.0245, q}, {x1 - 0.02, 0.0245, e}, {x0 + 0.02, 0.0245, e}}, i < 3 ? ToneTar : ToneSteelDark, 0);
            decal(hole, {{x0 + 0.02, 0.025, z}, {x1 - 0.02, 0.025, z}, {x1 - 0.02, 0.025, q}, {x0 + 0.02, 0.025, q}}, i < 2 ? ToneSidewalk : i < 5 ? TonePavement : i < 9 ? ToneTar : ToneSteelDark, 1);
        }
        for (int s : {-1, 1}) { // mureta baixa de granito
            group();
            box(s > 0 ? hx - 0.14 : -hx, s > 0 ? hx : -hx + 0.14, 0.02, 0.18, -hz, hz, ToneLimestone);
            railing({s * (hx - 0.07), 0.18, -hz + 0.07}, {s * (hx - 0.07), 0.18, hz - 0.10}, rh, g);
        }
        group();
        box(-hx + 0.14, hx - 0.14, 0.02, 0.18, -hz, -hz + 0.14, ToneLimestone);
        railing({-hx + 0.07, 0.18, -hz + 0.07}, {hx - 0.07, 0.18, -hz + 0.07}, rh, g);
        // placa atravessada na entrada
        group();
        part();
        const double sy = qMin(2.35, H * 0.78);
        const int b = box(-hx + 0.10, hx - 0.10, sy, sy + 0.42, hz - 0.13, hz - 0.07, ToneHole);
        for (int k : {0, 1}) {
            const double w = F[b + k].ww;
            lineUv(b + k, 0.04, 0.35, w - 0.04, 0.35, false);
            for (int i = 0; i < 3; ++i) {
                QVector<XY> c;
                for (int j = 0; j < 14; ++j) c.push_back({0.24 + i * 0.30 + std::cos(2 * M_PI * j / 14) * 0.115, 0.17 + std::sin(2 * M_PI * j / 14) * 0.115});
                decalUv(b + k, c, i == 0 ? ToneSignGreen : i == 1 ? ToneRoadYellow : ToneMailBlue, 1);
            }
            for (int i = 0; i < qBound(2, int((w - 1.2) / 0.13), 9); ++i) lineUv(b + k, 1.16 + i * 0.13, 0.12, 1.16 + i * 0.13, 0.24);
        }
        done();
        for (int s : {-1, 1}) { // colunas com globo
            group();
            const double x = s * (hx - 0.07), z = hz - 0.10, top = qMax(sy + 0.42, H - 0.42);
            part();
            limb({x, 0.18, z}, {x, top, z}, 0.050, 0.045, g, false, true);
            limb({x, 0.18, z}, {x, 0.42, z}, 0.085, 0.070, g);
            limb({x, top - 0.06, z}, {x, top, z}, 0.08, 0.10, g);
            done();
            ball({x, top + 0.19, z}, 0.19, 0.19, 0.19, ToneGlow, 14);
            part(); // metade de cima do globo, verde
            QVector<QVector<Vec3>> sec;
            for (int i = 0; i <= 3; ++i) {
                const double f2 = M_PI * 0.5 * i / 3;
                QVector<Vec3> ring;
                for (int k = 0; k < 14; ++k) ring.push_back({x + std::cos(2 * M_PI * k / 14) * std::cos(f2) * 0.196, top + 0.19 + std::sin(f2) * 0.196, z + std::sin(2 * M_PI * k / 14) * std::cos(f2) * 0.196});
                sec.push_back(ring);
            }
            loft(sec, true, ToneSignGreen, true, false, true, 0.2);
            done();
        }
    }

    void busShelter()
    {
        const double hx = W * 0.5, hz = D * 0.5, top = H;
        const FaceTone m = ToneSteelDark;
        group();
        part(); // cobertura
        const int r = box(-hx - 0.05, hx + 0.05, top - 0.10, top, -hz, hz + 0.10, m);
        rel(r, 0.3, F[r].ww - 0.3, 0.02, 0.08, 0.01, ToneMailBlue);
        finish(r + 5, FinRibs, 1.0, 1);
        done();
        const int panes = qBound(2, qRound(W / 1.35), 5);
        for (int i = 0; i <= panes; ++i) { // montantes de trás
            group();
            const double x = -hx + 0.05 + (W - 0.10) * i / panes;
            box(x - 0.035, x + 0.035, 0, top - 0.10, -hz + 0.02, -hz + 0.09, m);
        }
        for (int i = 0; i < panes; ++i) {
            group();
            const double x0 = -hx + 0.09 + (W - 0.10) * i / panes, x1 = x0 - 0.08 + (W - 0.10) / panes;
            part();
            const int g = box(x0, x1, 0.22, top - 0.22, -hz + 0.045, -hz + 0.065, ToneDayGlass);
            for (int k : {0, 1}) { lineUv(g + k, 0.25, 0.7, 0.55, 1.35); lineUv(g + k, 0.36, 0.7, 0.72, 1.45); }
            done();
        }
        group(); // painel de anúncio de um lado
        part();
        const int a = box(hx - 0.16, hx, 0.18, top - 0.14, -hz + 0.12, hz - 0.12, m);
        for (int k : {2, 3}) { const double w = F[a + k].ww, h = F[a + k].wh; rectUv(a + k, 0.07, w - 0.07, 0.09, h - 0.08, ToneBillboard, 2); }
        done();
        group();
        box(-hx, -hx + 0.07, 0, top - 0.10, hz - 0.12, hz - 0.05, m);
        const double bw = qMin(2.2, W - 1.2);
        group(); // banco
        box(-hx + 0.55, -hx + 0.55 + bw, 0.44, 0.49, -hz + 0.20, -hz + 0.62, ToneWoodCedar);
        for (double x : {-hx + 0.70, -hx + 0.40 + bw}) box(x - 0.03, x + 0.03, 0, 0.44, -hz + 0.28, -hz + 0.54, m);
    }

    void foodCart()
    {
        for (int s : {-1, 1}) { // rodas
            part();
            const double x = s * 0.62;
            for (int i = 0; i < 16; ++i) limb(around({x, 0.24, 0.36}, AxZ, 0.21, 2 * M_PI * i / 16, 0), around({x, 0.24, 0.36}, AxZ, 0.21, 2 * M_PI * (i + 1) / 16, 0), 0.026, 0.026, ToneRubber, true, true);
            for (int i = 0; i < 6; ++i) limb({x, 0.24, 0.36}, around({x, 0.24, 0.36}, AxZ, 0.20, 2 * M_PI * i / 6, 0), 0.008, 0.008, ToneChrome);
            done();
            sortBox(x - 0.2, x + 0.2, 0, 0.3, 0.33, 0.4);
        }
        part();
        const int f = box(-0.86, 0.86, 0.32, 0.98, -0.33, 0.32, ToneChrome);
        const double w = F[f].ww, h = F[f].wh;
        rectUv(f, w * 0.05, w * 0.95, h * 0.16, h * 0.90, ToneAwningRed, 1);
        rectUv(f, w * 0.12, w * 0.60, h * 0.32, h * 0.76, ToneBillboard, 1);
        for (int k = 0; k < 3; ++k) rel(f + 1, w * (0.06 + 0.31 * k), w * (0.06 + 0.31 * k) + w * 0.27, h * 0.12, h * 0.88, 0.012, ToneChrome);
        done();
        box(-0.95, 0.95, 0.98, 1.02, -0.42, 0.42, ToneChrome);
        box(-0.80, 0.10, 1.02, 1.16, -0.20, 0.18, ToneChrome); // chapa e vitrine
        part();
        const int v = box(0.18, 0.86, 1.02, 1.34, -0.16, 0.22, ToneTaxiGlass);
        for (int k = 0; k < 4; ++k) lineUv(f >= 0 ? v + k : v, 0.03, 0.15, F[v + k].ww - 0.03, 0.15);
        done();
        for (int i = 0; i < 4; ++i) { // mostarda, ketchup...
            part();
            const double x = -0.70 + i * 0.10;
            limb({x, 1.16, 0.10}, {x, 1.29, 0.10}, 0.028, 0.026, i & 1 ? ToneAwningRed : ToneRoadYellow);
            limb({x, 1.29, 0.10}, {x, 1.35, 0.10}, 0.014, 0.006, i & 1 ? ToneAwningRed : ToneRoadYellow);
            done();
        }
        pipe({{-0.90, 0.80, -0.20}, {-1.02, 0.92, -0.20}, {-1.02, 0.92, 0.20}, {-0.90, 0.80, 0.20}}, 0.018, ToneChrome);
        part();
        limb({0.0, 1.02, -0.27}, {0.0, 2.30, -0.27}, 0.022, 0.022, ToneChrome);
        done();
        group(); // guarda-sol
        const int n = 12;
        const Vec3 tip(0, 2.42, -0.10);
        part();
        const int first = F.size();
        for (int i = 0; i < n; ++i) {
            const double a = 2 * M_PI * i / n, b = 2 * M_PI * (i + 1) / n;
            const Vec3 p(std::cos(a) * 1.05, 2.02, -0.10 + std::sin(a) * 1.05), q(std::cos(b) * 1.05, 2.02, -0.10 + std::sin(b) * 1.05), d(0, -0.14, 0);
            const FaceTone t = i & 1 ? ToneBillboard : ToneAwningRed;
            face({p, q, tip}, {0, 2.0, -0.10}, t);
            face({p, q, tip}, {0, 3.4, -0.10}, i & 1 ? ToneLinen : ToneAwningRed); // por baixo
            face({p, q, q + d, p + d}, {0, 1.95, -0.10}, t);
            face({p, q, q + d, p + d}, p + (p - Vec3(0, 2.02, -0.10)) * 2.0, i & 1 ? ToneLinen : ToneAwningRed);
        }
        Q_UNUSED(first);
        G[curGroup].parts.last().convex = false;
        done();
    }

    void phone()
    {
        const double hx = 0.42;
        box(-0.46, 0.46, 0, 0.12, -0.46, 0.46, ToneSteelDark);
        for (int s : {-1, 1}) for (int z : {-1, 1}) box(s * hx - 0.04, s * hx + 0.04, 0.12, 2.16, z * hx - 0.04, z * hx + 0.04, ToneChrome);
        // aparelho, visto pelos vidros
        part();
        const int p = box(-0.17, 0.17, 1.05, 1.62, -hx + 0.04, -hx + 0.20, ToneSteelDark);
        const double w = F[p].ww, h = F[p].wh;
        for (int r = 0; r < 4; ++r) for (int c = 0; c < 3; ++c) rectUv(p, w * (0.42 + c * 0.17), w * (0.42 + c * 0.17) + w * 0.11, h * (0.30 + r * 0.11), h * (0.30 + r * 0.11) + h * 0.07, ToneChrome, 1);
        rectUv(p, w * 0.42, w * 0.87, h * 0.80, h * 0.92, ToneTaxiGlass, 1);
        rel(p, w * 0.08, w * 0.28, h * 0.25, h * 0.90, 0.05, ToneHole);
        done();
        box(-0.30, 0.30, 0.96, 1.0, -hx + 0.04, -hx + 0.32, ToneChrome);
        // três lados de vidro com travessas; a frente fica aberta
        auto side = [&](const Vec3 &a, const Vec3 &b) {
            part();
            const Vec3 d = b - a;
            for (double y : {0.12, 0.55, 1.02, 1.60, 2.10}) limb(a + Vec3(0, y, 0), b + Vec3(0, y, 0), 0.014, 0.014, ToneChrome);
            const int f = wires({a + Vec3(0, 0.12, 0), b + Vec3(0, 0.12, 0), b + Vec3(0, 2.1, 0), a + Vec3(0, 2.1, 0)});
            line(f, a + d * 0.25 + Vec3(0, 1.10, 0), a + d * 0.45 + Vec3(0, 1.52, 0));
            line(f, a + d * 0.38 + Vec3(0, 1.10, 0), a + d * 0.60 + Vec3(0, 1.52, 0));
            done();
        };
        side({-hx, 0, -hx}, {-hx, 0, hx});
        side({hx, 0, -hx}, {hx, 0, hx});
        side({-hx, 0, -hx}, {hx, 0, -hx});
        part();
        const int t = box(-0.48, 0.48, 2.16, 2.45, -0.48, 0.48, ToneSteelDark);
        for (int k = 0; k < 4; ++k) {
            const double u = F[t + k].ww, v = F[t + k].wh;
            rectUv(t + k, u * 0.06, u * 0.94, v * 0.18, v * 0.82, ToneGlow, 1);
            for (int i = 0; i < 5; ++i) lineUv(t + k, u * (0.22 + 0.14 * i), v * 0.36, u * (0.22 + 0.14 * i), v * 0.64, false);
        }
        done();
    }

    void bikeRack()
    {
        QVector<Vec3> p{{-0.36, 0, 0}, {-0.36, 0.56, 0}};
        for (int i = 1; i < 10; ++i) p.push_back({-std::cos(M_PI * i / 10) * 0.36, 0.56 + std::sin(M_PI * i / 10) * 0.36, 0});
        p.push_back({0.36, 0.56, 0});
        p.push_back({0.36, 0, 0});
        pipe(p, 0.032, ToneChrome);
        for (int s : {-1, 1}) { part(); limb({s * 0.36, 0, 0}, {s * 0.36, 0.02, 0}, 0.07, 0.07, ToneSteelDark); done(); }
        part();
        limb({-0.36, 0.42, 0}, {0.36, 0.42, 0}, 0.018, 0.018, ToneChrome);
        done();
    }

    void sign()
    {
        part();
        limb({0, 0, 0}, {0, 2.66, 0}, 0.026, 0.026, ToneChrome);
        done();
        const int k = pick(8, 3);
        if (k == 0) { // pare
            QVector<Vec3> o;
            for (int i = 0; i < 8; ++i) o.push_back({std::cos(M_PI * (i + 0.5) / 4) * 0.31, 2.32 + std::sin(M_PI * (i + 0.5) / 4) * 0.31, 0.032});
            part();
            const int f = face(o, {0, 2.3, -1}, ToneAwningRed);
            QVector<Vec3> in;
            for (const Vec3 &v : o) in.push_back({v.x * 0.90, 2.32 + (v.y - 2.32) * 0.90, 0.033});
            path(f, in, true, true);
            decal(f, {{-0.19, 2.26, 0.034}, {0.19, 2.26, 0.034}, {0.19, 2.38, 0.034}, {-0.19, 2.38, 0.034}}, ToneBillboard, 1);
            face(o, {0, 2.3, 1}, ToneChrome);
            done();
        } else {
            for (int s : {0, 1}) {
                part();
                const double y = 2.34 - s * 0.62;
                const int f = box(-0.17, 0.17, y - 0.22, y + 0.22, 0.028, 0.036, ToneBillboard);
                const double w = F[f].ww, h = F[f].wh;
                rectUv(f, 0.02, w - 0.02, h * 0.70, h * 0.95, s ? ToneSignGreen : ToneAwningRed, 1);
                for (int i = 0; i < 4; ++i) lineUv(f, w * 0.16, h * (0.14 + 0.13 * i), w * 0.84, h * (0.14 + 0.13 * i));
                done();
                if (k == 1) break;
            }
        }
    }

    // ---- telhado ------------------------------------------------------------------------------
    void roofUnit()
    {
        const double hx = W * 0.5, hz = D * 0.5;
        for (int s : {-1, 1}) box(-hx, hx, 0, 0.14, s * hz * 0.72 - 0.06, s * hz * 0.72 + 0.06, ToneSteelDark);
        part();
        const int f = box(-hx, hx, 0.14, H, -hz, hz, ToneChrome);
        for (int k = 0; k < 4; ++k) {
            const double w = F[f + k].ww, h = F[f + k].wh;
            if (k == 0 || k == 3) open(f + k, 0.10, w - 0.10, 0.12, h - 0.12, OpLouver, 0.05, ToneSteelDark);
            else {
                const int n = qMax(1, qRound(w / 0.8));
                for (int i = 0; i < n; ++i) { rel(f + k, w * i / n + 0.05, w * (i + 1) / n - 0.05, 0.08, h - 0.08, 0.012, ToneChrome); lineUv(f + k, w * (i + 1) / n - 0.13, h * 0.45, w * (i + 1) / n - 0.13, h * 0.58, false); }
            }
        }
        done();
        const int fans = qBound(1, qRound(W / D), 4);
        const double r = qMin(W / fans, D) * 0.36;
        for (int i = 0; i < fans; ++i) {
            const double x = -hx + W * (i + 0.5) / fans;
            lathe({x, H, 0}, AxY, {{r, 0}, {r, 0.13}}, ToneSteelDark, 18);
            const int cap = F.size() - 1;
            decal(cap, disc({x, H + 0.133, 0}, AxY, r * 0.90, 18), ToneHole, 1);
            for (int b = 0; b < 5; ++b) { // pás
                const double a = 2 * M_PI * b / 5;
                decal(cap, {{x + std::cos(a) * r * 0.18, H + 0.134, std::sin(a) * r * 0.18}, {x + std::cos(a - 0.12) * r * 0.84, H + 0.134, std::sin(a - 0.12) * r * 0.84}, {x + std::cos(a + 0.52) * r * 0.84, H + 0.134, std::sin(a + 0.52) * r * 0.84}}, ToneSteelDark, 1);
            }
            decal(cap, disc({x, H + 0.135, 0}, AxY, r * 0.20, 10), ToneChrome, 1);
            for (int k = 1; k < 3; ++k) { // grade de proteção
                const QVector<Vec3> c = disc({x, H + 0.136, 0}, AxY, r * 0.30 * k, 18);
                path(cap, c, true, true);
            }
            for (int k = 0; k < 4; ++k) line(cap, {x + std::cos(M_PI * k / 4) * r * 0.9, H + 0.136, std::sin(M_PI * k / 4) * r * 0.9}, {x - std::cos(M_PI * k / 4) * r * 0.9, H + 0.136, -std::sin(M_PI * k / 4) * r * 0.9});
        }
        pipe({{-hx, 0.40, hz * 0.3}, {-hx - 0.16, 0.40, hz * 0.3}, {-hx - 0.16, 0.03, hz * 0.3}}, 0.03, ToneChrome);
        pipe({{-hx, 0.52, hz * 0.45}, {-hx - 0.10, 0.52, hz * 0.45}, {-hx - 0.10, 0.03, hz * 0.45}}, 0.02, ToneRust);
    }

    void vent() // cano com turbina eólica
    {
        lathe({0, 0, 0}, AxY, {{0.27, 0}, {0.24, 0.05}, {0.17, 0.16}, {0.16, 0.18}, {0.16, 0.86}}, ToneChrome, 16, false);
        lathe({0, 0.86, 0}, AxY, {{0.19, 0}, {0.19, 0.05}}, ToneSteelDark, 16);
        const int n = 16;
        const int f = lathe({0, 0.91, 0}, AxY, {{0.17, 0}, {0.26, 0.10}, {0.30, 0.22}, {0.26, 0.34}, {0.12, 0.44}, {0.0, 0.47}}, ToneChrome, n, true, 0.1);
        for (int j = 0; j < 4; ++j) for (int i = 0; i < n; ++i) { // aletas
            const int fi = f + j * n + i;
            if (fi >= F.size() || F[fi].verts.size() < 4) continue;
            const QVector<Vec3> &v = F[fi].verts;
            F[fi].details.push_back({v[0], v[3], false, false});
        }
    }

    void bulkhead() // guarita da escada: paredes de tijolo, porta de aço e telhadinho
    {
        const double hx = W * 0.5, hz = D * 0.5, t = H - 0.16;
        const FaceTone c = oneOf(9, {ToneBrickRed, ToneBrickTan, ToneBrickWarm, TonePlaster});
        part();
        const int f = box(-hx, hx, 0, t, -hz, hz, c);
        for (int k = 0; k < 4; ++k) finish(f + k, FinBricks, 0.24, 0.08);
        const double m = W * 0.5;
        open(f, m - 0.46, m + 0.46, 0.10, 2.14, OpDoor, 0.12, ToneCarGreen);
        rel(f, m - 0.56, m + 0.56, 2.16, 2.30, 0.05, ToneLimestone);
        rel(f, m - 0.60, m + 0.60, 0, 0.10, 0.16, ToneLimestone);
        for (int k : {2, 3}) open(f + k, F[f + k].ww * 0.5 - 0.40, F[f + k].ww * 0.5 + 0.40, 1.25, 1.95, OpSteel, 0.10, ToneWindow, 2, 2);
        open(f + 1, m - 0.35, m + 0.35, 1.6, 2.1, OpLouver, 0.06, ToneSteelDark);
        done();
        box(-hx - 0.12, hx + 0.12, t, H, -hz - 0.12, hz + 0.12, ToneTar);
        part(); // luminária da porta
        limb({0.0, 2.44, hz}, {0.0, 2.50, hz + 0.16}, 0.016, 0.016, ToneSteelDark);
        limb({0.0, 2.50, hz + 0.16}, {0.0, 2.42, hz + 0.18}, 0.03, 0.075, ToneSteelDark);
        limb({0.0, 2.42, hz + 0.18}, {0.0, 2.40, hz + 0.18}, 0.05, 0.04, ToneGlow, false, true);
        done();
    }

    void skylight()
    {
        const double hx = W * 0.5, hz = D * 0.5, b = qMin(0.34, H * 0.38), m = 0.06;
        box(-hx, hx, 0, b, -hz, hz, ToneBrickWarm);
        box(-hx - m, hx + m, b, b + 0.05, -hz - m, hz + m, ToneChrome);
        const double y0 = b + 0.05;
        part(); // vidro em duas águas
        const Vec3 a0(-hx, y0, hz), a1(hx, y0, hz), b0(-hx, y0, -hz), b1(hx, y0, -hz), r0(-hx, H, 0), r1(hx, H, 0), in(0, y0 + 0.01, 0);
        const int f = face({a0, a1, r1, r0}, in, ToneTaxiGlass), g = face({b1, b0, r0, r1}, in, ToneTaxiGlass);
        face({a0, b0, r0}, in, ToneChrome);
        face({a1, b1, r1}, in, ToneChrome);
        const int n = qBound(2, qRound(W / 0.45), 12);
        for (int i = 1; i < n; ++i) {
            const Vec3 d(W * i / n, 0, 0), up(0, 0.004, 0);
            line(f, a0 + d + up, r0 + d + up, false);
            line(g, b0 + d + up, r0 + d + up, false);
        }
        line(f, (a0 + r0) * 0.5, (a1 + r1) * 0.5);
        line(g, (b0 + r0) * 0.5, (b1 + r1) * 0.5);
        done();
    }

    void antenna()
    {
        part();
        limb({-0.45, 0, 0}, {-0.45, 2.75, 0}, 0.022, 0.016, ToneChrome, false, true); // espinha de peixe
        done();
        for (double y : {2.62, 2.10}) {
            part();
            limb({-0.45, y, -0.40}, {-0.45, y, 0.44}, 0.010, 0.010, ToneChrome);
            for (int i = 0; i < 8; ++i) { const double z = -0.38 + i * 0.115, w = 0.32 - i * 0.022; limb({-0.45 - w, y, z}, {-0.45 + w, y, z}, 0.007, 0.007, ToneChrome); }
            done();
        }
        part();
        for (int s : {-1, 1}) limb({-0.45, 1.5, 0}, {-0.45 + s * 0.30, 0, 0.35}, 0.006, 0.006, ToneSteelDark);
        limb({-0.45, 1.5, 0}, {-0.45, 0, -0.45}, 0.006, 0.006, ToneSteelDark);
        done();
        part();
        limb({0.42, 0, 0}, {0.42, 0.95, 0}, 0.030, 0.030, ToneChrome);
        done();
        // parabólica: calota virada para cima e para a frente
        const Vec3 c(0.42, 1.18, 0.06), ax = norm3({0.25, 0.55, 0.80}), u = norm3(cross3({0, 1, 0}, ax)), v = cross3(ax, u);
        QVector<QVector<Vec3>> sec;
        for (int i = 0; i <= 3; ++i) {
            const double r = 0.36 * i / 3.0, d = r * r * 0.75;
            QVector<Vec3> ring;
            for (int k = 0; k < 16; ++k) ring.push_back(c + ax * d + (u * std::cos(2 * M_PI * k / 16) + v * std::sin(2 * M_PI * k / 16)) * qMax(1e-7, r));
            sec.push_back(ring);
        }
        part(false);
        const int first = F.size();
        for (int i = 0; i < 3; ++i) for (int k = 0; k < 16; ++k) {
            const int j = (k + 1) % 16;
            QVector<Vec3> q{sec[i][k], sec[i][j], sec[i + 1][j], sec[i + 1][k]};
            if (i == 0) q = {sec[1][k], sec[1][j], c};
            face(q, c + ax * 2.0, ToneChrome, false);  // costas
        }
        weld(first, F.size(), 0.2);
        const int in = F.size();
        for (int i = 0; i < 3; ++i) for (int k = 0; k < 16; ++k) {
            const int j = (k + 1) % 16;
            QVector<Vec3> q{sec[i][k], sec[i][j], sec[i + 1][j], sec[i + 1][k]};
            if (i == 0) q = {sec[1][k], sec[1][j], c};
            face(q, c - ax * 2.0, ToneBillboard, false); // concha
        }
        weld(in, F.size(), 0.2);
        done();
        part();
        const Vec3 e = c + ax * 0.38;
        for (int k = 0; k < 3; ++k) limb(sec[3][k * 5 + 1], e, 0.007, 0.007, ToneChrome);
        limb(e - ax * 0.05, e + ax * 0.05, 0.032, 0.032, ToneSteelDark, true, true);
        done();
        sortBox(e.x - 0.05, e.x + 0.05, c.y + 0.2, e.y + 0.1, c.z + 0.12, e.z + 0.1);
    }

    void duct()
    {
        const double hx = W * 0.5, h = H * 0.62, y = H - h, hz = D * 0.30;
        const int n = qBound(1, qRound(W / 0.9), 9);
        for (int i = 0; i < n; ++i) {
            const double x0 = -hx + W * i / n, x1 = -hx + W * (i + 1) / n;
            part();
            const int f = box(x0, x1, y, H, -hz, hz, ToneChrome);
            for (int k : {0, 1, 4}) { const double w = F[f + k].ww, v = F[f + k].wh; lineUv(f + k, 0.03, 0.03, w - 0.03, v - 0.03); lineUv(f + k, 0.03, v - 0.03, w - 0.03, 0.03); }
            done();
            box(x1 - 0.02, x1 + 0.02, y - 0.03, H + 0.03, -hz - 0.03, hz + 0.03, ToneChrome);
        }
        for (double x : {-hx + W * 0.15, hx - W * 0.15}) {
            box(x - 0.04, x + 0.04, 0, y, -hz, -hz + 0.06, ToneSteelDark);
            box(x - 0.04, x + 0.04, 0, y, hz - 0.06, hz, ToneSteelDark);
        }
        part(false); // joelho que entra na laje
        const double r = hz;
        loft({{{hx, y, -r}, {hx, y, r}, {hx, H, r}, {hx, H, -r}}, {{hx + 0.28, y - 0.06, -r}, {hx + 0.28, y - 0.06, r}, {hx + 0.42, H - 0.16, r}, {hx + 0.42, H - 0.16, -r}},
              {{hx + 0.34, 0, -r}, {hx + 0.34, 0, r}, {hx + 0.34 + h * 0.9, 0, r}, {hx + 0.34 + h * 0.9, 0, -r}}}, true, ToneChrome, true, true, false);
        done();
    }

    void clothesline()
    {
        const double hx = W * 0.5;
        if (obj.y < 1.5) for (int s : {-1, 1}) { // no alto, a corda vai de prédio a prédio
            part();
            limb({s * hx, 0, 0}, {s * hx, H, 0}, 0.032, 0.028, ToneWoodCedar, false, true);
            limb({s * hx, H - 0.12, -D * 0.5}, {s * hx, H - 0.12, D * 0.5}, 0.020, 0.020, ToneWoodCedar, true, true);
            done();
        }
        const FaceTone cloth[6] = {ToneLinen, ToneFabric, ToneBillboard, ToneAwningRed, ToneFabricWarm, ToneCarSand};
        for (int row = 0; row < 2; ++row) {
            const double z = (row ? 1 : -1) * D * 0.42, sag = 0.10;
            auto Y = [&](double x) { const double t = x / hx; return H - 0.12 - sag * (1 - t * t); };
            part();
            for (int i = 0; i < 10; ++i) { const double a = -hx + W * i / 10, b = -hx + W * (i + 1) / 10; limb({a, Y(a), z}, {b, Y(b), z}, 0.004, 0.004, ToneSteelDark); }
            done();
            double x = -hx + 0.25 + row * 0.2;
            for (int i = 0; x < hx - 0.35; ++i) {
                const int k = pick(30 + row * 10 + i, 3);
                const double w = k == 0 ? 0.75 : k == 1 ? 0.55 : 0.34, h = k == 0 ? 0.95 : k == 1 ? 0.62 : 0.78;
                if (x + w > hx - 0.1) break;
                const double y0 = Y(x), y1 = Y(x + w), d = 0.03 * (i & 1 ? 1 : -1);
                part();
                QVector<Vec3> p;
                if (k == 1) p = {{x, y0, z}, {x + w, y1, z}, {x + w + 0.10, y1 - 0.20, z}, {x + w - 0.03, y1 - 0.24, z}, {x + w - 0.05, y1 - h, z}, {x + 0.05, y0 - h, z}, {x + 0.03, y0 - 0.24, z}, {x - 0.10, y0 - 0.20, z}}; // camisa
                else p = {{x, y0, z}, {x + w, y1, z}, {x + w + 0.02, y1 - h, z}, {x - 0.01, y0 - h + 0.05, z}};
                for (Vec3 &q : p) q.z += d * (y0 + (y1 - y0) * (q.x - x) / w - q.y) / h; // balança com o vento, sem empenar
                const FaceTone t = cloth[pick(60 + row * 10 + i, 6)];
                for (int s : {-1, 1}) {
                    const int f = face(p, {x + w * 0.5, y0 - 0.3, z - s * 2.0}, t);
                    line(f, {x + w * 0.35, y0 - 0.05, z + s * 0.004}, {x + w * 0.30, y0 - h * 0.6, z + d + s * 0.004});
                    line(f, {x + w * 0.70, y0 - 0.05, z + s * 0.004}, {x + w * 0.74, y0 - h * 0.5, z + d + s * 0.004});
                }
                done();
                x += w + 0.10 + 0.12 * rnd(90 + row * 10 + i);
            }
        }
    }

    void barrel()
    {
        const FaceTone c = oneOf(11, {ToneRust, ToneMailBlue, ToneCarGreen, ToneSteelDark});
        const int f = lathe({0, 0, 0}, AxY, {{0.28, 0}, {0.29, 0.02}, {0.28, 0.04}, {0.28, 0.29}, {0.297, 0.31}, {0.28, 0.33}, {0.28, 0.58}, {0.297, 0.60}, {0.28, 0.62}, {0.28, 0.86}, {0.29, 0.88}, {0.28, 0.90}}, c, 18, false, 0.90);
        Q_UNUSED(f);
        const int cap = F.size() - 1;
        decal(cap, disc({0, 0.902, 0}, AxY, 0.25, 18), c, 1);
        decal(cap, disc({0.14, 0.904, 0.05}, AxY, 0.035, 10), ToneSteelDark, 1);
    }
};

} // namespace NanquimScene3d

#endif // NANQUIM_SCENE_STREET_H
