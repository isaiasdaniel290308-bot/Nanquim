/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_FRAME_GEOMETRY_H
#define NANQUIM_FRAME_GEOMETRY_H

// ---------------------------------------------------------------------------
// Requadros livres: a geometria. Um quadro é um polígono em pixels da página.
// Só depende do Qt, para o teste (testes/requadros.cpp) rodar sem o Krita.
// ---------------------------------------------------------------------------

#include <QLineF>
#include <QPainterPath>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QVector>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace NanquimFrame
{

using Polygon = QVector<QPointF>;   // sem repetir o primeiro ponto no fim

inline qreal dot(const QPointF &a, const QPointF &b) { return a.x() * b.x() + a.y() * b.y(); }
inline qreal cross(const QPointF &a, const QPointF &b) { return a.x() * b.y() - a.y() * b.x(); }
inline qreal length(const QPointF &v) { return std::hypot(v.x(), v.y()); }
inline QPointF unit(const QPointF &v) { const qreal l = length(v); return l > 0 ? v / l : QPointF(); }

inline qreal signedArea(const Polygon &p)
{
    qreal a = 0;
    for (int i = 0; i < p.size(); i++) a += cross(p[i], p[(i + 1) % p.size()]);
    return a / 2;
}
inline qreal area(const Polygon &p) { return std::abs(signedArea(p)); }

inline QRectF bounds(const Polygon &p) { return QPolygonF(p).boundingRect(); }
inline bool contains(const Polygon &p, const QPointF &pt) { return QPolygonF(p).containsPoint(pt, Qt::WindingFill); }

inline Polygon rectPolygon(const QRectF &r)
{
    return {r.topLeft(), r.topRight(), r.bottomRight(), r.bottomLeft()};
}

// tira pontos repetidos e os que estão no meio de uma reta
inline Polygon cleaned(const Polygon &in, qreal tolerance = 0.05)
{
    Polygon p;
    for (const QPointF &q : in) {
        if (p.isEmpty() || length(q - p.last()) > tolerance) p << q;
    }
    while (p.size() > 1 && length(p.first() - p.last()) <= tolerance) p.removeLast();
    Polygon out;
    for (int i = 0; i < p.size(); i++) {
        const QPointF a = out.isEmpty() ? p.last() : out.last(), b = p[i], c = p[(i + 1) % p.size()];
        const qreal base = length(c - a);
        const bool straight = base > 0 && std::abs(cross(c - a, b - a)) / base <= tolerance && dot(b - a, c - b) > 0;
        if (!straight) out << b;
    }
    return out.size() >= 3 ? out : p;
}

// ---- curvas ----------------------------------------------------------------
// Quadro desenhado à mão tem muitos pontos perto um do outro. O ponto é de
// curva quando vira pouco e os dois lados são curtos; senão é canto.
inline bool isCurvePoint(const Polygon &p, int i, qreal perimeter)
{
    const QPointF a = p[(i + p.size() - 1) % p.size()], b = p[i], c = p[(i + 1) % p.size()];
    if (length(b - a) > perimeter * 0.05 || length(c - b) > perimeter * 0.05) return false;
    return dot(unit(b - a), unit(c - b)) > std::cos(qDegreesToRadians(35.0));
}

inline qreal perimeterOf(const Polygon &p)
{
    qreal t = 0;
    for (int i = 0; i < p.size(); i++) t += length(p[(i + 1) % p.size()] - p[i]);
    return t;
}

inline QVector<int> corners(const Polygon &p)
{
    const qreal per = perimeterOf(p);
    QVector<int> out;
    for (int i = 0; i < p.size(); i++) {
        if (!isCurvePoint(p, i, per)) out << i;
    }
    return out;
}

/// o contorno para desenhar: cantos vivos, e curva lisa onde a mão curvou
inline QPainterPath outline(const Polygon &p)
{
    QPainterPath path;
    const int n = p.size();
    if (n < 3) return path;
    const qreal per = perimeterOf(p);
    QVector<bool> curve(n);
    for (int i = 0; i < n; i++) curve[i] = isCurvePoint(p, i, per);
    auto mid = [&](int i) { return (p[i] + p[(i + 1) % n]) / 2; };
    path.moveTo(curve[0] ? mid(n - 1) : p[0]);
    for (int i = 0; i < n; i++) {
        if (curve[i]) path.quadTo(p[i], mid(i));
        else path.lineTo(p[i]);
    }
    path.closeSubpath();
    return path;
}

/// traço da mão vira um quadro fechado e liso
inline Polygon fromHand(const Polygon &raw)
{
    Polygon p = cleaned(raw, 1.0);
    if (p.size() < 6) return Polygon();
    for (int pass = 0; pass < 4; pass++) {
        const Polygon q = p;
        const int n = q.size();
        for (int i = 0; i < n; i++) p[i] = (q[(i + n - 1) % n] + q[i] * 2 + q[(i + 1) % n]) / 4;
    }
    // pontos a distâncias iguais
    const qreal per = perimeterOf(p);
    const int count = 64;
    Polygon out;
    int k = 0;
    qreal walked = 0;
    for (int i = 0; i < count; i++) {
        const qreal want = per * i / count;
        while (k < p.size() - 1 && walked + length(p[(k + 1) % p.size()] - p[k]) < want) {
            walked += length(p[(k + 1) % p.size()] - p[k]);
            k++;
        }
        const QPointF a = p[k], b = p[(k + 1) % p.size()];
        const qreal seg = length(b - a);
        out << a + (b - a) * (seg > 0 ? qBound(0.0, (want - walked) / seg, 1.0) : 0.0);
    }
    return out;
}

// ---- medidas da página -------------------------------------------------------
struct Gutter {
    qreal columns {0};  // entre quadros lado a lado
    qreal rows {0};     // entre faixas
    /// calha de um corte nesta direção: deitado separa faixas, em pé separa colunas
    qreal along(const QPointF &direction) const
    {
        const QPointF u = unit(direction);
        return rows * std::abs(u.x()) + columns * std::abs(u.y());
    }
    qreal largest() const { return qMax(columns, rows); }
};

// ---- corte --------------------------------------------------------------------

// ajusta o risco ao ângulo certo mais perto: deitado, em pé, ou paralelo a uma
// borda que já existe. Gira em volta do começo.
inline QLineF straightened(const QLineF &line, const QVector<Polygon> &frames, qreal degrees = 5.0)
{
    const QPointF v = line.p2() - line.p1();
    const qreal len = length(v);
    if (len < 1) return line;
    const QPointF u = v / len;
    QVector<QPointF> dirs = {QPointF(1, 0), QPointF(0, 1)};
    for (const Polygon &f : frames) {
        const qreal per = perimeterOf(f);
        for (int i = 0; i < f.size(); i++) {
            const QPointF e = f[(i + 1) % f.size()] - f[i];
            if (length(e) > per * 0.08) dirs << unit(e);
        }
    }
    qreal best = std::sin(qDegreesToRadians(degrees));
    QPointF pick;
    for (int i = 0; i < dirs.size(); i++) {
        // deitado e em pé ganham empate com as bordas inclinadas
        const qreal off = std::abs(cross(u, dirs[i])) + (i < 2 ? 0.0 : 0.01);
        if (off < best) { best = off; pick = dirs[i]; }
    }
    if (pick.isNull()) return line;
    if (dot(pick, u) < 0) pick = -pick;
    return QLineF(line.p1(), line.p1() + pick * len);
}

// quanto do quadro o risco atravessa (0 a 1); o risco não precisa sair dos dois lados
inline qreal crossing(const Polygon &frame, const QLineF &line)
{
    const QPointF o = line.p1(), v = line.p2() - line.p1();
    const qreal len = length(v);
    if (len < 1) return 0;
    const QPointF u = v / len;
    QVector<qreal> ts;
    for (int i = 0; i < frame.size(); i++) {
        const QPointF a = frame[i], e = frame[(i + 1) % frame.size()] - a;
        const qreal d = cross(u, e);
        if (std::abs(d) < 1e-9) continue;
        const qreal s = cross(u, o - a) / cross(u, e);
        if (s < 0 || s >= 1) continue;
        ts << dot(a + e * s - o, u);
    }
    std::sort(ts.begin(), ts.end());
    qreal chord = 0, covered = 0;
    for (int i = 0; i + 1 < ts.size(); i += 2) {
        chord += ts[i + 1] - ts[i];
        covered += qMax(0.0, qMin(ts[i + 1], len) - qMax(ts[i], 0.0));
    }
    return chord > 0 ? covered / chord : 0;
}

// O Qt devolve os braços de um quadro em U como um polígono só, ligados por um
// fio em cima do corte. Aqui cada braço vira o seu quadro.
inline QVector<Polygon> splitArms(const Polygon &p, const QPointF &origin, const QPointF &u, const QPointF &normal)
{
    const int n = p.size();
    auto onLine = [&](int i) { return std::abs(dot(p[i % n] - origin, normal)) < 0.1; };
    int start = 0;
    while (start < n && !(onLine(start) && !onLine(start + 1))) start++;
    if (start == n) return {p};
    QVector<Polygon> arms;
    Polygon arm;
    for (int k = 0; k <= n; k++) {
        const int i = (start + k) % n;
        if (!onLine(i)) { arm << p[i]; continue; }
        if (!arm.isEmpty() && arm.size() > 1) { arm << p[i]; arms << arm; }
        arm = {p[i]};
    }
    if (arms.size() < 2) return {p};
    for (int a = 0; a < arms.size(); a++) for (int b = a + 1; b < arms.size(); b++) {
        const qreal a1 = dot(arms[a].first(), u), a2 = dot(arms[a].last(), u);
        const qreal b1 = dot(arms[b].first(), u), b2 = dot(arms[b].last(), u);
        if (qMin(qMax(a1, a2), qMax(b1, b2)) - qMax(qMin(a1, a2), qMin(b1, b2)) > 0.1) return {p};  // um dentro do outro
    }
    return arms;
}

inline QVector<Polygon> clipped(const Polygon &frame, const QPointF &origin, const QPointF &u, const QPointF &normal, qreal reach)
{
    QPainterPath half, path;
    half.addPolygon(QPolygonF({origin - u * reach, origin + u * reach, origin + u * reach + normal * reach,
                               origin - u * reach + normal * reach, origin - u * reach}));
    path.addPolygon(QPolygonF(frame));
    path.closeSubpath();
    QVector<Polygon> out;
    const QList<QPolygonF> parts = path.intersected(half).toSubpathPolygons();
    for (const QPolygonF &part : parts) {
        const Polygon p = cleaned(part);
        if (p.size() < 3) continue;
        for (const Polygon &arm : splitArms(p, origin, u, normal)) {
            const Polygon q = cleaned(arm);
            if (q.size() >= 3) out << q;
        }
    }
    return out;
}

/// divide o quadro pelo risco e abre a calha no meio; vazio se o risco não o atravessa
inline QVector<Polygon> cut(const Polygon &frame, const QLineF &line, qreal gutter)
{
    if (crossing(frame, line) < 0.6) return {};
    const QPointF u = unit(line.p2() - line.p1()), n(-u.y(), u.x());
    const QRectF box = bounds(frame);
    const qreal reach = 4 * (box.width() + box.height()) + length(line.p1() - box.center());
    const qreal least = area(frame) * 0.01;
    QVector<Polygon> out;
    for (const qreal side : {-1.0, 1.0}) {
        for (const Polygon &p : clipped(frame, line.p1() + n * (side * gutter / 2), u, n * side, reach)) {
            if (area(p) > least) out << p;
        }
    }
    return out.size() >= 2 ? out : QVector<Polygon>();
}

// ---- ajuste ---------------------------------------------------------------------
struct Grip {
    enum Kind { None, Corner, Edge, Whole } kind {None};
    int frame {-1};
    int index {-1};   // ponto (Corner) ou lado que começa nele (Edge)
    explicit operator bool() const { return kind != None; }
};

inline qreal distanceToSegment(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const QPointF e = b - a;
    const qreal l2 = dot(e, e);
    const qreal t = l2 > 0 ? qBound(0.0, dot(p - a, e) / l2, 1.0) : 0.0;
    return length(p - (a + e * t));
}

/// o que está debaixo da caneta: canto, borda ou o quadro inteiro
inline Grip gripAt(const QVector<Polygon> &frames, const QPointF &p, qreal cornerReach, qreal edgeReach)
{
    Grip best;
    qreal dist = cornerReach;
    for (int f = 0; f < frames.size(); f++) {
        for (int i : corners(frames[f])) {
            const qreal d = length(frames[f][i] - p);
            if (d < dist) { dist = d; best.kind = Grip::Corner; best.frame = f; best.index = i; }
        }
    }
    if (best) return best;
    dist = edgeReach;
    for (int f = 0; f < frames.size(); f++) {
        const qreal per = perimeterOf(frames[f]);
        for (int i = 0; i < frames[f].size(); i++) {
            const QPointF a = frames[f][i], b = frames[f][(i + 1) % frames[f].size()];
            if (length(b - a) < per * 0.05) continue;
            const qreal d = distanceToSegment(p, a, b);
            if (d < dist) { dist = d; best.kind = Grip::Edge; best.frame = f; best.index = i; }
        }
    }
    if (best) return best;
    for (int f = frames.size() - 1; f >= 0; f--) {
        if (contains(frames[f], p)) { best.kind = Grip::Whole; best.frame = f; best.index = 0; return best; }
    }
    return best;
}

/// anda com um lado, deslizando nos dois lados vizinhos: eles não mudam de ângulo
inline Polygon withMovedEdge(const Polygon &p, int i, qreal offset)
{
    const int n = p.size();
    const int j = (i + 1) % n;
    const QPointF a = p[i], b = p[j], u = unit(b - a), normal(-u.y(), u.x());
    const QPointF before = p[(i + n - 1) % n], after = p[(j + 1) % n];
    auto slide = [&](const QPointF &from, const QPointF &neighbour) {
        const QPointF d = from - neighbour;
        const qreal along = dot(d, normal);
        // vizinho quase paralelo: sai em linha reta
        if (std::abs(along) < 0.2 * length(d)) return from + normal * offset;
        return from + d * (offset / along);
    };
    Polygon out = p;
    out[i] = slide(a, before);
    out[j] = slide(b, after);
    return out;
}

/// põe um lado em cima de outra reta; os vizinhos só esticam ou encolhem
inline Polygon withEdgeOn(const Polygon &p, int i, const QPointF &origin, const QPointF &u)
{
    const int n = p.size();
    const int j = (i + 1) % n;
    auto meet = [&](const QPointF &from, const QPointF &neighbour) {
        const QPointF d = unit(from - neighbour);
        const qreal c = cross(d, u);
        if (std::abs(c) < 0.2) return origin + u * dot(from - origin, u);  // quase paralelo: o ponto mais perto
        return from + d * (cross(origin - from, u) / c);
    };
    Polygon out = p;
    out[i] = meet(p[i], p[(i + n - 1) % n]);
    out[j] = meet(p[j], p[(j + 1) % n]);
    return out;
}

/**
 * Os lados que formam a mesma calha: os que olham para este do outro lado, os
 * que olham para eles, e assim por diante. Numa página em grade, a calha
 * inteira anda junto, mesmo quando os cortes de cima e de baixo não se alinham.
 */
inline QVector<Grip> gutterEdges(const QVector<Polygon> &frames, const Grip &edge, qreal gutter)
{
    auto ends = [&](const Grip &g) {
        const Polygon &p = frames[g.frame];
        return QLineF(p[g.index], p[(g.index + 1) % p.size()]);
    };
    QVector<Grip> found = {edge};
    for (int k = 0; k < found.size(); k++) {
        const QLineF from = ends(found[k]);
        const QPointF a = from.p1(), u = unit(from.p2() - a), n(-u.y(), u.x());
        const qreal len = from.length();
        const qreal outward = signedArea(frames[found[k].frame]) > 0 ? -1.0 : 1.0;   // o lado de fora do quadro
        for (int f = 0; f < frames.size(); f++) {
            if (std::any_of(found.constBegin(), found.constEnd(), [f](const Grip &g) { return g.frame == f; })) continue;
            const Polygon &q = frames[f];
            for (int i = 0; i < q.size(); i++) {
                const QPointF c = q[i], d = q[(i + 1) % q.size()];
                if (length(d - c) < 1 || std::abs(cross(u, unit(d - c))) > 0.05) continue;
                const qreal gap = dot((c + d) / 2 - a, n) * outward;
                if (gap < -1 || gap > gutter * 1.6 + 1) continue;
                const qreal t1 = dot(c - a, u), t2 = dot(d - a, u);
                const qreal shared = qMin(qMax(t1, t2), len) - qMax(qMin(t1, t2), 0.0);
                if (shared < 0.02 * qMin(len, std::abs(t2 - t1))) continue;
                Grip g;
                g.kind = Grip::Edge; g.frame = f; g.index = i;
                found << g;
                break;
            }
        }
    }
    found.removeFirst();
    return found;
}

inline bool isSimple(const Polygon &p)
{
    const int n = p.size();
    if (n < 3) return false;
    auto side = [](const QPointF &a, const QPointF &b, const QPointF &c) { return cross(b - a, c - a); };
    for (int i = 0; i < n; i++) for (int j = i + 2; j < n; j++) {
        if (i == 0 && j == n - 1) continue;
        const QPointF a = p[i], b = p[(i + 1) % n], c = p[j], d = p[(j + 1) % n];
        if (side(a, b, c) * side(a, b, d) < 0 && side(c, d, a) * side(c, d, b) < 0) return false;
    }
    return true;
}

/// aplica o arrasto. linked: o vizinho do outro lado da calha acompanha.
/// Devolve os quadros como estavam se algum ficaria torcido ou sumiria.
inline QVector<Polygon> dragged(const QVector<Polygon> &frames, const Grip &grip, const QPointF &delta,
                                qreal gutter, bool linked)
{
    QVector<Polygon> out = frames;
    if (!grip) return out;
    QVector<int> touched = {grip.frame};
    const Polygon &p = frames[grip.frame];
    if (grip.kind == Grip::Whole) {
        for (QPointF &q : out[grip.frame]) q += delta;
        return out;
    }
    if (grip.kind == Grip::Corner) {
        // cada um dos dois lados do canto gira em volta da outra ponta da calha
        // dele, e a calha inteira gira junto, com a mesma largura
        const int n = p.size();
        const QPointF corner = p[grip.index], target = corner + delta;
        for (const int side : {(grip.index + n - 1) % n, grip.index}) {
            Grip edge;
            edge.kind = Grip::Edge; edge.frame = grip.frame; edge.index = side;
            const QPointF other = side == grip.index ? p[(side + 1) % n] : p[side];
            const QPointF u = unit(corner - other), normal(-u.y(), u.x());
            QVector<Grip> group = {edge};
            if (linked) group += gutterEdges(frames, edge, gutter);
            qreal start = 0;
            for (const Grip &g : group) {
                const Polygon &q = frames[g.frame];
                start = qMin(start, qMin(dot(q[g.index] - other, u), dot(q[(g.index + 1) % q.size()] - other, u)));
            }
            const QPointF pivot = other + u * start, turned = unit(target - pivot), across(-turned.y(), turned.x());
            for (const Grip &g : group) {
                const qreal offset = dot(frames[g.frame][g.index] - other, normal);
                out[g.frame] = withEdgeOn(out[g.frame], g.index, pivot + across * offset, turned);
                touched << g.frame;
            }
        }
    } else {
        const QPointF a = p[grip.index], b = p[(grip.index + 1) % p.size()], u = unit(b - a), n(-u.y(), u.x());
        const qreal offset = dot(delta, n);
        out[grip.frame] = withMovedEdge(p, grip.index, offset);
        if (linked) {
            const QVector<Grip> facing = gutterEdges(frames, grip, gutter);
            for (const Grip &g : facing) {
                const Polygon &q = frames[g.frame];
                const QPointF v = unit(q[(g.index + 1) % q.size()] - q[g.index]);
                out[g.frame] = withMovedEdge(q, g.index, dot(u, v) > 0 ? offset : -offset);
                touched << g.frame;
            }
        }
    }
    for (int f : touched) {
        if (!isSimple(out[f]) || area(out[f]) < area(frames[f]) * 0.02
                || (signedArea(out[f]) > 0) != (signedArea(frames[f]) > 0)) return frames;
    }
    return out;
}

// ---- encaixe ----------------------------------------------------------------------
/// puxa o ponto para a margem, para as bordas dos outros quadros e para a calha ao lado delas
inline QPointF snapped(const QPointF &p, const QVector<Polygon> &frames, const QRectF &inner,
                       const Gutter &gutter, qreal reach, int skipFrame = -1)
{
    QVector<qreal> xs = {inner.left(), inner.right()}, ys = {inner.top(), inner.bottom()};
    for (int f = 0; f < frames.size(); f++) {
        if (f == skipFrame) continue;
        const Polygon &q = frames[f];
        for (int i = 0; i < q.size(); i++) {
            const QPointF a = q[i], b = q[(i + 1) % q.size()];
            if (length(b - a) < 4) continue;
            if (std::abs(a.x() - b.x()) < 0.5) xs << a.x() << a.x() - gutter.columns << a.x() + gutter.columns;
            if (std::abs(a.y() - b.y()) < 0.5) ys << a.y() << a.y() - gutter.rows << a.y() + gutter.rows;
        }
    }
    auto pull = [reach](qreal v, const QVector<qreal> &to) {
        qreal best = reach, out = v;
        for (qreal t : to) {
            if (std::abs(t - v) < best) { best = std::abs(t - v); out = t; }
        }
        return out;
    };
    return QPointF(pull(p.x(), xs), pull(p.y(), ys));
}

/// tudo o que fica fora dos quadros, para tapar a arte que passa da borda
inline QPainterPath outside(const QRectF &page, const QVector<Polygon> &frames)
{
    QPainterPath path;
    path.addRect(page);
    for (const Polygon &f : frames) path = path.subtracted(outline(f));
    return path;
}

} // namespace NanquimFrame

#endif // NANQUIM_FRAME_GEOMETRY_H
