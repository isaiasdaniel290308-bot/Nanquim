/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_CITY_BUILDINGS_H
#define NANQUIM_CITY_BUILDINGS_H

#include <functional>
#include "NanquimScene3dGeometry.h"

/**
 * Prédios de Nova York da Cena 3D.
 *
 * Cada tipo segue um prédio que existe às centenas na cidade, com as medidas de verdade: lote de
 * 7,6 m do cortiço, porta do brownstone a 1,9 m da calçada, térreo de 4,8 m do SoHo, recuos dos
 * arranha-céus de antes da guerra. A largura e o número de andares que o usuário escolher só
 * mudam quantos vãos e andares cabem, nunca o tamanho de uma porta ou janela.
 *
 * O campo look sorteia o que muda de um prédio para outro do mesmo tipo: tijolo, vergas, lojas,
 * cornija e telhado.
 */
namespace NanquimScene3d
{

void buildObjectGeometry(const SceneObject &obj, int idx, QVector<Face3D> &faces, QVector<Edge3D> &edges, QVector<SceneGroup> *groups = nullptr);

constexpr int CITY_BUILDING_STYLES = 16;

class CityBuilding
{
public:
    CityBuilding(const SceneObject &object, int index, QVector<Face3D> &faceList, QVector<Edge3D> &edgeList, QVector<SceneGroup> *groupList)
        : obj(object), idx(index), F(faceList), E(edgeList), G(groupList)
    {
        W = obj.w;
        H = obj.h;
        D = obj.d;
        floors = obj.subParam > 0 ? qBound(1, obj.subParam, 35) : qBound(1, qRound(obj.h / 3.2), 35);
        roof = qBound(0, obj.extraFlag, 5);
        det = sceneDetailed();
        seed = quint32(obj.look) * 2654435761u + quint32(obj.variant) * 40503u + 977u;
    }

    void build()
    {
        switch (qBound(0, obj.variant, CITY_BUILDING_STYLES - 1)) {
        case 0:  postwar(); break;
        case 1:  glassSlab(); break;
        case 2:  shopsBlock(); break;
        case 3:  brownstone(); break;
        case 4:  decoTower(); break;
        case 5:  flatiron(); break;
        case 6:  warehouse(); break;
        case 7:  roundTower(); break;
        case 8:  tenement(); break;
        case 9:  house(); break;
        case 10: castIron(); break;
        case 11: garage(); break;
        case 12: prewar(); break;
        case 13: slimTower(); break;
        case 14: housingProject(); break;
        default: theater(); break;
        }
    }

private:
    const SceneObject &obj;
    int idx;
    QVector<Face3D> &F;
    QVector<Edge3D> &E;
    QVector<SceneGroup> *G;
    double W = 6, H = 12, D = 10;
    int floors = 4, roof = 1;
    bool det = false;
    quint32 seed = 0;
    Opening scratch;

    struct Mass {
        int front = -1, right = -1, back = -1, left = -1;
        double x0 = 0, x1 = 0, z0 = 0, z1 = 0; // planta
        double deck = 0;                        // altura do piso do telhado
        double top = 0;                         // alto do parapeito
    };
    enum Head { HNone, HSlab, HHood, HKey, HPediment, HArch };
    struct Win {
        double w = 1.0, h = 1.7;
        OpeningKind kind = OpSash;
        double rise = 0.0, depth = 0.20;
        Head head = HSlab;
        bool sill = true, ac = false;
        int cols = 1, rows = 1;
        FaceTone trim = ToneLimestone;
    };
    struct Pt {
        double a, b;
    };

    // ---- sorteio ------------------------------------------------------------------------------
    double rnd(quint32 k) const
    {
        quint32 h = seed ^ (k * 2246822519u + 374761393u);
        h ^= h >> 15;
        h *= 2654435761u;
        h ^= h >> 13;
        h *= 3266489917u;
        h ^= h >> 16;
        return h / 4294967296.0;
    }
    int pick(quint32 k, int n) const { return qMin(n - 1, int(rnd(k) * n)); }
    FaceTone oneOf(quint32 k, std::initializer_list<FaceTone> list) const { return *(list.begin() + pick(k, int(list.size()))); }

    // ---- peças básicas ------------------------------------------------------------------------
    Vec3 at(double x, double y, double z) const { return localToWorld(obj, x, y, z); }

    int solid(const QVector<Vec3> &v, const Vec3 &inside, FaceTone tone, bool outline = true)
    {
        Face3D fc;
        fc.objIndex = idx;
        fc.tone = tone;
        fc.verts = v;
        Vec3 n = norm3(cross3(v[1] - v[0], v[2] - v[0]));
        if (dot3(n, v[0] - inside) < 0.0) { // a sombra no chão soma as faces e precisa de todas no mesmo sentido
            n = n * -1.0;
            std::reverse(fc.verts.begin(), fc.verts.end());
        }
        fc.normal = n;
        F.push_back(fc);
        if (outline) {
            for (int i = 0; i < v.size(); ++i) E.push_back({v[i], v[(i + 1) % v.size()], idx, false});
        }
        return F.size() - 1;
    }

    // Quadro com moldura de parede: origem o, u para a direita de quem olha de fora, v para cima
    int panel(const Vec3 &o, const Vec3 &u, const Vec3 &v, double w, double h, FaceTone tone)
    {
        Face3D fc;
        fc.objIndex = idx;
        fc.tone = tone;
        fc.wall = true;
        fc.wo = o;
        fc.wu = u;
        fc.wv = v;
        fc.ww = w;
        fc.wh = h;
        fc.normal = norm3(cross3(u, v));
        fc.verts = {o, o + u * w, o + u * w + v * h, o + v * h};
        for (int i = 0; i < 4; ++i) E.push_back({fc.verts[i], fc.verts[(i + 1) % 4], idx, false});
        F.push_back(fc);
        return F.size() - 1;
    }

    int wall(double ax, double az, double bx, double bz, double y0, double y1, FaceTone tone)
    {
        const Vec3 a = at(ax, y0, az), b = at(bx, y0, bz), t = at(ax, y1, az);
        const Vec3 du = b - a, dv = t - a;
        return panel(a, norm3(du), norm3(dv), std::sqrt(dot3(du, du)), std::sqrt(dot3(dv, dv)), tone);
    }

    // Volume retangular. Com parapeito (ph), as paredes sobem e o piso do telhado fica embutido.
    enum { SkipFront = 1, SkipTop = 2 };
    Mass mass(double x0, double x1, double z0, double z1, double y0, double y1, FaceTone tone,
              double ph = 0.0, int skip = 0, FaceTone deck = ToneTar)
    {
        Mass m;
        m.x0 = x0; m.x1 = x1; m.z0 = z0; m.z1 = z1;
        m.deck = y1;
        m.top = y1 + ph;
        if (!(skip & SkipFront)) m.front = wall(x0, z1, x1, z1, y0, m.top, tone);
        m.right = wall(x1, z1, x1, z0, y0, m.top, tone);
        m.back = wall(x1, z0, x0, z0, y0, m.top, tone);
        m.left = wall(x0, z0, x0, z1, y0, m.top, tone);
        const Vec3 in = at((x0 + x1) * 0.5, (y0 + y1) * 0.5, (z0 + z1) * 0.5);
        solid({at(x0, y0, z0), at(x1, y0, z0), at(x1, y0, z1), at(x0, y0, z1)}, in, tone, false);
        if (skip & SkipTop) return m;
        if (ph < 0.05) {
            solid({at(x0, y1, z1), at(x1, y1, z1), at(x1, y1, z0), at(x0, y1, z0)}, in, deck);
            return m;
        }
        const double t = qMin(0.28, qMin(x1 - x0, z1 - z0) * 0.1);
        const double a0 = x0 + t, a1 = x1 - t, c0 = z0 + t, c1 = z1 - t;
        const double o[4][2] = {{x0, z1}, {x1, z1}, {x1, z0}, {x0, z0}};
        const double n[4][2] = {{a0, c1}, {a1, c1}, {a1, c0}, {a0, c0}};
        for (int i = 0; i < 4; ++i) {
            const int j = (i + 1) % 4;
            solid({at(o[i][0], m.top, o[i][1]), at(o[j][0], m.top, o[j][1]), at(n[j][0], m.top, n[j][1]), at(n[i][0], m.top, n[i][1])}, in, ToneLimestone);
            // face de dentro do parapeito, virada para o telhado
            Face3D fc;
            fc.objIndex = idx;
            fc.tone = tone;
            fc.verts = {at(n[j][0], y1, n[j][1]), at(n[i][0], y1, n[i][1]), at(n[i][0], m.top, n[i][1]), at(n[j][0], m.top, n[j][1])};
            fc.normal = norm3(cross3(fc.verts[1] - fc.verts[0], fc.verts[2] - fc.verts[0]));
            F.push_back(fc);
        }
        solid({at(a0, y1, c1), at(a1, y1, c1), at(a1, y1, c0), at(a0, y1, c0)}, in, deck);
        return m;
    }

    int box(double cx, double y, double cz, double w, double h, double d, FaceTone tone)
    {
        return appendBoxGeometry(obj, idx, cx, y, cz, w, h, d, F, E, tone);
    }

    // Caixa de verdade encostada na parede. Devolve a primeira de 6 faces, todas com moldura:
    // +0 frente, +1 topo, +2 por baixo, +3 lado esquerdo, +4 lado direito, +5 fundo
    int boxOn(int wl, double u0, double u1, double v0, double v1, double w0, double w1, FaceTone tone)
    {
        const Vec3 o = F[wl].wo, u = F[wl].wu, v = F[wl].wv, n = F[wl].normal;
        auto p = [&](double a, double b, double c) { return o + u * a + v * b + n * c; };
        const int first = panel(p(u0, v0, w1), u, v, u1 - u0, v1 - v0, tone);
        panel(p(u0, v1, w1), u, n * -1.0, u1 - u0, w1 - w0, tone);
        panel(p(u0, v0, w0), u, n, u1 - u0, w1 - w0, tone);
        panel(p(u0, v0, w0), n, v, w1 - w0, v1 - v0, tone);
        panel(p(u1, v0, w1), n * -1.0, v, w1 - w0, v1 - v0, tone);
        panel(p(u1, v0, w0), u * -1.0, v, u1 - u0, v1 - v0, tone);
        return first;
    }

    // Perfil convexo (afastamento da parede, altura) puxado ao longo dela: toldo, rampa, degraus.
    // A face k é a do lado k do perfil.
    int extrude(int wl, double u0, double u1, const QVector<Pt> &profile, FaceTone tone)
    {
        const Vec3 o = F[wl].wo, u = F[wl].wu, v = F[wl].wv, n = F[wl].normal;
        auto p = [&](double a, const Pt &q) { return o + u * a + n * q.a + v * q.b; };
        Pt c{0, 0};
        for (const Pt &q : profile) c = {c.a + q.a / profile.size(), c.b + q.b / profile.size()};
        const Vec3 in = p((u0 + u1) * 0.5, c);
        const int first = F.size();
        QVector<Vec3> l, r;
        for (int i = 0; i < profile.size(); ++i) {
            const Pt &a = profile[i], &b = profile[(i + 1) % profile.size()];
            solid({p(u0, a), p(u1, a), p(u1, b), p(u0, b)}, in, tone);
            l.push_back(p(u0, a));
            r.push_back(p(u1, a));
        }
        solid(l, in, tone);
        solid(r, in, tone);
        return first;
    }

    // Devolve a abertura para ajustes; a que não coube na parede vai para o rascunho
    Opening &open(int wl, double u0, double u1, double v0, double v1, OpeningKind kind, double depth = 0.20, double rise = 0.0,
                  int cols = 1, int rows = 1, FaceTone tone = ToneWindow, int blind = 0)
    {
        if (wl >= 0) {
            u0 = qMax(0.0, u0);
            v0 = qMax(0.0, v0);
            u1 = qMin(F[wl].ww, u1);
            v1 = qMin(F[wl].wh, v1);
        }
        if (wl < 0 || u1 - u0 < 0.15 || v1 - v0 < 0.15) return scratch;
        Opening o;
        o.u0 = float(u0); o.u1 = float(u1); o.v0 = float(v0); o.v1 = float(v1);
        o.kind = kind;
        o.depth = float(depth);
        o.rise = float(qMin(rise, (u1 - u0) * 0.5));
        o.cols = quint8(qBound(1, cols, 40));
        o.rows = quint8(qBound(1, rows, 40));
        o.tone = tone;
        o.blind = quint8(blind);
        F[wl].openings.push_back(o);
        const Face3D &f = F[wl];
        const Vec3 a = f.wo + f.wu * u0 + f.wv * v0, b = a + f.wu * (u1 - u0), h = f.wv * (v1 - v0);
        E.push_back({a, b, idx, true});
        E.push_back({b, b + h, idx, true});
        E.push_back({b + h, a + h, idx, true});
        E.push_back({a + h, a, idx, true});
        return F[wl].openings.last();
    }

    void rel(int wl, double u0, double u1, double v0, double v1, double depth, FaceTone tone, ReliefKind kind = ReBox,
             bool openEnds = false, double rise = 0.0, int rows = 0)
    {
        if (wl < 0 || u1 - u0 < 0.01 || v1 - v0 < 0.01) return;
        Relief r;
        r.u0 = float(u0); r.u1 = float(u1); r.v0 = float(v0); r.v1 = float(v1);
        r.depth = float(depth);
        r.tone = tone;
        r.kind = kind;
        r.openEnds = openEnds;
        r.rise = float(rise);
        r.rows = quint8(rows);
        F[wl].reliefs.push_back(r);
        F[wl].bulge = qMax(F[wl].bulge, depth);
    }

    void mark(int wl, double u0, double v0, double u1, double v1, bool subtle)
    {
        const Face3D &f = F[wl];
        const Vec3 lift = f.normal * 0.004;
        const Vec3 a = f.wo + f.wu * u0 + f.wv * v0 + lift, b = f.wo + f.wu * u1 + f.wv * v1 + lift;
        F[wl].details.push_back({a, b, subtle, false});
        E.push_back({a, b, idx, subtle});
    }

    void cuts(int wl, double u0, double du, int nu, double v0, double dv, int nv)
    {
        if (wl < 0) return;
        for (int i = 0; i <= nu; ++i) F[wl].cutsU.push_back(float(u0 + du * i));
        for (int i = 0; i <= nv; ++i) F[wl].cutsV.push_back(float(v0 + dv * i));
    }

    // Faixa horizontal comprida, emendada nos mesmos pontos em que a parede pode ser dividida: inteira,
    // ela seria pintada com um pedaço só da parede e passaria por cima do que está na frente dos outros
    void band(int wl, double u0, double u1, double v0, double v1, double depth, FaceTone tone)
    {
        if (wl < 0) return;
        QVector<float> c = F[wl].cutsU;
        std::sort(c.begin(), c.end());
        double a = u0;
        for (float q : qAsConst(c)) {
            if (q < a + 0.4 || q > u1 - 0.4) continue;
            rel(wl, a, q, v0, v1, depth, tone, ReBox, true);
            a = q;
        }
        rel(wl, a, u1, v0, v1, depth, tone, ReBox, true);
    }

    // Cinta de ponta a ponta. wrap: ela dá a volta no prédio, então cada parede desenha também a quina
    void belt(int wl, double v0, double v1, double depth, FaceTone tone, bool wrap = true)
    {
        if (wl < 0) return;
        const double out = wrap ? depth : 0.0;
        band(wl, -out, F[wl].ww + out, v0, v1, depth, tone);
    }

