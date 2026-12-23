/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_SCENE_VEHICLES_H
#define NANQUIM_SCENE_VEHICLES_H

#include "NanquimSceneParts.h"

/**
 * Veículos da Cena 3D. A frente aponta para +z e as rodas tocam y = 0.
 *
 * Carros são desenhados em medidas de projeto e esticados para a largura, a altura e o comprimento
 * do objeto. Ônibus e vagão usam a medida real: mais comprido significa mais janelas, não janelas
 * maiores. O campo look sorteia a cor e os detalhes.
 */
namespace NanquimScene3d
{

struct ObjectSpec {
    const char *name;
    double w, h, d;
};

constexpr int VEHICLE_TYPES = 10;
inline const ObjectSpec &vehicleSpec(int type)
{
    static const ObjectSpec specs[VEHICLE_TYPES] = {
        {"Carro", 1.84, 1.46, 4.6},    {"Van de entrega", 2.02, 2.45, 5.6}, {"Moto", 0.80, 1.16, 2.1},
        {"Táxi NY", 1.86, 1.64, 4.7},  {"SUV", 1.96, 1.78, 4.8},            {"Picape", 2.0, 1.84, 5.6},
        {"Caminhão-baú", 2.4, 3.3, 7.4}, {"Vagão de metrô", 2.75, 3.4, 12.5}, {"Bicicleta", 0.56, 1.08, 1.75},
        {"Viatura", 1.88, 1.66, 4.8},
    };
    return specs[qBound(0, type, VEHICLE_TYPES - 1)];
}

class SceneVehicle : public PartBuilder
{
public:
    using PartBuilder::PartBuilder;

    void build()
    {
        group();
        switch (qBound(0, obj.variant, VEHICLE_TYPES - 1)) {
        case 0: car(rnd(90) < 0.62 ? Sedan : Hatch, paint()); break;
        case 1: (D > 7.0 ? (H > 3.15 && W > 2.6 ? subway() : bus()) : van()); break; // cenas antigas usavam o tipo 1 para tudo
        case 2: motorcycle(); break;
        case 3: car(Taxi, ToneTaxiYellow); break;
        case 4: car(Suv, paint()); break;
        case 5: car(Pickup, paint()); break;
        case 6: boxTruck(); break;
        case 7: subway(); break;
        case 8: bicycle(); break;
        default: car(Police, ToneCarWhite); break;
        }
    }

private:
    enum Body { Sedan, Hatch, Taxi, Suv, Pickup, Police };

    struct Station {
        double z, hw, yb, ys, yt; // meia largura, baixo, ombro, alto
    };
    QVector<Station> st;

    FaceTone paint() const
    {
        return oneOf(91, {ToneCarGraphite, ToneCarWhite, ToneCarBlue, ToneCarRed, ToneCarSand, ToneCarGreen, ToneCarGraphite, ToneChrome});
    }

    Station section(double z) const
    {
        if (z >= st.first().z) return st.first();
        for (int i = 0; i + 1 < st.size(); ++i) {
            const Station &a = st[i], &b = st[i + 1];
            if (z <= a.z && z >= b.z) {
                const double t = (a.z - z) / qMax(1e-6, a.z - b.z);
                return {z, a.hw + (b.hw - a.hw) * t, a.yb + (b.yb - a.yb) * t, a.ys + (b.ys - a.ys) * t, a.yt + (b.yt - a.yt) * t};
            }
        }
        return st.last();
    }
    static QVector<XY> half(const Station &s) // meia seção, de baixo para cima
    {
        const double h = s.ys - s.yb;
        return {{s.hw * 0.86, s.yb}, {s.hw * 0.985, s.yb + h * 0.20}, {s.hw, s.yb + h * 0.56}, {s.hw * 0.962, s.ys}, {s.hw * 0.90, s.yt}};
    }
    double sideX(double y, double z) const
    {
        const QVector<XY> h = half(section(z));
        for (int i = 0; i + 1 < h.size(); ++i) {
            if (y <= h[i + 1].y) return h[i].x + (h[i + 1].x - h[i].x) * qBound(0.0, (y - h[i].y) / qMax(1e-6, h[i + 1].y - h[i].y), 1.0);
        }
        return h.last().x;
    }
    // ponto da lataria, 4 mm para fora
    Vec3 skin(int s, double y, double z) const { return {s * (sideX(y, z) + 0.004), y, z}; }
    double endZ(double x, bool front) const // z da ponta (frente ou traseira) nessa distância do meio
    {
        const int n = st.size();
        const double ax = std::abs(x);
        for (int i = 0; i + 1 < 4 && i + 1 < n; ++i) {
            const Station &a = front ? st[i] : st[n - 1 - i], &b = front ? st[i + 1] : st[n - 2 - i];
            const double wa = a.hw * 0.97, wb = b.hw * 0.97;
            if (ax <= wa) return a.z;
            if (ax <= wb) return a.z + (b.z - a.z) * (ax - wa) / qMax(1e-6, wb - wa);
        }
        return front ? st[3].z : st[n - 4].z;
    }
    Vec3 nose(double x, double y, bool front) const
    {
        const double e = front ? 0.006 : -0.006;
        return {x, y, endZ(x, front) + e};
    }
    QVector<Vec3> noseBox(double x0, double x1, double y0, double y1, bool front, double slant = 0.0) const
    {
        const double xm = (x0 + x1) * 0.5;
        return {nose(x0, y0, front), nose(xm, y0, front), nose(x1, y0, front), nose(x1, y1 + slant, front), nose(xm, y1 + slant * 0.5, front), nose(x0, y1, front)};
    }

    void bodyLoft(FaceTone tone, double crown = 0.02)
    {
        QVector<QVector<Vec3>> sec;
        for (const Station &s : qAsConst(st)) {
            const QVector<XY> h = half(s);
            QVector<Vec3> ring;
            for (const XY &p : h) ring.push_back({p.x, p.y, s.z});
            ring.push_back({0, s.yt + crown, s.z});
            for (int i = h.size() - 1; i >= 0; --i) ring.push_back({-h[i].x, h[i].y, s.z});
            sec.push_back(ring);
        }
        loft(sec, true, tone, true, true, false); // capô, cintura e porta-malas fazem degrau
    }

    // A parte do pneu que fica por dentro da lataria. Montada antes dela: só aparece por baixo do carro.
    void tire(int s, double x, double z, double R, double width)
    {
        lathe({s * (x - width), R, z}, AxX, {{R * 0.97, 0}, {R, s * 0.02}, {R, s * width}}, ToneRubber, 16);
        sortBox(-0.1, 0.1, 0.3, 0.4, z - 0.1, z + 0.1);
    }

    // Roda com o vão do para-lama. s = lado (-1 esquerda, +1 direita), x = plano externo
    void wheel(int s, double x, double z, double R, double width, double archR, double archFloor, int style, FaceTone rim = ToneChrome)
    {
        part();
        if (archR > 0.0) {
            QVector<Vec3> arch;
            const double low = std::asin(qBound(-1.0, (archFloor - R) / archR, 1.0));
            for (int i = 0; i <= 14; ++i) {
                const double a = low + (M_PI - 2.0 * low) * i / 14.0;
                arch.push_back({s * (x + 0.004), R + std::sin(a) * archR, z + std::cos(a) * archR});
            }
            face(arch, {0, R, z}, ToneHole);
        }
        const double o = x + 0.018;
        if (archR > 0.0) width = 0.022; // o resto do pneu está em tire()
        const int first = lathe({s * (o - width), R, z}, AxX, {{R, 0}, {R, s * width * 0.88}, {R * 0.93, s * width}}, ToneRubber, 18);
        int cap = -1; // tampa de fora
        for (int i = first; i < F.size(); ++i) if (F[i].verts.size() == 18) cap = i;
        if (cap >= 0) {
            const Vec3 c(s * (o + 0.004), R, z);
            decal(cap, disc(c, AxX, R * 0.70, 18), rim, 2);
            if (style == 0) { // cinco raios
                for (int k = 0; k < 5; ++k) {
                    const double a = 2.0 * M_PI * (k + 0.5) / 5.0, w0 = 0.20, w1 = 0.46;
                    decal(cap, {around(c, AxX, R * 0.24, a - w0, s * 0.002), around(c, AxX, R * 0.60, a - w1, s * 0.002),
                                around(c, AxX, R * 0.63, a, s * 0.002), around(c, AxX, R * 0.60, a + w1, s * 0.002), around(c, AxX, R * 0.24, a + w0, s * 0.002)},
                          ToneHole, 1);
                }
                decal(cap, disc(c, AxX, R * 0.12, 8), ToneChrome, 1);
            } else if (style == 1) { // calota ou roda de aço
                decal(cap, disc(c, AxX, R * 0.48, 16), ToneChrome, 1);
                decal(cap, disc(c, AxX, R * 0.17, 10), ToneSteelDark, 1);
                for (int k = 0; k < 8; ++k) decal(cap, disc(around(c, AxX, R * 0.58, 2.0 * M_PI * k / 8, s * 0.002), AxX, R * 0.045, 6), ToneHole, 1);
            } else { // caminhão: cubo fundo e parafusos
                decal(cap, disc(c, AxX, R * 0.50, 16), ToneHole, 1);
                decal(cap, disc(c, AxX, R * 0.26, 12), ToneChrome, 1);
            }
        }
        done();
        sortBox(s > 0 ? x : -x - 0.03, s > 0 ? x + 0.03 : -x, 0, 2 * R, z - R, z + R);
    }

    int sideSheet(int s, double x, double y0, double y1, double z0, double z1)
    {
        part();
        const int fi = sheet({{s * x, y0, z0}, {s * x, y0, z1}, {s * x, y1, z1}, {s * x, y1, z0}}, {0, (y0 + y1) * 0.5, (z0 + z1) * 0.5});
        return fi;
    }
    void closeSide(int s, double x, double y0, double y1, double z0, double z1)
    {
        done();
        sortBox(s > 0 ? x : -x - 0.01, s > 0 ? x + 0.01 : -x, y0, y1, z0, z1);
    }
    int endSheet(bool front, double z, double x, double y0, double y1)
    {
        part();
        return sheet({{-x, y0, z}, {x, y0, z}, {x, y1, z}, {-x, y1, z}}, {0, (y0 + y1) * 0.5, z + (front ? -1.0 : 1.0)});
    }
    void closeEnd(bool front, double z, double x, double y0, double y1)
    {
        done();
        sortBox(-x, x, y0, y1, front ? z : z - 0.01, front ? z + 0.01 : z);
    }

