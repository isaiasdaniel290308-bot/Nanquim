/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_GROUP_PAINTER_H
#define NANQUIM_GROUP_PAINTER_H

#include <functional>
#include "NanquimScene3dGeometry.h"
#include "NanquimWallPainter.h"

/**
 * Pinta um objeto montado em peças (NanquimSceneParts.h): põe as peças em ordem, traça a silhueta
 * grossa em volta de tudo e, por dentro, linhas mais leves. É a hierarquia de traço da arte-final:
 * contorno do carro forte, vinco da porta fino.
 *
 * Tubos e folhas não têm faces: são manchas voltadas para a câmera. O contorno é riscado antes e o
 * preenchimento cobre o que caiu para dentro, então um galho sai do outro sem emenda.
 */
namespace NanquimScene3d
{

struct P2d {
    double x, y;
};

inline double windingOf(const QVector<P2d> &w)
{
    double a = 0.0;
    for (int i = 0; i < w.size(); ++i) a += w[i].x * w[(i + 1) % w.size()].y - w[(i + 1) % w.size()].x * w[i].y;
    return a >= 0.0 ? 1.0 : -1.0;
}

// Polígono recortado por uma janela convexa (Sutherland-Hodgman)
inline QPolygonF clipConvex(const QPolygonF &poly, const QVector<P2d> &win)
{
    const double o = windingOf(win);
    QVector<QPointF> a = poly, b;
    for (int e = 0; e < win.size() && !a.isEmpty(); ++e) {
        const P2d &p = win[e], &q = win[(e + 1) % win.size()];
        const double ex = q.x - p.x, ey = q.y - p.y;
        b.clear();
        for (int i = 0; i < a.size(); ++i) {
            const QPointF &c = a[i], &d = a[(i + a.size() - 1) % a.size()];
            const double sc = o * (ex * (c.y() - p.y) - ey * (c.x() - p.x)), sd = o * (ex * (d.y() - p.y) - ey * (d.x() - p.x));
            if ((sc >= 0.0) != (sd >= 0.0)) b.push_back(d + (c - d) * (sd / (sd - sc)));
            if (sc >= 0.0) b.push_back(c);
        }
        a = b;
    }
    return QPolygonF(a);
}

inline bool clipLineConvex(QPointF &a, QPointF &b, const QVector<P2d> &win)
{
    const double o = windingOf(win);
    double t0 = 0.0, t1 = 1.0;
    for (int e = 0; e < win.size(); ++e) {
        const P2d &p = win[e], &q = win[(e + 1) % win.size()];
        const double ex = q.x - p.x, ey = q.y - p.y;
        const double sa = o * (ex * (a.y() - p.y) - ey * (a.x() - p.x)), sb = o * (ex * (b.y() - p.y) - ey * (b.x() - p.x));
        if (sa < 0.0 && sb < 0.0) return false;
        if (sa < 0.0) t0 = qMax(t0, sa / (sa - sb));
        else if (sb < 0.0) t1 = qMin(t1, sa / (sa - sb));
    }
    if (t1 <= t0) return false;
    const QPointF d = b - a, a0 = a;
    a = a0 + d * t0;
    b = a0 + d * t1;
    return true;
}

// Acabamento de parede ou piso. Cada linha só é traçada onde sobra espaço até a vizinha: ao longe
// ficam as linhas de número par, depois as múltiplas de quatro, e por fim nenhuma.
inline void paintFinish(QPainter &g, const ProjectedFrame &pf, const Face3D &f, const QPolygonF &area, double unit, const QPen &pen, bool fast,
                        const std::function<QColor(FaceTone)> &color, bool stamp, double pu0, double pu1, double pv0, double pv1)
{
    if (area.size() < 3 || f.finish.du <= 0.0f || f.finish.dv <= 0.0f) return;
    const double lim = (fast ? 9.0 : 4.2) * unit, du = f.finish.du, dv = f.finish.dv;
    const double a0 = qMax(0.0, pu0), a1 = qMin(f.ww, pu1), b0 = qMax(0.0, pv0), b1 = qMin(f.wh, pv1);
    if (a1 <= a0 || b1 <= b0) return;
    QVector<P2d> win;
    for (const QPointF &q : area) win.push_back({q.x(), q.y()});
    const QRectF view = pf.viewRect.adjusted(-20, -20, 20, 20);
    const Vec3 lift = f.normal * 0.002;
    auto spot = [&](double u, double v, bool &ok) {
        const Vec3 c = pf.toCam(f.wo + f.wu * u + f.wv * v + lift);
        ok = c.z >= ProjectedFrame::NEAR_Z;
        return pf.camToScreen(c);
    };
    QVector<QLineF> lines;
    // Trecho de linha em pedaços; gu,gv = passo até a linha vizinha; rank = de quantas em quantas ela conta
    auto run = [&](double u0, double v0, double u1, double v1, double gu, double gv, int i, double limit) {
        int rank = 1;
        if (i == 0) rank = 64;
        else while (rank < 64 && i % (rank * 2) == 0) rank *= 2;
        const double len = std::hypot(u1 - u0, v1 - v0);
        const int n = qBound(1, int(len / 1.2) + 1, fast ? 6 : 14);
        bool okA = false;
        QPointF a = spot(u0, v0, okA);
        for (int k = 1; k <= n; ++k) {
            const double t = double(k) / n, tm = (k - 0.5) / n;
            bool okB = false, okM = false, okG = false;
            const QPointF b = spot(u0 + (u1 - u0) * t, v0 + (v1 - v0) * t, okB);
            if (okA && okB) {
                const double um = u0 + (u1 - u0) * tm, vm = v0 + (v1 - v0) * tm;
                const QPointF m = spot(um, vm, okM), w = spot(um + gu, vm + gv, okG);
                const QPointF dir = b - a, off = w - m;
                const double dl = std::hypot(dir.x(), dir.y());
                const double gap = dl > 1e-6 ? std::abs(dir.x() * off.y() - dir.y() * off.x()) / dl : 0.0;
                if (okM && okG && gap * rank >= limit) {
                    QPointF p = a, q = b;
                    if (view.intersects(QRectF(p, q).normalized().adjusted(-1, -1, 1, 1)) && clipLineConvex(p, q, win)) lines.push_back(QLineF(p, q));
                }
            }
            a = b;
            okA = okB;
        }
    };
    const int i0 = int(std::floor(a0 / du)), i1 = int(std::ceil(a1 / du)), j0 = int(std::floor(b0 / dv)), j1 = int(std::ceil(b1 / dv));
    if ((i1 - i0) > 400 || (j1 - j0) > 400) return;
    switch (f.finish.kind) {
    case FinCheck:
        if (!stamp && !fast) {
            g.setPen(Qt::NoPen);
            g.setBrush(color(f.finish.tone));
            const bool aa = g.testRenderHint(QPainter::Antialiasing);
            for (int i = i0; i < i1; ++i) {
                for (int j = j0; j < j1; ++j) {
                    if ((i + j) & 1) continue;
                    bool ok[4];
                    const QPointF p[4] = {spot(i * du, j * dv, ok[0]), spot(qMin(a1, (i + 1) * du), j * dv, ok[1]),
                                          spot(qMin(a1, (i + 1) * du), qMin(b1, (j + 1) * dv), ok[2]), spot(i * du, qMin(b1, (j + 1) * dv), ok[3])};
                    if (!ok[0] || !ok[1] || !ok[2] || !ok[3]) continue;
                    if (std::abs(p[0].y() - p[2].y()) < 1.2 * unit && std::abs(p[1].y() - p[3].y()) < 1.2 * unit) continue;
                    const QPolygonF q = clipConvex(QPolygonF(QVector<QPointF>{p[0], p[1], p[2], p[3]}), win);
                    if (q.size() >= 3) g.drawPolygon(q);
                }
            }
            g.setRenderHint(QPainter::Antialiasing, aa);
            g.setBrush(Qt::NoBrush);
        }
        Q_FALLTHROUGH();
    case FinTiles:
        for (int i = qMax(1, i0); i <= i1; ++i) if (i * du > a0 - 1e-6 && i * du < a1 - 0.01) run(i * du, b0, i * du, b1, du, 0, i, lim);
        for (int j = qMax(1, j0); j <= j1; ++j) if (j * dv > b0 - 1e-6 && j * dv < b1 - 0.01) run(a0, j * dv, a1, j * dv, 0, dv, j, lim);
        break;
    case FinRibs:
        for (int i = qMax(1, i0); i <= i1; ++i) if (i * du > a0 - 1e-6 && i * du < a1 - 0.01) run(i * du, b0, i * du, b1, du, 0, i, lim);
        break;
    case FinBond:
    case FinBoards: {
        for (int j = qMax(1, j0); j <= j1; ++j) if (j * dv > b0 - 1e-6 && j * dv < b1 - 0.01) run(a0, j * dv, a1, j * dv, 0, dv, j, lim);
        for (int j = j0; j < j1; ++j) {
            const double v0 = qMax(b0, j * dv), v1 = qMin(b1, (j + 1) * dv);
            if (v1 - v0 < 1e-4) continue;
            const double shift = f.finish.kind == FinBond ? (j & 1 ? 0.5 : 0.0) : ((j * 37) % 10) * 0.1;
            for (int i = i0 - 1; i <= i1; ++i) {
                const double u = (i + shift) * du;
                if (u > a0 + 0.01 && u < a1 - 0.01) run(u, v0, u, v1, qMin(du, dv * 1.6), 0, 1, lim * 1.5);
            }
        }
        break;
    }
    case FinBricks: {
        // punhados de fiadas, em lugares sempre iguais, como se sugere tijolo a nanquim
        const double cu = du * 9.0, cv = dv * 14.0;
        const int c0 = int(std::floor(a0 / cu)), c1 = int(std::ceil(a1 / cu)), r0 = int(std::floor(b0 / cv)), r1 = int(std::ceil(b1 / cv));
        for (int r = r0; r < r1; ++r) {
            for (int c = c0; c < c1; ++c) {
                const quint32 h = (quint32(c + 91) * 7919u + quint32(r + 53) * 104729u) * 2654435761u >> 12;
                if (h % 100 > 58) continue;
                const double u = c * cu + (h >> 7) % 100 * 0.01 * cu * 0.5, v = r * cv + (h >> 13) % 100 * 0.01 * cv * 0.5;
                const int rows = 3 + h % 3, cols = 3 + (h >> 4) % 3;
                for (int k = 0; k <= rows; ++k) {
                    const double y = v + k * dv, s = ((k * 5 + int(h >> 9)) % 3) * du * 0.5;
                    const double x0 = qMax(a0, u + s), x1 = qMin(a1, u + cols * du - ((k * 3) % 2) * du * 0.5);
                    if (y <= b0 || y >= b1 || x1 - x0 < du * 0.4) continue;
                    run(x0, y, x1, y, 0, dv, 1, lim);
                    if (k == rows || y + dv >= b1) continue;
                    for (int i = 0; i <= cols; ++i) {
                        const double x = u + i * du + (k & 1 ? du * 0.5 : 0.0);
                        if (x > x0 && x < x1) run(x, y, x, y + dv, dv, 0, 1, lim);
                    }
                }
            }
        }
        break;
    }
    default:
        break;
    }
    if (lines.isEmpty()) return;
    g.setPen(pen);
    g.drawLines(lines.constData(), lines.size());
}

// Contorno convexo (anti-horário) de um punhado de pontos da tela
inline QVector<QPointF> convexOutline(QVector<QPointF> p)
{
    std::sort(p.begin(), p.end(), [](const QPointF &a, const QPointF &b) { return a.x() < b.x() || (a.x() == b.x() && a.y() < b.y()); });
    if (p.size() < 3) return p;
    auto turn = [](const QPointF &a, const QPointF &b, const QPointF &c) { return (b.x() - a.x()) * (c.y() - a.y()) - (b.y() - a.y()) * (c.x() - a.x()); };
    QVector<QPointF> h;
    h.reserve(p.size() + 1);
    for (int pass = 0; pass < 2; ++pass) {
        const int base = h.size();
        for (const QPointF &q : qAsConst(p)) {
            while (h.size() >= base + 2 && turn(h[h.size() - 2], h.last(), q) <= 0.0) h.removeLast();
            h.push_back(q);
        }
        h.removeLast();
        std::reverse(p.begin(), p.end());
    }
    return h;
}

class GroupPainter
{
public:
    using FaceFn = std::function<void(int, const QPolygonF &, double, double, double)>;