    // Só traços (grade, corrimão, antena): vistos dos dois lados, sem tapar o que está atrás
    int lineSheet(const Vec3 &a, const Vec3 &b, const Vec3 &c, const Vec3 &d)
    {
        Face3D fc;
        fc.objIndex = idx;
        fc.tone = ToneSteelDark;
        fc.linesOnly = true;
        fc.verts = {a, b, c, d};
        fc.normal = norm3(cross3(b - a, d - a));
        F.push_back(fc);
        return F.size() - 1;
    }
    void lineOn(int sheet, const Vec3 &a, const Vec3 &b, bool subtle)
    {
        F[sheet].details.push_back({a, b, subtle, false});
        E.push_back({a, b, idx, subtle});
    }

    // Grade de ferro entre dois pontos do chão (ou de um degrau): corrimão, travessa e balaústres
    void railing(const Vec3 &a, const Vec3 &b, double h, double gap, bool posts = true)
    {
        const Vec3 up(0, h, 0), d = b - a;
        const double len = std::sqrt(dot3(d, d));
        if (len < 0.1) return;
        const int s = lineSheet(a, b, b + up, a + up);
        lineOn(s, a + up, b + up, false);
        lineOn(s, a + up * 0.14, b + up * 0.14, true);
        if (posts) {
            lineOn(s, a, a + up, false);
            lineOn(s, b, b + up, false);
        }
        const int n = qBound(2, int(len / gap), 60);
        for (int i = 1; i < n; ++i) lineOn(s, a + d * (double(i) / n) + up * 0.14, a + d * (double(i) / n) + up, true);
    }

    // ---- peças de fachada ----------------------------------------------------------------------

    void window(int wl, double uc, double v0, const Win &s, quint32 key)
    {
        const double u0 = uc - s.w * 0.5, u1 = uc + s.w * 0.5, v1 = v0 + s.h;
        const double r = rnd(key * 31u + 5u);
        const int blind = r < 0.26 ? 2 + int(r * 14.0) : (r < 0.32 ? 9 : 0);
        open(wl, u0, u1, v0, v1, s.kind, s.depth, s.rise, s.cols, s.rows, ToneWindow, s.kind <= OpTriple ? blind : 0);
        if (s.sill) rel(wl, u0 - 0.10, u1 + 0.10, v0 - 0.15, v0, 0.12, s.trim);
        switch (s.head) {
        case HSlab:
            rel(wl, u0 - 0.10, u1 + 0.10, v1, v1 + 0.22, 0.05, s.trim);
            break;
        case HHood:
            rel(wl, u0 - 0.10, u1 + 0.10, v1, v1 + 0.22, 0.08, s.trim);
            rel(wl, u0 - 0.20, u1 + 0.20, v1 + 0.22, v1 + 0.35, 0.24, s.trim);
            if (det) {
                rel(wl, u0 - 0.17, u0 - 0.03, v1 - 0.22, v1 + 0.22, 0.17, s.trim);
                rel(wl, u1 + 0.03, u1 + 0.17, v1 - 0.22, v1 + 0.22, 0.17, s.trim);
            }
            break;
        case HKey:
            rel(wl, u0 - 0.12, u1 + 0.12, v1, v1 + 0.26, 0.03, s.trim);
            rel(wl, uc - 0.10, uc + 0.10, v1 - 0.03, v1 + 0.34, 0.10, s.trim);
            break;
        case HPediment:
            rel(wl, u0 - 0.10, u1 + 0.10, v1, v1 + 0.16, 0.08, s.trim);
            rel(wl, u0 - 0.20, u1 + 0.20, v1 + 0.16, v1 + 0.26, 0.20, s.trim);
            rel(wl, u0 - 0.20, u1 + 0.20, v1 + 0.26, v1 + 0.26 + s.w * 0.30, 0.18, s.trim, RePediment);
            break;
        case HArch: {
            const double t = s.w < 1.02 ? s.w * 0.235 : 0.24;
            rel(wl, u0 - t, u1 + t, v1 - s.rise - 0.22, v1 + t, 0.09, s.trim, ReArchHood, false, s.rise);
            if (det) rel(wl, uc - 0.10, uc + 0.10, v1 - 0.02, v1 + t + 0.10, 0.15, s.trim);
            break;
        }
        default:
            break;
        }
        // ar-condicionado de janela, sempre nas mesmas
        if (s.ac && det && s.w >= 0.8 && rnd(key * 17u + 9u) < 0.17) {
            rel(wl, uc - 0.32, uc + 0.32, v0, v0 + 0.40, 0.36, ToneNeutral, ReGrille, false, 0.0, 3);
        }
    }

    // Punhados de tijolo aparente nos trechos lisos
    void brickwork(int wl, double v0, double v1, quint32 key)
    {
        if (!det || wl < 0) return;
        const int n = qBound(2, int(F[wl].ww * (v1 - v0) / 22.0), 16);
        for (int i = 0; i < n * 3; ++i) {
            const double w = 0.9 + rnd(key + i * 3u) * 0.9, h = 0.26 + 0.13 * pick(key + i * 3u + 1u, 3);
            const double u = rnd(key + i * 5u + 77u) * (F[wl].ww - w), v = v0 + rnd(key + i * 7u + 99u) * (v1 - v0 - h);
            bool free = u > 0.05;
            for (const Opening &o : qAsConst(F[wl].openings)) {
                if (u < o.u1 + 0.30 && u + w > o.u0 - 0.30 && v < o.v1 + 0.45 && v + h > o.v0 - 0.30) { free = false; break; }
            }
            for (const Relief &r : qAsConst(F[wl].reliefs)) {
                if (!free) break;
                if (u < r.u1 + 0.05 && u + w > r.u0 - 0.05 && v < r.v1 + 0.05 && v + h > r.v0 - 0.05) free = false;
            }
            if (free) rel(wl, u, u + w, v, v + h, 0.0, F[wl].tone, ReBricks);
        }
    }

    // Lojas de rua: vitrine com porta recuada, letreiro em branco e, em algumas, toldo ou porta de enrolar
    void shops(int wl, double u0, double u1, double h, quint32 key, FaceTone trim, double shopW = 4.2)
    {
        const int n = qMax(1, qRound((u1 - u0) / shopW));
        const double w = (u1 - u0) / n;
        for (int i = 0; i < n; ++i) {
            const double a = u0 + w * i, b = a + w;
            const quint32 k = key + quint32(i) * 13u;
            const double gt = h - 1.10;
            if (rnd(k) < 0.15) open(wl, a + 0.22, b - 0.22, 0.02, gt, OpRollDown, 0.22, 0, 1, 1, ToneNeutral);
            else open(wl, a + 0.22, b - 0.22, 0.02, gt, OpShop, 0.34, 0, qMax(3, qRound((w - 0.4) / 1.15)));
            const FaceTone sign = oneOf(k + 1u, {ToneBillboard, ToneAwningGreen, ToneAwningRed, ToneSteelDark, ToneTaxiYellow, ToneBillboard});
            rel(wl, a + 0.12, b - 0.12, h - 1.02, h - 0.34, 0.14, sign, ReSign);
            rel(wl, a - 0.13, a + 0.13, 0.0, h - 1.02, 0.10, trim);
            if (rnd(k + 2u) < 0.5) {
                const FaceTone cloth = oneOf(k + 3u, {ToneAwningGreen, ToneAwningRed, ToneAwningGreen, ToneCurtain, ToneSteelDark});
                const double t = h - 1.06, d = 1.15;
                const int aw = extrude(wl, a + 0.20, b - 0.20, {{0.0, t}, {d, t - 0.62}, {d, t - 0.84}, {0.0, t - 0.84}}, cloth);
                const Vec3 o = F[wl].wo, u = F[wl].wu, v = F[wl].wv, m = F[wl].normal;
                const int st = qMax(3, qRound(w / 0.55));
                for (int s = 1; s < st; ++s) {
                    const double q = a + 0.20 + (w - 0.40) * s / st;
                    lineOn(aw, o + u * q + v * (t + 0.005), o + u * q + m * d + v * (t - 0.615), true);
                }
            }
        }
        rel(wl, u1 - 0.13, u1 + 0.13, 0.0, h - 1.02, 0.10, trim);
        band(wl, u0 - 0.10, u1 + 0.10, h - 0.32, h - 0.06, 0.24, trim);
    }

    // Cornija de chapa: friso na parede, coroa saliente e mísulas penduradas por baixo dela
    void cornice(int wl, double vTop, double proj, double h, FaceTone tone, double spacing, bool pediment = false, double ends = 0.10)
    {
        const double ww = F[wl].ww;
        band(wl, 0.0, ww, vTop - h, vTop - h + 0.13, 0.12, tone);
        const int crown = boxOn(wl, -ends, ww + ends, vTop - 0.24, vTop, 0.0, proj, tone);
        boxOn(wl, -ends - 0.07, ww + ends + 0.07, vTop, vTop + 0.13, 0.0, proj + 0.09, tone);
        const int soffit = crown + 2;
        const int n = qBound(2, qRound(ww / spacing) + 1, 26);
        for (int i = 0; i < n; ++i) {
            const double u = ends + 0.18 + (ww - 0.36) * i / (n - 1);
            rel(soffit, u - 0.09, u + 0.09, 0.0, proj * 0.42, h - 0.42, tone);
            if (det) rel(soffit, u - 0.075, u + 0.075, 0.0, proj * 0.82, (h - 0.42) * 0.45, tone);
            // almofada do friso entre duas mísulas
            if (det && i + 1 < n && ww / n > 0.7) {
                const double a = u - ends + 0.20, b = u - ends + (ww - 0.36) / (n - 1) - 0.20;
                rel(wl, a, b, vTop - h + 0.26, vTop - 0.42, 0.035, tone);
            }
        }
        if (pediment) {
            const double c = ww * 0.5, w = qMin(3.4, ww * 0.42);
            boxOn(wl, c - w * 0.42, c + w * 0.42, vTop + 0.13, vTop + 0.75, proj * 0.25, proj * 0.85, tone);
            extrudeFront(wl, c - w * 0.5, c + w * 0.5, vTop + 0.75, vTop + 0.75 + w * 0.22, proj * 0.20, proj * 0.95, tone);
        }
    }

    // Prisma triangular de frente para a rua (frontão no alto da cornija, água de telhado)
    void extrudeFront(int wl, double u0, double u1, double v0, double v1, double w0, double w1, FaceTone tone)
    {
        const Vec3 o = F[wl].wo, u = F[wl].wu, v = F[wl].wv, n = F[wl].normal;
        auto p = [&](double a, double b, double c) { return o + u * a + v * b + n * c; };
        const double m = (u0 + u1) * 0.5;
        const Vec3 in = p(m, v0 + (v1 - v0) * 0.3, (w0 + w1) * 0.5);
        solid({p(u0, v0, w1), p(u1, v0, w1), p(m, v1, w1)}, in, tone);
        solid({p(u0, v0, w0), p(u1, v0, w0), p(m, v1, w0)}, in, tone);
        solid({p(u0, v0, w0), p(u0, v0, w1), p(m, v1, w1), p(m, v1, w0)}, in, tone);
        solid({p(u1, v0, w0), p(u1, v0, w1), p(m, v1, w1), p(m, v1, w0)}, in, tone);
        solid({p(u0, v0, w0), p(u1, v0, w0), p(u1, v0, w1), p(u0, v0, w1)}, in, tone);
    }

    // Cornija que dá a volta em qualquer planta convexa (x, z na ordem frente-esquerda, frente-direita, ...)
    QVector<int> ringCornice(const QVector<Pt> &plan, double y0, double y1, double proj, FaceTone tone)
    {
        const int n = plan.size();
        QVector<Pt> out(n);
        for (int i = 0; i < n; ++i) {
            const Pt &p = plan[(i + n - 1) % n], &q = plan[i], &r = plan[(i + 1) % n];
            auto nrm = [](const Pt &a, const Pt &b) { // para fora, na ordem da planta
                const double dx = b.a - a.a, dz = b.b - a.b, l = qMax(1e-6, std::hypot(dx, dz));
                return Pt{-dz / l, dx / l};
            };
            const Pt a = nrm(p, q), b = nrm(q, r);
            const double k = proj / qMax(0.35, 1.0 + a.a * b.a + a.b * b.b);
            out[i] = {q.a + (a.a + b.a) * k, q.b + (a.b + b.b) * k};
        }
        Pt c{0, 0};
        for (const Pt &p : plan) c = {c.a + p.a / n, c.b + p.b / n};
        QVector<int> soffits;
        QVector<Vec3> cap;
        for (int i = 0; i < n; ++i) {
            const int j = (i + 1) % n;
            wall(out[i].a, out[i].b, out[j].a, out[j].b, y0, y1, tone);
            // por baixo: moldura com u ao longo da parede e v para fora
            Face3D fc;
            fc.objIndex = idx;
            fc.tone = tone;
            const Vec3 a = at(plan[i].a, y0, plan[i].b), b = at(plan[j].a, y0, plan[j].b);
            fc.verts = {a, b, at(out[j].a, y0, out[j].b), at(out[i].a, y0, out[i].b)};
            fc.wall = true;
            fc.wo = a;
            fc.wu = norm3(b - a);
            fc.normal = norm3(at(0, -1, 0) - at(0, 0, 0));
            fc.wv = cross3(fc.normal, fc.wu);
            fc.ww = std::sqrt(dot3(b - a, b - a));
            fc.wh = proj;
            F.push_back(fc);
            soffits.push_back(F.size() - 1);
            const Vec3 mid = at((plan[i].a + out[i].a + plan[j].a + out[j].a) * 0.25, (y0 + y1) * 0.5, (plan[i].b + out[i].b + plan[j].b + out[j].b) * 0.25);
            solid({at(plan[i].a, y1, plan[i].b), at(plan[j].a, y1, plan[j].b), at(out[j].a, y1, out[j].b), at(out[i].a, y1, out[i].b)}, mid, tone);
            // lado de dentro, que aparece quando o telhado fica abaixo da cornija
            solid({at(plan[i].a, y0, plan[i].b), at(plan[j].a, y0, plan[j].b), at(plan[j].a, y1, plan[j].b), at(plan[i].a, y1, plan[i].b)}, mid, tone, false);
        }
        return soffits;
    }

    void hangBrackets(int soffit, double proj, double drop, double spacing, FaceTone tone)
    {
        const double ww = F[soffit].ww;
        const int n = qMax(1, qRound(ww / spacing));
        for (int i = 0; i < n; ++i) {
            const double u = ww * (i + 0.5) / n;
            rel(soffit, u - 0.10, u + 0.10, 0.0, proj * 0.55, drop, tone);
        }
    }

    void fireEscape(int wl, double uc, double width, double v0, double fh, int levels, double gap = 0.03)
    {
        if (levels < 1) return;
        SceneObject fe;
        fe.kind = KindFireEscape;
        fe.w = width;
        fe.d = 1.10;
        fe.h = levels * fh;
        const Face3D &f = F[wl];
        const Vec3 p = f.wo + f.wu * uc + f.wv * v0 + f.normal * (fe.d * 0.5 + gap);
        fe.x = p.x;
        fe.y = p.y;
        fe.z = p.z;
        fe.rotY = qRadiansToDegrees(std::atan2(-f.wu.z, f.wu.x));
        appendFireEscapeGeometry(fe, idx, levels, fh, F, E);
    }

    // ---- telhado -------------------------------------------------------------------------------

    void waterTank(double x, double y, double z, double size)
    {
        SceneObject t;
        t.kind = KindWaterTower;
        t.w = t.d = size;
        t.h = size * 2.15;
        const Vec3 p = at(x, y, z);
        t.x = p.x;
        t.y = p.y;
        t.z = p.z;
        t.rotY = obj.rotY + 20.0;
        buildObjectGeometry(t, idx, F, E, G);
    }