    void word(int fi, const char *text, const Vec3 &o, const Vec3 &u, const Vec3 &v, double h) // letras de traço, centradas em o
    {
        const double w = h * 0.62, gap = h * 0.26;
        const int n = int(qstrlen(text));
        Vec3 p = o - u * ((n * w + (n - 1) * gap) * 0.5) - v * (h * 0.5);
        for (int i = 0; i < n; ++i, p = p + u * (w + gap)) {
            auto L = [&](double a, double b, double c, double d) { line(fi, p + u * (a * w) + v * (b * h), p + u * (c * w) + v * (d * h), false); };
            switch (text[i]) {
            case 'T': L(0, 1, 1, 1); L(0.5, 0, 0.5, 1); break;
            case 'A': L(0, 0, 0.5, 1); L(0.5, 1, 1, 0); L(0.2, 0.36, 0.8, 0.36); break;
            case 'X': L(0, 0, 1, 1); L(0, 1, 1, 0); break;
            case 'I': L(0.5, 0, 0.5, 1); break;
            default: break;
            }
        }
    }

    // ============================================================================================
    // CARROS
    // ============================================================================================
    void car(Body kind, FaceTone tone)
    {
        const bool tall = kind == Suv || kind == Taxi || kind == Police || kind == Pickup;
        const bool bed = kind == Pickup;
        const double hw = 0.92, L = bed ? 2.8 : 2.3, R = kind == Suv || bed ? 0.385 : tall ? 0.36 : 0.335;
        const double roofY = bed ? 1.80 : kind == Suv ? 1.74 : tall ? 1.60 : 1.44;
        const double up = tall ? (kind == Suv || bed ? 0.16 : 0.09) : 0.0;
        const ObjectSpec nominal{"", 1.84, roofY + (kind == Taxi || kind == Police ? 0.0 : 0.02), L * 2.0};
        scale = {W / nominal.w, H / nominal.h, D / nominal.d};
        const double fz = L - 0.92, rz = -L + (bed ? 1.10 : 0.92); // eixos

        if (bed) {
            st = {{L, 0.70, 0.42, 0.72, 0.78}, {L - 0.07, 0.84, 0.34, 0.90, 0.95}, {L - 0.32, 0.90, 0.30, 1.00, 1.07}, {fz, hw, 0.30, 1.04, 1.12},
                  {L - 1.45, hw, 0.30, 1.06, 1.15}, {0.0, hw, 0.30, 1.06, 1.15}, {-0.62, hw, 0.30, 1.06, 1.12}, {-0.63, hw, 0.30, 1.05, 1.11}, {rz, hw, 0.32, 1.05, 1.11},
                  {-L + 0.10, hw * 0.985, 0.42, 1.05, 1.11}, {-L, hw * 0.95, 0.46, 1.04, 1.10}};
        } else {
            const double tail = kind == Sedan || kind == Hatch ? 0.0 : 0.03;
            st = {{L, 0.66, 0.32 + up * 0.6, 0.58 + up, 0.63 + up},
                  {L - 0.08, 0.80, 0.26 + up * 0.6, 0.67 + up, 0.72 + up},
                  {L - 0.35, 0.885, 0.21 + up * 0.6, 0.75 + up, 0.82 + up},
                  {fz, hw, 0.20 + up * 0.6, 0.82 + up, 0.90 + up},
                  {0.85, hw, 0.20 + up * 0.6, 0.86 + up, 0.95 + up},
                  {0.0, hw, 0.20 + up * 0.6, 0.88 + up, 0.96 + up},
                  {-1.0, hw, 0.20 + up * 0.6, 0.90 + up, 0.97 + up},
                  {rz - 0.2, 0.905, 0.24 + up * 0.6, 0.90 + up, 0.965 + up},
                  {-L + 0.25, 0.875, 0.30 + up * 0.6, 0.87 + up + tail, 0.93 + up + tail},
                  {-L + 0.06, 0.80, 0.36 + up * 0.6, 0.82 + up + tail, 0.88 + up + tail},
                  {-L, 0.72, 0.40 + up * 0.6, 0.76 + up + tail, 0.82 + up + tail}};
        }
        for (int s : {-1, 1}) for (double z : {fz, rz}) tire(s, hw - 0.01, z, R, 0.20);
        bodyLoft(tone);
        const double belt = section(0.0).yt;
        sortBox(-hw, hw, 0.1, belt, -L, L);

        // --- cabine
        const double by = belt - 0.015;
        double wsBase = 0.98, roofF = 0.20, roofM = -0.35, roofR = -1.02, rgBase = -1.72;
        if (kind == Hatch) { roofR = -1.45; rgBase = -2.02; }
        if (kind == Suv) { wsBase = 1.02; roofF = 0.32; roofM = -0.6; roofR = -1.85; rgBase = -2.18; }
        if (kind == Taxi || kind == Police) { wsBase = 1.04; roofF = 0.28; roofM = -0.45; roofR = -1.66; rgBase = -2.10; }
        if (bed) { wsBase = 1.12; roofF = 0.48; roofM = 0.0; roofR = -0.46; rgBase = -0.60; }
        const double bw = 0.815, rw = 0.60 + (tall ? 0.03 : 0.0), ry = roofY, edge = ry - 0.045;
        const double rearY = kind == Sedan ? section(rgBase).yt - 0.01 : by;
        part();
        const Vec3 in(0, (by + ry) * 0.5, (roofF + roofR) * 0.5);
        auto glassX = [&](double y, double b) { return b + (rw - b) * qBound(0.0, (y - by) / (edge - by), 1.0); };
        const int ws = face({{-bw * 0.95, by, wsBase}, {bw * 0.95, by, wsBase}, {rw, edge, roofF}, {-rw, edge, roofF}}, in, tone);
        const int rg = face({{-bw * 0.93, rearY, rgBase}, {bw * 0.93, rearY, rgBase}, {rw * 0.98, edge, roofR}, {-rw * 0.98, edge, roofR}}, in, tone);
        int sideF[2];
        for (int k = 0; k < 2; ++k) {
            const double s = k ? 1 : -1;
            sideF[k] = face({{s * bw * 0.95, by, wsBase}, {s * rw, edge, roofF}, {s * rw * 1.02, edge + 0.012, roofM}, {s * rw * 0.98, edge, roofR}, {s * bw * 0.93, rearY, rgBase}, {s * bw, by, roofM}}, in, tone);
        }
        // teto com leve abaulado
        const int roof0 = F.size();
        const double c0 = roofF - 0.10, c1 = roofR + 0.10, iw = rw * 0.80;
        face({{-iw, ry, c0}, {iw, ry, c0}, {iw, ry, c1}, {-iw, ry, c1}}, in, tone, false);
        face({{-rw, edge, roofF}, {rw, edge, roofF}, {iw, ry, c0}, {-iw, ry, c0}}, in, tone, false);
        face({{-rw * 0.98, edge, roofR}, {rw * 0.98, edge, roofR}, {iw, ry, c1}, {-iw, ry, c1}}, in, tone, false);
        for (int s : {-1, 1}) face({{s * rw, edge, roofF}, {s * rw * 1.02, edge + 0.012, roofM}, {s * rw * 0.98, edge, roofR}, {s * iw, ry, c1}, {s * iw, ry, c0}}, in, tone, false);
        weld(roof0, F.size(), 0.55);
        done();
        sortBox(-bw, bw, belt, ry, rgBase, wsBase);

        // vidros: para-brisa e traseiro
        auto wsPoint = [&](double x, double t) { // t = 0 embaixo, 1 em cima; x em fração da meia largura
            const double b = bw * 0.95, k = b + (rw - b) * t;
            return Vec3(x * k, by + (edge - by) * t, wsBase + (roofF - wsBase) * t);
        };
        const Vec3 wn = norm3(cross3(wsPoint(1, 0) - wsPoint(-1, 0), wsPoint(0, 1) - wsPoint(0, 0))) * 0.004;
        auto W2 = [&](double x, double t) { return wsPoint(x, t) + wn; };
        decal(ws, {W2(-0.93, 0.06), W2(0.93, 0.06), W2(0.91, 0.93), W2(-0.91, 0.93)}, ToneTaxiGlass, 2);
        for (double x : {-0.46, 0.46}) { // encostos dos bancos
            decal(ws, {W2(x - 0.22, 0.08), W2(x + 0.22, 0.08), W2(x + 0.20, 0.50), W2(x + 0.11, 0.56), W2(x + 0.11, 0.74), W2(x - 0.11, 0.74), W2(x - 0.11, 0.56), W2(x - 0.20, 0.50)}, ToneWindow, 0);
        }
        decal(ws, {W2(-0.12, 0.84), W2(0.12, 0.84), W2(0.12, 0.92), W2(-0.12, 0.92)}, ToneHole, 0);
        line(ws, W2(-0.72, 0.30), W2(-0.52, 0.72));
        line(ws, W2(-0.62, 0.26), W2(-0.40, 0.74));
        line(ws, W2(-0.05, 0.075), W2(-0.70, 0.12), false);
        line(ws, W2(0.70, 0.075), W2(0.08, 0.12), false);
        auto rgPoint = [&](double x, double t) {
            const double b = bw * 0.93, k = b + (rw * 0.98 - b) * t;
            return Vec3(x * k, rearY + (edge - rearY) * t, rgBase + (roofR - rgBase) * t);
        };
        Vec3 rn = norm3(cross3(rgPoint(-1, 0) - rgPoint(1, 0), rgPoint(0, 1) - rgPoint(0, 0))) * 0.004;
        auto R2 = [&](double x, double t) { return rgPoint(x, t) + rn; };
        if (bed) decal(rg, {R2(-0.62, 0.16), R2(0.62, 0.16), R2(0.60, 0.88), R2(-0.60, 0.88)}, ToneTaxiGlass, 2);
        else decal(rg, {R2(-0.90, kind == Sedan ? 0.10 : 0.30), R2(0.90, kind == Sedan ? 0.10 : 0.30), R2(0.88, 0.92), R2(-0.88, 0.92)}, ToneTaxiGlass, 2);
        line(rg, R2(-0.5, 0.42), R2(-0.3, 0.80));

        // vidros laterais
        const double zB = bed ? -0.02 : (kind == Suv || tall ? -0.22 : -0.28);
        const double g0 = by + 0.05, g1 = edge - 0.055;
        for (int k = 0; k < 2; ++k) {
            const double s = k ? 1 : -1;
            auto gp = [&](double z, double y) { return Vec3(s * (glassX(y, bw) + 0.006), y, z); };
            auto za = [&](double y) { return wsBase + (roofF - wsBase) * (y - by) / (edge - by) - 0.085; };
            auto zc = [&](double y) { return rgBase + (roofR - rgBase) * (y - rearY) / (edge - rearY) + (kind == Suv ? 0.10 : 0.085); };
            decal(sideF[k], {gp(za(g0) - 0.05, g0), gp(za(g1), g1), gp(zB + 0.035, g1), gp(zB + 0.035, g0)}, ToneTaxiGlass, 2);
            if (bed) continue;
            const double zq = rz + R * 0.55;
            decal(sideF[k], {gp(zB - 0.035, g0), gp(zB - 0.035, g1), gp(qMax(zq + 0.03, zc(g1)), g1), gp(zq + 0.03, g0)}, ToneTaxiGlass, 2);
            if (kind != Sedan && zc(g0) < zq - 0.12) decal(sideF[k], {gp(zq - 0.02, g0), gp(qMin(zq - 0.02, qMax(zc(g1), zq - 0.6)), g1), gp(qMax(zc(g1), rgBase), g1), gp(zc(g0), g0)}, ToneTaxiGlass, 2);
            line(sideF[k], gp(zB + 0.30, g0 + 0.05), gp(zB + 0.42, g1 - 0.06));
        }

        // --- caçamba da picape: vão fundo em cima
        if (bed) {
            part();
            const double y = section(-1.5).yt + 0.012;
            const int fi = sheet({{-0.80, y, -L + 0.06}, {0.80, y, -L + 0.06}, {0.80, y, -0.66}, {-0.80, y, -0.66}}, {0, 0, -1.5});
            decal(fi, {{-0.74, y, -L + 0.10}, {0.74, y, -L + 0.10}, {0.74, y, -0.70}, {-0.74, y, -0.70}}, ToneHole, 2);
            for (int i = 1; i < 7; ++i) line(fi, {-0.74 + 1.48 * i / 7.0, y, -L + 0.12}, {-0.74 + 1.48 * i / 7.0, y, -0.72});
            done();
            sortBox(-0.8, 0.8, y, y + 0.01, -L, -0.66);
        }

        // --- laterais: portas, maçanetas, vincos
        for (int s : {-1, 1}) {
            const int fi = sideSheet(s, hw, 0.2, belt, -L, L);
            const double f0 = fz - R - 0.13, low = section(0).yb + 0.09, top = section(0).ys + 0.02;
            auto P = [&](double y, double z) { return skin(s, y, z); };
            path(fi, {P(top, f0 + 0.05), P(low + 0.30, f0), P(low, f0 - 0.02)}, false);
            line(fi, P(top, zB), P(low, zB + 0.02), false);
            if (!bed) path(fi, {P(top, rz + R * 0.35), P(top - 0.18, rz + R * 0.70), P(R * 1.55, rz + R + 0.10), P(low, rz + R + 0.13)}, false);
            else path(fi, {P(top, -0.60), P(low, -0.60)}, false);
            path(fi, {P(low, f0 - 0.02), P(low - 0.005, 0.2), P(low, bed ? -0.60 : rz + R + 0.13)});
            // vinco no ombro
            path(fi, {P(top - 0.13, L - 0.45), P(top - 0.10, 0.4), P(top - 0.09, -0.8), P(top - 0.10, -L + 0.35)});
            for (double hz : {zB + 0.10, bed ? 99.0 : rz + R + 0.20}) {
                if (hz > 9) continue;
                const double y = top - 0.075;
                decal(fi, {P(y - 0.014, hz), P(y - 0.014, hz + 0.17), P(y + 0.016, hz + 0.17), P(y + 0.016, hz)}, kind == Taxi ? tone : ToneChrome, 1);
            }
            decal(fi, {P(top - 0.17, rz + 0.12), P(top - 0.17, rz + 0.27), P(top - 0.04, rz + 0.27), P(top - 0.04, rz + 0.12)}, tone, 1); // tampa do tanque
            decal(fi, {P(0.62 + up, L - 0.44), P(0.62 + up, L - 0.34), P(0.655 + up, L - 0.34), P(0.655 + up, L - 0.44)}, ToneOrange, 1);
            if (kind == Taxi) { // faixa xadrez e emblema em branco
                const double y0 = low + 0.20, q = 0.055;
                for (int i = 0; i < 15; ++i) for (int r = 0; r < 2; ++r) {
                    if ((i + r) & 1) continue;
                    const double z = -0.95 + i * q * 1.9;
                    decal(fi, {P(y0 + r * q, z), P(y0 + r * q, z + q * 1.9), P(y0 + (r + 1) * q, z + q * 1.9), P(y0 + (r + 1) * q, z)}, ToneHole, 1);
                }
                QVector<Vec3> c;
                for (int i = 0; i < 14; ++i) c.push_back(P(low + 0.44 + std::sin(2 * M_PI * i / 14) * 0.095, 0.36 + std::cos(2 * M_PI * i / 14) * 0.095));
                decal(fi, c, ToneBillboard, 1);
            }
            if (kind == Police) {
                const double y0 = low + 0.17;
                decal(fi, {P(y0, L - 0.52 - R), P(y0 + 0.15, L - 0.46 - R), P(y0 + 0.18, 0), P(y0 + 0.15, rz + R + 0.10), P(y0, rz + R + 0.10), P(y0, 0)}, ToneMailBlue, 1);
                line(fi, P(y0 - 0.03, f0), P(y0 - 0.03, rz + R + 0.12));
            }
            closeSide(s, hw, 0.0, belt, -L, L);
        }

        // --- frente
        {
            const int fi = endSheet(true, L, hw, 0.2, belt);
            const double yh = section(L).yt, yb = section(L).yb;
            const double y0 = yh - 0.13, y1 = yh - 0.01;
            decal(fi, noseBox(-0.40, 0.40, y0 - 0.05, y1, true), tone == ToneCarGraphite ? ToneChrome : ToneHole, 2);
            for (int i = 1; i <= (bed || kind == Suv ? 4 : 3); ++i) {
                const double y = y0 - 0.05 + (y1 - y0 + 0.05) * i / (bed || kind == Suv ? 5.0 : 4.0);
                line(fi, nose(-0.38, y, true) + Vec3(0, 0, 0.003), nose(0.38, y, true) + Vec3(0, 0, 0.003));
            }
            decal(fi, disc({0, (y0 + y1) * 0.5 - 0.02, L + 0.012}, AxZ, 0.052, 12), ToneChrome, 1);
            for (int s : {-1, 1}) {
                decal(fi, noseBox(s * 0.46, s * 0.80, y0 - 0.01, y1 + 0.01, true, 0.035), ToneBillboard, 2);
                const double cx = s * 0.60, cy = (y0 + y1) * 0.5 + 0.01;
                decal(fi, disc({cx, cy, endZ(cx, true) + 0.012}, AxZ, 0.047, 12), ToneChrome, 1);
                decal(fi, noseBox(s * 0.52, s * 0.72, yb + 0.05, yb + 0.12, true), ToneHole, 1);
            }
            decal(fi, noseBox(-0.42, 0.42, yb + 0.03, yb + 0.11, true), ToneHole, 1);
            decal(fi, {{-0.155, yb + 0.14, L + 0.014}, {0.155, yb + 0.14, L + 0.014}, {0.155, yb + 0.235, L + 0.014}, {-0.155, yb + 0.235, L + 0.014}}, ToneBillboard, 1);
            path(fi, {nose(-0.80, y0 - 0.075, true), nose(-0.62, y0 - 0.075, true), nose(0.62, y0 - 0.075, true), nose(0.80, y0 - 0.075, true)});
            closeEnd(true, L, hw, 0.0, belt);
        }
        // --- traseira
        {
            const int fi = endSheet(false, -L, hw, 0.2, belt);
            const double yh = section(-L).yt, yb = section(-L).yb;
            for (int s : {-1, 1}) decal(fi, noseBox(s * 0.50, s * 0.80, yh - 0.17, yh - 0.03, false), ToneAwningRed, 2);
            for (int s : {-1, 1}) decal(fi, noseBox(s * 0.50, s * 0.60, yh - 0.11, yh - 0.06, false), ToneBillboard, 1);
            decal(fi, {{-0.155, yh - 0.17, -L - 0.010}, {0.155, yh - 0.17, -L - 0.010}, {0.155, yh - 0.075, -L - 0.010}, {-0.155, yh - 0.075, -L - 0.010}}, ToneBillboard, 1);
            path(fi, {nose(-0.80, yb + 0.16, false), nose(-0.6, yb + 0.16, false), nose(0.6, yb + 0.16, false), nose(0.80, yb + 0.16, false)}, false);
            path(fi, {nose(-0.47, yh, false), nose(-0.47, yb + 0.17, false)});
            path(fi, {nose(0.47, yh, false), nose(0.47, yb + 0.17, false)});
            decal(fi, noseBox(-0.36, 0.36, yb + 0.02, yb + 0.07, false), ToneHole, 1);
            closeEnd(false, -L, hw, 0.0, belt);
        }
        // --- capô e porta-malas
        {
            part();
            const int fi = sheet({{-0.85, belt, wsBase}, {0.85, belt, wsBase}, {0.70, belt, L}, {-0.70, belt, L}}, {0, 0, 1.5});
            auto top = [&](double x, double z) {
                const Station q = section(z);
                return Vec3(x, q.yt + 0.02 * (1.0 - std::abs(x) / (q.hw * 0.9)) + 0.005, z);
            };
            for (int s : {-1, 1}) {
                path(fi, {top(s * 0.76, wsBase - 0.02), top(s * 0.74, fz + 0.1), top(s * 0.60, L - 0.14)}, false);
                path(fi, {top(s * 0.40, wsBase), top(s * 0.36, fz), top(s * 0.30, L - 0.16)});
            }
            path(fi, {top(-0.60, L - 0.12), top(0, L - 0.10), top(0.60, L - 0.12)});
            line(fi, top(-0.74, wsBase - 0.01), top(0.74, wsBase - 0.01));
            done();
            sortBox(-hw, hw, belt - 0.02, belt - 0.01, wsBase, L);
            if (kind == Sedan) {
                part();
                const int ti = sheet({{-0.80, belt, -L + 0.05}, {0.80, belt, -L + 0.05}, {0.80, belt, rgBase}, {-0.80, belt, rgBase}}, {0, 0, -1.5});
                for (int s : {-1, 1}) path(ti, {top(s * 0.72, rgBase - 0.04), top(s * 0.68, -L + 0.14)}, false);
                line(ti, top(-0.72, rgBase - 0.04), top(0.72, rgBase - 0.04), false);
                done();
                sortBox(-hw, hw, belt - 0.02, belt - 0.01, -L, rgBase);
            }
        }
        // --- retrovisores e rodas
        for (int s : {-1, 1}) {
            part();
            const double mz = wsBase - 0.24, my = belt + 0.05, mx = bw + 0.03;
            loft({{{s * mx, my, mz + 0.05}, {s * (mx + 0.17), my + 0.01, mz + 0.03}, {s * (mx + 0.17), my + 0.11, mz + 0.03}, {s * mx, my + 0.10, mz + 0.05}},
                  {{s * mx, my - 0.01, mz - 0.05}, {s * (mx + 0.20), my, mz - 0.06}, {s * (mx + 0.20), my + 0.125, mz - 0.06}, {s * mx, my + 0.11, mz - 0.05}}}, true, kind == Taxi ? ToneRubber : tone);
            done();
            sortBox(s > 0 ? bw : -bw - 0.22, s > 0 ? bw + 0.22 : -bw, my, my + 0.12, mz - 0.06, mz + 0.05);
        }
        const int rim = kind == Taxi || kind == Police ? 1 : pick(93, 2);
        for (int s : {-1, 1}) for (double z : {fz, rz}) wheel(s, hw - 0.005, z, R, 0.21, R + 0.065, section(z).yb + 0.005, rim);

        // --- teto
        if (kind == Taxi) {
            part();
            const double z = (roofF + roofR) * 0.5 + 0.25, y = ry + 0.004;
            const int fi = loft({{{-0.36, y, z + 0.11}, {0.36, y, z + 0.11}, {0.36, y, z - 0.11}, {-0.36, y, z - 0.11}},
                                 {{-0.31, y + 0.17, z + 0.055}, {0.31, y + 0.17, z + 0.055}, {0.31, y + 0.17, z - 0.055}, {-0.31, y + 0.17, z - 0.055}}}, true, ToneGlow);
            for (int k = fi; k < F.size(); ++k) {
                if (std::abs(dot3(F[k].normal, localToWorld(obj, 0, 0, 1) - localToWorld(obj, 0, 0, 0))) < 0.6) continue;
                const double q = dot3(F[k].normal, localToWorld(obj, 0, 0, 1) - localToWorld(obj, 0, 0, 0)) > 0 ? 1 : -1;
                const Vec3 up2 = norm3({0, 0.17, -q * 0.055});
                word(k, "TAXI", {0, y + 0.085, z + q * 0.087}, {q, 0, 0}, up2, 0.095);
            }
            done();
        }
        if (kind == Police) {
            part();
            const double z = (roofF + roofR) * 0.5 + 0.30, y = ry + 0.004;
            box(-0.56, 0.56, y, y + 0.05, z - 0.13, z + 0.13, ToneSteelDark);
            done();
            part();
            box(-0.55, -0.06, y + 0.05, y + 0.14, z - 0.11, z + 0.11, ToneAwningRed);
            done();
            part();
            box(0.06, 0.55, y + 0.05, y + 0.14, z - 0.11, z + 0.11, ToneMailBlue);
            done();
            part();
            box(-0.06, 0.06, y + 0.05, y + 0.12, z - 0.10, z + 0.10, ToneChrome);
            done();
        }
        if (kind == Suv && rnd(94) < 0.7) {
            for (int s : {-1, 1}) pipe({{s * iw, ry + 0.005, roofF - 0.2}, {s * iw, ry + 0.055, roofF - 0.32}, {s * iw, ry + 0.055, roofR + 0.25}, {s * iw, ry + 0.005, roofR + 0.12}}, 0.016, ToneChrome);
        }
        if (kind == Sedan || kind == Hatch) { // antena
            part();
            limb({0.0, ry, roofR + 0.06}, {0.0, ry + 0.05, roofR - 0.08}, 0.018, 0.010, ToneSteelDark, false, true);
            done();
        }
    }

