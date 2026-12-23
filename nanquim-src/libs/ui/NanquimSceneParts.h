/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_SCENE_PARTS_H
#define NANQUIM_SCENE_PARTS_H

#include <initializer_list>
#include "NanquimScene3dGeometry.h"

/**
 * Peças com que se montam carros, postes, árvores e móveis da Cena 3D.
 *
 * Um objeto é um ou mais grupos, e um grupo é uma lista de peças convexas. A cena ordena só a
 * caixa de cada grupo; dentro dele, a ordem sai do plano que separa a caixa de uma peça da caixa
 * da outra. Um carro com 300 faces custa à ordenação da cena o mesmo que um caixote.
 *
 * Regras para montar uma peça nova:
 *  - Peças vizinhas não se atravessam: encostam. Se precisar entrar um pouco (roda no para-lama),
 *    diga com sortBox() de que lado do plano ela fica.
 *  - Quem passa por baixo ou se senta em cima pede grupos separados (mesa: tampo e pés).
 *  - Cano, galho e poste redondo são tubos (limb): o contorno sai em volta do conjunto.
 */
namespace NanquimScene3d
{

struct XY {
    double x, y;
};

class PartBuilder
{
public:
    PartBuilder(const SceneObject &object, int index, QVector<Face3D> &faceList, QVector<Edge3D> &edgeList, QVector<SceneGroup> *groupList)
        : obj(object), idx(index), F(faceList), E(edgeList), G(groupList ? *groupList : ownGroups)
    {
        det = sceneDetailed();
        seed = quint32(obj.look) * 2654435761u + quint32(obj.variant) * 40503u + quint32(obj.kind) * 7919u + 977u;
        W = obj.w;
        H = obj.h;
        D = obj.d;
    }

protected:
    const SceneObject &obj;
    int idx;
    QVector<Face3D> &F;
    QVector<Edge3D> &E;
    QVector<SceneGroup> ownGroups;
    QVector<SceneGroup> &G;
    double W, H, D;
    bool det = false;
    quint32 seed = 0;

    Vec3 scale{1.0, 1.0, 1.0};      // medidas de projeto -> medidas do objeto
    int curGroup = -1;
    bool holding = false;           // peça aberta: as próximas faces entram nela
    bool holdConvex = true;
    quint8 ink = 0;                 // (reservado para peças finas)

    // subconjunto girado e deslocado dentro do objeto (cadeiras em volta da mesa, por exemplo)
    Vec3 org{0.0, 0.0, 0.0};
    double spinC = 1.0, spinS = 0.0;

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
    double rnd(quint32 k, double a, double b) const { return a + (b - a) * rnd(k); }
    int pick(quint32 k, int n) const { return qMin(n - 1, int(rnd(k) * n)); }
    FaceTone oneOf(quint32 k, std::initializer_list<FaceTone> list) const { return *(list.begin() + pick(k, int(list.size()))); }

    // ---- espaço -------------------------------------------------------------------------------
    void place(double x, double y, double z, double deg = 0.0)
    {
        org = {x, y, z};
        spinC = std::cos(qDegreesToRadians(deg));
        spinS = std::sin(qDegreesToRadians(deg));
    }
    Vec3 loc(const Vec3 &p) const
    {
        const Vec3 q(org.x + p.x * spinC + p.z * spinS, org.y + p.y, org.z - p.x * spinS + p.z * spinC);
        return {q.x * scale.x, q.y * scale.y, q.z * scale.z};
    }
    Vec3 out(const Vec3 &l) const { return localToWorld(obj, l.x, l.y, l.z); }
    Vec3 at(const Vec3 &p) const { return out(loc(p)); }
    Vec3 at(double x, double y, double z) const { return at(Vec3(x, y, z)); }