    // Guarita da escada, com porta e laje
    void bulkhead(double x, double y, double z, double w, double d, double h, FaceTone tone)
    {
        const Mass b = mass(x - w * 0.5, x + w * 0.5, z - d * 0.5, z + d * 0.5, y, y + h, tone, 0.0, SkipTop);
        box(x, y + h, z, w + 0.24, 0.14, d + 0.24, ToneLimestone);
        open(b.front, w * 0.5 - 0.45, w * 0.5 + 0.45, 0.05, 2.05, OpDoor, 0.12, 0, 1, 1, ToneDoor);
        if (d > 2.2) open(b.right, d * 0.5 - 0.35, d * 0.5 + 0.35, 1.1, 1.9, OpLouver, 0.08, 0, 1, 1, ToneSteelDark);
    }

    void condenser(double x, double y, double z, double s)
    {
        const int b = box(x, y + 0.12, z, s, s * 0.85, s * 0.8, ToneNeutral);
        const double r = s * 0.32, ty = y + 0.12 + s * 0.85 + 0.01;
        for (int k = 0; k < 8; ++k) {
            const double a = 2.0 * M_PI * k / 8.0, c = 2.0 * M_PI * (k + 1) / 8.0;
            lineOn(b + 4, at(x + std::cos(a) * r, ty, z + std::sin(a) * r), at(x + std::cos(c) * r, ty, z + std::sin(c) * r), false);
        }
        lineOn(b + 4, at(x - r, ty, z), at(x + r, ty, z), true);
        lineOn(b + 4, at(x, ty, z - r), at(x, ty, z + r), true);
        for (int k = 1; k < 6; ++k) {
            const double yy = y + 0.12 + s * 0.85 * k / 6.0;
            lineOn(b, at(x - s * 0.42, yy, z + s * 0.405), at(x + s * 0.42, yy, z + s * 0.405), true);
        }
    }

    void chimney(double x, double y, double z, double h, FaceTone tone)
    {
        box(x, y, z, 0.95, h, 0.55, tone);
        box(x, y + h, z, 1.10, 0.14, 0.70, ToneLimestone);
        for (double s : {-0.24, 0.24}) box(x + s, y + h + 0.14, z, 0.22, 0.42, 0.22, ToneBrickRed);
    }

    void antenna(double x, double y, double z, double h)
    {
        const Vec3 a = at(x, y, z), b = at(x, y + h, z), w = at(x + 0.8, y, z) - a;
        const int s = lineSheet(a - w, a + w, b + w, b - w);
        lineOn(s, a, b, false);
        for (int i = 0; i < 4; ++i) {
            const Vec3 c = a + (b - a) * (0.66 + 0.10 * i);
            lineOn(s, c - w * (0.75 - i * 0.12), c + w * (0.75 - i * 0.12), true);
        }
    }

    // O que fica em cima de um telhado plano. big = prédio alto (casa de máquinas, torres de resfriamento)
    void rooftop(const Mass &m, FaceTone tone, bool big)
    {
        const double w = m.x1 - m.x0, d = m.z1 - m.z0, y = m.deck;
        if (qMin(w, d) < 3.2) return;
        const double cx = (m.x0 + m.x1) * 0.5, cz = (m.z0 + m.z1) * 0.5;
        const double sx = rnd(900) < 0.5 ? -1.0 : 1.0;
        auto X = [&](double f) { return cx + sx * f * (w * 0.5 - 0.6); };
        auto Z = [&](double f) { return cz + f * (d * 0.5 - 0.6); };

        if (roof == 3) {
            deckCrown(m, tone);
            return;
        }
        if (roof == 4) {
            gable(m, tone);
            return;
        }
        if (roof == 5 || (roof == 2 && big && rnd(901) < 0.5)) waterTank(X(-0.45), y, Z(-0.15), qBound(1.9, qMin(w, d) * 0.30, 3.4));
        if (roof == 2) {
            const double pw = qBound(2.2, w * 0.38, 7.5), pd = qBound(2.2, d * 0.32, 6.5), ph = big ? 4.0 : 2.7;
            const Mass p = mass(X(0.35) - pw * 0.5, X(0.35) + pw * 0.5, Z(-0.45) - pd * 0.5, Z(-0.45) + pd * 0.5, y, y + ph, tone, 0.25);
            for (int wl : {p.front, p.right, p.back, p.left}) {
                const double q = F[wl].ww;
                open(wl, q * 0.18, q * 0.82, ph * 0.38, ph * 0.80, OpLouver, 0.10, 0, 1, 1, ToneSteelDark);
            }
        }
        if (!det && roof != 1 && roof != 5) return;
        if (roof != 2) bulkhead(X(0.62), y, Z(-0.62), 2.2, qMin(2.8, d * 0.3), 2.5, tone);
        if (!det) return;
        const double s = big ? 1.5 : 0.95;
        condenser(X(-0.70), y, Z(0.70), s);
        if (w > 6.0) condenser(X(-0.70) + sx * (s + 0.4), y, Z(0.70), s);
        if (!big) {
            chimney(X(0.80), y, Z(0.20), 1.7 + rnd(902) * 0.9, tone);
            if (rnd(903) < 0.6) antenna(X(0.15), y, Z(0.35), 2.6);
            // claraboia
            const double kx = X(0.18), kz = Z(-0.10);
            const Vec3 in = at(kx, y + 0.3, kz);
            const Vec3 a = at(kx - 0.8, y + 0.35, kz - 0.6), b = at(kx + 0.8, y + 0.35, kz - 0.6), c = at(kx + 0.8, y + 0.35, kz + 0.6), e = at(kx - 0.8, y + 0.35, kz + 0.6);
            const Vec3 r0 = at(kx - 0.8, y + 0.85, kz), r1 = at(kx + 0.8, y + 0.85, kz);
            box(kx, y, kz, 1.7, 0.35, 1.3, ToneNeutral);
            solid({a, b, r1, r0}, in, ToneTaxiGlass);
            solid({e, c, r1, r0}, in, ToneTaxiGlass);
            solid({a, e, r0}, in, ToneTaxiGlass);
            solid({b, c, r1}, in, ToneTaxiGlass);
        }
        for (int i = 0; i < 3; ++i) {
            const double vx = X(-0.2 + 0.35 * i), vz = Z(rnd(910 + i) * 1.2 - 0.3);
            box(vx, y, vz, 0.14, 0.8, 0.14, ToneSteelDark);
            box(vx, y + 0.8, vz, 0.26, 0.10, 0.26, ToneSteelDark);
        }
    }

    void deckCrown(const Mass &m, FaceTone tone)
    {
        double x0 = m.x0, x1 = m.x1, z0 = m.z0, z1 = m.z1, y = m.deck;
        const double unit = qBound(1.6, H * 0.05, 3.6);
        for (int s = 0; s < 3; ++s) {
            const double ix = (x1 - x0) * 0.15, iz = (z1 - z0) * 0.15;
            x0 += ix; x1 -= ix; z0 += iz; z1 -= iz;
            if (x1 - x0 < 1.2 || z1 - z0 < 1.2) break;
            const double h = unit * (s == 2 ? 1.4 : 1.0);
            const Mass t = mass(x0, x1, z0, z1, y, y + h, tone);
            for (int wl : {t.front, t.right, t.back, t.left}) {
                const double q = F[wl].ww;
                const int n = qBound(2, qRound(q / 1.3), 7);
                for (int i = 0; i <= n; ++i) rel(wl, qMax(0.0, q * i / n - 0.14), qMin(q, q * i / n + 0.14), 0.0, h + 0.35, 0.16, ToneLimestone);
                if (s < 2) for (int i = 0; i < n; ++i) open(wl, q * (i + 0.22) / n, q * (i + 0.78) / n, 0.35, h - 0.3, OpSash, 0.2);
                else open(wl, q * 0.25, q * 0.75, 0.3, h - 0.3, OpLouver, 0.25, h * 0.25, 1, 1, ToneSteelDark);
            }
            y += h;
        }
        const double cx = (x0 + x1) * 0.5, cz = (z0 + z1) * 0.5, mast = qBound(3.0, H * 0.16, 15.0);
        box(cx, y, cz, qMin(1.4, (x1 - x0) * 0.6), mast * 0.25, qMin(1.4, (z1 - z0) * 0.6), ToneSteelDark);
        box(cx, y + mast * 0.25, cz, 0.45, mast * 0.35, 0.45, ToneSteelDark);
        box(cx, y + mast * 0.60, cz, 0.16, mast * 0.40, 0.16, ToneSteelDark);
    }

    // Telhado de duas águas com a cumeeira ao longo da profundidade
    void gable(const Mass &m, FaceTone tone)
    {
        const double y = m.top, hx = (m.x1 - m.x0) * 0.5 + 0.35, cx = (m.x0 + m.x1) * 0.5;
        const double z0 = m.z0 - 0.30, z1 = m.z1 + 0.35, rh = qBound(1.4, hx * 0.80, 4.2);
        const Vec3 in = at(cx, y + rh * 0.3, (z0 + z1) * 0.5);
        const Vec3 a = at(cx - hx, y, z0), b = at(cx + hx, y, z0), c = at(cx + hx, y, z1), d = at(cx - hx, y, z1);
        const Vec3 r0 = at(cx, y + rh, z0), r1 = at(cx, y + rh, z1);
        solid({a, b, r0}, in, tone);
        const int g = solid({d, c, r1}, in, tone);
        const int l = solid({d, a, r0, r1}, in, ToneTar), r = solid({b, c, r1, r0}, in, ToneTar);
        solid({a, b, c, d}, in, ToneLimestone);
        for (int i = 1; i < 9; ++i) { // fiadas de telha
            const double t = i / 9.0;
            lineOn(l, d + (r1 - d) * t, a + (r0 - a) * t, true);
            lineOn(r, c + (r1 - c) * t, b + (r0 - b) * t, true);
        }
        // janelinha do sótão
        const Vec3 o = at(cx, y + rh * 0.22, z1 + 0.01), u = norm3(c - d), v(0, 1, 0);
        const double w = 0.42, h = qMin(1.1, rh * 0.42);
        const Vec3 q[4] = {o - u * w, o + u * w, o + u * w + v * h, o - u * w + v * h};
        for (int i = 0; i < 4; ++i) lineOn(g, q[i], q[(i + 1) % 4], false);
        lineOn(g, (q[0] + q[3]) * 0.5, (q[1] + q[2]) * 0.5, true);
    }

    // Chaminé que nasce em cima da água do telhado: o pé acompanha a inclinação, porque duas peças que se
    // atravessam não têm ordem certa de pintura (o telhado comeria um pedaço dela)
    void gableChimney(const Mass &m, double x, double z)
    {
        const double hx = (m.x1 - m.x0) * 0.5 + 0.35, cx = (m.x0 + m.x1) * 0.5, rh = qBound(1.4, hx * 0.80, 4.2);
        auto roofY = [&](double q) { return m.top + rh * (1.0 - qAbs(q - cx) / hx) + 0.005; };
        const double a = x - 0.475, b = x + 0.475, c = z - 0.275, d = z + 0.275, top = m.top + rh + 0.55;
        const Vec3 in = at(x, (roofY(x) + top) * 0.5, z);
        const Vec3 lo[4] = {at(a, roofY(a), d), at(b, roofY(b), d), at(b, roofY(b), c), at(a, roofY(a), c)};
        const Vec3 hi[4] = {at(a, top, d), at(b, top, d), at(b, top, c), at(a, top, c)};
        for (int i = 0; i < 4; ++i) solid({lo[i], lo[(i + 1) % 4], hi[(i + 1) % 4], hi[i]}, in, ToneBrickRed);
        box(x, top, z, 1.10, 0.14, 0.70, ToneLimestone);
        for (double s : {-0.24, 0.24}) box(x + s, top + 0.14, z, 0.22, 0.42, 0.22, ToneBrickRed);
    }

    // ============================================================================================
    // TIPOS
    // ============================================================================================

    // Paredes de lado e de fundo: janelas simples. party = empena (quase cega, com anúncio pintado)
    void sideWall(int wl, double v0, double fh, int n, bool party, quint32 key, const Win &base)
    {
        if (wl < 0 || n < 1) return;
        const double ww = F[wl].ww;
        const int cols = qBound(1, int((ww - 1.2) / (party ? 4.2 : 2.6)), 12);
        const double cw = (ww - 1.0) / cols;
        cuts(wl, 0.5, cw, cols, v0, fh, n);
        Win s = base;
        s.head = HSlab;
        s.rise = 0.0;
        s.w = qMin(s.w, 1.0);
        s.h = qMin(s.h, fh * 0.56);
        if (s.kind != OpSteel) s.kind = OpSash;
        const bool ghost = party && ww > 7.0 && n >= 3 && rnd(key) < 0.6;
        const double ga = ww * 0.16, gb = ww * 0.62, g0 = v0 + fh * 1.1, g1 = v0 + fh * qMin(3.1, n - 0.3);
        for (int f = 0; f < n; ++f) {
            for (int c = 0; c < cols; ++c) {
                const double u = 0.5 + cw * (c + 0.5), v = v0 + fh * f + fh * 0.26;
                if (party && rnd(key + quint32(c) * 3u + 40u) < 0.35) continue;
                if (ghost && u > ga - 0.9 && u < gb + 0.9 && v + s.h > g0 - 0.3 && v < g1 + 0.3) continue;
                window(wl, u, v, s, key + quint32(f) * 64u + quint32(c));
            }
        }
        if (ghost) { // anúncio pintado direto no tijolo, em branco
            rel(wl, ga, gb, g0, g1, 0.012, ToneCurtain, ReSign);
        }
        brickwork(wl, v0 * 0.3, v0 + fh * n, key + 500u);
    }