    // ============================================================================================
    // VAN, CAMINHÃO, ÔNIBUS E VAGÃO
    // ============================================================================================
    static QVector<Vec3> shell(double hw, double y0, double y1, double r, double z, double foot = 0.0) // seção com cantos de cima redondos
    {
        QVector<Vec3> v;
        v.push_back({hw - foot, y0, z});
        v.push_back({hw, y0 + 0.12, z});
        for (int i = 0; i <= 3; ++i) {
            const double a = M_PI * 0.5 * i / 3.0;
            v.push_back({hw - r + std::cos(a) * r, y1 - r + std::sin(a) * r, z});
        }
        for (int i = v.size() - 1; i >= 0; --i) v.push_back({-v[i].x, v[i].y, z});
        return v;
    }

    void van()
    {
        scale = {W / 2.02, H / 2.45, D / 5.6};
        const double hw = 1.0, L = 2.8, R = 0.35, top = 2.43;
        const FaceTone tone = oneOf(95, {ToneCarWhite, ToneCarWhite, ToneCarSand, ToneCarBlue, ToneCarGraphite});
        const double wb = 1.92, wt = 1.18; // para-brisa
        const double fz = 1.88, rz = -1.75;
        for (int s : {-1, 1}) for (double z : {fz, rz}) tire(s, hw - 0.01, z, R, 0.21);
        // nariz
        part();
        loft({shell(0.78, 0.36, 0.98, 0.10, L, 0.03), shell(0.93, 0.30, 1.08, 0.12, L - 0.12, 0.05), shell(hw * 0.985, 0.28, 1.22, 0.12, 2.35, 0.06), shell(hw, 0.28, 1.34, 0.12, wb, 0.06)}, true, tone);
        done();
        sortBox(-hw, hw, 0, 1.34, wb, L);
        part();
        const int bf = loft({shell(hw, 0.28, 1.34, 0.12, wb, 0.06), shell(hw, 0.28, 2.33, 0.20, wt, 0.06), shell(hw, 0.28, top, 0.20, 0.6, 0.06), shell(hw, 0.28, top, 0.20, -L + 0.08, 0.06), shell(hw * 0.985, 0.32, top - 0.05, 0.20, -L, 0.06)}, true, tone);
        Q_UNUSED(bf);
        done();
        sortBox(-hw, hw, 0, top, -L, wb);
        auto wp = [&](double x, double t) { return Vec3(x, 1.34 + (2.33 - 1.34) * t + 0.004, wb + (wt - wb) * t + 0.006); };
        {
            part();
            const int fi = sheet({wp(-0.9, 0), wp(0.9, 0), wp(0.9, 1), wp(-0.9, 1)}, {0, 1.5, 0});
            decal(fi, {wp(-0.86, 0.05), wp(0.86, 0.05), wp(0.78, 0.90), wp(-0.78, 0.90)}, ToneTaxiGlass, 2);
            for (double x : {-0.45, 0.45}) decal(fi, {wp(x - 0.22, 0.06), wp(x + 0.22, 0.06), wp(x + 0.18, 0.50), wp(x + 0.10, 0.56), wp(x + 0.10, 0.70), wp(x - 0.10, 0.70), wp(x - 0.10, 0.56), wp(x - 0.18, 0.50)}, ToneWindow, 0);
            line(fi, wp(-0.62, 0.28), wp(-0.44, 0.68));
            line(fi, wp(-0.52, 0.24), wp(-0.32, 0.70));
            line(fi, wp(0.02, 0.055), wp(-0.68, 0.10), false);
            line(fi, wp(0.72, 0.055), wp(0.08, 0.10), false);
            done();
            sortBox(-hw, hw, 1.34, top, wb, wb + 0.01);
        }
        {
            const int fi = endSheet(true, L, hw, 0.3, 1.3);
            const double z = L + 0.006, z2 = L - 0.03;
            decal(fi, {{-0.44, 0.66, z}, {0.44, 0.66, z}, {0.44, 0.88, z}, {-0.44, 0.88, z}}, ToneHole, 2);
            for (int i = 1; i < 5; ++i) line(fi, {-0.44, 0.66 + 0.044 * i, z}, {0.44, 0.66 + 0.044 * i, z});
            for (int s : {-1, 1}) decal(fi, {{s * 0.50, 0.68, z}, {s * 0.74, 0.70, z}, {s * 0.86, 0.72, z2 - 0.03}, {s * 0.86, 0.92, z2 - 0.03}, {s * 0.72, 0.92, z}, {s * 0.50, 0.88, z}}, ToneBillboard, 2);
            path(fi, {{-0.9, 0.60, L - 0.09}, {-0.77, 0.60, z}, {0.77, 0.60, z}, {0.9, 0.60, L - 0.09}}, false);
            decal(fi, {{-0.16, 0.45, z}, {0.16, 0.45, z}, {0.16, 0.55, z}, {-0.16, 0.55, z}}, ToneBillboard, 1);
            closeEnd(true, L, hw, 0, 1.3);
        }
        for (int s : {-1, 1}) {
            const int fi = sideSheet(s, hw, 0.3, top, -L, L);
            const double x = s * (hw + 0.004);
            auto rect = [&](double z0, double z1, double y0, double y1, FaceTone t, int k) { decal(fi, {{x, y0, z0}, {x, y0, z1}, {x, y1, z1}, {x, y1, z0}}, t, k); };
            decal(fi, {{x, 1.42, 0.62}, {x, 1.42, 1.72}, {x, 1.52, 1.72}, {x, 2.02, 1.32}, {x, 2.02, 0.62}}, ToneTaxiGlass, 2);
            line(fi, {x, 1.48, 1.0}, {x, 1.96, 1.16});
            path(fi, {{x, 0.42, 1.40}, {x, 1.0, 1.46}, {x, 1.36, 1.78}}, false);
            path(fi, {{x, 0.42, 1.40}, {x, 0.42, 0.52}, {x, 2.10, 0.52}, {x, 2.10, 1.30}}, false);
            rect(0.58, 0.76, 1.16, 1.20, ToneChrome, 1);
            if (s > 0) { // porta de correr
                path(fi, {{x, 0.42, 0.46}, {x, 2.12, 0.46}, {x, 2.12, -0.86}, {x, 0.42, -0.86}, {x, 0.42, 0.46}}, false);
                rect(0.22, 0.40, 1.16, 1.20, ToneChrome, 1);
                line(fi, {x, 1.30, -0.86}, {x, 1.30, -2.6}, false);
            }
            line(fi, {x, 0.62, -0.95}, {x, 0.62, -1.28});
            path(fi, {{x, 0.94, 1.36}, {x, 0.94, -2.72}});
            rect(-2.70, -2.62, 1.0, 1.35, ToneAwningRed, 1);
            for (int r = 0; r < 2 && s < 0; ++r) line(fi, {x, 1.45 + 0.52 * r, 0.40}, {x, 1.45 + 0.52 * r, -2.60}); // espaço para o letreiro
            closeSide(s, hw, 0, top, -L, wb);
        }
        {
            const int fi = endSheet(false, -L, hw, 0.3, top);
            const double z = -L - 0.006;
            line(fi, {0, 0.44, z}, {0, 2.20, z}, false);
            path(fi, {{-0.86, 0.44, z}, {0.86, 0.44, z}, {0.86, 2.20, z}, {-0.86, 2.20, z}}, false, true);
            for (int s : {-1, 1}) {
                decal(fi, {{s * 0.10, 1.38, z}, {s * 0.72, 1.38, z}, {s * 0.68, 1.98, z}, {s * 0.10, 1.98, z}}, ToneTaxiGlass, 2);
                decal(fi, {{s * 0.88, 0.78, z}, {s * 0.965, 0.78, z}, {s * 0.965, 1.14, z}, {s * 0.88, 1.14, z}}, ToneAwningRed, 1);
            }
            decal(fi, {{0.05, 1.12, z}, {0.09, 1.12, z}, {0.09, 1.26, z}, {0.05, 1.26, z}}, ToneChrome, 1);
            decal(fi, {{-0.62, 0.80, z}, {-0.30, 0.80, z}, {-0.30, 0.92, z}, {-0.62, 0.92, z}}, ToneBillboard, 1);
            closeEnd(false, -L, hw, 0, top);
        }
        part();
        box(-0.95, 0.95, 0.30, 0.42, -L - 0.10, -L - 0.012, ToneRubber);
        done();
        for (int s : {-1, 1}) {
            part();
            box(s > 0 ? hw + 0.05 : -hw - 0.22, s > 0 ? hw + 0.22 : -hw - 0.05, 1.38, 1.68, 1.62, 1.72, ToneRubber);
            limb({s * hw, 1.46, 1.66}, {s * (hw + 0.06), 1.46, 1.66}, 0.02, 0.02, ToneRubber);
            done();
            sortBox(s > 0 ? hw : -hw - 0.22, s > 0 ? hw + 0.22 : -hw, 1.38, 1.68, 1.62, 1.72);
        }
        for (int s : {-1, 1}) for (double z : {fz, rz}) wheel(s, hw - 0.005, z, R, 0.22, R + 0.07, 0.29, 1);
        if (rnd(96) < 0.45) { // escada no teto
            part();
            for (double x : {-0.30, 0.30}) limb({x, top + 0.10, 0.55}, {x, top + 0.10, -2.55}, 0.028, 0.028, ToneChrome);
            for (int i = 0; i <= 9; ++i) limb({-0.30, top + 0.10, 0.45 - i * 0.32}, {0.30, top + 0.10, 0.45 - i * 0.32}, 0.016, 0.016, ToneChrome);
            for (double z : {0.2, -2.2}) limb({-0.8, top + 0.05, z}, {0.8, top + 0.05, z}, 0.022, 0.022, ToneSteelDark);
            done();
        }
    }