    GroupPainter(QPainter &painter, const ProjectedFrame &frame, const WallStyle &style, const SceneGroup &group, const QVector<Face3D> &faces, const QRectF &cull)
        : g(painter), pf(frame), st(style), gr(group), F(faces), view(cull)
    {
    }

    void paint(const FaceFn &face)
    {
        const Vec3 d = pf.camPos - gr.o;
        eye[0] = dot3(d, gr.ax);
        eye[1] = dot3(d, gr.ay);
        eye[2] = dot3(d, gr.az);
        const Vec3 mid = (gr.lo + gr.hi) * 0.5;
        const Vec3 c = pf.toCam(gr.o + gr.ax * mid.x + gr.ay * mid.y + gr.az * mid.z);
        const Vec3 ext = gr.hi - gr.lo;
        const double rad = std::sqrt(dot3(ext, ext)) * 0.5;
        perM = pf.pxPerUnit / qMax(0.35, qMax(c.z, c.z - rad * 0.6)) / st.unit;
        if (c.z < rad) perM = pf.pxPerUnit / qMax(0.35, rad * 0.5) / st.unit; // câmera dentro ou colada
        const double size = perM * rad * 2.0;
        if (size < 2.5) return;
        inkMul = qBound(0.34, 0.30 + size / 520.0, 1.0) * std::abs(gr.ink);

        const int n = gr.parts.size();
        seen.resize(n);
        for (int i = 0; i < n; ++i) seen[i] = visible(gr.parts[i], i);
        sortParts();

        // silhueta: tudo riscado grosso, e o preenchimento de cada peça apaga o que caiu para dentro
        if (st.lines && !st.fast && size >= 26.0 && gr.ink > 0.0) {
            const double w = qBound(0.9, 0.9 + size / 260.0, 2.6) * st.stroke * 1.5;
            g.setPen(inkPen(st.main, w));
            g.setBrush(Qt::NoBrush);
            for (int i = 0; i < n; ++i) {
                if (!seen[i]) continue;
                const ScenePart &p = gr.parts[i];
                QVector<QPointF> rim; // peça convexa: basta riscar o contorno dela
                for (const Seen &f : qAsConst(faces[i])) {
                    if (F[f.face].linesOnly) continue;
                    if (p.convex) rim += f.poly;
                    else strokeLoop(g, f.poly);
                }
                if (rim.size() > 2) strokeLoop(g, convexOutline(rim));
                if (p.limbs) limbOutlines(p, w * 0.5);
            }
        }
        for (int i : qAsConst(order)) {
            if (!seen[i]) continue;
            const ScenePart &p = gr.parts[i];
            for (const Seen &f : qAsConst(faces[i])) face(f.face, f.poly, f.depth, inkMul, perM);
            if (p.limbs) limbs(p);
            if (p.puffs) leaves(p);
        }
    }

private:
    struct Seen {
        int face;
        QPolygonF poly;
        double depth;
    };
    struct Tube {
        QPointF q[4];
        QPointF a, b;
        double ra, rb, shade, dark;
        bool capA, capB, lit;
        FaceTone tone;
    };