    // --- 8: CORTIÇO (tenement do Lower East Side, 1880-1910) ---
    void tenement()
    {
        const FaceTone tone = oneOf(1, {ToneBrickRed, ToneBrickRed, ToneBrickWarm, ToneBrickTan, ToneBrownstone});
        const FaceTone trim = tone == ToneBrownstone ? ToneBrownstone : oneOf(2, {ToneLimestone, ToneBrownstone, ToneIronCream});
        const FaceTone metal = oneOf(3, {ToneCopper, ToneIronCream, ToneBrownstone, ToneAwningGreen});
        const int n = floors;
        const double g = n > 1 ? qMin(4.3, H / (n + 0.35) * 1.35) : H, fh = n > 1 ? (H - g - 0.5) / (n - 1) : H;
        const Mass m = mass(-W / 2, W / 2, -D / 2, D / 2, 0, H, tone, roof == 0 || roof == 4 ? 0.0 : 0.85);
        const int fr = m.front;
        const int cols = qMax(2, qRound((W - 0.5) / 1.80));
        const double cw = (W - 0.6) / cols;
        cuts(fr, 0.3, cw, cols, g, fh, n - 1);

        // térreo: porta dos apartamentos entre as lojas (ou ao lado, nos estreitos)
        const double dw = 1.35, du = W > 6.4 ? W * 0.5 : (rnd(4) < 0.5 ? 0.95 : W - 0.95);
        if (du - dw * 0.5 > 1.6) shops(fr, 0.15, du - dw * 0.5 - 0.15, g, 20, trim, 3.4);
        if (W - du - dw * 0.5 > 1.6) shops(fr, du + dw * 0.5 + 0.15, W - 0.15, g, 60, trim, 3.4);
        open(fr, du - 0.52, du + 0.52, 0.18, 2.95, OpDoor, 0.45, rnd(5) < 0.5 ? 0.35 : 0.0, 1, 1, ToneDoor);
        rel(fr, du - 0.72, du - 0.52, 0.0, 3.05, 0.16, trim);
        rel(fr, du + 0.52, du + 0.72, 0.0, 3.05, 0.16, trim);
        rel(fr, du - 0.85, du + 0.85, 3.05, 3.42, 0.30, trim);
        boxOn(fr, du - 0.75, du + 0.75, 0.0, 0.18, 0.0, 0.45, ToneSidewalk);

        // vergas: cada andar com a sua, como se fazia para dar importância à fachada
        const int look = pick(6, 4);
        for (int f = 1; f < n; ++f) {
            Win s;
            s.w = qMin(1.02, cw * 0.62);
            s.h = qMin(1.85, fh * 0.60);
            s.trim = trim;
            s.ac = true;
            s.kind = look == 1 ? OpSash2 : OpSash;
            if (look == 0) s.head = f == 1 ? HPediment : HHood;
            if (look == 1) { s.head = HArch; s.rise = f == n - 1 ? s.w * 0.5 : 0.18; }
            if (look == 2) s.head = f % 2 ? HKey : HHood;
            if (look == 3) { s.head = f == n - 1 ? HArch : HKey; s.rise = f == n - 1 ? s.w * 0.5 : 0.0; }
            for (int c = 0; c < cols; ++c) window(fr, 0.3 + cw * (c + 0.5), g + fh * (f - 1) + fh * 0.20, s, quint32(f * 32 + c));
            if (f > 1 && look != 1) belt(fr, g + fh * (f - 1) - 0.02, g + fh * (f - 1) + 0.13, 0.07, trim, false);
        }
        // cunhais de pedra nas quinas
        if (look != 3) {
            for (double q = g + 0.3; q < H - 1.6; q += 0.62) {
                rel(fr, 0.0, 0.34, q, q + 0.34, 0.04, trim);
                rel(fr, W - 0.34, W, q, q + 0.34, 0.04, trim);
            }
        }
        if (roof != 4) cornice(fr, H + (m.top - m.deck) * 0.6, 0.85, 1.25, metal, 1.0, rnd(7) < 0.45);
        if (n >= 3) {
            const bool two = W > 11.0;
            const double fw = qBound(2.2, cw * (cols >= 4 ? 2.0 : 1.6), 4.4);
            const double u0 = two ? 0.3 + cw * 1.0 : 0.3 + cw * (cols / 2);
            fireEscape(fr, qBound(fw * 0.5, u0, W - fw * 0.5), fw, g - 0.12, fh, n - 1);
            if (two) fireEscape(fr, W - 0.3 - cw * 1.0, fw, g - 0.12, fh, n - 1);
        }
        Win p;
        p.trim = trim;
        p.h = 1.5;
        const bool corner = rnd(8) < 0.35;
        sideWall(m.right, g, fh, n - 1, !corner, 200, p);
        sideWall(m.left, g, fh, n - 1, true, 300, p);
        sideWall(m.back, g, fh, n - 1, false, 400, p);
        rooftop(m, tone, false);
    }

    // --- 3: BROWNSTONE (casas geminadas do Harlem e do Brooklyn, 1860-1900) ---
    void brownstone()
    {
        const int units = qMax(1, qRound(W / 5.8));
        const double uw = W / units;
        const int n = qMax(2, floors);
        const double g = qMin(1.95, H / (n + 0.2) * 0.62);        // o piso nobre fica acima da calçada
        const double fh = (H - g - 0.9) / (n - 1 + 0.18), ph = fh * 1.18;
        const FaceTone back = ToneBrickRed;
        const Mass m = mass(-W / 2, W / 2, -D / 2, D / 2, 0, H, back, roof == 0 || roof == 4 ? 0.0 : 0.45, SkipFront);
        for (int k = 0; k < units; ++k) {
            const quint32 key = 1000u + quint32(k) * 97u;
            const FaceTone tone = oneOf(key, {ToneBrownstone, ToneBrownstone, ToneBrickRed, ToneLimestone, ToneBrownstone});
            const FaceTone trim = tone == ToneBrickRed ? oneOf(key + 1, {ToneLimestone, ToneBrownstone}) : tone;
            const double x0 = -W / 2 + uw * k, x1 = x0 + uw;
            const int fr = wall(x0, D / 2, x1, D / 2, 0, m.top, tone);
            const int cols = uw > 6.6 ? 4 : (uw < 4.2 ? 2 : 3);
            const double cw = (uw - 0.5) / cols;
            cuts(fr, 0.25, cw, cols, g, fh, n - 1);
            const bool doorLeft = ((k + pick(9, 2)) % 2) == 0;
            const int dc = doorLeft ? 0 : cols - 1;
            const double du = 0.25 + cw * (dc + 0.5);
            const int look = pick(key + 2, 3);

            // escadaria: patamar, lance com degraus e corrimão de ferro
            const double sw = qMin(1.75, cw * 0.98), run = 2.6, land = 0.95;
            boxOn(fr, du - sw / 2, du + sw / 2, 0.0, g, 0.0, land, trim);
            const int st = extrude(fr, du - sw / 2, du + sw / 2, {{land, 0.0}, {land + run, 0.0}, {land, g}}, trim);
            const Vec3 o = F[fr].wo, u = F[fr].wu, v = F[fr].wv, z = F[fr].normal;
            const int steps = qMax(4, qRound(g / 0.18));
            for (int i = 0; i < steps; ++i) {
                const double y = g * (i + 1) / steps, w = land + run * (1.0 - double(i + 1) / steps);
                const double w1 = land + run * (1.0 - double(i) / steps);
                const Vec3 a = o + u * (du - sw / 2) + v * y + z * w1, b = a + u * sw;
                lineOn(st + 1, a, b, false);
                lineOn(st + 1, a - z * (w1 - w), b - z * (w1 - w), true);
            }
            for (double s : {-1.0, 1.0}) {
                const double q = du + s * (sw / 2 - 0.08);
                const Vec3 top = o + u * q + v * g, foot = o + u * q;
                railing(foot + z * (land + run), top + z * land, 0.92, 0.17);
                railing(top + z * land, top, 0.92, 0.17, false);
                boxOn(fr, q - 0.14, q + 0.14, 0.0, 1.15, land + run, land + run + 0.28, trim);
            }

            // porta dupla funda, com pilastras e cobertura sobre mísulas
            const double dh = qMin(2.95, ph * 0.80), dw = qMin(1.35, cw * 0.72);
            open(fr, du - dw / 2, du + dw / 2, g, g + dh, OpDoubleDoor, 0.55, look == 1 ? dw * 0.5 : 0.0, 1, 1, ToneDoor);
            rel(fr, du - dw / 2 - 0.24, du - dw / 2 - 0.02, g, g + dh + 0.05, 0.18, trim);
            rel(fr, du + dw / 2 + 0.02, du + dw / 2 + 0.24, g, g + dh + 0.05, 0.18, trim);
            rel(fr, du - dw / 2 - 0.34, du + dw / 2 + 0.34, g + dh + 0.05, g + dh + 0.32, 0.26, trim);
            rel(fr, du - dw / 2 - 0.44, du + dw / 2 + 0.44, g + dh + 0.32, g + dh + 0.46, 0.48, trim);
            if (look == 0) rel(fr, du - dw / 2 - 0.44, du + dw / 2 + 0.44, g + dh + 0.46, g + dh + 0.98, 0.40, trim, RePediment);

            // porão: janelas baixas com peitoril; piso nobre: janelas altas; depois diminuem
            for (int c = 0; c < cols; ++c) {
                if (c == dc) continue;
                const double uc = 0.25 + cw * (c + 0.5);
                Win b;
                b.w = qMin(1.05, cw * 0.62);
                b.h = qMax(0.7, g * 0.62);
                b.trim = trim;
                window(fr, uc, g * 0.20, b, key + 10u + quint32(c));
                Win s = b;
                s.h = qMin(2.55, ph * 0.70);
                s.kind = OpSash2;
                s.head = look == 0 ? HPediment : (look == 1 ? HArch : HHood);
                s.rise = look == 1 ? 0.22 : 0.0;
                window(fr, uc, g + ph * 0.10, s, key + 20u + quint32(c));
            }
            for (int f = 2; f < n; ++f) {
                const double v0 = g + ph + fh * (f - 2);
                for (int c = 0; c < cols; ++c) {
                    Win s;
                    s.w = qMin(1.0, cw * 0.60);
                    s.h = qMin(1.95, fh * 0.60) * (1.0 - 0.06 * (f - 2));
                    s.head = look == 1 ? HArch : (look == 0 && f > 2 ? HSlab : HHood);
                    s.rise = look == 1 ? 0.18 : 0.0;
                    s.trim = trim;
                    s.ac = true;
                    window(fr, 0.25 + cw * (c + 0.5), v0 + fh * 0.18, s, key + quint32(f) * 16u + quint32(c) + 40u);
                }
            }
            belt(fr, g - 0.16, g + 0.02, 0.10, trim, false);
            if (look != 1) belt(fr, g + ph - 0.05, g + ph + 0.08, 0.06, trim, false);
            if (roof != 4) cornice(fr, m.top - 0.05, 0.62, 0.95, oneOf(key + 3, {ToneBrownstone, ToneSteelDark, ToneCopper}), 1.15, false, 0.0);

            // grade baixa da área de entrada, até o pé da escada
            const double fz = land + run * 0.62;
            const Vec3 fo = o + z * fz;
            if (doorLeft) railing(fo + u * (du + sw / 2 + 0.1), fo + u * (uw - 0.05), 1.05, 0.16);
            else railing(fo + u * 0.05, fo + u * (du - sw / 2 - 0.1), 1.05, 0.16);
        }
        Win p;
        p.trim = ToneLimestone;
        sideWall(m.right, g, fh, n - 1, true, 2200, p);
        sideWall(m.left, g, fh, n - 1, true, 2300, p);
        sideWall(m.back, g, fh, n - 1, false, 2400, p);
        rooftop(m, back, false);
    }

    // --- 10: FERRO FUNDIDO (lofts do SoHo, 1870-1890) ---
    void castIron()
    {
        const FaceTone tone = oneOf(1, {ToneIronCream, ToneIronCream, ToneLimestone, ToneNeutral, ToneBrickTan});
        const int n = floors;
        const double g = n > 1 ? qMin(5.0, H / (n + 0.4) * 1.30) : H, fh = n > 1 ? (H - g - 0.4) / (n - 1) : H;
        const Mass m = mass(-W / 2, W / 2, -D / 2, D / 2, 0, H, ToneBrickRed, roof == 0 || roof == 4 ? 0.0 : 0.8, SkipFront);
        const int fr = wall(-W / 2, D / 2, W / 2, D / 2, 0, m.top, tone);
        const int bays = qMax(2, qRound((W - 0.8) / 2.35));
        const double bw = (W - 0.8) / bays;
        cuts(fr, 0.4, bw, bays, g, fh, n - 1);
        const bool arched = rnd(2) < 0.45;
        for (int f = 0; f < n; ++f) {
            const double v0 = f == 0 ? 0.0 : g + fh * (f - 1), h = f == 0 ? g : fh;
            for (int b = 0; b < bays; ++b) {
                const double u0 = 0.4 + bw * b + 0.24, u1 = 0.4 + bw * (b + 1) - 0.24;
                if (f == 0) {
                    if (b == bays / 2) open(fr, u0, u1, 0.42, h - 0.95, OpDoubleDoor, 0.7, 0, 1, 1, ToneDoor);
                    else open(fr, u0, u1, 0.42, h - 0.95, OpShop, 0.45, 0, 2);
                } else {
                    open(fr, u0, u1, v0 + h * 0.16, v0 + h * 0.80, OpSash2, 0.42, arched ? (u1 - u0) * 0.30 : 0.0, 1, 1, ToneWindow,
                         rnd(quint32(f * 40 + b)) < 0.2 ? 4 : 0);
                    rel(fr, u0 + 0.10, u1 - 0.10, v0 + h * 0.03, v0 + h * 0.12, 0.05, tone);
                }
            }
            for (int b = 0; b <= bays; ++b) { // colunas com base e capitel
                const double u = 0.4 + bw * b, y0 = v0 + (f == 0 ? 0.42 : h * 0.14), y1 = v0 + (f == 0 ? h - 0.92 : h * 0.82);
                rel(fr, u - 0.16, u + 0.16, y0, y1, 0.24, tone);
                rel(fr, u - 0.23, u + 0.23, y0 - 0.02, y0 + 0.30, 0.31, tone);
                rel(fr, u - 0.23, u + 0.23, y1 - 0.24, y1, 0.32, tone);
                rel(fr, u - 0.28, u + 0.28, y1, y1 + 0.08, 0.37, tone);
            }
            if (f < n - 1) { // entablamento de cada andar
                belt(fr, v0 + h - 0.42, v0 + h - 0.14, 0.14, tone, false);
                belt(fr, v0 + h - 0.14, v0 + h + 0.03, 0.38, tone, false);
            }
        }
        // plataforma de carga de ferro, com dois degraus
        boxOn(fr, 0.2, W - 0.2, 0.0, 0.42, 0.0, 1.15, ToneSteelDark);
        boxOn(fr, W * 0.5 - 1.1, W * 0.5 + 1.1, 0.0, 0.21, 1.15, 1.50, ToneSteelDark);
        if (roof != 4) cornice(fr, m.top + 0.15, 1.05, 1.45, tone, bw * 0.5, rnd(3) < 0.6);
        if (n >= 4 && rnd(4) < 0.6) fireEscape(fr, 0.4 + bw * (bays > 4 ? 1.5 : bays * 0.5), qMin(bw * 1.9, 4.6), g - 0.10, fh, n - 1, 0.40);
        Win p;
        p.w = 1.1;
        p.h = 2.0;
        sideWall(m.right, g, fh, n - 1, true, 210, p);
        sideWall(m.left, g, fh, n - 1, true, 310, p);
        sideWall(m.back, g, fh, n - 1, false, 410, p);
        rooftop(m, ToneBrickRed, false);
    }