    void boxTruck()
    {
        scale = {W / 2.4, H / 3.3, D / 7.4};
        const double hw = 1.12, L = 3.7, R = 0.46;
        const FaceTone cab = oneOf(97, {ToneCarWhite, ToneCarBlue, ToneCarRed, ToneCarGreen, ToneCarSand});
        const double back = 1.55; // fundo da cabine
        for (int s : {-1, 1}) tire(s, hw - 0.02, 2.62, R, 0.27);
        // cabine: capô curto e para-brisa inclinado
        part();
        loft({shell(0.98, 0.52, 1.30, 0.10, L, 0.02), shell(1.08, 0.48, 1.42, 0.12, L - 0.14, 0.04), shell(hw, 0.46, 1.56, 0.12, 3.02, 0.05)}, true, cab);
        done();
        sortBox(-hw, hw, 0, 1.56, 3.02, L);
        part();
        loft({shell(hw, 0.46, 1.56, 0.12, 3.02, 0.05), shell(hw, 0.46, 2.50, 0.16, 2.46, 0.05), shell(hw, 0.46, 2.55, 0.16, back, 0.05)}, true, cab);
        done();
        sortBox(-hw, hw, 0, 2.55, back, 3.02);
        auto wp = [&](double x, double t) { return Vec3(x, 1.56 + 0.94 * t + 0.004, 3.02 - 0.56 * t + 0.008); };
        {
            part();
            const int fi = sheet({wp(-1, 0), wp(1, 0), wp(1, 1), wp(-1, 1)}, {0, 1.5, 0});
            decal(fi, {wp(-0.96, 0.06), wp(0.96, 0.06), wp(0.92, 0.86), wp(-0.92, 0.86)}, ToneTaxiGlass, 2);
            for (double x : {-0.5, 0.5}) decal(fi, {wp(x - 0.24, 0.07), wp(x + 0.24, 0.07), wp(x + 0.20, 0.52), wp(x + 0.10, 0.58), wp(x + 0.10, 0.70), wp(x - 0.10, 0.70), wp(x - 0.10, 0.58), wp(x - 0.20, 0.52)}, ToneWindow, 0);
            line(fi, wp(-0.72, 0.26), wp(-0.52, 0.66));
            line(fi, wp(0.02, 0.07), wp(-0.80, 0.13), false);
            line(fi, wp(0.84, 0.07), wp(0.08, 0.13), false);
            done();
            sortBox(-hw, hw, 1.56, 2.55, 3.02, 3.03);
        }
        {
            const int fi = endSheet(true, L, hw, 0.5, 1.5);
            const double z = L + 0.006;
            decal(fi, {{-0.62, 0.86, z}, {0.62, 0.86, z}, {0.62, 1.24, z}, {-0.62, 1.24, z}}, ToneHole, 2);
            for (int i = 1; i < 6; ++i) line(fi, {-0.62, 0.86 + 0.063 * i, z}, {0.62, 0.86 + 0.063 * i, z});
            for (int s : {-1, 1}) decal(fi, {{s * 0.68, 0.90, z}, {s * 0.94, 0.90, z}, {s * 0.94, 1.18, z}, {s * 0.68, 1.18, z}}, ToneBillboard, 2);
            closeEnd(true, L, hw, 0, 1.5);
        }
        part();
        box(-1.10, 1.10, 0.48, 0.76, L + 0.01, L + 0.12, ToneChrome);
        done();
        for (int s : {-1, 1}) {
            const int fi = sideSheet(s, hw, 0.5, 2.5, back, 3.4);
            const double x = s * (hw + 0.004);
            decal(fi, {{x, 1.62, 1.72}, {x, 1.62, 2.78}, {x, 2.30, 2.40}, {x, 2.30, 1.72}}, ToneTaxiGlass, 2);
            path(fi, {{x, 0.60, 2.30}, {x, 1.0, 2.38}, {x, 1.56, 2.86}}, false);
            path(fi, {{x, 0.60, 2.30}, {x, 0.60, 1.64}, {x, 2.38, 1.64}}, false);
            decal(fi, {{x, 1.36, 1.72}, {x, 1.36, 1.92}, {x, 1.41, 1.92}, {x, 1.41, 1.72}}, ToneChrome, 1);
            closeSide(s, hw, 0, 2.55, back, L);
            part();
            limb({s * hw, 1.62, 2.86}, {s * (hw + 0.20), 1.70, 2.90}, 0.018, 0.018, ToneChrome);
            limb({s * hw, 2.22, 2.62}, {s * (hw + 0.20), 2.20, 2.90}, 0.018, 0.018, ToneChrome);
            box(s > 0 ? hw + 0.12 : -hw - 0.30, s > 0 ? hw + 0.30 : -hw - 0.12, 1.70, 2.20, 2.86, 2.94, ToneRubber);
            done();
            sortBox(s > 0 ? hw : -hw - 0.3, s > 0 ? hw + 0.3 : -hw, 1.6, 2.25, 2.86, 2.94);
        }
        // chassi e baú
        part();
        box(-0.48, 0.48, 0.56, 0.86, -L + 0.15, back - 0.02, ToneSteelDark);
        done();
        const double bx = 1.19, y0 = 0.90, y1 = 3.28;
        part();
        const int bf = box(-bx, bx, y0, y1, -L, back - 0.10, ToneCarWhite);
        done();
        for (int k : {2, 3}) {
            finish(bf + k, FinRibs, 0.62 * scale.z, 1);
            const double w = F[bf + k].ww, h = F[bf + k].wh;
            rel(bf + k, 0, w, 0, 0.09, 0.02, ToneChrome);
            rel(bf + k, 0, w, h - 0.08, h, 0.02, ToneChrome);
            rel(bf + k, w * 0.12, w * 0.88, h * 0.30, h * 0.78, 0.012, ToneBillboard, ReSign);
        }
        {
            const double w = F[bf + 1].ww, h = F[bf + 1].wh; // porta traseira de enrolar
            open(bf + 1, 0.10, w - 0.10, 0.14, h - 0.14, OpRollDown, 0.03, ToneCarWhite);
            rel(bf + 1, 0, w, 0, 0.10, 0.03, ToneSteelDark);
        }
        part();
        box(-0.9, 0.9, 2.62, 3.18, back - 0.08, back + 0.50, ToneChrome); // motor do frigorífico
        done();
        sortBox(-0.9, 0.9, 2.62, 3.18, back, back + 0.5);
        part();
        box(-1.0, 1.0, 0.50, 0.62, -L - 0.06, -L + 0.02, ToneSteelDark);
        done();
        for (int s : {-1, 1}) {
            wheel(s, hw - 0.02, 2.62, R, 0.28, R + 0.07, 0.47, 2, ToneChrome);
            part();
            done();
            wheel(s, 1.08, -2.05, R, 0.46, 0.0, 0.0, 2, ToneChrome);
            sortBox(s > 0 ? 0.5 : -1.1, s > 0 ? 1.1 : -0.5, 0, 0.90, -2.05 - R, -2.05 + R);
            part(); // tanque
            box(s > 0 ? 0.62 : -1.06, s > 0 ? 1.06 : -0.62, 0.42, 0.84, 0.10, 1.15, ToneChrome);
            done();
        }
    }