    // ---- grupos e peças -----------------------------------------------------------------------
    void group(double inkScale = 0.62)
    {
        SceneGroup g;
        g.objIndex = idx;
        g.firstFace = F.size();
        g.o = localToWorld(obj, 0, 0, 0);
        g.ax = localToWorld(obj, 1, 0, 0) - g.o;
        g.ay = localToWorld(obj, 0, 1, 0) - g.o;
        g.az = localToWorld(obj, 0, 0, 1) - g.o;
        g.ink = inkScale;
        curGroup = G.size();
        G.push_back(g);
        holding = false;
    }
    void solo() // as próximas faces entram na ordenação da cena uma a uma (parede, piso)
    {
        curGroup = -1;
        holding = false;
    }
    void part(bool convex = true) // junta as próximas chamadas em uma peça só
    {
        newPart(convex);
        holding = true;
        holdConvex = convex;
    }
    void done() { holding = false; }

    ScenePart *target(bool convex = true)
    {
        if (curGroup < 0) return nullptr;
        if (!holding) newPart(convex);
        return &G[curGroup].parts.last();
    }
    void newPart(bool convex)
    {
        if (curGroup < 0) return;
        SceneGroup &g = G[curGroup];
        if (!g.parts.isEmpty() && g.parts.last().count + g.parts.last().limbs + g.parts.last().puffs == 0) g.parts.removeLast(); // aberta e não usada
        ScenePart p;
        p.first = F.size() - g.firstFace;
        p.limb0 = g.limbs.size();
        p.puff0 = g.puffs.size();
        p.convex = convex;
        g.parts.push_back(p);
    }
    static void grow(Vec3 &lo, Vec3 &hi, const Vec3 &p, double r = 0.0)
    {
        lo.x = qMin(lo.x, p.x - r); lo.y = qMin(lo.y, p.y - r); lo.z = qMin(lo.z, p.z - r);
        hi.x = qMax(hi.x, p.x + r); hi.y = qMax(hi.y, p.y + r); hi.z = qMax(hi.z, p.z + r);
    }
    void reach(ScenePart *t, const Vec3 &l, double r = 0.0)
    {
        if (!t) return;
        grow(t->lo, t->hi, l, r);
        grow(G[curGroup].lo, G[curGroup].hi, l, r);
    }
    // Caixa usada só para ordenar a última peça (medidas de projeto)
    void sortBox(double x0, double x1, double y0, double y1, double z0, double z1)
    {
        if (curGroup < 0 || G[curGroup].parts.isEmpty()) return;
        ScenePart &t = G[curGroup].parts.last();
        t.lo = {1e9, 1e9, 1e9};
        t.hi = {-1e9, -1e9, -1e9};
        for (double x : {x0, x1}) for (double y : {y0, y1}) for (double z : {z0, z1}) grow(t.lo, t.hi, loc({x, y, z}));
    }

    // ---- faces --------------------------------------------------------------------------------
    int face(const QVector<Vec3> &v, const Vec3 &inside, FaceTone tone, bool outline = true)
    {
        ScenePart *t = target();
        Face3D fc;
        fc.objIndex = idx;
        fc.tone = tone;
        fc.group = curGroup;
        fc.verts.reserve(v.size());
        for (const Vec3 &p : v) {
            const Vec3 l = loc(p);
            reach(t, l);
            fc.verts.push_back(out(l));
        }
        Vec3 n(0, 0, 0); // vale também para polígono côncavo ou levemente empenado
        for (int i = 0; i < fc.verts.size(); ++i) n = n + cross3(fc.verts[i], fc.verts[(i + 1) % fc.verts.size()]);
        n = norm3(n);
        if (dot3(n, fc.verts[0] - at(inside)) < 0.0) {
            n = n * -1.0;
            std::reverse(fc.verts.begin(), fc.verts.end());
        }
        fc.normal = n;
        F.push_back(fc);
        if (t) ++t->count;
        if (outline) {
            for (int i = 0; i < fc.verts.size(); ++i) E.push_back({fc.verts[i], fc.verts[(i + 1) % fc.verts.size()], idx, false});
        }
        return F.size() - 1;
    }