    QPainter &g;
    const ProjectedFrame &pf;
    const WallStyle &st;
    const SceneGroup &gr;
    const QVector<Face3D> &F;
    QRectF view;
    double eye[3] = {0, 0, 0};
    double perM = 1.0, inkMul = 1.0;
    QVector<char> seen;
    QHash<int, QVector<Seen>> faces;
    QVector<QRectF> boxes;
    QVector<int> order;

    bool visible(const ScenePart &p, int i)
    {
        const Vec3 ext = p.hi - p.lo;
        if (std::sqrt(dot3(ext, ext)) * perM < (st.fast ? 4.0 : 1.6)) return false;
        bool any = p.limbs > 0 || p.puffs > 0;
        QVector<Seen> list;
        for (int k = 0; k < p.count; ++k) {
            const int fi = gr.firstFace + p.first + k;
            const Face3D &f = F[fi];
            if ((!f.linesOnly || f.oneSided) && dot3(f.normal, pf.camPos - f.verts[0]) <= 0.0) continue;
            if (st.fast && f.linesOnly && perM < 60.0) continue;
            Seen s;
            s.face = fi;
            if (!pf.clipPolygon(f.verts, s.poly, s.depth)) continue;
            const QRectF br = s.poly.boundingRect();
            if (!view.intersects(br) || (qMax(br.width(), br.height()) < 0.8 * st.unit && !f.linesOnly)) continue;
            list.push_back(s);
        }
        if (!p.convex) std::sort(list.begin(), list.end(), [](const Seen &a, const Seen &b) { return a.depth > b.depth; });
        any = any || !list.isEmpty();
        faces.insert(i, list);
        return any;
    }