    // --- 12: PRÉ-GUERRA (apartamentos do Upper West Side, 1905-1930) ---
    void prewar()
    {
        const FaceTone brick = oneOf(1, {ToneBrickTan, ToneBrickWarm, ToneBrickRed, ToneBrickTan});
        const FaceTone stone = ToneLimestone;
        const int n = floors, bf = n >= 9 ? 3 : (n >= 4 ? 2 : 1), tf = n >= 9 ? 2 : (n >= 6 ? 1 : 0);
        const double g = qMin(4.6, H / (n + 0.4) * 1.40), fh = n > 1 ? (H - g) / (n - 1) : H;
        const double hb = n > 1 ? g + fh * (bf - 1) : H;
        const Mass b = mass(-W / 2, W / 2, -D / 2, D / 2, 0, hb, stone, 0, n > bf ? SkipTop : 0);
        const int walls[4] = {b.front, b.right, b.back, b.left};
        Mass m = b;
        int shaft[4] = {-1, -1, -1, -1};
        if (n > bf) {
            m = mass(-W / 2, W / 2, -D / 2, D / 2, hb, H, brick, roof == 0 ? 0.2 : 1.0);
            shaft[0] = m.front; shaft[1] = m.right; shaft[2] = m.back; shaft[3] = m.left;
        }
        for (int s = 0; s < 4; ++s) {
            const double ww = F[walls[s]].ww;
            const int cols = qMax(2, qRound((ww - 1.0) / 2.45));
            const double cw = (ww - 0.8) / cols;
            cuts(walls[s], 0.4, cw, cols, g, fh, bf - 1);
            const int door = s == 0 ? cols / 2 : -1;
            for (int f = 0; f < bf; ++f) {
                const double v0 = f == 0 ? 0.0 : g + fh * (f - 1);
                for (int c = 0; c < cols; ++c) {
                    const double u = 0.4 + cw * (c + 0.5);
                    if (f == 0 && c == door) {
                        const double q = qMin(1.0, cw * 0.41); // meia porta
                        open(walls[s], u - q, u + q, 0.12, qMin(3.4, g * 0.78), OpDoubleDoor, 0.6, q, 1, 1, ToneDoor);
                        rel(walls[s], u - q - 0.40, u - q - 0.02, 0.0, g * 0.80, 0.20, stone);
                        rel(walls[s], u + q + 0.02, u + q + 0.40, 0.0, g * 0.80, 0.20, stone);
                        rel(walls[s], u - q - 0.55, u + q + 0.55, g * 0.80, g * 0.92, 0.34, stone);
                        continue;
                    }
                    Win q;
                    q.w = qMin(1.25, cw * 0.62);
                    q.h = f == 0 ? qMin(2.2, g * 0.50) : fh * 0.58;
                    q.kind = OpSash6;
                    q.head = f == 0 ? HArch : HSlab;
                    q.rise = f == 0 ? 0.55 : 0.0;
                    window(walls[s], u, v0 + (f == 0 ? g * 0.24 : fh * 0.22), q, quint32(s * 999 + f * 40 + c));
                }
            }
            for (double y = 0.55; y < hb - 0.3; y += 0.55) mark(walls[s], 0.0, y, ww, y, true); // pedra rusticada
            belt(walls[s], hb - 0.26, hb - 0.02, 0.20, stone);
            if (shaft[s] < 0) continue;

            // fuste: janelas aos pares e avulsas, seis vidros em cima
            const int wl = shaft[s], k = n - bf;
            cuts(wl, 0.4, cw, cols, 0.0, fh, k);
            for (int f = 0; f < k; ++f) {
                const bool crown = f >= k - tf;
                for (int c = 0; c < cols; ++c) {
                    const double u = 0.4 + cw * (c + 0.5), v = fh * f + fh * 0.24;
                    Win q;
                    q.kind = OpSash6;
                    q.h = fh * 0.55;
                    q.w = qMin(1.05, cw * 0.62);
                    q.ac = true;
                    q.head = crown ? HArch : HNone;
                    q.rise = crown ? 0.5 : 0.0;
                    q.trim = stone;
                    const quint32 key = quint32(s * 7919 + f * 64 + c);
                    const bool pair = cw > 2.3 && ((c + pick(5, 2)) % 3 == 0);
                    if (pair && !crown) {
                        q.w = 0.88;
                        window(wl, u - 0.52, v, q, key);
                        window(wl, u + 0.52, v, q, key + 5000u);
                    } else {
                        window(wl, u, v, q, key);
                    }
                }
                if (f > 0 && f % 4 == 0 && !crown) belt(wl, fh * f - 0.10, fh * f + 0.06, 0.08, stone);
            }
            if (tf > 0) belt(wl, fh * (k - tf) - 0.14, fh * (k - tf) + 0.16, 0.24, stone);
        }
        if (roof != 0 && roof != 4) {
            const QVector<Pt> plan = {{-W / 2, D / 2}, {W / 2, D / 2}, {W / 2, -D / 2}, {-W / 2, -D / 2}};
            const double y = H + 0.15;
            for (int s : ringCornice(plan, y, y + 0.34, 0.95, stone)) hangBrackets(s, 0.95, 0.55, 1.25, stone);
        }
        // toldo da portaria até o meio-fio, em quatro postes
        const int fr = b.front;
        const double u = 0.4 + (W - 0.8) / qMax(2, qRound((W - 1.0) / 2.45)) * (qMax(2, qRound((W - 1.0) / 2.45)) / 2 + 0.5);
        const FaceTone cloth = oneOf(6, {ToneAwningGreen, ToneAwningRed, ToneSteelDark});
        extrude(fr, u - 1.15, u + 1.15, {{0.05, 2.55}, {3.6, 2.55}, {3.6, 2.85}, {0.05, 2.85}}, cloth);
        for (double pu : {u - 1.05, u + 1.05}) boxOn(fr, pu - 0.04, pu + 0.04, 0.0, 2.55, 3.45, 3.53, ToneSteelDark);
        // cobertura recuada
        if (n >= 9 && W > 9 && D > 9) {
            const Mass t = mass(m.x0 + W * 0.18, m.x1 - W * 0.18, m.z0 + D * 0.2, m.z1 - D * 0.2, m.deck, m.deck + 3.2, brick, 0.5);
            for (int wl : {t.front, t.right, t.back, t.left}) {
                const int c = qMax(1, int(F[wl].ww / 2.4));
                Win q;
                q.kind = OpSash6;
                q.h = 1.6;
                for (int i = 0; i < c; ++i) window(wl, F[wl].ww * (i + 0.5) / c, 0.8, q, quint32(8000 + i));
            }
            rooftop(t, brick, true);
        } else {
            rooftop(m, brick, true);
        }
    }

    // --- 0: PÓS-GUERRA (tijolo branco com sacadas, 1955-1970) ---
    void postwar()
    {
        const FaceTone tone = oneOf(1, {ToneBrickWhite, ToneBrickWhite, ToneBrickTan, ToneBrickRed});
        const int n = floors, set = n >= 12 ? 2 : 0;
        const double g = n > 1 ? qMin(3.9, H / n * 1.2) : H, fh = n > 1 ? (H - g) / (n - 1) : H;
        const double hm = H - fh * set;
        const Mass b = mass(-W / 2, W / 2, -D / 2, D / 2, 0, g, ToneNeutral, 0, n > 1 ? SkipTop : 0);
        const Mass m = n > 1 ? mass(-W / 2, W / 2, -D / 2, D / 2, g, hm, tone, roof == 0 ? 0.12 : 0.9) : b;
        const int fr = b.front;
        // portaria envidraçada e marquise de concreto
        const double lw = qMin(5.2, W * 0.5);
        open(fr, W / 2 - lw / 2, W / 2 + lw / 2, 0.05, g - 0.55, OpShop, 1.0, 0, qMax(3, qRound(lw / 1.2)));
        boxOn(fr, W / 2 - lw / 2 - 0.3, W / 2 + lw / 2 + 0.3, g - 0.50, g - 0.25, 0.0, 2.3, ToneLimestone);
        for (double q = 0.6; q < g - 0.2; q += 0.6) {
            mark(fr, 0, q, W / 2 - lw / 2 - 0.05, q, true);
            mark(fr, W / 2 + lw / 2 + 0.05, q, W, q, true);
        }
        if (W > 9) {
            boxOn(fr, 0.4, W / 2 - lw / 2 - 0.5, 0.0, 0.55, 0.05, 1.0, ToneBrickRed);
            boxOn(fr, W / 2 + lw / 2 + 0.5, W - 0.4, 0.0, 0.55, 0.05, 1.0, ToneBrickRed);
        }
        if (n < 2) {
            rooftop(m, tone, false);
            return;
        }
        auto facade = [&](const Mass &q, int k, int s, double depthOff) {
            const int wl = s == 0 ? q.front : s == 1 ? q.right : s == 2 ? q.back : q.left;
            const double ww = F[wl].ww;
            const int cols = qMax(1, qRound(ww / 3.1));
            const double cw = ww / cols;
            cuts(wl, 0, cw, cols, 0, fh, k);
            const bool bal = (s == 0 || (s == 2 && D > 14)) && depthOff == 0.0;
            const int b0 = cols > 3 ? cols - 1 : cols / 2, b1 = cols > 5 ? 0 : -1;
            for (int f = 0; f < k; ++f) {
                for (int c = 0; c < cols; ++c) {
                    const double u = cw * (c + 0.5), v = fh * f;
                    const quint32 key = quint32(s * 7001 + f * 64 + c + int(depthOff * 10) * 3000);
                    const bool balc = bal && (c == b0 || c == b1);
                    if (balc) {
                        open(wl, u - cw * 0.34, u + cw * 0.34, v + 0.08, v + fh * 0.80, OpPlate, 0.12, 0, 2, 1, ToneWindow);
                        if (f > 0 || depthOff == 0.0) rel(wl, u - cw * 0.46, u + cw * 0.46, v - 0.10, v + 0.98, 1.35, ToneNeutral, ReBalcony);
                        continue;
                    }
                    Win q2;
                    q2.w = qMin(cw * 0.66, c % 2 ? 1.4 : 2.2);
                    q2.h = fh * 0.52;
                    q2.kind = q2.w > 1.7 ? OpTriple : OpSash;
                    q2.head = HNone;
                    window(wl, u, v + fh * 0.30, q2, key);
                    if (det || cw > 2.6) rel(wl, u - 0.36, u + 0.36, v + fh * 0.30 - 0.60, v + fh * 0.30 - 0.22, 0.04, ToneSteelDark, ReGrille, false, 0, 3);
                }
            }
            brickwork(wl, 0.0, fh * k, quint32(3100 + s * 50));
        };
        for (int s = 0; s < 4; ++s) facade(m, n - 1 - set, s, 0.0);
        Mass top = m;
        for (int s = 0; s < set; ++s) { // terraços recuados no alto
            const double k = 1.7;
            top = mass(top.x0 + (s ? k : 0.0), top.x1 - k, top.z0 + k * 0.6, top.z1 - k, top.deck, top.deck + fh, tone, 0.9);
            for (int q = 0; q < 4; ++q) facade(top, 1, q, 1.0 + s);
        }
        rooftop(top, tone, n > 7);
    }

    // --- 14: CONJUNTO HABITACIONAL (torres em cruz de tijolo vermelho, 1945-1965) ---
    void housingProject()
    {
        const FaceTone tone = oneOf(1, {ToneBrickRed, ToneBrickRed, ToneBrickWarm});
        const double aw = W * 0.44, ad = D * 0.44, x = W / 2, z = D / 2, a = aw / 2, c = ad / 2;
        const QVector<Pt> plan = {{-a, z}, {a, z}, {a, c}, {x, c}, {x, -c}, {a, -c}, {a, -z}, {-a, -z}, {-a, -c}, {-x, -c}, {-x, c}, {-a, c}};
        const int n = floors;
        const double fh = H / n;
        for (int i = 0; i < 12; ++i) {
            const Pt &p = plan[i], &q = plan[(i + 1) % 12];
            const int wl = wall(p.a, p.b, q.a, q.b, 0, H, tone);
            const double ww = F[wl].ww;
            const int cols = qMax(1, int(ww / 2.3));
            const double cw = ww / cols;
            cuts(wl, 0, cw, cols, 0, fh, n);
            for (int f = 0; f < n; ++f) {
                for (int k = 0; k < cols; ++k) {
                    const double u = cw * (k + 0.5), v = fh * f + fh * 0.30;
                    const bool door = i == 0 && f == 0 && k == cols / 2;
                    if (door) {
                        open(wl, u - 0.95, u + 0.95, 0.05, 2.35, OpDoubleDoor, 0.5, 0, 1, 1, ToneSteelDark);
                        boxOn(wl, u - 1.6, u + 1.6, 2.55, 2.75, 0.0, 1.8, ToneLimestone);
                        continue;
                    }
                    Win s;
                    s.kind = (k % 3 == 1) ? OpSash : OpTriple;
                    s.w = qMin(cw * 0.62, k % 3 == 1 ? 0.95 : 1.75);
                    s.h = fh * 0.48;
                    s.head = HNone;
                    s.ac = true;
                    window(wl, u, v, s, quint32(i * 4001 + f * 32 + k));
                }
            }
            belt(wl, H - 0.32, H, 0.05, ToneLimestone);
            if (i % 3 == 0) brickwork(wl, 0, H, quint32(600 + i * 40));
        }
        const Vec3 in = at(0, H * 0.5, 0);
        for (int e = 0; e < 2; ++e) {
            const double y = e ? H : 0.0;
            const FaceTone t = e ? ToneTar : tone;
            solid({at(-a, y, z), at(a, y, z), at(a, y, -z), at(-a, y, -z)}, in, t, e);
            solid({at(a, y, c), at(x, y, c), at(x, y, -c), at(a, y, -c)}, in, t, e);
            solid({at(-x, y, c), at(-a, y, c), at(-a, y, -c), at(-x, y, -c)}, in, t, e);
        }
        // casa do elevador, caixa d'água de tijolo e grade no telhado
        const double bw = qMin(aw * 0.8, 6.0), bd = qMin(ad * 0.8, 5.0);
        mass(-bw / 2, bw / 2, -bd / 2, bd / 2, H, H + 3.4, tone, 0.3);
        box(bw * 0.2, H + 3.4, 0, 1.0, 2.2, 1.0, tone);
        if (roof == 5) waterTank(0, H, z * 0.62, qMin(2.6, aw * 0.5));
        railing(at(-a, H, z - 0.1), at(a, H, z - 0.1), 1.0, 0.35);
        railing(at(x - 0.1, H, c), at(x - 0.1, H, -c), 1.0, 0.35);
        railing(at(-x + 0.1, H, -c), at(-x + 0.1, H, c), 1.0, 0.35);
        railing(at(a, H, -z + 0.1), at(-a, H, -z + 0.1), 1.0, 0.35);
    }

    // Um corpo de arranha-céu Art Déco: pilastras que sobem direto e colunas de janelas entre elas
    void decoBody(const Mass &m, double fh, int n, FaceTone stone, FaceTone spandrel, quint32 key, double bay)
    {
        for (int s = 0; s < 4; ++s) {
            const int wl = s == 0 ? m.front : s == 1 ? m.right : s == 2 ? m.back : m.left;
            const double ww = F[wl].ww;
            const int cols = qMax(2, qRound((ww - 1.0) / bay));
            const double cw = (ww - 1.0) / cols;
            const int chunk = 4;
            for (int c = 0; c <= cols; ++c) F[wl].cutsU.push_back(float(0.5 + cw * c));
            for (int f = 0; f < n; f += chunk) F[wl].cutsV.push_back(float(fh * f));
            for (int f = 0; f < n; f += chunk) {
                const int k = qMin(chunk, n - f);
                const double v0 = fh * f, v1 = fh * (f + k) - (f + k >= n ? fh * 0.30 : 0.0);
                for (int c = 0; c < cols; ++c) {
                    const double u = 0.5 + cw * (c + 0.5), w = cw * 0.56;
                    Opening &o = open(wl, u - w / 2, u + w / 2, v0, v1, OpStrip, 0.34, 0, w > 1.3 ? 2 : 1, k);
                    o.seed = quint8(1 + pick(key + quint32(s * 50 + f * 13 + c), 250));
                    o.spandrel = spandrel;
                }
                for (int c = 0; c <= cols; ++c) {
                    const double u = 0.5 + cw * c, w = (c % 2 == 0) ? 0.24 : 0.15;
                    // no alto as pilastras passam da platibanda
                    const double t = f + k >= n ? F[wl].wh + (c % 2 == 0 ? 0.75 : 0.35) : fh * (f + k);
                    rel(wl, u - w, u + w, v0, t, c % 2 == 0 ? 0.30 : 0.18, stone, ReBox, true);
                }
            }
        }
    }