    // Quadro com moldura de parede (aceita aberturas, relevos e acabamento): o = canto de baixo à
    // esquerda de quem olha de fora, u para a direita, v para cima, em medidas de projeto
    int panel(const Vec3 &o, const Vec3 &u, const Vec3 &v, FaceTone tone)
    {
        ScenePart *t = target();
        Face3D fc;
        fc.objIndex = idx;
        fc.tone = tone;
        fc.group = curGroup;
        const Vec3 l[4] = {loc(o), loc(o + u), loc(o + u + v), loc(o + v)};
        for (const Vec3 &p : l) {
            reach(t, p);
            fc.verts.push_back(out(p));
        }
        const Vec3 du = fc.verts[1] - fc.verts[0], dv = fc.verts[3] - fc.verts[0];
        fc.wall = true;
        fc.wo = fc.verts[0];
        fc.ww = std::sqrt(dot3(du, du));
        fc.wh = std::sqrt(dot3(dv, dv));
        fc.wu = norm3(du);
        fc.wv = norm3(dv);
        fc.normal = norm3(cross3(du, dv));
        F.push_back(fc);
        if (t) ++t->count;
        for (int i = 0; i < 4; ++i) E.push_back({fc.verts[i], fc.verts[(i + 1) % 4], idx, false});
        return F.size() - 1;
    }

    // Caixa: +0 frente (+z), +1 trás, +2 esquerda, +3 direita, +4 topo, +5 base. Todas com moldura.
    enum { NoBottom = 1, NoTop = 2, NoBack = 4 };
    int box(double x0, double x1, double y0, double y1, double z0, double z1, FaceTone tone)
    {
        if (x1 < x0) std::swap(x0, x1); // objeto encolhido até a peça virar do avesso
        if (y1 < y0) std::swap(y0, y1);
        if (z1 < z0) std::swap(z0, z1);
        const bool was = holding;
        if (curGroup >= 0 && !holding) part();
        const double w = x1 - x0, h = y1 - y0, d = z1 - z0;
        const int first = panel({x0, y0, z1}, {w, 0, 0}, {0, h, 0}, tone);
        panel({x1, y0, z0}, {-w, 0, 0}, {0, h, 0}, tone);
        panel({x0, y0, z0}, {0, 0, d}, {0, h, 0}, tone);
        panel({x1, y0, z1}, {0, 0, -d}, {0, h, 0}, tone);
        panel({x0, y1, z1}, {w, 0, 0}, {0, 0, -d}, tone);
        panel({x0, y0, z0}, {w, 0, 0}, {0, 0, d}, tone);
        holding = was;
        return first;
    }
    int cbox(double cx, double y0, double cz, double w, double h, double d, FaceTone tone)
    {
        return box(cx - w * 0.5, cx + w * 0.5, y0, y0 + h, cz - d * 0.5, cz + d * 0.5, tone);
    }