    // Peça a antes da b? O plano que separa as duas caixas decide; sem plano, vale a ordem de montagem.
    // Dois planos que discordam querem dizer que nenhuma das duas tapa a outra ('apart').
    bool before(const ScenePart &a, const ScenePart &b, bool builtFirst, bool &certain, bool &apart) const
    {
        const double al[3] = {a.lo.x, a.lo.y, a.lo.z}, ah[3] = {a.hi.x, a.hi.y, a.hi.z};
        const double bl[3] = {b.lo.x, b.lo.y, b.lo.z}, bh[3] = {b.hi.x, b.hi.y, b.hi.z};
        double best = -0.025;
        bool res = builtFirst;
        certain = false;
        bool aFirst = false, bFirst = false;
        for (int k = 0; k < 3; ++k) {
            if (bl[k] - ah[k] > -1e-4) (eye[k] > (bl[k] + ah[k]) * 0.5 ? aFirst : bFirst) = true;
            if (al[k] - bh[k] > -1e-4) (eye[k] < (al[k] + bh[k]) * 0.5 ? aFirst : bFirst) = true;
            if (bl[k] - ah[k] > best) {
                certain = true;
                best = bl[k] - ah[k];
                res = eye[k] > (bl[k] + ah[k]) * 0.5;
            }
            if (al[k] - bh[k] > best) {
                certain = true;
                best = al[k] - bh[k];
                res = eye[k] < (al[k] + bh[k]) * 0.5;
            }
        }
        apart = aFirst && bFirst;
        return res;
    }