    // --- 4: ART DÉCO ESCALONADO (arranha-céu de Midtown com os recuos da lei de 1916) ---
    void decoTower()
    {
        const FaceTone stone = oneOf(1, {ToneLimestone, ToneBrickTan, ToneLimestone, ToneBrickWhite});
        const FaceTone span = oneOf(2, {ToneSteelDark, ToneCopper, ToneSteelDark, ToneBrownstone});
        const int n = qMax(3, floors);
        const double g = qMin(6.0, H / (n + 0.6) * 1.6), fh = (H - g) / (n - 1);
        const double bay = 1.75;
        // térreo: lojas altas e um portal de dois andares
        const Mass b = mass(-W / 2, W / 2, -D / 2, D / 2, 0, g, stone, 0, SkipTop);
        for (int wl : {b.front, b.right, b.back, b.left}) {
            const double ww = F[wl].ww;
            if (wl == b.front && ww > 7) {
                shops(wl, 0.3, ww * 0.5 - 1.9, g, 30, stone, 4.0);
                shops(wl, ww * 0.5 + 1.9, ww - 0.3, g, 50, stone, 4.0);
                open(wl, ww * 0.5 - 1.15, ww * 0.5 + 1.15, 0.05, g - 0.55, OpDoubleDoor, 0.9, 0, 1, 1, ToneDoor);
                for (int k = 0; k < 3; ++k) { // moldura em degraus
                    const double q = 1.15 + 0.22 * k, d = 0.34 - 0.10 * k;
                    rel(wl, ww * 0.5 - q - 0.22, ww * 0.5 - q, 0.0, g - 0.35 + 0.4 * (2 - k), d, stone);
                    rel(wl, ww * 0.5 + q, ww * 0.5 + q + 0.22, 0.0, g - 0.35 + 0.4 * (2 - k), d, stone);
                }
            } else {
                shops(wl, 0.3, ww - 0.3, g, quint32(70 + wl), stone, 4.4);
            }
        }
        // quatro corpos: embasamento, dois recuos e a torre
        const double part[4] = {0.36, 0.24, 0.16, 0.24}, inset[4] = {0.0, 0.13, 0.22, 0.29};
        int left = n - 1;
        double y = g;
        Mass top = b;
        const double off = (rnd(3) - 0.5) * 0.06 * W;
        for (int t = 0; t < 4 && left > 0; ++t) {
            const int k = t == 3 ? left : qBound(1, qRound((n - 1) * part[t]), left);
            const double ix = W * inset[t], iz = D * inset[t] * (t == 1 ? 0.7 : 1.0);
            const double y1 = y + fh * k;
            top = mass(-W / 2 + ix + (t ? off : 0), W / 2 - ix + (t ? off : 0), -D / 2 + iz, D / 2 - iz, y, y1, stone, 0.6);
            decoBody(top, fh, k, stone, span, quint32(4000 + t * 700), bay);
            y = y1;
            left -= k;
        }
        if (roof == 3 || roof == 0) deckCrown(top, stone);
        else rooftop(top, stone, true);
    }

    // --- 1: ESCRITÓRIO DE VIDRO (placa modernista com térreo recuado sobre pilares, 1955-1975) ---
    void curtain(int wl, double v0, double fh, int n, FaceTone glass, FaceTone span, FaceTone metal, double mullion, quint32 key)
    {
        const double ww = F[wl].ww;
        const int cols = qMax(2, qRound(ww / mullion)), per = qMin(cols, 5), groups = qMax(1, qRound(double(cols) / per));
        const int chunk = 4;
        for (int i = 0; i <= groups; ++i) F[wl].cutsU.push_back(float(ww * i / groups));
        for (int f = 0; f < n; f += chunk) F[wl].cutsV.push_back(float(v0 + fh * f));
        for (int f = 0; f < n; f += chunk) {
            const int k = qMin(chunk, n - f);
            for (int i = 0; i < groups; ++i) {
                const double a = ww * i / groups, b = ww * (i + 1) / groups;
                const int c = qMax(1, qRound(cols / double(groups)));
                Opening &o = open(wl, a + 0.02, b - 0.02, v0 + fh * f, v0 + fh * (f + k), OpStrip, 0.05, 0, c, k, glass);
                o.seed = quint8(1 + pick(key + quint32(f * 17 + i), 250));
                o.spandrel = span;
                o.soft = true;
                for (int q = 0; q <= c; ++q) { // montantes salientes
                    if (q == 0 && i > 0) continue;
                    const double u = a + (b - a) * q / c;
                    rel(wl, u - 0.05, u + 0.05, v0 + fh * f, v0 + fh * (f + k), 0.17, metal, ReBox, true);
                }
            }
        }
    }

    void glassSlab()
    {
        const FaceTone metal = oneOf(1, {ToneSteelDark, ToneNeutral, ToneSteelDark});
        const FaceTone glass = metal == ToneSteelDark ? oneOf(2, {ToneTaxiGlass, ToneGlassTower, ToneWindow}) : ToneGlassTower;
        const FaceTone span = metal == ToneSteelDark ? ToneSteelDark : oneOf(3, {ToneGlassTower, ToneLimestone, ToneCopper});
        const int n = floors;
        const double g = n > 2 ? qMin(6.5, H / (n + 1) * 1.9) : H * 0.45, fh = (H - g) / qMax(1, n - 1);
        const double in = qBound(0.6, qMin(W, D) * 0.12, 2.2);
        // saguão recuado
        const Mass l = mass(-W / 2 + in, W / 2 - in, -D / 2 + in, D / 2 - in, 0, g, ToneTaxiGlass, 0, SkipTop);
        for (int wl : {l.front, l.right, l.back, l.left}) {
            const double ww = F[wl].ww;
            const int c = qMax(2, qRound(ww / 1.6));
            if (wl != l.front || ww < 4.5) {
                open(wl, 0.05, ww - 0.05, 0.05, g - 0.15, OpPlate, 0.05, 0, c, 2, ToneTaxiGlass);
                continue;
            }
            const double m = ww * 0.5;
            open(wl, 0.05, m - 1.05, 0.05, g - 0.15, OpPlate, 0.05, 0, qMax(1, c / 2 - 1), 2, ToneTaxiGlass);
            open(wl, m + 1.05, ww - 0.05, 0.05, g - 0.15, OpPlate, 0.05, 0, qMax(1, c / 2 - 1), 2, ToneTaxiGlass);
            open(wl, m - 1.0, m + 1.0, 0.0, 2.6, OpDoubleDoor, 0.12, 0, 1, 1, ToneTaxiGlass);
            open(wl, m - 1.0, m + 1.0, 2.7, g - 0.15, OpPlate, 0.05, 0, 1, 1, ToneTaxiGlass);
        }
        const int px = qMax(2, qRound(W / 6.0) + 1), pz = qMax(2, qRound(D / 6.0) + 1);
        for (int i = 0; i < px; ++i) {
            const double x = -W / 2 + 0.45 + (W - 0.9) * i / (px - 1);
            for (double s : {-1.0, 1.0}) box(x, 0, s * (D / 2 - 0.45), 0.7, g, 0.7, metal);
        }
        for (int i = 1; i + 1 < pz; ++i) {
            const double z = -D / 2 + 0.45 + (D - 0.9) * i / (pz - 1);
            for (double s : {-1.0, 1.0}) box(s * (W / 2 - 0.45), 0, z, 0.7, g, 0.7, metal);
        }
        const Mass m = mass(-W / 2, W / 2, -D / 2, D / 2, g, H, metal, roof == 0 ? 0.1 : 0.5);
        const int mech = n >= 14 ? 2 : 1; // andares técnicos no alto, com veneziana
        for (int s = 0; s < 4; ++s) {
            const int wl = s == 0 ? m.front : s == 1 ? m.right : s == 2 ? m.back : m.left;
            const int k = qMax(1, n - 1 - mech);
            curtain(wl, 0.0, fh, k, glass, span, metal, 1.5, quint32(5000 + s * 300));
            const double ww = F[wl].ww, v = fh * k;
            const int c = qMax(1, qRound(ww / 5.0));
            if (n - 1 > k) {
                for (int i = 0; i < c; ++i) open(wl, ww * i / c + 0.15, ww * (i + 1) / c - 0.15, v + 0.25, F[wl].wh - 0.5, OpLouver, 0.12, 0, 1, 1, ToneSteelDark);
            }
        }
        if (roof == 3) {
            deckCrown(m, metal);
            return;
        }
        // caixa das máquinas recuada, torres de resfriamento
        if (W > 5 && D > 5) {
            const Mass p = mass(-W * 0.28, W * 0.28, -D * 0.26, D * 0.22, m.deck, m.deck + 3.8, ToneNeutral, 0.2);
            for (int wl : {p.front, p.right, p.back, p.left}) open(wl, 0.4, F[wl].ww - 0.4, 0.5, 3.1, OpLouver, 0.1, 0, 1, 1, ToneSteelDark);
            if (det) {
                condenser(-W * 0.36, m.deck, D * 0.36, 1.5);
                condenser(-W * 0.36 + 2.0, m.deck, D * 0.36, 1.5);
                antenna(W * 0.2, m.deck + 3.8, 0, qBound(3.0, H * 0.10, 9.0));
            }
            if (roof == 5) waterTank(W * 0.36, m.deck, -D * 0.34, qBound(1.9, qMin(W, D) * 0.2, 3.2));
        }
    }

    // --- 13: TORRE FINA (residencial altíssima de 2010 em diante, trama de concreto) ---
    void slimTower()
    {
        const FaceTone frame = oneOf(1, {ToneBrickWhite, ToneNeutral, ToneSteelDark, ToneLimestone});
        const int n = qMax(4, floors);
        const double g = qMin(6.0, H / (n + 1) * 1.7), fh = (H - g) / (n - 1);
        const Mass l = mass(-W / 2 + 0.35, W / 2 - 0.35, -D / 2 + 0.35, D / 2 - 0.35, 0, g, ToneTaxiGlass, 0, SkipTop);
        for (int wl : {l.front, l.right, l.back, l.left}) {
            const double ww = F[wl].ww;
            open(wl, 0.05, ww - 0.05, 0.05, g - 0.2, OpPlate, 0.05, 0, qMax(2, qRound(ww / 1.8)), 2, ToneTaxiGlass);
        }
        boxOn(l.front, F[l.front].ww * 0.5 - 1.9, F[l.front].ww * 0.5 + 1.9, 3.0, 3.18, 0.0, 2.4, frame);
        // três trechos separados por andares abertos ao vento
        const int bodies = n >= 16 ? 3 : (n >= 9 ? 2 : 1);
        double y = g;
        int left = n - 1;
        Mass top = l;
        for (int t = 0; t < bodies; ++t) {
            const int k = t == bodies - 1 ? left : (n - 1) / bodies;
            const double shrink = 0.05 * t * W;
            const int glassFloors = t == bodies - 1 ? k : k - 1;
            top = mass(-W / 2 + shrink, W / 2, -D / 2 + shrink, D / 2, y, y + fh * k, frame, t == bodies - 1 ? 0.4 : 0.0);
            for (int s = 0; s < 4; ++s) {
                const int wl = s == 0 ? top.front : s == 1 ? top.right : s == 2 ? top.back : top.left;
                const double ww = F[wl].ww;
                const int cols = qMax(2, qRound(ww / 2.3));
                const double cw = ww / cols;
                cuts(wl, 0, cw, cols, 0, fh, k);
                for (int f = 0; f < k; ++f) {
                    for (int c = 0; c < cols; ++c) {
                        const double u = cw * (c + 0.5), v = fh * f;
                        if (f >= glassFloors) {
                            open(wl, u - cw * 0.36, u + cw * 0.36, v + fh * 0.12, v + fh * 0.88, OpDark, 0.9, 0, 1, 1, ToneTar);
                            continue;
                        }
                        const quint32 key = quint32(t * 9001 + s * 2003 + f * 32 + c);
                        const double r = rnd(key);
                        open(wl, u - cw * 0.37, u + cw * 0.37, v + fh * 0.10, v + fh * 0.88, OpPlate, 0.38, 0, 1, 1, ToneTaxiGlass, r < 0.18 ? 3 + int(r * 30) : 0);
                    }
                }
            }
            y += fh * k;
            left -= k;
        }
        if (roof == 3) {
            deckCrown(top, frame);
            return;
        }
        const double w = (top.x1 - top.x0) * 0.3, d = (top.z1 - top.z0) * 0.3, cx = (top.x0 + top.x1) / 2, cz = (top.z0 + top.z1) / 2;
        mass(cx - w, cx + w, cz - d, cz + d, top.deck, top.deck + 4.5, frame, 0.0);
        if (roof == 5) waterTank(cx, top.deck + 4.5, cz, qMin(2.2, w * 1.6));
    }

    // --- 7: TORRE CURVA (vidro contemporâneo, planta oval) ---
    void roundTower()
    {
        constexpr int SEG = 24;
        const FaceTone glass = oneOf(1, {ToneGlassTower, ToneTaxiGlass});
        const int n = floors;
        const double g = qMin(5.5, H / (n + 1) * 1.8), fh = (H - g) / qMax(1, n - 1);
        QVector<Pt> plan;
        for (int i = 0; i < SEG; ++i) {
            const double a = M_PI + 2.0 * M_PI * i / SEG; // da esquerda, pela frente, para a direita
            plan.push_back({std::cos(a) * W / 2, -std::sin(a) * D / 2});
        }
        const Vec3 in = at(0, H * 0.5, 0);
        QVector<Vec3> bot, top, deck;
        for (int i = 0; i < SEG; ++i) {
            const Pt &p = plan[i], &q = plan[(i + 1) % SEG];
            const int lb = wall(p.a * 0.93, p.b * 0.93, q.a * 0.93, q.b * 0.93, 0, g, ToneTaxiGlass);
            open(lb, 0.03, F[lb].ww - 0.03, 0.05, g - 0.3, OpPlate, 0.04, 0, 1, 2, ToneTaxiGlass);
            const int wl = wall(p.a, p.b, q.a, q.b, g, H, glass);
            const double ww = F[wl].ww;
            for (int f = 0; f < n - 1; f += 4) {
                const int k = qMin(4, n - 1 - f);
                F[wl].cutsV.push_back(float(fh * f));
                Opening &o = open(wl, 0.02, ww - 0.02, fh * f, fh * (f + k), OpStrip, 0.05, 0, qMax(1, qRound(ww / 1.4)), k, glass);
                o.seed = quint8(1 + pick(quint32(i * 31 + f), 250));
                o.spandrel = ToneNeutral;
                o.soft = true;
                rel(wl, -0.06, 0.06, fh * f, fh * (f + k), 0.24, ToneNeutral, ReBox, true);
            }
            bot.push_back(at(p.a * 0.93, 0, p.b * 0.93));
            deck.push_back(at(p.a, g, p.b));
            top.push_back(at(p.a, H, p.b));
        }
        solid(bot, in, ToneLimestone);
        solid(deck, in, ToneNeutral);
        solid(top, in, ToneTar);
        // coroa: anel de brises e casa de máquinas
        ringCornice(plan, H - 0.02, H + 0.22, 0.30, ToneNeutral);
        Mass m;
        const double k = 0.44;
        m = mass(-W * k / 2, W * k / 2, -D * k / 2, D * k / 2, H, H + 3.6, ToneNeutral, 0.0);
        for (int wl : {m.front, m.right, m.back, m.left}) open(wl, 0.3, F[wl].ww - 0.3, 0.4, 3.1, OpLouver, 0.1, 0, 1, 1, ToneSteelDark);
        if (roof == 3) deckCrown(m, ToneNeutral);
        if (roof == 5) waterTank(0, H + 3.6, 0, qMin(2.6, W * k * 0.6));
    }