    // Superfície por seções (cada uma com o mesmo número de pontos). Aresta com dobra forte vira
    // quina; as outras só aparecem quando estão no contorno.
    int loft(const QVector<QVector<Vec3>> &sec, bool closed, FaceTone tone, bool capStart = true, bool capEnd = true,
             bool convex = true, double crease = 0.72)
    {
        const bool was = holding;
        if (curGroup >= 0 && !holding) part(convex);
        const int m = sec.size(), n = sec.first().size(), cols = closed ? n : n - 1;
        Vec3 in(0, 0, 0);
        for (const auto &s : sec) for (const Vec3 &p : s) in = in + p * (1.0 / (m * n));
        const int first = F.size();
        // Tubo fechado: o sinal do volume diz para que lado fica o lado de fora de todos os quadros de uma
        // vez, também nos degraus e reentrâncias do perfil. Aberto: vale o eixo entre as duas seções.
        double volume = 0.0;
        auto wedge = [&](const Vec3 &a, const Vec3 &b, const Vec3 &c) { volume += dot3(a - in, cross3(b - in, c - in)); };
        if (closed) {
            for (int i = 0; i + 1 < m; ++i) for (int j = 0; j < n; ++j) {
                const int k = (j + 1) % n;
                wedge(sec[i][j], sec[i][k], sec[i + 1][k]);
                wedge(sec[i][j], sec[i + 1][k], sec[i + 1][j]);
            }
            for (int j = 1; j + 1 < n; ++j) {
                wedge(sec[0][0], sec[0][j + 1], sec[0][j]);
                wedge(sec[m - 1][0], sec[m - 1][j], sec[m - 1][j + 1]);
            }
        }
        const double way = volume < 0.0 ? -1.0 : 1.0;
        auto behind = [&](const QVector<Vec3> &q, double side) { // um ponto por dentro desta face
            Vec3 nn(0, 0, 0);
            for (int i = 0; i < q.size(); ++i) nn = nn + cross3(q[i] - q[0], q[(i + 1) % q.size()] - q[0]);
            return q[0] - norm3(nn) * (way * side);
        };
        for (int i = 0; i + 1 < m; ++i) {
            for (int j = 0; j < cols; ++j) {
                const int k = (j + 1) % n;
                QVector<Vec3> q;
                for (const Vec3 &p : {sec[i][j], sec[i][k], sec[i + 1][k], sec[i + 1][j]}) {
                    if (q.isEmpty() || (dist2(q.last(), p) > 1e-10 && dist2(q.first(), p) > 1e-10)) q.push_back(p);
                }
                if (q.size() < 3) continue;
                // dentro: o eixo entre as duas seções, que serve também para forma comprida e torta
                Vec3 mid(0, 0, 0);
                for (int s = 0; s < n; ++s) mid = mid + (sec[i][s] + sec[i + 1][s]) * (0.5 / n);
                face(q, closed ? behind(q, 1.0) : convex ? in : mid, tone, false);
            }
        }
        for (int e = 0; e < 2; ++e) {
            if (!(e ? capEnd : capStart) || !closed) continue;
            const QVector<Vec3> &s = sec[e ? m - 1 : 0];
            QVector<Vec3> q;
            for (const Vec3 &p : s) if (q.isEmpty() || (dist2(q.last(), p) > 1e-10 && dist2(q.first(), p) > 1e-10)) q.push_back(p);
            if (q.size() < 3) continue;
            face(q, behind(q, e ? 1.0 : -1.0), tone, false);
        }
        // vizinhanças: acha, para cada aresta, a face que divide os mesmos dois pontos
        weld(first, F.size(), crease);
        holding = was;
        return first;
    }

    static double dist2(const Vec3 &a, const Vec3 &b)
    {
        const Vec3 d = a - b;
        return dot3(d, d);
    }

    // Liga as faces [a, b) pelas arestas em comum: dobra forte = quina, o resto só no contorno
    void weld(int a, int b, double crease)
    {
        for (int i = a; i < b; ++i) {
            Face3D &fi = F[i];
            const int n = fi.verts.size();
            fi.nb.fill(Vec3(0, 0, 0), n);
            for (int k = 0; k < n; ++k) {
                const Vec3 p = fi.verts[k], q = fi.verts[(k + 1) % n];
                for (int j = a; j < b; ++j) {
                    if (j == i) continue;
                    const QVector<Vec3> &v = F[j].verts;
                    bool hp = false, hq = false;
                    for (const Vec3 &c : v) {
                        hp = hp || dist2(c, p) < 1e-9;
                        hq = hq || dist2(c, q) < 1e-9;
                    }
                    if (!hp || !hq) continue;
                    if (dot3(fi.normal, F[j].normal) >= crease) fi.nb[k] = F[j].normal;
                    break;
                }
                if (dot3(fi.nb[k], fi.nb[k]) < 0.5) E.push_back({p, q, idx, false});
                else if (i % 3 == 0) E.push_back({p, q, idx, true});
            }
        }
    }