    void sortParts()
    {
        const int n = gr.parts.size();
        boxes.resize(n);
        for (int i = 0; i < n; ++i) {
            if (!seen[i]) continue;
            const ScenePart &p = gr.parts[i];
            QRectF br;
            bool behind = false;
            for (const Seen &s : qAsConst(faces[i])) br = br.isNull() ? s.poly.boundingRect() : br.united(s.poly.boundingRect());
            if (p.limbs || p.puffs) {
                for (int k = 0; k < 8; ++k) {
                    const Vec3 c = pf.toCam(gr.o + gr.ax * (k & 1 ? p.hi.x : p.lo.x) + gr.ay * (k & 2 ? p.hi.y : p.lo.y) + gr.az * (k & 4 ? p.hi.z : p.lo.z));
                    if (c.z < ProjectedFrame::NEAR_Z) {
                        behind = true;
                        break;
                    }
                    const QRectF q(pf.camToScreen(c), QSizeF(0.01, 0.01));
                    br = br.isNull() ? q : br.united(q);
                }
            }
            boxes[i] = behind ? view : br.adjusted(-0.5, -0.5, 0.5, 0.5);
        }
        // A ordem dada por um plano entre as caixas é certa; a de montagem é só preferência, e cede
        QVector<QVector<int>> sure(n), maybe(n); // quem só pode vir depois de i
        QVector<int> waitSure(n, 0), waitMaybe(n, 0);
        int left = 0;
        for (int i = 0; i < n; ++i) {
            if (!seen[i]) continue;
            ++left;
            for (int j = i + 1; j < n; ++j) {
                if (!seen[j] || !boxes[i].intersects(boxes[j])) continue;
                bool certain = false, apart = false;
                const bool ij = before(gr.parts[i], gr.parts[j], true, certain, apart);
                if (apart) continue;
                const int a = ij ? i : j, b = ij ? j : i;
                (certain ? sure : maybe)[a].push_back(b);
                ++(certain ? waitSure : waitMaybe)[b];
            }
        }
        order.clear();
        QVector<char> done(n, 0);
        while (left-- > 0) {
            int best = -1;
            for (int i = 0; i < n; ++i) {
                if (!seen[i] || done[i]) continue;
                if (best < 0 || waitSure[i] < waitSure[best] || (waitSure[i] == waitSure[best] && waitMaybe[i] < waitMaybe[best])) best = i;
            }
            done[best] = 1;
            order.push_back(best);
            for (int k : qAsConst(sure[best])) --waitSure[k];
            for (int k : qAsConst(maybe[best])) --waitMaybe[k];
        }
    }