    // --- 5: CUNHA (prédio de esquina aguda, 1900-1910) ---
    void flatiron()
    {
        const FaceTone tone = oneOf(1, {ToneLimestone, ToneBrickTan, ToneLimestone, ToneBrickWarm});
        const int n = floors;
        const double r = qBound(0.9, W * 0.13, 1.9), zc = D / 2 - r;
        const double g = qMin(5.0, H / (n + 0.4) * 1.45), fh = n > 1 ? (H - g) / (n - 1) : H;
        QVector<Pt> plan;
        constexpr int NOSE = 6;
        for (int i = 0; i <= NOSE; ++i) {
            const double a = M_PI * (1.0 - double(i) / NOSE);
            plan.push_back({std::cos(a) * r, zc + std::sin(a) * r});
        }
        plan.push_back({W / 2, -D / 2});
        plan.push_back({-W / 2, -D / 2});
        const int k = plan.size();
        const Vec3 in = at(0, H * 0.5, -D * 0.15);
        QVector<Vec3> bot, top;
        const int bf = n >= 8 ? 3 : 1, tf = n >= 8 ? 2 : (n >= 5 ? 1 : 0);
        for (int i = 0; i < k; ++i) {
            const Pt &p = plan[i], &q = plan[(i + 1) % k];
            const int wl = wall(p.a, p.b, q.a, q.b, 0, H, tone);
            const double ww = F[wl].ww;
            const bool nose = i < NOSE;
            const int cols = nose ? 1 : qMax(2, qRound((ww - 0.6) / 1.95));
            const double cw = (ww - (nose ? 0.0 : 0.6)) / cols, u0 = nose ? 0.0 : 0.3;
            if (!nose) cuts(wl, u0, cw, cols, g, fh, n - 1);
            else for (int f = 0; f < n; ++f) F[wl].cutsV.push_back(float(g + fh * f));
            if (nose) open(wl, 0.06, ww - 0.06, 0.4, g - 1.0, OpPlate, 0.12, 0, 1, 1);
            else shops(wl, 0.3, ww - 0.3, g, quint32(40 + i * 30), tone, 3.9);
            for (int f = 1; f < n; ++f) {
                const double v = g + fh * (f - 1);
                const bool crown = f >= n - tf, low = f < bf;
                for (int c = 0; c < cols; ++c) {
                    Win s;
                    s.w = qMin(nose ? ww * 0.78 : 1.12, cw * 0.72);
                    s.h = fh * (crown ? 0.66 : 0.58);
                    s.head = crown ? HArch : (low ? HKey : HSlab);
                    s.rise = crown ? s.w * 0.5 : 0.0;
                    s.trim = tone;
                    if (nose) { s.head = HNone; s.rise = 0.0; }
                    window(wl, u0 + cw * (c + 0.5), v + fh * 0.18, s, quint32(i * 3001 + f * 64 + c));
                    if (!nose && !low && !crown && c % 3 == 1) { // almofada entre andares
                        rel(wl, u0 + cw * (c + 0.5) - s.w * 0.45, u0 + cw * (c + 0.5) + s.w * 0.45, v + fh * 0.02, v + fh * 0.10, 0.05, tone);
                    }
                }
                if (low || (f % 3 == 0 && !crown)) belt(wl, v - 0.06, v + 0.08, 0.06, tone);
            }
            for (double y = 0.6; !nose && y < g + fh * (bf - 1); y += 0.6) mark(wl, 0, y, ww, y, true);
            belt(wl, g - 0.10, g + 0.14, 0.26, tone);
            if (n > bf) belt(wl, g + fh * (bf - 1) - 0.12, g + fh * (bf - 1) + 0.12, 0.22, tone);
            if (tf) belt(wl, g + fh * (n - tf - 1) - 0.14, g + fh * (n - tf - 1) + 0.14, 0.30, tone);
            bot.push_back(at(p.a, 0, p.b));
            top.push_back(at(p.a, H, p.b));
        }
        solid(bot, in, tone);
        solid(top, in, ToneTar);
        for (int s : ringCornice(plan, H - 0.15, H + 0.35, 1.05, tone)) hangBrackets(s, 1.05, 0.62, 0.95, tone);
        // mureta do telhado e o que cabe nele
        const double z1 = -D * 0.08, half = W * 0.5 * (D / 2 - z1) / D * 0.72;
        Mass m;
        m.x0 = -half; m.x1 = half; m.z0 = -D / 2 + 0.8; m.z1 = z1; m.deck = H; m.top = H;
        if (roof == 3) {
            deckCrown(m, tone);
        } else {
            const int keep = roof;
            if (roof == 4) roof = 1;
            rooftop(m, tone, n > 9);
            roof = keep;
        }
    }

    // --- 6: ARMAZÉM (DUMBO e Meatpacking, 1880-1915) ---
    void warehouse()
    {
        const FaceTone tone = oneOf(1, {ToneBrickRed, ToneBrickWarm, ToneBrickRed});
        const FaceTone shutter = oneOf(2, {ToneAwningGreen, ToneSteelDark, ToneAwningRed});
        const int n = floors;
        const double g = n > 1 ? qMin(5.0, H / (n + 0.3) * 1.25) : H, fh = n > 1 ? (H - g - 0.6) / (n - 1) : H;
        const Mass m = mass(-W / 2, W / 2, -D / 2, D / 2, 0, H, tone, roof == 0 || roof == 4 ? 0.15 : 0.9);
        const bool shutters = rnd(3) < 0.5;
        for (int s = 0; s < 4; ++s) {
            const int wl = s == 0 ? m.front : s == 1 ? m.right : s == 2 ? m.back : m.left;
            const double ww = F[wl].ww;
            const int bays = qMax(1, qRound(ww / 3.3));
            const double bw = ww / bays;
            cuts(wl, 0, bw, bays, g, fh, n - 1);
            for (int f = 0; f < n; ++f) {
                const double v0 = f == 0 ? 0.0 : g + fh * (f - 1), h = f == 0 ? g : fh;
                for (int b = 0; b < bays; ++b) {
                    const double u = bw * (b + 0.5);
                    if (f == 0 && s == 0) {
                        const bool roll = rnd(quint32(20 + b)) < 0.65;
                        open(wl, u - bw * 0.36, u + bw * 0.36, 1.0, g - 1.05, roll ? OpRollDown : OpSteel, 0.35, roll ? 0.0 : 0.3, 4, 3, roll ? ToneNeutral : ToneWindow);
                        continue;
                    }
                    const double w = qMin(bw * 0.68, 2.6), hw = h * 0.64, y = v0 + h * 0.17, rise = 0.32;
                    if (shutters) {
                        const double q = qMin(1.05, bw * 0.30);
                        for (double e : {-0.58, 0.58}) {
                            if (bw > 2.6 && q * 2 + 1.3 > bw) continue;
                            open(wl, u + e - q / 2, u + e + q / 2, y, y + hw, OpSash2, 0.28, 0.20);
                            rel(wl, u + e - q / 2 - 0.10, u + e + q / 2 + 0.10, y - 0.16, y, 0.12, ToneBrownstone);
                            const double x = e < 0 ? u + e - q / 2 - q * 0.62 : u + e + q / 2 + 0.03;
                            if (rnd(quint32(f * 77 + b * 5 + s)) < 0.7) rel(wl, x, x + q * 0.59, y, y + hw - 0.15, 0.05, shutter, ReGrille, false, 0, 2);
                        }
                        continue;
                    }
                    open(wl, u - w / 2, u + w / 2, y, y + hw, OpSteel, 0.32, rise, qMax(3, qRound(w / 0.52)), qMax(3, qRound(hw / 0.62)));
                    rel(wl, u - w / 2 - 0.12, u + w / 2 + 0.12, y - 0.18, y, 0.14, ToneBrownstone);
                    rel(wl, u - w / 2 - 0.24, u + w / 2 + 0.24, y + hw - rise - 0.10, y + hw + 0.24, 0.06, tone, ReArchHood, false, rise);
                }
            }
            for (int b = 0; b <= bays; ++b) { // contrafortes e placas de tirante
                const double u = bw * b, a = qMax(0.0, u - 0.30), c = qMin(ww, u + 0.30);
                for (int f = 0; f < n; ++f) {
                    const double v0 = f == 0 ? 0.0 : g + fh * (f - 1), v1 = f == 0 ? g : v0 + fh;
                    rel(wl, a, c, v0, v1, 0.16, tone, ReBox, true);
                    if (f > 0 && b > 0 && b < bays) rel(wl, u - 0.17, u + 0.17, v0 - 0.17, v0 + 0.17, 0.21, ToneSteelDark, ReStar);
                }
            }
            // cornija de tijolo em degraus
            const double t = H - 0.05;
            belt(wl, t - 0.55, t - 0.35, 0.12, tone);
            const int dn = det ? qMin(60, int(ww / 0.52)) : 0;
            for (int i = 0; i < dn; ++i) rel(wl, ww * (i + 0.25) / dn, ww * (i + 0.75) / dn, t - 0.35, t - 0.12, 0.17, tone);
            belt(wl, t - 0.12, t + 0.10, 0.24, tone);
            if (n >= 3) { // faixa com o nome da firma, em branco
                const double v = g + fh * (n - 1) - fh * 0.13;
                rel(wl, ww * 0.16, ww * 0.84, v - 0.42, v + 0.36, 0.17, ToneCurtain, ReSign);
            }
            brickwork(wl, g, H - 1, quint32(700 + s * 60));
        }
        // doca, marquise de aço pendurada por tirantes
        const int fr = m.front;
        boxOn(fr, 0.0, W, 0.0, 1.0, 0.0, 1.5, ToneNeutral);
        boxOn(fr, W * 0.5 - 0.8, W * 0.5 + 0.8, 0.0, 0.5, 1.5, 2.1, ToneNeutral);
        const double cy = g - 0.85;
        const int can = boxOn(fr, 0.2, W - 0.2, cy, cy + 0.22, 0.0, 2.7, ToneSteelDark);
        const int ribs = qMax(3, qRound(W / 1.1));
        for (int i = 0; i <= ribs; ++i) rel(can + 2, (W - 0.4) * i / ribs - 0.04, (W - 0.4) * i / ribs + 0.04, 0.0, 2.7, 0.10, ToneSteelDark);
        const Vec3 o = F[fr].wo, u = F[fr].wu, v = F[fr].wv, z = F[fr].normal;
        const int rods = qMax(2, qRound(W / 3.3));
        for (int i = 0; i <= rods; ++i) {
            const double q = 0.3 + (W - 0.6) * i / rods;
            const Vec3 a = o + u * q + v * (cy + 1.9) + z * 0.2, b = o + u * q + v * (cy + 0.22) + z * 2.55;
            const int sh = lineSheet(a, b, b + u * 0.05, a + u * 0.05);
            lineOn(sh, a, b, false);
        }
        rooftop(m, tone, false);
    }

    // --- 2: LOJAS (sobrado comercial de avenida, 1 a 4 andares) ---
    void shopsBlock()
    {
        const FaceTone tone = oneOf(1, {ToneBrickTan, ToneIronCream, ToneBrickRed, ToneBrickWhite, ToneBrickWarm});
        const FaceTone trim = tone == ToneIronCream ? ToneLimestone : oneOf(2, {ToneLimestone, ToneIronCream});
        const int n = floors;
        const double g = n > 1 ? qMin(4.4, H / (n + 0.3) * 1.30) : H - 0.6, fh = n > 1 ? (H - g - 0.4) / (n - 1) : 0.0;
        const Mass m = mass(-W / 2, W / 2, -D / 2, D / 2, 0, H, tone, roof == 0 || roof == 4 ? 0.1 : 0.9);
        for (int s : {0, 1, 2, 3}) {
            const int wl = s == 0 ? m.front : s == 1 ? m.right : s == 2 ? m.back : m.left;
            const double ww = F[wl].ww;
            const bool street = s == 0 || (s == 1 && rnd(3) < 0.6);
            if (!street) {
                Win p;
                p.trim = trim;
                sideWall(wl, g, fh > 0 ? fh : 3.0, n - 1, s == 3, quint32(100 + s * 100), p);
                continue;
            }
            const int cols = qMax(1, qRound(ww / 3.6));
            const double cw = ww / cols;
            cuts(wl, 0, cw, cols, g, fh, n - 1);
            shops(wl, 0.12, ww - 0.12, g, quint32(20 + s * 40), trim, 4.4);
            for (int f = 1; f < n; ++f) {
                for (int c = 0; c < cols; ++c) {
                    Win q;
                    q.w = qMin(2.7, cw * 0.74);
                    q.h = qMin(2.1, fh * 0.60);
                    q.kind = f == n - 1 && rnd(4) < 0.4 ? OpSash2 : OpTriple;
                    q.head = HSlab;
                    q.trim = trim;
                    window(wl, cw * (c + 0.5), g + fh * (f - 1) + fh * 0.20, q, quint32(s * 900 + f * 32 + c));
                }
                if (rnd(quint32(60 + f)) < 0.5) rel(wl, cw * 0.15, cw * (cols > 1 ? 1.4 : 0.85), g + fh * f - fh * 0.14, g + fh * f + 0.10, 0.12, oneOf(quint32(70 + f), {ToneBillboard, ToneAwningRed, ToneTaxiYellow}), ReSign);
            }
            for (int c = 0; c <= cols; ++c) rel(wl, qMax(0.0, cw * c - 0.18), qMin(ww, cw * c + 0.18), g, H - 0.25, 0.08, trim, ReBox, true);
            belt(wl, H - 0.30, H - 0.08, 0.16, trim, false);
            // platibanda em degraus, com o ano ou o nome no meio
            if (s == 0 && roof != 4) {
                const double t = m.top;
                boxOn(wl, ww * 0.30, ww * 0.70, t, t + 0.55, -0.26, 0.02, tone);
                const int pl = boxOn(wl, ww * 0.38, ww * 0.62, t + 0.55, t + 0.95, -0.26, 0.02, tone);
                rel(pl, 0.12, F[pl].ww - 0.12, -0.55, 0.28, 0.05, trim, ReSign);
            }
        }
        // letreiro vertical na quina
        if (n >= 2) {
            const double top = qMin(H + 0.6, g + 5.5);
            const int bl = boxOn(m.front, W - 0.62, W - 0.42, g + 0.25, top, 0.25, 1.45, oneOf(5, {ToneBillboard, ToneAwningRed, ToneTaxiYellow}));
            for (int k : {3, 4}) rel(bl + k, 0.10, 1.10, 0.12, top - g - 0.37, 0.02, F[bl].tone, ReSign);
        }
        rooftop(m, tone, false);
        // outdoor no telhado
        if (det && W > 6 && rnd(6) < 0.6 && roof != 4 && roof != 3) {
            SceneObject b;
            b.kind = KindBillboard;
            b.w = qMin(7.0, W * 0.7);
            b.h = b.w * 0.62;
            b.d = 0.25;
            const Vec3 p = at(-W * 0.08, m.deck, D * 0.22);
            b.x = p.x; b.y = p.y; b.z = p.z;
            b.rotY = obj.rotY + (rnd(7) - 0.5) * 24.0;
            buildObjectGeometry(b, idx, F, E, G);
        }
    }