    // Contorno (x, y) puxado ao longo de z, de z0 a z1. Curvas lisas saem sem riscos entre as faces.
    int prismZ(const QVector<XY> &pr, double z0, double z1, FaceTone tone, bool convex = true, double crease = 0.72)
    {
        QVector<Vec3> a, b;
        for (const XY &p : pr) {
            a.push_back({p.x, p.y, z0});
            b.push_back({p.x, p.y, z1});
        }
        return loft({a, b}, true, tone, true, true, convex, crease);
    }
    // Perfil (z, y) puxado ao longo de x
    int prismX(const QVector<XY> &pr, double x0, double x1, FaceTone tone, bool convex = true, double crease = 0.72)
    {
        QVector<Vec3> a, b;
        for (const XY &p : pr) {
            a.push_back({x0, p.y, p.x});
            b.push_back({x1, p.y, p.x});
        }
        return loft({a, b}, true, tone, true, true, convex, crease);
    }
    // Planta (x, z) puxada para cima
    int prismY(const QVector<XY> &pr, double y0, double y1, FaceTone tone, bool convex = true, double crease = 0.72)
    {
        QVector<Vec3> a, b;
        for (const XY &p : pr) {
            a.push_back({p.x, y0, p.y});
            b.push_back({p.x, y1, p.y});
        }
        return loft({a, b}, true, tone, true, true, convex, crease);
    }

    // Peça torneada: perfil (raio, altura) em volta de um eixo que sai de c
    enum Axis { AxX, AxY, AxZ };
    static Vec3 around(const Vec3 &c, Axis ax, double r, double a, double h)
    {
        const double p = std::cos(a) * r, q = std::sin(a) * r;
        if (ax == AxY) return {c.x + p, c.y + h, c.z + q};
        if (ax == AxX) return {c.x + h, c.y + p, c.z + q};
        return {c.x + p, c.y + q, c.z + h};
    }
    int lathe(const Vec3 &c, Axis ax, const QVector<XY> &pr, FaceTone tone, int n = 14, bool convex = true, double crease = 0.72)
    {
        QVector<QVector<Vec3>> sec;
        for (const XY &p : pr) {
            QVector<Vec3> ring;
            for (int i = 0; i < n; ++i) ring.push_back(around(c, ax, qMax(1e-7, p.x), 2.0 * M_PI * (i + 0.5) / n, p.y));
            sec.push_back(ring);
        }
        return loft(sec, true, tone, pr.first().x > 1e-4, pr.last().x > 1e-4, convex, crease);
    }
    int ball(const Vec3 &c, double rx, double ry, double rz, FaceTone tone, int n = 12)
    {
        QVector<QVector<Vec3>> sec;
        const int m = qMax(4, n / 2);
        for (int i = 0; i <= m; ++i) {
            const double f = -M_PI * 0.5 + M_PI * i / m;
            QVector<Vec3> ring;
            for (int k = 0; k < n; ++k) {
                const double a = 2.0 * M_PI * k / n;
                ring.push_back({c.x + std::cos(a) * std::cos(f) * rx, c.y + std::sin(f) * ry, c.z + std::sin(a) * std::cos(f) * rz});
            }
            sec.push_back(ring);
        }
        return loft(sec, true, tone, false, false, true, 0.2);
    }

    static QVector<XY> roundRect(double w, double h, double r, int seg = 3) // centrado em x, de 0 a h em y
    {
        QVector<XY> p;
        const double hw = w * 0.5;
        r = qMin(r, qMin(hw, h * 0.5));
        const XY c[4] = {{hw - r, r}, {hw - r, h - r}, {-hw + r, h - r}, {-hw + r, r}};
        for (int k = 0; k < 4; ++k) {
            for (int i = 0; i <= seg; ++i) {
                const double a = -M_PI * 0.5 + M_PI * 0.5 * (k + double(i) / seg);
                p.push_back({c[k].x + std::cos(a) * r, c[k].y + std::sin(a) * r});
            }
        }
        return p;
    }