    void bus()
    {
        const double hw = W * 0.5, L = D * 0.5, top = H, y0 = 0.34, r = 0.22, R = 0.49;
        const FaceTone tone = ToneCarWhite, band = oneOf(98, {ToneMailBlue, ToneMailBlue, ToneCarBlue});
        const double belt = y0 + (top - y0) * 0.36, head = top - 0.42;
        const double fz = L - 2.45, rz = -L + 2.75;
        for (int s : {-1, 1}) for (double z : {fz, rz}) tire(s, hw - 0.01, z, R, 0.30);
        part();
        loft({shell(hw * 0.90, y0 + 0.05, top - 0.10, r, L, 0.02), shell(hw * 0.975, y0, top - 0.03, r, L - 0.10, 0.04), shell(hw, y0, top, r, L - 0.32, 0.05),
              shell(hw, y0, top, r, -L + 0.20, 0.05), shell(hw * 0.97, y0 + 0.02, top - 0.04, r, -L, 0.05)}, true, tone);
        done();
        sortBox(-hw, hw, 0, top, -L, L);
        // --- laterais. Na calçada (direita de quem dirige, x negativo olhando para +z) ficam as portas
        for (int s : {-1, 1}) {
            const int fi = sideSheet(s, hw, y0, top, -L, L);
            const double x = s * (hw + 0.004);
            auto rect = [&](double z0, double z1, double a, double b, FaceTone t, int k) { decal(fi, {{x, a, z0}, {x, a, z1}, {x, b, z1}, {x, b, z0}}, t, k); };
            rect(-L + 0.22, L - 0.34, belt - 0.24, belt - 0.02, band, 1);
            rect(-L + 0.22, L - 0.34, belt, head, ToneWindow, 2); // faixa de vidro
            QVector<QPair<double, double>> doors;
            if (s < 0) doors = {{L - 1.62, L - 0.48}, {-0.55, 0.65}};
            const double z0 = -L + 0.50, z1 = L - (s < 0 ? 1.75 : 0.55);
            const int n = qMax(2, qRound((z1 - z0) / 1.42));
            for (int i = 0; i < n; ++i) {
                const double a = z0 + (z1 - z0) * i / n + 0.05, b = z0 + (z1 - z0) * (i + 1) / n - 0.05;
                bool clash = false;
                for (const auto &q : qAsConst(doors)) clash = clash || (b > q.first - 0.02 && a < q.second + 0.02);
                if (clash) continue;
                rect(a, b, belt + 0.06, head - 0.05, ToneTaxiGlass, 1);
                line(fi, {x, head - 0.34, a}, {x, head - 0.34, b});
                if (rnd(200 + i + s) < 0.55) line(fi, {x, belt + 0.18, a + 0.3}, {x, head - 0.42, a + 0.52});
                if (rnd(230 + i + s) < 0.6) decal(fi, {{x, belt + 0.07, b - 0.62}, {x, belt + 0.07, b - 0.24}, {x, belt + 0.42, b - 0.28}, {x, belt + 0.42, b - 0.58}}, ToneWindow, 0); // encosto
            }
            for (const auto &q : qAsConst(doors)) {
                rect(q.first, q.second, y0 + 0.02, head, ToneSteelDark, 2);
                const double m = (q.first + q.second) * 0.5;
                rect(q.first + 0.07, m - 0.03, y0 + 0.14, head - 0.08, ToneTaxiGlass, 1);
                rect(m + 0.03, q.second - 0.07, y0 + 0.14, head - 0.08, ToneTaxiGlass, 1);
                line(fi, {x, y0 + 0.95, m - 0.10}, {x, y0 + 1.55, m - 0.10}, false);
                line(fi, {x, y0 + 0.95, m + 0.10}, {x, y0 + 1.55, m + 0.10}, false);
            }
            line(fi, {x, y0 + 0.22, -L + 0.22}, {x, y0 + 0.22, L - 0.34});
            for (double z = -L + 1.2; z < L - 1.0; z += 1.9) {
                if (std::abs(z - fz) < R + 0.1 || std::abs(z - rz) < R + 0.1) continue;
                line(fi, {x, y0 + 0.04, z}, {x, belt - 0.24, z});
            }
            if (s > 0) rect(-L * 0.30, L * 0.24, y0 + 0.28, belt - 0.28, ToneBillboard, 1); // anúncio
            rect(-L + 0.26, -L + 0.36, belt - 0.42, belt - 0.27, ToneAwningRed, 1);
            line(fi, {x, top - r, -L + 0.2}, {x, top - r, L - 0.34});
            closeSide(s, hw, 0, top, -L, L);
        }
        // --- frente
        {
            const int fi = endSheet(true, L, hw, y0, top);
            const double x = hw * 0.88, z = L + 0.006, zc = L - 0.085, xc = hw * 0.965;
            decal(fi, {{-xc, belt - 0.12, zc}, {-x, belt - 0.12, z}, {x, belt - 0.12, z}, {xc, belt - 0.12, zc}, {xc, head - 0.02, zc}, {x, head - 0.02, z}, {-x, head - 0.02, z}, {-xc, head - 0.02, zc}}, ToneTaxiGlass, 2);
            line(fi, {0, belt - 0.12, z}, {0, head - 0.02, z}, false);
            decal(fi, {{x * 0.30, belt - 0.10, z}, {x * 0.72, belt - 0.10, z}, {x * 0.66, belt + 0.62, z}, {x * 0.36, belt + 0.62, z}}, ToneWindow, 0);
            decal(fi, {{-x * 0.94, head + 0.02, z - 0.03}, {x * 0.94, head + 0.02, z - 0.03}, {x * 0.94, top - 0.14, z - 0.03}, {-x * 0.94, top - 0.14, z - 0.03}}, ToneHole, 2); // letreiro de destino
            decal(fi, {{-x * 0.60, head + 0.07, z - 0.02}, {x * 0.60, head + 0.07, z - 0.02}, {x * 0.60, top - 0.19, z - 0.02}, {-x * 0.60, top - 0.19, z - 0.02}}, ToneRoadYellow, 1);
            for (int s : {-1, 1}) {
                decal(fi, {{s * x * 0.62, y0 + 0.34, z}, {s * x * 0.98, y0 + 0.34, z}, {s * x * 0.98, y0 + 0.54, z}, {s * x * 0.62, y0 + 0.54, z}}, ToneBillboard, 2);
                line(fi, {s * x * 0.80, y0 + 0.34, z}, {s * x * 0.80, y0 + 0.54, z});
                line(fi, {s * x * 0.12, belt - 0.10, z + 0.01}, {s * x * 0.55, belt + 0.60, z + 0.01}, false); // limpador
            }
            decal(fi, {{-x, y0 + 0.10, z}, {x, y0 + 0.10, z}, {x, y0 + 0.28, z}, {-x, y0 + 0.28, z}}, ToneRubber, 1);
            line(fi, {-x, belt - 0.18, z}, {x, belt - 0.18, z});
            closeEnd(true, L, hw, 0, top);
        }
        {
            const int fi = endSheet(false, -L, hw, y0, top);
            const double x = hw * 0.90, z = -L - 0.006;
            decal(fi, {{-x * 0.86, belt + 0.30, z}, {x * 0.86, belt + 0.30, z}, {x * 0.86, head, z}, {-x * 0.86, head, z}}, ToneWindow, 2);
            decal(fi, {{-x * 0.86, y0 + 0.40, z}, {x * 0.86, y0 + 0.40, z}, {x * 0.86, belt + 0.18, z}, {-x * 0.86, belt + 0.18, z}}, ToneSteelDark, 2);
            for (int i = 1; i < 8; ++i) line(fi, {-x * 0.86, y0 + 0.40 + (belt - y0 - 0.22) * i / 8.0, z}, {x * 0.86, y0 + 0.40 + (belt - y0 - 0.22) * i / 8.0, z});
            for (int s : {-1, 1}) decal(fi, {{s * x * 0.90, belt - 0.05, z}, {s * x * 1.0, belt - 0.05, z}, {s * x * 1.0, belt + 0.32, z}, {s * x * 0.90, belt + 0.32, z}}, ToneAwningRed, 1);
            closeEnd(false, -L, hw, 0, top);
        }
        // ar-condicionado e escotilhas
        part();
        box(-hw * 0.62, hw * 0.62, top + 0.005, top + 0.24, -L + 0.6, -L + 0.6 + qMin(2.4, D * 0.22), ToneCarWhite);
        done();
        part();
        box(-0.35, 0.35, top + 0.005, top + 0.09, L * 0.30, L * 0.30 + 0.7, ToneCarWhite);
        done();
        for (int s : {-1, 1}) { // espelhos
            part();
            limb({s * hw * 0.92, top - 0.30, L - 0.05}, {s * (hw + 0.12), top - 0.55, L + 0.20}, 0.022, 0.022, ToneRubber);
            box(s > 0 ? hw + 0.02 : -hw - 0.22, s > 0 ? hw + 0.22 : -hw - 0.02, top - 1.05, top - 0.56, L + 0.14, L + 0.24, ToneRubber);
            done();
            sortBox(-hw - 0.22, hw + 0.22, top - 1.1, top - 0.3, L, L + 0.24);
        }
        for (int s : {-1, 1}) {
            wheel(s, hw - 0.005, fz, R, 0.30, R + 0.09, y0 + 0.004, 2);
            wheel(s, hw - 0.005, rz, R, 0.30, R + 0.09, y0 + 0.004, 2);
        }
    }