    // --- 15: TEATRO (casa da Broadway: marquise, letreiro em pé e torre de palco, 1905-1930) ---
    void theater()
    {
        const FaceTone tone = oneOf(1, {ToneIronCream, ToneLimestone, ToneBrickTan, ToneBrickRed});
        const FaceTone trim = tone == ToneBrickRed ? ToneLimestone : tone;
        const double fd = D * 0.52, g = qMin(4.4, H * 0.34);
        const Mass m = mass(-W / 2, W / 2, D / 2 - fd, D / 2, 0, H, tone, 0.8);
        const Mass fly = mass(-W / 2 + 0.6, W / 2 - 0.6, -D / 2, D / 2 - fd, 0, H * 1.42, ToneBrickRed, 0.4);
        const int fr = m.front;
        // térreo: portas em fila, cartazes dos lados, bilheteria no meio
        const int doors = qMax(2, qRound(W * 0.56 / 1.7));
        const double da = W * 0.22, dw = W * 0.56 / doors;
        for (int i = 0; i < doors; ++i) open(fr, da + dw * i + 0.08, da + dw * (i + 1) - 0.08, 0.05, 2.55, OpDoubleDoor, 0.9, 0, 1, 1, ToneTaxiGlass);
        for (double c : {0.11, 0.89}) {
            const double pw = qMin(W * 0.075, 1.4), pi = pw * 0.74;
            rel(fr, W * c - pw, W * c + pw, 0.55, 2.75, 0.10, ToneSteelDark, ReSign);
            rel(fr, W * c - pi, W * c + pi, 0.70, 2.60, 0.12, ToneBillboard);
        }
        // marquise com moldura de lâmpadas nas três faces e no forro
        const double ma = W * 0.17, mb = W * 0.83, my = 3.1, mh = qBound(1.1, g * 0.36, 1.7), mp = 3.2;
        const int mq = boxOn(fr, ma, mb, my, my + mh, 0.0, mp, ToneSteelDark);
        for (int k : {0, 3, 4}) {
            const double w = F[mq + k].ww;
            rel(mq + k, 0.18, w - 0.18, 0.20, mh - 0.20, 0.06, ToneBillboard, ReSign, false, 0, det ? 2 : 0);
            const int bulbs = qRound(w / 0.32);
            for (int i = 0; det && i < bulbs; ++i) {
                const double u = w * (i + 0.5) / bulbs;
                rel(mq + k, u - 0.045, u + 0.045, 0.055, 0.145, 0.07, ToneTaxiYellow);
                rel(mq + k, u - 0.045, u + 0.045, mh - 0.145, mh - 0.055, 0.07, ToneTaxiYellow);
            }
        }
        const double mw = mb - ma;
        for (int i = 1; i < 6; ++i) mark(mq + 2, mw * i / 6, 0, mw * i / 6, mp, true);
        for (int i = 1; i < 4; ++i) mark(mq + 2, 0, mp * i / 4, mw, mp * i / 4, true);
        // letreiro vertical
        const double b0 = my + mh + 0.4, b1 = qMin(H + 1.2, b0 + H * 0.62), bu = W * 0.5;
        const int bl = boxOn(fr, bu - 0.22, bu + 0.22, b0, b1, 0.35, 1.75, oneOf(3, {ToneAwningRed, ToneSteelDark, ToneAwningGreen}));
        for (int k : {3, 4}) rel(bl + k, 0.12, 1.28, 0.15, b1 - b0 - 0.15, 0.03, ToneBillboard, ReSign);
        for (double y : {b0 + 0.4, b1 - 0.5}) boxOn(fr, bu - 0.05, bu + 0.05, y, y + 0.08, 0.0, 0.35, ToneSteelDark);
        // andar nobre: janelas de palco em arco, colunas e balaustrada
        const int cols = qMax(2, qRound(W / 3.4)) | 1;
        const double cw = (W - 1.0) / cols, v0 = my + mh + 0.9, vh = qMax(1.6, H - v0 - 2.3);
        cuts(fr, 0.5, cw, cols, my, H, 1);
        for (int c = 0; c < cols; ++c) {
            const double u = 0.5 + cw * (c + 0.5), w = qMin(cw * 0.58, 1.9);
            open(fr, u - w / 2, u + w / 2, v0, v0 + vh, OpPlate, 0.35, w * 0.5, 2, 4);
            const double t = w < 1.02 ? w * 0.235 : 0.24;
            rel(fr, u - w / 2 - t, u + w / 2 + t, v0 + vh - w * 0.5 - 0.3, v0 + vh + t, 0.12, trim, ReArchHood, false, w * 0.5);
            rel(fr, u - w / 2 - 0.15, u + w / 2 + 0.15, v0 - 0.20, v0, 0.24, trim);
        }
        for (int c = 0; c <= cols; ++c) {
            const double u = 0.5 + cw * c;
            rel(fr, u - 0.20, u + 0.20, v0 - 0.2, H - 1.5, 0.22, trim);
            rel(fr, u - 0.28, u + 0.28, H - 1.75, H - 1.5, 0.30, trim);
            rel(fr, u - 0.28, u + 0.28, v0 - 0.2, v0 + 0.15, 0.30, trim);
        }
        belt(fr, H - 1.5, H - 1.15, 0.18, trim, false);
        cornice(fr, m.top - 0.1, 0.80, 0.95, trim, 0.9, true);
        Win p;
        sideWall(m.right, 1.2, 3.2, qMax(1, int((H - 2) / 3.2)), true, 90, p);
        sideWall(m.left, 1.2, 3.2, qMax(1, int((H - 2) / 3.2)), true, 95, p);
        for (int wl : {fly.right, fly.left, fly.back}) {
            brickwork(wl, 1.0, H * 1.4, quint32(400 + wl));
            rel(wl, F[wl].ww * 0.2, F[wl].ww * 0.8, H * 0.75, H * 1.2, 0.012, ToneCurtain, ReSign);
            open(wl, F[wl].ww * 0.42, F[wl].ww * 0.58, 0.1, 3.2, OpRollDown, 0.2, 0, 1, 1, ToneSteelDark);
        }
        if (det) condenser(W * 0.28, m.deck, D / 2 - fd * 0.6, 1.3);
        if (roof == 5) waterTank(0, fly.deck, (fly.z0 + fly.z1) / 2, qBound(1.9, qMin(W, D) * 0.18, 3.0));
    }

    // --- 9: CASA (madeira dos bairros afastados: varanda, janela saliente e empena) ---
    void house()
    {
        const FaceTone tone = oneOf(1, {ToneBrickWhite, ToneIronCream, ToneGlassTower, ToneBrickTan, ToneBrickRed});
        const int n = qMin(floors, 4);
        const double base = 0.75, fh = (H - base) / n;
        const Mass m = mass(-W / 2, W / 2, -D / 2, D / 2, 0, H, tone, roof == 1 || roof == 5 ? 0.35 : 0.0);
        const bool boards = tone != ToneBrickRed;
        const double du = rnd(2) < 0.5 ? W * 0.26 : W * 0.74, bu = W - du;
        for (int s = 0; s < 4; ++s) {
            const int wl = s == 0 ? m.front : s == 1 ? m.right : s == 2 ? m.back : m.left;
            const double ww = F[wl].ww;
            const int cols = qMax(2, qRound(ww / 2.7));
            const double cw = ww / cols;
            cuts(wl, 0, cw, cols, base, fh, n);
            if (boards) for (double y = base; y < H - 0.1; y += det ? 0.28 : 0.56) mark(wl, 0, y, ww, y, true);
            for (int f = 0; f < n; ++f) {
                for (int c = 0; c < cols; ++c) {
                    const double u = cw * (c + 0.5);
                    if (s == 0 && (std::abs(u - bu) < 1.5 || (f == 0 && std::abs(u - du) < 1.2))) continue;
                    Win q;
                    q.w = 0.92;
                    q.h = fh * 0.52;
                    q.depth = 0.08;
                    q.kind = OpSash6;
                    q.trim = ToneBrickWhite;
                    q.ac = true;
                    window(wl, u, base + fh * f + fh * 0.26, q, quint32(s * 500 + f * 16 + c));
                }
            }
            belt(wl, 0, base, 0.05, ToneNeutral);
            rel(wl, 0, 0.14, base, H, 0.05, ToneBrickWhite);
            rel(wl, ww - 0.14, ww, base, H, 0.05, ToneBrickWhite);
        }
        const int fr = m.front;
        // janela saliente de três faces
        const Vec3 o = F[fr].wo, u = F[fr].wu, v = F[fr].wv, z = F[fr].normal;
        const double bw = qMin(1.35, W * 0.22), bp = 0.75, bh = base + fh * qMin(n, 2) - 0.15;
        const Pt pl[4] = {{bu - bw, 0.0}, {bu - bw * 0.55, bp}, {bu + bw * 0.55, bp}, {bu + bw, 0.0}};
        QVector<Vec3> lo, hi;
        for (const Pt &q : pl) {
            lo.push_back(o + u * q.a + z * q.b);
            hi.push_back(o + u * q.a + z * q.b + v * bh);
        }
        const Vec3 in = o + u * bu + z * bp * 0.4 + v * bh * 0.5;
        for (int i = 0; i < 3; ++i) {
            const Vec3 d = lo[i + 1] - lo[i];
            const double w = std::sqrt(dot3(d, d));
            const int wl = panel(lo[i], norm3(d), v, w, bh, tone);
            for (int f = 0; f < qMin(n, 2); ++f) {
                Win q;
                q.w = w * 0.66;
                q.h = fh * 0.52;
                q.depth = 0.08;
                q.trim = ToneBrickWhite;
                q.head = HNone;
                window(wl, w / 2, base + fh * f + fh * 0.26, q, quint32(3000 + i * 8 + f));
            }
            if (boards) for (double y = base; y < bh; y += det ? 0.28 : 0.56) mark(wl, 0, y, w, y, true);
        }
        solid(hi, in, ToneTar);
        solid(lo, in, tone);
        solid({lo[0], lo[3], hi[3], hi[0]}, in, tone, false);
        // varanda com colunas, degraus e porta
        open(fr, du - 0.50, du + 0.50, base, base + 2.15, OpDoor, 0.12, 0, 1, 1, ToneDoor);
        rel(fr, du - 0.64, du - 0.50, base, base + 2.25, 0.07, ToneBrickWhite);
        rel(fr, du + 0.50, du + 0.64, base, base + 2.25, 0.07, ToneBrickWhite);
        const double pw = qMin(1.45, W * 0.22), pd = 1.7, py = base + qMin(2.55, fh * 0.92);
        boxOn(fr, du - pw, du + pw, 0.0, base, 0.0, pd, ToneNeutral);
        extrude(fr, du - pw - 0.15, du + pw + 0.15, {{0.0, py}, {pd + 0.2, py}, {pd + 0.2, py + 0.16}, {0.0, py + 0.62}}, ToneTar);
        for (double q : {du - pw + 0.1, du + pw - 0.1}) boxOn(fr, q - 0.08, q + 0.08, base, py, pd - 0.18, pd - 0.02, ToneBrickWhite);
        railing(o + u * (du - pw + 0.1) + v * base + z * (pd - 0.1), o + u * (du - pw + 0.1) + v * base, 0.85, 0.15, false);
        railing(o + u * (du + pw - 0.1) + v * base + z * (pd - 0.1), o + u * (du + pw - 0.1) + v * base, 0.85, 0.15, false);
        for (int i = 0; i < 3; ++i) boxOn(fr, du - 0.75, du + 0.75, 0.0, base * (3 - i) / 4.0, pd + 0.30 * i, pd + 0.30 * (i + 1), ToneNeutral);
        if (roof == 4 || roof == 3) {
            gable(m, tone);
            gableChimney(m, W * 0.28, -D * 0.2);
        } else {
            cornice(fr, m.top - 0.02, 0.45, 0.70, ToneBrickWhite, 0.8, false, 0.0);
            if (roof == 5) waterTank(-W * 0.2, m.deck, -D * 0.2, 1.8);
            else chimney(W * 0.28, m.deck, -D * 0.25, 1.4, ToneBrickRed);
        }
    }

    // --- 11: GARAGEM (andares abertos, muretas e rampa) ---
    void garage()
    {
        const int n = floors;
        const double fh = H / n, slab = qMin(0.28, fh * 0.10), t = 0.20, par = qMin(1.05, fh * 0.36);
        const int nx = qBound(2, qRound(W / 5.5) + 1, 7), nz = qBound(2, qRound(D / 5.5) + 1, 7);
        box(0, 0, 0, W, 0.10, D, ToneSidewalk);
        for (int f = 1; f <= n; ++f) {
            const double top = f * fh;
            for (int ix = 0; ix < nx; ++ix) {
                for (int iz = 0; iz < nz; ++iz) {
                    const bool edge = ix == 0 || iz == 0 || ix == nx - 1 || iz == nz - 1;
                    if (!edge && (n > 3 || nx * nz > 16)) continue;
                    const double cx = -W / 2 + 0.28 + (W - 0.56) * ix / (nx - 1), cz = -D / 2 + 0.28 + (D - 0.56) * iz / (nz - 1);
                    const double y0 = f == 1 ? 0.10 : (f - 1) * fh + par, h = top - slab - y0;
                    if (h > 0.05) box(cx, y0, cz, 0.42, h, 0.42, ToneNeutral);
                }
            }
            box(0, top - slab, 0, W, slab, D, ToneNeutral);
            const double q[4][4] = {{-W / 2, D / 2, W / 2, D / 2}, {W / 2, D / 2, W / 2, -D / 2}, {W / 2, -D / 2, -W / 2, -D / 2}, {-W / 2, -D / 2, -W / 2, D / 2}};
            for (int s = 0; s < 4; ++s) {
                const bool x = s % 2 == 0;
                const double cx = s == 1 ? W / 2 - t / 2 : s == 3 ? -W / 2 + t / 2 : 0.0, cz = s == 0 ? D / 2 - t / 2 : s == 2 ? -D / 2 + t / 2 : 0.0;
                const int b = box(cx, top, cz, x ? W : t, par, x ? t : D - 2 * t, ToneNeutral);
                const int face = b + (s == 0 ? 0 : s == 1 ? 3 : s == 2 ? 1 : 2);
                const Vec3 a = at(q[s][0], top, q[s][1]), c = at(q[s][2], top, q[s][3]);
                const Vec3 lift = F[face].normal * 0.006;
                for (double k : {0.30, 0.70}) lineOn(face, a + Vec3(0, par * k, 0) + lift, c + Vec3(0, par * k, 0) + lift, true);
                const int c1 = x ? nx : nz;
                for (int i = 1; i + 1 < c1; ++i) {
                    const Vec3 p = a + (c - a) * (double(i) / (c1 - 1)) + lift;
                    lineOn(face, p, p + Vec3(0, par, 0), true);
                }
            }
        }
        // guarita, cancela, torre da escada e letreiro vertical
        box(-W / 2 + 2.0, 0.1, D / 2 - 1.2, 1.5, 2.4, 1.5, ToneTaxiYellow);
        const Mass s = mass(W / 2 - 2.9, W / 2 - 0.02, -D / 2 + 0.02, -D / 2 + 3.4, 0.1, H + 2.7, ToneBrickRed, 0.2);
        for (int f = 0; f <= n; ++f) open(s.right, 0.7, 2.6, f * fh + 0.9, f * fh + qMin(2.3, fh * 0.8), OpSteel, 0.15, 0, 3, 3);
        const double sh = qMin(6.0, H * 0.7);
        const int bl = box(W / 2 - 1.0, qMax(2.8, H * 0.3), D / 2 + 0.75, 0.22, sh, 1.3, ToneBillboard);
        const double x0 = W / 2 - 1.0 + 0.115, y0 = qMax(2.8, H * 0.3);
        for (int side = 0; side < 2; ++side) {
            const double x = side ? 2 * (W / 2 - 1.0) - x0 : x0;
            const Vec3 c[4] = {at(x, y0 + 0.15, D / 2 + 0.22), at(x, y0 + 0.15, D / 2 + 1.28), at(x, y0 + sh - 0.15, D / 2 + 1.28), at(x, y0 + sh - 0.15, D / 2 + 0.22)};
            for (int i = 0; i < 4; ++i) lineOn(bl + (side ? 2 : 3), c[i], c[(i + 1) % 4], false);
        }
        if (det) {
            for (double k : {-0.30, 0.30}) {
                box(W * k, H, 0, 0.12, 3.4, 0.12, ToneSteelDark);
                box(W * k, H + 3.4, 0, 0.80, 0.12, 0.28, ToneSteelDark);
            }
        }
    }
};

inline void buildCityBuilding(const SceneObject &obj, int idx, QVector<Face3D> &faces, QVector<Edge3D> &edges, QVector<SceneGroup> *groups)
{
    CityBuilding(obj, idx, faces, edges, groups).build();
}

} // namespace NanquimScene3d

#endif // NANQUIM_CITY_BUILDINGS_H