    // ---- figuras sobre uma face ---------------------------------------------------------------
    static QVector<Vec3> disc(const Vec3 &c, Axis ax, double r, int n = 16)
    {
        QVector<Vec3> v;
        for (int i = 0; i < n; ++i) v.push_back(around(c, ax, r, 2.0 * M_PI * (i + 0.5) / n, 0.0));
        return v;
    }
    void decal(int fi, const QVector<Vec3> &p, FaceTone tone, int inkLevel = 1)
    {
        if (fi < 0) return;
        Decal d;
        for (const Vec3 &q : p) d.p.push_back(at(q));
        d.tone = tone;
        d.ink = quint8(inkLevel);
        F[fi].decals.push_back(d);
        if (inkLevel > 0) {
            for (int i = 0; i < d.p.size(); ++i) E.push_back({d.p[i], d.p[(i + 1) % d.p.size()], idx, true});
        }
    }
    void line(int fi, const Vec3 &a, const Vec3 &b, bool subtle = true)
    {
        if (fi < 0) return;
        const Vec3 p = at(a), q = at(b);
        F[fi].details.push_back({p, q, subtle, false});
        E.push_back({p, q, idx, subtle});
    }
    void path(int fi, const QVector<Vec3> &p, bool subtle = true, bool close = false)
    {
        for (int i = 0; i + 1 < p.size() + (close ? 1 : 0); ++i) line(fi, p[i], p[(i + 1) % p.size()], subtle);
    }
    // Folha invisível que carrega figuras e traços e só vale para quem olha de frente para ela
    int sheet(const QVector<Vec3> &v, const Vec3 &inside)
    {
        const int fi = face(v, inside, ToneNeutral, false);
        F[fi].linesOnly = true;
        F[fi].oneSided = true;
        return fi;
    }
    // Só traços, vistos dos dois lados
    int wires(const QVector<Vec3> &v)
    {
        const int fi = face(v, v[0] + Vec3(0.3, 0.3, 0.3), ToneNeutral, false);
        F[fi].linesOnly = true;
        return fi;
    }