    // ---- tubos --------------------------------------------------------------------------------
    bool tube(const Limb &l, Tube &t) const
    {
        Vec3 a = pf.toCam(l.a), b = pf.toCam(l.b);
        if (a.z < ProjectedFrame::NEAR_Z && b.z < ProjectedFrame::NEAR_Z) return false;
        double ra = l.ra, rb = l.rb;
        if (a.z < ProjectedFrame::NEAR_Z) {
            const double k = (ProjectedFrame::NEAR_Z - a.z) / (b.z - a.z);
            a = a + (b - a) * k;
            ra += (rb - ra) * k;
        } else if (b.z < ProjectedFrame::NEAR_Z) {
            const double k = (ProjectedFrame::NEAR_Z - b.z) / (a.z - b.z);
            b = b + (a - b) * k;
            rb += (ra - rb) * k;
        }
        t.a = pf.camToScreen(a);
        t.b = pf.camToScreen(b);
        t.ra = ra * pf.pxPerUnit / a.z;
        t.rb = rb * pf.pxPerUnit / b.z;
        QPointF d = t.b - t.a;
        const double len = std::hypot(d.x(), d.y());
        QPointF nrm(1.0, 0.0);
        if (len > 1e-6) nrm = QPointF(-d.y() / len, d.x() / len);
        t.q[0] = t.a + nrm * t.ra;
        t.q[1] = t.b + nrm * t.rb;
        t.q[2] = t.b - nrm * t.rb;
        t.q[3] = t.a - nrm * t.ra;
        t.capA = l.capA || len < t.ra;
        t.capB = l.capB || len < t.rb;
        t.tone = l.tone;
        const Vec3 side = pf.right * nrm.x() - pf.up * nrm.y();
        const double s = dot3(side, st.sun);
        t.lit = s > 0.0;
        const double facing = dot3(pf.fwd * -1.0, st.sun);
        t.shade = qBound(0.0, 0.50 + facing * 0.30 + std::abs(s) * 0.30, 1.0);
        t.dark = qBound(0.0, t.shade - 0.42, 1.0);
        if (l.tone == ToneRubber) t.shade = t.dark = 0.45; // pneu em pedaços: cor igual em toda a volta
        return true;
    }

    void limbOutlines(const ScenePart &p, double grow)
    {
        Q_UNUSED(grow);
        Tube t;
        for (int i = 0; i < p.limbs; ++i) {
            if (!tube(gr.limbs[p.limb0 + i], t) || qMax(t.ra, t.rb) < 0.8 * st.unit) continue;
            g.drawPolygon(t.q, 4);
            if (t.capA) g.drawEllipse(t.a, t.ra, t.ra);
            if (t.capB) g.drawEllipse(t.b, t.rb, t.rb);
        }
    }

    void limbs(const ScenePart &p)
    {
        QVector<Tube> ts;
        QVector<QLineF> thin;
        double wide = 0.0;
        for (int i = 0; i < p.limbs; ++i) {
            Tube t;
            if (!tube(gr.limbs[p.limb0 + i], t)) continue;
            const QRectF br = QPolygonF(QVector<QPointF>{t.q[0], t.q[1], t.q[2], t.q[3]}).boundingRect().adjusted(-t.ra, -t.ra, t.ra, t.ra);
            if (!view.intersects(br)) continue;
            if (qMax(t.ra, t.rb) < 0.8 * st.unit) thin.push_back(QLineF(t.a, t.b));
            else {
                ts.push_back(t);
                wide = qMax(wide, qMax(t.ra, t.rb));
            }
        }
        if (st.lines && !thin.isEmpty()) {
            g.setPen(st.fast ? QPen(st.main, 1) : inkPen(st.main, qMax(0.8 * st.unit, 1.25 * st.stroke * inkMul)));
            g.drawLines(thin.constData(), thin.size());
        }
        if (ts.isEmpty()) return;
        if (st.lines) {
            const double w = 1.85 * st.stroke * qBound(0.42, inkMul * (0.7 + wide / st.unit / 40.0), 1.0);
            g.setPen(st.fast ? QPen(st.main, 2) : inkPen(st.main, w * 2.0));
            g.setBrush(Qt::NoBrush);
            for (const Tube &t : qAsConst(ts)) {
                strokeLoop(g, t.q, 4);
                if (t.capA) g.drawEllipse(t.a, t.ra, t.ra);
                if (t.capB) g.drawEllipse(t.b, t.rb, t.rb);
            }
        }
        g.setPen(Qt::NoPen);
        for (const Tube &t : qAsConst(ts)) {
            fillBrush(t.tone, t.shade);
            g.drawPolygon(t.q, 4);
            if (t.capA) g.drawEllipse(t.a, t.ra, t.ra);
            if (t.capB) g.drawEllipse(t.b, t.rb, t.rb);
            endFill();
        }
        if (!st.stamp && !st.fast) {
            for (const Tube &t : qAsConst(ts)) { // lado da sombra
                if (qMax(t.ra, t.rb) < 2.2 || t.dark == t.shade) continue;
                const QPointF m0 = (t.q[0] + t.q[3]) * 0.5, m1 = (t.q[1] + t.q[2]) * 0.5;
                const QPointF e0 = t.lit ? t.q[3] : t.q[0], e1 = t.lit ? t.q[2] : t.q[1];
                const QPointF half[4] = {m0 + (e0 - m0) * 0.15, m1 + (e1 - m1) * 0.15, e1, e0};
                g.setBrush(st.color(t.tone, t.dark));
                g.drawPolygon(half, 4);
            }
        }
    }