    void subway() // vagão de aço inox corrugado, com cabine nas duas pontas
    {
        const double hw = W * 0.5, L = D * 0.5, top = H, y0 = 0.92, r = 0.42;
        const double winLo = y0 + (top - y0) * 0.40, winHi = y0 + (top - y0) * 0.72, doorHi = y0 + (top - y0) * 0.80;
        part();
        loft({shell(hw * 0.965, y0, top - 0.03, r, L, 0.02), shell(hw, y0, top, r, L - 0.08, 0.03), shell(hw, y0, top, r, -L + 0.08, 0.03), shell(hw * 0.965, y0, top - 0.03, r, -L, 0.02)}, true, ToneChrome);
        done();
        sortBox(-hw, hw, y0, top, -L, L);
        const int nd = qMax(2, qRound(D / 4.2)); // portas por lado
        const double pitch = D / nd, dw = 1.28;
        for (int s : {-1, 1}) {
            const int fi = sideSheet(s, hw, y0, top, -L, L);
            const double x = s * (hw + 0.004);
            auto rect = [&](double z0, double z1, double a, double b, FaceTone t, int k) { decal(fi, {{x, a, z0}, {x, a, z1}, {x, b, z1}, {x, b, z0}}, t, k); };
            rect(-L + 0.10, L - 0.10, top - r - 0.10, top - r + 0.02, ToneCarBlue, 1);
            double from = -L + 0.10;
            for (int i = 0; i <= nd; ++i) {
                const double dz = -L + pitch * (i + 0.5), to = i < nd ? dz - dw * 0.5 : L - 0.10;
                // trecho entre portas: corrugado embaixo e janela
                for (int k = 1; k < 6; ++k) line(fi, {x, y0 + (winLo - y0 - 0.06) * k / 6.0, from + 0.04}, {x, y0 + (winLo - y0 - 0.06) * k / 6.0, to - 0.04});
                line(fi, {x, winLo - 0.08, from}, {x, winLo - 0.08, to}, false);
                const double len = to - from;
                if (len > 0.7) {
                    const int nw = len > 2.2 ? 2 : 1;
                    for (int w = 0; w < nw; ++w) {
                        const double a = from + len * w / nw + 0.14, b = from + len * (w + 1) / nw - 0.14;
                        rect(a, b, winLo, winHi, ToneWindow, 2);
                        rect(a + 0.05, b - 0.05, winLo + 0.05, winHi - 0.05, ToneTaxiGlass, 1);
                        line(fi, {x, winHi - 0.26, a + 0.05}, {x, winHi - 0.26, b - 0.05});
                        line(fi, {x, winLo + 0.14, a + 0.22}, {x, winHi - 0.34, a + 0.36});
                    }
                }
                if (i == nd) break;
                rect(dz - dw * 0.5, dz + dw * 0.5, y0 + 0.01, doorHi, ToneChrome, 2);
                line(fi, {x, y0 + 0.01, dz}, {x, doorHi, dz}, false);
                for (int k : {-1, 1}) {
                    const double c = dz + k * dw * 0.25;
                    rect(c - 0.20, c + 0.20, winLo - 0.02, winHi + 0.02, ToneTaxiGlass, 2);
                }
                line(fi, {x, doorHi + 0.05, dz - dw * 0.5}, {x, doorHi + 0.05, dz + dw * 0.5});
                from = dz + dw * 0.5;
            }
            rect(-0.34, 0.34, winHi + 0.10, winHi + 0.24, ToneHole, 1); // painel de destino
            closeSide(s, hw, y0, top, -L, L);
        }
        for (bool front : {true, false}) {
            const double q = front ? 1 : -1, z = q * (L + 0.006), x = hw * 0.93;
            const int fi = endSheet(front, q * L, hw, y0, top);
            decal(fi, {{-0.36, y0 + 0.04, z}, {0.36, y0 + 0.04, z}, {0.36, doorHi + 0.06, z}, {-0.36, doorHi + 0.06, z}}, ToneChrome, 2);
            decal(fi, {{-0.24, winLo, z}, {0.24, winLo, z}, {0.24, doorHi - 0.06, z}, {-0.24, doorHi - 0.06, z}}, ToneWindow, 2);
            for (int s : {-1, 1}) decal(fi, {{s * 0.48, winLo, z}, {s * x * 0.90, winLo, z}, {s * x * 0.84, doorHi - 0.02, z}, {s * 0.48, doorHi - 0.02, z}}, ToneTaxiGlass, 2);
            for (int s : {-1, 1}) decal(fi, {{s * x * 0.62, y0 + 0.30, z}, {s * x * 0.90, y0 + 0.30, z}, {s * x * 0.90, y0 + 0.44, z}, {s * x * 0.62, y0 + 0.44, z}}, front ? ToneBillboard : ToneAwningRed, 2);
            decal(fi, disc({-q * x * 0.62, winLo - 0.26, z}, AxZ, 0.19, 18), oneOf(99, {ToneAwningRed, ToneMailBlue, ToneRoadYellow, ToneSignGreen, ToneOrange}), 2); // círculo da linha, em branco
            decal(fi, {{-0.62, top - 0.34, z}, {0.62, top - 0.34, z}, {0.62, top - 0.17, z}, {-0.62, top - 0.17, z}}, ToneHole, 1);
            for (int k = 1; k < 5; ++k) for (int s : {-1, 1}) line(fi, {s * 0.42, y0 + 0.10 * k, z}, {s * x, y0 + 0.10 * k, z});
            closeEnd(front, q * L, hw, y0, top);
            part();
            limb({-0.55, y0 + 0.98, z + q * 0.10}, {-0.55, y0 + 0.10, z + q * 0.10}, 0.014, 0.014, ToneChrome);
            limb({0.55, y0 + 0.98, z + q * 0.10}, {0.55, y0 + 0.10, z + q * 0.10}, 0.014, 0.014, ToneChrome);
            box(-0.30, 0.30, y0 - 0.22, y0 - 0.02, front ? L - 0.05 : -L - 0.28, front ? L + 0.28 : -L + 0.05, ToneSteelDark); // engate
            done();
            sortBox(-0.6, 0.6, y0 - 0.2, y0 + 1.0, front ? L : -L - 0.28, front ? L + 0.28 : -L);
        }
        // truques: laterais, rodas e a caixa de equipamentos no meio
        for (double c : {L - 2.1, -L + 2.1}) {
            part();
            box(-hw + 0.30, hw - 0.30, 0.50, y0 - 0.03, c - 0.9, c + 0.9, ToneHole);
            done();
            for (int s : {-1, 1}) {
                part();
                box(s > 0 ? hw - 0.28 : -hw + 0.18, s > 0 ? hw - 0.18 : -hw + 0.28, 0.42, 0.72, c - 1.30, c + 1.30, ToneSteelDark);
                done();
                for (double z : {c - 0.95, c + 0.95}) {
                    wheel(s, hw - 0.30, z, 0.42, 0.13, 0.0, 0.0, 2, ToneSteelDark);
                    sortBox(s > 0 ? hw - 0.42 : -hw + 0.29, s > 0 ? hw - 0.29 : -hw + 0.42, 0, 0.84, z - 0.42, z + 0.42);
                }
            }
        }
        if (L > 4.0) {
            part();
            const int bf = box(-hw + 0.20, hw - 0.20, 0.38, y0 - 0.03, -(L - 3.8), L - 3.8, ToneSteelDark);
            finishAll(bf, FinRibs, 0.9, 1, ToneHole, 4);
            done();
        }
    }