    // Figuras em u,v (metros) numa face com moldura
    Vec3 onWall(const Face3D &f, double u, double v, double lift = 0.003) const { return f.wo + f.wu * u + f.wv * v + f.normal * lift; }
    void decalUv(int fi, const QVector<XY> &p, FaceTone tone, int inkLevel = 1)
    {
        if (fi < 0) return;
        Decal d;
        for (const XY &q : p) d.p.push_back(onWall(F[fi], q.x, q.y));
        d.tone = tone;
        d.ink = quint8(inkLevel);
        F[fi].decals.push_back(d);
        if (inkLevel > 0) {
            for (int i = 0; i < d.p.size(); ++i) E.push_back({d.p[i], d.p[(i + 1) % d.p.size()], idx, true});
        }
    }
    void rectUv(int fi, double u0, double u1, double v0, double v1, FaceTone tone, int inkLevel = 1)
    {
        decalUv(fi, {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}}, tone, inkLevel);
    }
    void lineUv(int fi, double u0, double v0, double u1, double v1, bool subtle = true)
    {
        if (fi < 0) return;
        const Vec3 a = onWall(F[fi], u0, v0), b = onWall(F[fi], u1, v1);
        F[fi].details.push_back({a, b, subtle, false});
        E.push_back({a, b, idx, subtle});
    }
    void finish(int fi, FinishKind kind, double du, double dv, FaceTone tone = ToneHole)
    {
        F[fi].finish.kind = kind;
        F[fi].finish.du = float(du);
        F[fi].finish.dv = float(dv);
        F[fi].finish.tone = tone;
    }
    void finishAll(int first, FinishKind kind, double du, double dv, FaceTone tone = ToneHole, int n = 6)
    {
        for (int i = 0; i < n; ++i) finish(first + i, kind, du, dv, tone);
    }
    Opening &open(int fi, double u0, double u1, double v0, double v1, OpeningKind kind, double depth, FaceTone tone = ToneWindow,
                  int cols = 1, int rows = 1, double rise = 0.0)
    {
        static Opening scratch;
        u0 = qMax(0.0, u0);
        v0 = qMax(0.0, v0);
        u1 = qMin(F[fi].ww, u1);
        v1 = qMin(F[fi].wh, v1);
        if (u1 - u0 < 0.05 || v1 - v0 < 0.05) return scratch;
        Opening o;
        o.u0 = float(u0); o.u1 = float(u1); o.v0 = float(v0); o.v1 = float(v1);
        o.kind = kind;
        o.depth = float(depth);
        o.tone = tone;
        o.rise = float(qMin(rise, (u1 - u0) * 0.5));
        o.cols = quint8(qBound(1, cols, 40));
        o.rows = quint8(qBound(1, rows, 40));
        F[fi].openings.push_back(o);
        const Vec3 p[4] = {onWall(F[fi], u0, v0), onWall(F[fi], u1, v0), onWall(F[fi], u1, v1), onWall(F[fi], u0, v1)};
        for (int i = 0; i < 4; ++i) E.push_back({p[i], p[(i + 1) % 4], idx, true});
        return F[fi].openings.last();
    }
    void rel(int fi, double u0, double u1, double v0, double v1, double depth, FaceTone tone, ReliefKind kind = ReBox, bool openEnds = false, int rows = 0)
    {
        if (u1 - u0 < 0.005 || v1 - v0 < 0.005) return;
        Relief r;
        r.u0 = float(u0); r.u1 = float(u1); r.v0 = float(v0); r.v1 = float(v1);
        r.depth = float(depth);
        r.tone = tone;
        r.kind = kind;
        r.openEnds = openEnds;
        r.rows = quint8(rows);
        F[fi].reliefs.push_back(r);
        F[fi].bulge = qMax(F[fi].bulge, depth);
    }

    // ---- tubos e folhas -----------------------------------------------------------------------
    void limb(const Vec3 &a, const Vec3 &b, double ra, double rb, FaceTone tone, bool capA = false, bool capB = false)
    {
        ScenePart *t = target();
        if (!t) return;
        Limb l;
        const Vec3 la = loc(a), lb = loc(b);
        l.a = out(la);
        l.b = out(lb);
        l.ra = ra;
        l.rb = rb;
        l.tone = tone;
        l.capA = capA;
        l.capB = capB;
        reach(t, la, ra);
        reach(t, lb, rb);
        G[curGroup].limbs.push_back(l);
        ++t->limbs;
        E.push_back({l.a, l.b, idx, false});
    }
    // Cano dobrado: uma peça só
    void pipe(const QVector<Vec3> &p, double r, FaceTone tone, bool close = false)
    {
        const bool was = holding;
        if (!holding) part();
        for (int i = 0; i + 1 < p.size() + (close ? 1 : 0); ++i) limb(p[i], p[(i + 1) % p.size()], r, r, tone, i > 0 || close, true);
        holding = was;
    }
    void puff(const Vec3 &c, double r, double light, int style, quint32 sd)
    {
        ScenePart *t = target();
        if (!t) return;
        Puff p;
        const Vec3 l = loc(c);
        p.c = out(l);
        p.r = r;
        p.light = light;
        p.style = quint8(style);
        p.seed = sd;
        reach(t, l, r);
        G[curGroup].puffs.push_back(p);
        ++t->puffs;
        for (int i = 0; i < 6; ++i) { // no modo de linhas de trás, um círculo deitado
            const double a = M_PI * i / 3.0, b = M_PI * (i + 1) / 3.0;
            E.push_back({p.c + Vec3(std::cos(a) * r, 0, std::sin(a) * r), p.c + Vec3(std::cos(b) * r, 0, std::sin(b) * r), idx, true});
        }
    }
};

} // namespace NanquimScene3d

#endif // NANQUIM_SCENE_PARTS_H