    void fillBrush(FaceTone tone, double shade)
    {
        if (st.stamp) {
            g.setCompositionMode(QPainter::CompositionMode_Source);
            if (st.shade && shade < 0.54) g.setBrush(QColor(st.shadeColor.red(), st.shadeColor.green(), st.shadeColor.blue(), qBound(20, qRound((0.54 - shade) * 170.0), 105)));
            else g.setBrush(QColor(0, 0, 0, 0));
        } else {
            g.setBrush(st.color(tone, shade));
        }
    }
    void endFill()
    {
        if (st.stamp) g.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }

    // ---- folhas -------------------------------------------------------------------------------
    struct Tuft {
        const Puff *p;
        Vec3 c;
        double px;
        QPolygonF rim;
        QVector<int> lobe; // início de cada lóbulo no contorno
    };

    static double hashOf(quint32 s, quint32 k)
    {
        quint32 h = (s ^ (k * 2246822519u + 374761393u)) * 2654435761u;
        h ^= h >> 13;
        h *= 3266489917u;
        h ^= h >> 16;
        return h / 4294967296.0;
    }

    void rimOf(Tuft &t) const
    {
        const double r = t.p->r;
        auto put = [&](double a, double k) {
            t.rim << pf.camToScreen(Vec3(t.c.x + std::cos(a) * r * k, t.c.y + std::sin(a) * r * k, t.c.z));
        };
        const double px = t.px;
        if (px < 7.0 || st.fast) {
            const int n = px < 5.0 ? 7 : 10;
            for (int i = 0; i < n; ++i) put(2.0 * M_PI * i / n, i % 2 ? 0.93 : 1.0);
            return;
        }
        if (t.p->style == 1) { // agulhas: pontas para fora e um pouco para baixo
            const int n = 13;
            for (int i = 0; i < n; ++i) {
                const double a = 2.0 * M_PI * (i + 0.3 * hashOf(t.p->seed, i)) / n, b = a + M_PI / n;
                t.lobe.push_back(t.rim.size());
                put(a, 1.02 + 0.10 * hashOf(t.p->seed, i + 40));
                put(b, 0.70 + 0.10 * hashOf(t.p->seed, i + 80));
            }
            return;
        }
        const bool trimmed = t.p->style == 2;
        const int n = trimmed ? 15 : 10;
        const int steps = px > 60.0 ? 7 : px > 22.0 ? 5 : 3;
        for (int i = 0; i < n; ++i) {
            const double a = 2.0 * M_PI * (i + 0.55 * (hashOf(t.p->seed, i) - 0.5)) / n;
            const double b = 2.0 * M_PI * (i + 1 + 0.55 * (hashOf(t.p->seed, (i + 1) % n) - 0.5)) / n;
            const double amp = trimmed ? 0.07 : 0.17 + 0.10 * hashOf(t.p->seed, i + 40);
            t.lobe.push_back(t.rim.size());
            for (int s = 0; s < steps; ++s) {
                const double u = double(s) / steps;
                double k = 0.88 + amp * std::pow(std::sin(M_PI * u), 0.6);
                if (!trimmed && px > 60.0) k += 0.035 * std::abs(std::sin(3.0 * M_PI * u)); // folhas na borda
                put(a + (b - a) * u, k);
            }
        }
    }