    // ============================================================================================
    // DUAS RODAS
    // ============================================================================================
    void ring(const Vec3 &c, double r, double t, FaceTone tone, int n = 22) // pneu em pé, no plano x = c.x
    {
        for (int i = 0; i < n; ++i) {
            limb(around(c, AxX, r, 2 * M_PI * i / n, 0), around(c, AxX, r, 2 * M_PI * (i + 1) / n, 0), t, t, tone, true, true);
        }
    }

    void motorcycle()
    {
        scale = {W / 0.80, H / 1.16, D / 2.1};
        const FaceTone tone = oneOf(100, {ToneCarRed, ToneCarGraphite, ToneCarBlue, ToneCarGreen, ToneCarWhite});
        const double R = 0.29, t = 0.052, fz = 0.74, rz = -0.70;
        for (double z : {fz, rz}) {
            part();
            ring({0, R + t, z}, R, z > 0 ? t * 0.85 : t, ToneRubber);
            done();
            sortBox(-0.05, 0.05, 0, 2 * (R + t), z - R - t, z + R + t);
            part();
            for (int k = 0; k < 6; ++k) limb({0, R + t, z}, around({0, R + t, z}, AxX, R - 0.03, 2 * M_PI * (k + 0.3) / 6, 0), 0.022, 0.016, ToneChrome);
            limb({-0.07, R + t, z}, {0.07, R + t, z}, 0.055, 0.055, ToneSteelDark);
            done();
            sortBox(-0.05, 0.05, 0.1, 0.6, z - 0.2, z + 0.2);
            for (int s : {-1, 1}) { // disco de freio
                if (z < 0 && s < 0) continue;
                part();
                const int fi = face(disc({s * 0.075, R + t, z}, AxX, 0.125, 14), {0, R + t, z}, ToneChrome);
                decal(fi, disc({s * 0.077, R + t, z}, AxX, 0.06, 10), ToneSteelDark, 1);
                face(disc({s * 0.073, R + t, z}, AxX, 0.125, 14), {s * 0.2, R + t, z}, ToneChrome); // verso
                done();
            }
        }
        // garfo, guidão e farol
        for (int s : {-1, 1}) {
            part();
            limb({s * 0.095, R + t, fz}, {s * 0.095, 0.86, fz - 0.27}, 0.027, 0.024, ToneChrome, true);
            done();
            part();
            limb({s * 0.10, R + t, rz}, {s * 0.10, 0.52, -0.22}, 0.030, 0.034, ToneSteelDark, true);
            limb({s * 0.13, 0.50, -0.50}, {s * 0.13, 0.80, -0.40}, 0.030, 0.026, ToneChrome); // amortecedor
            done();
            part();
            limb({s * 0.16, 0.36, 0.18}, {s * 0.17, 0.30, -0.38}, 0.036, 0.036, ToneChrome);
            limb({s * 0.17, 0.30, -0.38}, {s * 0.18, 0.34, -0.98}, 0.044, 0.050, ToneChrome, true);
            done();
            sortBox(s > 0 ? 0.13 : -0.24, s > 0 ? 0.24 : -0.13, 0.2, 0.45, -1.0, 0.2);
            part();
            limb({s * 0.10, 0.33, 0.02}, {s * 0.28, 0.33, 0.02}, 0.020, 0.024, ToneRubber, false, true);
            done();
        }
        part();
        pipe({{-0.25, 1.012, 0.335}, {-0.20, 1.02, 0.37}, {-0.08, 0.93, 0.44}, {0.08, 0.93, 0.44}, {0.20, 1.02, 0.37}, {0.25, 1.012, 0.335}}, 0.017, ToneChrome);
        done();
        for (int s : {-1, 1}) {
            part();
            limb({s * 0.25, 1.012, 0.335}, {s * 0.38, 0.995, 0.245}, 0.026, 0.026, ToneRubber, true, true);
            limb({s * 0.22, 1.02, 0.36}, {s * 0.27, 1.13, 0.33}, 0.008, 0.008, ToneChrome);
            done();
            part();
            face(disc({s * 0.29, 1.15, 0.325}, AxZ, 0.055, 12), {s * 0.29, 1.15, 0.5}, ToneTaxiGlass);
            face(disc({s * 0.29, 1.15, 0.330}, AxZ, 0.055, 12), {s * 0.29, 1.15, 0.2}, ToneChrome);
            done();
        }
        lathe({0, 0.86, 0.50}, AxZ, {{0.055, 0}, {0.095, 0.07}, {0.10, 0.12}}, ToneChrome, 14);
        decal(F.size() - 1, disc({0, 0.86, 0.624}, AxZ, 0.082, 14), ToneGlow, 1);
        // para-lamas
        for (double z : {fz, rz}) {
            QVector<QVector<Vec3>> sec;
            const double a0 = z > 0 ? 0.62 : 0.55, a1 = z > 0 ? 2.40 : 2.15;
            for (int i = 0; i <= 7; ++i) {
                const double a = a0 + (a1 - a0) * i / 7.0, b = z > 0 ? a : M_PI - a, rr = R + t + 0.055;
                const Vec3 p(0, R + t + std::sin(b) * rr, z + std::cos(b) * rr), n(0, std::sin(b), std::cos(b));
                sec.push_back({p + Vec3(-0.085, 0, 0) - n * 0.03, p + n * 0.012, p + Vec3(0.085, 0, 0) - n * 0.03, p - n * 0.02});
            }
            loft(sec, true, tone, true, true, false);
            sortBox(-0.08, 0.08, 2 * (R + t), 2 * (R + t) + 0.1, z - 0.3, z + 0.3);
        }
        // motor: cárter, cilindros em V com aletas
        part();
        prismX({{0.17, 0.22}, {0.23, 0.27}, {0.24, 0.36}, {0.18, 0.44}, {0.06, 0.49}, {-0.16, 0.49}, {-0.27, 0.44}, {-0.30, 0.34}, {-0.27, 0.25}, {-0.20, 0.21}}, -0.12, 0.12, ToneSteelDark);
        done();
        for (double lean : {0.42, -0.42}) {
            part();
            const Vec3 b(0, 0.48, lean > 0 ? 0.06 : -0.08), u(0, std::cos(lean), std::sin(lean));
            limb(b, b + u * 0.24, 0.10, 0.10, ToneChrome, false, false);
            done();
            const Vec3 w = norm3(cross3(u, Vec3(1, 0, 0))) * 0.082;
            for (int s : {-1, 1}) {
                part();
                for (int k = 1; k <= 4; ++k) {
                    const Vec3 c = b + u * (0.05 * k) + Vec3(s * 0.106, 0, 0);
                    limb(c - w, c + w, 0.013, 0.013, ToneSteelDark);
                }
                done();
                sortBox(s > 0 ? 0.101 : -0.12, s > 0 ? 0.12 : -0.101, 0.50, 0.70, b.z - 0.1, b.z + 0.1);
            }
        }
        for (int s : {-1, 1}) {
            part();
            const int fi = face(disc({s * 0.135, 0.35, -0.13}, AxX, 0.105, 16), {0, 0.35, -0.13}, ToneChrome);
            decal(fi, disc({s * 0.137, 0.35, -0.13}, AxX, 0.062, 12), ToneSteelDark, 1);
            for (int k = 0; k < 5; ++k) decal(fi, disc(around({s * 0.137, 0.35, -0.13}, AxX, 0.084, 2 * M_PI * k / 5, 0), AxX, 0.008, 6), ToneHole, 1);
            const int fj = face(disc({s * 0.130, 0.36, 0.10}, AxX, 0.07, 12), {0, 0.36, 0.10}, ToneChrome);
            decal(fj, disc({s * 0.132, 0.36, 0.10}, AxX, 0.03, 8), ToneSteelDark, 1);
            done();
            sortBox(s > 0 ? 0.121 : -0.14, s > 0 ? 0.14 : -0.121, 0.24, 0.46, -0.24, 0.18);
        }
        // tanque, banco e lanterna
        loft({{{-0.05, 0.72, 0.38}, {0.05, 0.72, 0.38}, {0.05, 0.80, 0.38}, {0, 0.82, 0.38}, {-0.05, 0.80, 0.38}},
              {{-0.12, 0.70, 0.24}, {0.12, 0.70, 0.24}, {0.145, 0.82, 0.24}, {0, 0.93, 0.24}, {-0.145, 0.82, 0.24}},
              {{-0.12, 0.70, 0.02}, {0.12, 0.70, 0.02}, {0.14, 0.80, 0.02}, {0, 0.905, 0.02}, {-0.14, 0.80, 0.02}},
              {{-0.08, 0.68, -0.14}, {0.08, 0.68, -0.14}, {0.09, 0.74, -0.14}, {0, 0.79, -0.14}, {-0.09, 0.74, -0.14}}}, true, tone, true, true, true, 0.34);
        loft({{{-0.08, 0.68, -0.15}, {0.08, 0.68, -0.15}, {0.10, 0.76, -0.15}, {-0.10, 0.76, -0.15}},
              {{-0.14, 0.66, -0.36}, {0.14, 0.66, -0.36}, {0.16, 0.755, -0.36}, {-0.16, 0.755, -0.36}},
              {{-0.12, 0.70, -0.58}, {0.12, 0.70, -0.58}, {0.13, 0.80, -0.58}, {-0.13, 0.80, -0.58}},
              {{-0.09, 0.73, -0.92}, {0.09, 0.73, -0.92}, {0.09, 0.82, -0.92}, {-0.09, 0.82, -0.92}}}, true, ToneRubber, true, true, true, 0.6);
        part();
        box(-0.06, 0.06, 0.64, 0.71, -1.02, -0.93, ToneAwningRed);
        done();
        part();
        limb({0, 0.72, 0.32}, {0, 0.36, 0.25}, 0.022, 0.022, ToneSteelDark);
        limb({0, 0.70, -0.10}, {0, 0.62, -0.62}, 0.024, 0.024, ToneSteelDark);
        done();
        part();
        limb({-0.13, 0.24, -0.10}, {-0.27, 0.02, -0.20}, 0.012, 0.012, ToneSteelDark, false, true); // descanso
        done();
    }