    void leaves(const ScenePart &p)
    {
        QVector<Tuft> ts;
        for (int i = 0; i < p.puffs; ++i) {
            Tuft t;
            t.p = &gr.puffs[p.puff0 + i];
            t.c = pf.toCam(t.p->c);
            if (t.c.z < ProjectedFrame::NEAR_Z + t.p->r * 0.25) continue;
            t.px = t.p->r * pf.pxPerUnit / t.c.z / st.unit;
            if (t.px < 0.9) continue;
            rimOf(t);
            if (!view.intersects(t.rim.boundingRect())) continue;
            ts.push_back(t);
        }
        std::sort(ts.begin(), ts.end(), [](const Tuft &a, const Tuft &b) { return a.c.z > b.c.z; });
        if (ts.isEmpty()) return;
        const double big = ts.last().px;
        const double w = 1.85 * st.stroke * qBound(0.40, 0.34 + big / 70.0, 1.0);
        if (st.lines) {
            g.setPen(st.fast ? QPen(st.main, 2) : inkPen(st.main, w * 2.0));
            g.setBrush(Qt::NoBrush);
            for (const Tuft &t : qAsConst(ts)) strokeLoop(g, t.rim);
        }
        const double sx = dot3(st.sun, pf.right), sy = dot3(st.sun, pf.up);
        const double lit = std::atan2(sy, sx);
        const QPen inner = inkPen(st.sub, qMax(0.7 * st.unit, 1.05 * st.stroke * qBound(0.5, 0.4 + big / 60.0, 1.0)));
        for (const Tuft &t : qAsConst(ts)) {
            const double l = t.p->light;
            g.setPen(Qt::NoPen);
            fillBrush(l < 0.34 ? ToneLeafDark : l < 0.72 ? ToneFoliage : ToneLeafLight, 0.35 + 0.55 * l);
            g.drawPolygon(t.rim);
            endFill();
            if (!st.lines || st.fast || t.px < 7.0 || t.lobe.isEmpty()) continue;
            // meio contorno, do lado da sombra: separa um tufo do outro sem fechar bolinha por bolinha
            g.setPen(inner);
            g.setBrush(Qt::NoBrush);
            const int n = t.lobe.size(), total = t.rim.size();
            const double skip = hashOf(t.p->seed, 7);
            QPolygonF run;
            auto flush = [&]() {
                if (run.size() > 1) strokeLoop(g, run, false);
                run.clear();
            };
            for (int i = 0; i < n; ++i) {
                const double a = 2.0 * M_PI * (i + 0.5) / n;
                double diff = std::abs(std::remainder(a - lit, 2.0 * M_PI));
                if (diff < 1.75 || int(skip * n) == i) {
                    flush();
                    continue;
                }
                const int from = t.lobe[i], to = i + 1 < n ? t.lobe[i + 1] : total;
                for (int k = from; k <= to; ++k) {
                    const QPointF q = t.rim[k % total];
                    if (run.isEmpty() || run.last() != q) run << q;
                }
            }
            flush();
            if (t.px < 20.0 || t.p->style == 2) continue;
            // folhas soltas no miolo
            const int marks = t.px > 60.0 ? 5 : t.px > 34.0 ? 3 : 2;
            for (int m = 0; m < marks; ++m) {
                const double a = lit + M_PI + (hashOf(t.p->seed, m + 60) - 0.5) * 3.6, d = t.p->r * (0.25 + 0.45 * hashOf(t.p->seed, m + 70));
                const double cx = t.c.x + std::cos(a) * d, cy = t.c.y + std::sin(a) * d, q = t.p->r * 0.13;
                auto pt = [&](double x, double y) { return pf.camToScreen(Vec3(cx + x * q, cy + y * q, t.c.z)); };
                if (t.p->style == 1) {
                    g.drawLine(pt(-0.8, 0.9), pt(0.0, -0.6));
                    g.drawLine(pt(0.0, -0.6), pt(0.8, 0.9));
                } else {
                    QPolygonF leaf;
                    leaf << pt(-1.5, 0.15) << pt(-1.05, -0.35) << pt(-0.5, -0.45) << pt(-0.05, 0.05) << pt(0.4, -0.45) << pt(0.95, -0.4) << pt(1.4, 0.15);
                    strokeLoop(g, leaf, false);
                }
            }
        }
    }
};

} // namespace NanquimScene3d

#endif // NANQUIM_GROUP_PAINTER_H