    void bicycle()
    {
        scale = {W / 0.56, H / 1.08, D / 1.75};
        const FaceTone tone = oneOf(101, {ToneCarRed, ToneCarBlue, ToneCarGreen, ToneCarGraphite, ToneOrange});
        const double R = 0.325, t = 0.017, fz = 0.55, rz = -0.50;
        const Vec3 hubF(0, R + t, fz), hubR(0, R + t, rz), bb(0, 0.29, -0.06), seat(0, 0.86, -0.24), headT(0, 0.90, 0.33), headB(0, 0.76, 0.375);
        for (const Vec3 &h : {hubF, hubR}) {
            part();
            for (int k = 0; k < 14; ++k) limb(h, around(h, AxX, R, 2 * M_PI * k / 14, 0), 0.0018, 0.0018, ToneChrome);
            done();
            sortBox(-0.01, 0.01, 0, 0.68, h.z - R, h.z + R);
            part();
            ring(h, R, t, ToneRubber, 26);
            limb(h - Vec3(0.05, 0, 0), h + Vec3(0.05, 0, 0), 0.02, 0.02, ToneChrome);
            done();
            sortBox(-0.01, 0.01, 0, 0.68, h.z - R, h.z + R);
        }
        part(); // quadro
        limb(seat + Vec3(0, -0.12, 0.045), headT, 0.017, 0.017, tone, true, true);
        limb(bb, headB, 0.021, 0.021, tone, true, true);
        limb(bb, seat, 0.017, 0.017, tone, true, true);
        limb(headT + Vec3(0, 0.03, -0.01), headB + Vec3(0, -0.03, 0.01), 0.021, 0.021, tone, true, true);
        for (int s : {-1, 1}) {
            limb(bb, hubR + Vec3(s * 0.055, 0, 0), 0.011, 0.010, tone, true, true);
            limb(seat + Vec3(0, -0.12, 0.045), hubR + Vec3(s * 0.055, 0, 0), 0.010, 0.009, tone, true, true);
            limb(headB, hubF + Vec3(s * 0.05, 0, 0), 0.015, 0.011, tone, true, true);
        }
        done();
        sortBox(-0.02, 0.02, 0.0, 0.95, rz, fz);
        part();
        limb(seat, seat + Vec3(0, 0.10, -0.03), 0.013, 0.013, ToneChrome);
        limb(headT, headT + Vec3(0, 0.12, -0.03), 0.013, 0.013, ToneChrome, false, true);
        done();
        part();
        loft({{{-0.07, 0.955, -0.40}, {0.07, 0.955, -0.40}, {0.075, 0.99, -0.40}, {-0.075, 0.99, -0.40}},
              {{-0.03, 0.95, -0.24}, {0.03, 0.95, -0.24}, {0.035, 0.985, -0.24}, {-0.035, 0.985, -0.24}},
              {{-0.012, 0.95, -0.12}, {0.012, 0.95, -0.12}, {0.015, 0.975, -0.12}, {-0.015, 0.975, -0.12}}}, true, ToneRubber);
        done();
        pipe({{-0.26, 1.047, 0.18}, {-0.22, 1.05, 0.26}, {0, 1.02, 0.31}, {0.22, 1.05, 0.26}, {0.26, 1.047, 0.18}}, 0.012, ToneChrome);
        for (int s : {-1, 1}) {
            part();
            limb({s * 0.26, 1.047, 0.18}, {s * 0.275, 1.044, 0.10}, 0.018, 0.018, ToneRubber, true, true);
            done();
        }
        part(); // pedivela
        const int fi = face(disc({0.045, 0.29, -0.06}, AxX, 0.085, 14), {0, 0.29, -0.06}, ToneSteelDark);
        decal(fi, disc({0.047, 0.29, -0.06}, AxX, 0.055, 10), ToneChrome, 1);
        face(disc({0.043, 0.29, -0.06}, AxX, 0.085, 14), {0.2, 0.29, -0.06}, ToneSteelDark); // verso
        done();
        for (int s : {-1, 1}) {
            part();
            const Vec3 e = bb + Vec3(s * 0.08, s * 0.10, s * 0.13);
            limb(bb + Vec3(s * 0.06, 0, 0), e, 0.010, 0.010, ToneChrome, true, true);
            limb(e, e + Vec3(s * 0.10, 0, 0), 0.018, 0.018, ToneRubber, true, true);
            done();
        }
    }
};

} // namespace NanquimScene3d

#endif // NANQUIM_SCENE_VEHICLES_H
