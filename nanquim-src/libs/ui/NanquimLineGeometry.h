/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_LINE_GEOMETRY_H
#define NANQUIM_LINE_GEOMETRY_H

#include <QHash>
#include <QLineF>
#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <QTransform>
#include <QVector>
#include <QtMath>

#include <algorithm>
#include <functional>

// ---------------------------------------------------------------------------
// A conta da camada de traço: por onde a caneta passou, onde uma linha cruza a
// outra, o que sobra depois da borracha. Só Qt, para dar para testar sozinha
// (testes/traco.cpp).
// ---------------------------------------------------------------------------
namespace NanquimLine
{

inline qreal dot(const QPointF &a, const QPointF &b) { return a.x() * b.x() + a.y() * b.y(); }
inline qreal cross(const QPointF &a, const QPointF &b) { return a.x() * b.y() - a.y() * b.x(); }
inline qreal length(const QPointF &a) { return std::sqrt(dot(a, a)); }
inline QPointF unit(const QPointF &a)
{
    const qreal l = length(a);
    return l > 1e-9 ? a / l : QPointF(1, 0);
}
template <class T> inline T lerp(const T &a, const T &b, qreal t) { return T(a + (b - a) * t); }

/// Um ponto da caneta. As alças são relativas ao ponto; as duas nulas num trecho = reta.
struct Node {
    QPointF p, in, out;
    float pressure = 1, xTilt = 0, yTilt = 0, rotation = 0, tangential = 0, speed = 0;
    double time = 0;
    float width = 1; ///< correção da grossura, por cima do que o pincel faz
    float r = 0;     ///< meia grossura que a tinta teve ali
};

inline Node mix(const Node &a, const Node &b, qreal t)
{
    Node n;
    n.p = lerp(a.p, b.p, t);
    n.pressure = lerp(a.pressure, b.pressure, t);
    n.xTilt = lerp(a.xTilt, b.xTilt, t);
    n.yTilt = lerp(a.yTilt, b.yTilt, t);
    float turn = std::fmod(b.rotation - a.rotation, 360.0f);
    if (turn > 180) turn -= 360;
    if (turn < -180) turn += 360;
    n.rotation = a.rotation + turn * float(t);
    n.tangential = lerp(a.tangential, b.tangential, t);
    n.speed = lerp(a.speed, b.speed, t);
    n.time = lerp(a.time, b.time, t);
    n.width = lerp(a.width, b.width, t);
    n.r = lerp(a.r, b.r, t);
    return n;
}

struct Path {
    QVector<Node> nodes;
    bool shape = false;  ///< forma pronta (retângulo, elipse): vai inteira para o pincel
    bool filled = false; ///< forma com o miolo pintado

    bool isEmpty() const { return nodes.isEmpty(); }
    qreal last() const { return qMax(0, nodes.size() - 1); }
};

/// O caminho em pedacinhos retos. t = número do nó + quanto andou até o seguinte.
struct Sample {
    QPointF p;
    float t = 0, r = 0;
};
using Samples = QVector<Sample>;

inline QPointF bezier(const QPointF &a, const QPointF &b, const QPointF &c, const QPointF &d, qreal t)
{
    const qreal s = 1 - t;
    return a * (s * s * s) + b * (3 * s * s * t) + c * (3 * s * t * t) + d * (t * t * t);
}

inline bool isStraight(const Node &a, const Node &b) { return a.out.isNull() && b.in.isNull(); }

inline qreal segmentLength(const Node &a, const Node &b)
{
    if (isStraight(a, b)) return length(b.p - a.p);
    // entre a corda e o contorno das alças
    return 0.5 * (length(b.p - a.p) + length(a.out) + length(b.p + b.in - a.p - a.out) + length(b.in));
}

inline QPointF pointAt(const Path &path, qreal t)
{
    if (path.nodes.isEmpty()) return QPointF();
    const int i = qBound(0, int(t), qMax(0, path.nodes.size() - 2));
    if (path.nodes.size() == 1) return path.nodes[0].p;
    const Node &a = path.nodes[i], &b = path.nodes[i + 1];
    const qreal u = qBound<qreal>(0, t - i, 1);
    return isStraight(a, b) ? lerp(a.p, b.p, u) : bezier(a.p, a.p + a.out, b.p + b.in, b.p, u);
}

inline Samples flatten(const Path &path, qreal step = 2.0)
{
    Samples out;
    if (path.nodes.isEmpty()) return out;
    out.reserve(path.nodes.size() * 3);
    out << Sample{path.nodes[0].p, 0, path.nodes[0].r};
    for (int i = 0; i + 1 < path.nodes.size(); i++) {
        const Node &a = path.nodes[i], &b = path.nodes[i + 1];
        const bool straight = isStraight(a, b);
        const qreal len = segmentLength(a, b);
        const int n = straight ? 1 + int(len / 32) : qBound(1, int(std::ceil(len / step)), 4000);
        for (int k = 1; k <= n; k++) {
            const qreal u = qreal(k) / n;
            out << Sample{straight ? lerp(a.p, b.p, u) : bezier(a.p, a.p + a.out, b.p + b.in, b.p, u),
                          float(i + u), float(lerp(a.r, b.r, u))};
        }
    }
    return out;
}

inline QRectF boundsOf(const Samples &s, qreal extra = 0)
{
    if (s.isEmpty()) return QRectF();
    qreal l = 1e18, t = 1e18, r = -1e18, b = -1e18;
    for (const Sample &x : s) {
        const qreal m = x.r + extra;
        l = qMin(l, x.p.x() - m);
        t = qMin(t, x.p.y() - m);
        r = qMax(r, x.p.x() + m);
        b = qMax(b, x.p.y() + m);
    }
    return QRectF(QPointF(l, t), QPointF(r, b));
}

/// distância de um ponto a um pedacinho; u diz onde
inline qreal distanceToSegment(const QPointF &p, const QPointF &a, const QPointF &b, qreal *u = nullptr)
{
    const QPointF d = b - a;
    const qreal len2 = dot(d, d);
    const qreal k = len2 > 1e-12 ? qBound<qreal>(0, dot(p - a, d) / len2, 1) : 0;
    if (u) *u = k;
    return length(p - (a + d * k));
}

inline qreal distanceBetween(const QPointF &a, const QPointF &b, const QPointF &c, const QPointF &d)
{
    const qreal s1 = cross(b - a, c - a), s2 = cross(b - a, d - a), s3 = cross(d - c, a - c), s4 = cross(d - c, b - c);
    if (((s1 > 0) != (s2 > 0)) && ((s3 > 0) != (s4 > 0))) return 0;
    return qMin(qMin(distanceToSegment(a, c, d), distanceToSegment(b, c, d)),
                qMin(distanceToSegment(c, a, b), distanceToSegment(d, a, b)));
}

struct Hit {
    qreal distance = 1e18; ///< até o meio da linha
    qreal t = 0;
    qreal r = 0;
    bool valid() const { return distance < 1e17; }
};

/// o lugar da linha mais perto do pedacinho a-b (a ponta da caneta andando)
inline Hit nearest(const Samples &s, const QPointF &a, const QPointF &b)
{
    Hit best;
    if (s.size() == 1) {
        best.distance = distanceToSegment(s[0].p, a, b);
        best.t = s[0].t;
        best.r = s[0].r;
        return best;
    }
    for (int i = 0; i + 1 < s.size(); i++) {
        const qreal d = distanceBetween(s[i].p, s[i + 1].p, a, b);
        if (d < best.distance) {
            best.distance = d;
            // onde, neste pedaço: o ponto mais perto do meio do gesto
            qreal u = 0;
            const QPointF e = s[i + 1].p - s[i].p, f = b - a;
            const qreal den = cross(e, f);
            if (d == 0 && qAbs(den) > 1e-12) u = qBound<qreal>(0, cross(a - s[i].p, f) / den, 1);
            else distanceToSegment(distanceToSegment(a, s[i].p, s[i + 1].p) < distanceToSegment(b, s[i].p, s[i + 1].p) ? a : b,
                                   s[i].p, s[i + 1].p, &u);
            best.t = lerp(s[i].t, s[i + 1].t, u);
            best.r = lerp(s[i].r, s[i + 1].r, u);
        }
    }
    return best;
}
inline Hit nearest(const Samples &s, const QPointF &p) { return nearest(s, p, p); }

// ---------------------------------------------------------------------------
// Cruzamentos
// ---------------------------------------------------------------------------
struct Crossing {
    qreal t = 0;   ///< onde, na linha que está sendo apagada
    QPointF p;
    QPointF dir;   ///< direção da outra linha ali
    qreal r = 0;   ///< meia grossura da outra
    bool corner = false; ///< a outra termina aqui: o encontro é uma quina, não um cruzamento
};

/// pedacinhos de uma linha separados em quadrados, para achar vizinhos sem comparar todos
class Grid
{
public:
    explicit Grid(const Samples &s, qreal cell = 48) : m_s(s), m_cell(cell)
    {
        for (int i = 0; i + 1 < s.size(); i++) {
            each(QRectF(s[i].p, s[i + 1].p).normalized(), [&](qint64 k) { m_cells[k] << i; });
        }
    }
    template <class F> void near_(const QRectF &area, F f) const
    {
        QVector<int> seen;
        each(area, [&](qint64 k) {
            const auto it = m_cells.constFind(k);
            if (it != m_cells.constEnd()) seen += *it;
        });
        std::sort(seen.begin(), seen.end());
        seen.erase(std::unique(seen.begin(), seen.end()), seen.end());
        for (int i : qAsConst(seen)) f(i);
    }

private:
    template <class F> void each(const QRectF &r, F f) const
    {
        const int x0 = qFloor(r.left() / m_cell), x1 = qFloor(r.right() / m_cell);
        const int y0 = qFloor(r.top() / m_cell), y1 = qFloor(r.bottom() / m_cell);
        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) f((qint64(x) << 32) ^ quint32(y));
        }
    }
    const Samples &m_s;
    qreal m_cell;
    QHash<qint64, QVector<int>> m_cells;
};

/// Onde a linha A encontra a linha B. Encostar com a ponta também vale: um fio de cabelo que
/// nasce na borda de outro é um cruzamento para quem está apagando o outro.
inline void addCrossings(const Samples &a, const Grid &grid, const Samples &b, bool same, QVector<Crossing> *out)
{
    if (a.size() < 2 || b.size() < 2) return;
    // a outra acaba logo ali? Então é uma quina
    const auto own = [&](int i, qreal u, qreal r) {
        const QPointF p = lerp(a[i].p, a[i + 1].p, u);
        return qMin(length(b.first().p - p), length(b.last().p - p)) <= qMax<qreal>(1.5, 1.2 * qMax(r, lerp<qreal>(a[i].r, a[i + 1].r, u)));
    };
    // o quanto andou, para uma linha não cruzar com ela mesma no mesmo lugar
    for (int j = 0; j + 1 < b.size(); j++) {
        const QPointF c = b[j].p, d = b[j + 1].p;
        grid.near_(QRectF(c, d).normalized().adjusted(-0.01, -0.01, 0.01, 0.01), [&](int i) {
            if (same && qAbs(i - j) < 2) return;
            const QPointF e = a[i + 1].p - a[i].p, f = d - c;
            const qreal den = cross(e, f);
            if (qAbs(den) < 1e-12) return;
            const qreal u = cross(c - a[i].p, f) / den, v = cross(c - a[i].p, e) / den;
            if (u < 0 || u > 1 || v < 0 || v > 1) return;
            const qreal ta = lerp(a[i].t, a[i + 1].t, u);
            const qreal r = lerp(b[j].r, b[j + 1].r, v);
            if (same) {
                // a volta tem que ser de verdade, não o tremido de um lugar só
                const qreal tb = lerp(b[j].t, b[j + 1].t, v);
                qreal walked = 0;
                const int from = qMin(i, j), to = qMax(i, j);
                for (int k = from; k < to && walked < 4 * r + 4; k++) walked += length(a[k + 1].p - a[k].p);
                if (walked < 4 * r + 4) return;
                *out << Crossing{ta, a[i].p + e * u, unit(f), r, own(i, u, r)} << Crossing{tb, a[i].p + e * u, unit(e), r, own(i, u, r)};
                return;
            }
            *out << Crossing{ta, a[i].p + e * u, unit(f), r, own(i, u, r)};
        });
    }
    if (same) return;
    // as pontas de B que param dentro da tinta de A
    for (int end = 0; end < 2; end++) {
        const Sample &tip = end ? b.last() : b.first();
        const QPointF back = end ? b[b.size() - 2].p : b[1].p;
        Hit best;
        const qreal reach = 64;
        grid.near_(QRectF(tip.p, tip.p).adjusted(-reach, -reach, reach, reach), [&](int i) {
            qreal u = 0;
            const qreal dist = distanceToSegment(tip.p, a[i].p, a[i + 1].p, &u);
            if (dist < best.distance) best = Hit{dist, lerp(a[i].t, a[i + 1].t, u), lerp(a[i].r, a[i + 1].r, u)};
        });
        if (best.valid() && best.distance <= best.r + tip.r + 1.5) {
            bool known = false;
            for (const Crossing &x : qAsConst(*out)) known |= length(x.p - tip.p) <= best.r + tip.r + 3;
            if (!known) *out << Crossing{best.t, tip.p, unit(tip.p - back), tip.r, true};
        }
    }
}

/// O trecho entre os dois cruzamentos em volta de t. Sem cruzamento de um lado, vai até a ponta.
struct Span {
    qreal from = 0, to = 0;
    int first = -1, second = -1; ///< qual cruzamento limita cada lado (-1 = a ponta)
};
inline Span spanAround(const QVector<Crossing> &all, qreal t, qreal end)
{
    Span s{0, end, -1, -1};
    for (int i = 0; i < all.size(); i++) {
        if (all[i].t <= t && (s.first < 0 || all[i].t > s.from)) {
            s.from = all[i].t;
            s.first = i;
        }
        if (all[i].t > t && (s.second < 0 || all[i].t < s.to)) {
            s.to = all[i].t;
            s.second = i;
        }
    }
    return s;
}

// ---------------------------------------------------------------------------
// Cortar
// ---------------------------------------------------------------------------
/// o pedaço do caminho entre dois lugares
inline Path piece(const Path &path, qreal from, qreal to)
{
    Path out;
    out.shape = false;
    const int n = path.nodes.size();
    if (n == 0 || to < from) return out;
    if (n == 1) {
        out.nodes = path.nodes;
        return out;
    }
    from = qBound<qreal>(0, from, n - 1);
    to = qBound<qreal>(0, to, n - 1);
    const int first = qMin(int(from), n - 2), final = qMin(int(std::ceil(to)) - 1, n - 2);
    for (int i = first; i <= qMax(first, final); i++) {
        const Node &a = path.nodes[i], &b = path.nodes[i + 1];
        const qreal u0 = i == first ? from - i : 0, u1 = i >= final ? qBound<qreal>(0, to - i, 1) : 1;
        Node x = mix(a, b, u0), y = mix(a, b, u1);
        if (!isStraight(a, b)) {
            const QPointF p0 = a.p, p1 = a.p + a.out, p2 = b.p + b.in, p3 = b.p;
            const auto slope = [&](qreal t) {
                const qreal s = 1 - t;
                return ((p1 - p0) * (s * s) + (p2 - p1) * (2 * s * t) + (p3 - p2) * (t * t)) * 3;
            };
            x.p = bezier(p0, p1, p2, p3, u0);
            y.p = bezier(p0, p1, p2, p3, u1);
            x.out = slope(u0) * ((u1 - u0) / 3);
            y.in = slope(u1) * (-(u1 - u0) / 3);
        }
        if (out.nodes.isEmpty()) {
            x.in = QPointF();
            out.nodes << x;
        } else {
            out.nodes.last().out = x.out;
        }
        out.nodes << y;
    }
    out.nodes.last().out = QPointF();
    return out;
}

/// Um corte: de que lado da outra linha fica o que foi apagado.
/// O fim novo de uma linha: redondo, como a caneta deixaria. Num cruzamento ele fica escondido embaixo da
/// outra linha, e continua inteiro se um dia a outra sumir. O que passaria da borda de fora dela é aparado.
/// Numa quina (a outra acaba ali) as duas ficam com um canto redondo só.
struct Cut {
    QPointF p;
    QPointF along;   ///< para onde a linha ia
    qreal r = 0;     ///< meia grossura da linha cortada
    qreal round = 0; ///< raio da ponta em volta de p
    QPointF across;  ///< atravessado na outra linha, para o lado que some (nulo = não apara)
    qreal limit = 0; ///< até onde pode ir nessa direção
};

inline Cut makeCut(const Path &path, qreal t, bool goneIsAhead, const Crossing &other)
{
    const qreal step = 0.02;
    Cut cut;
    cut.p = pointAt(path, t);
    cut.along = unit(pointAt(path, qMin<qreal>(path.last(), t + step)) - pointAt(path, qMax<qreal>(0, t - step)));
    if (!goneIsAhead) cut.along = -cut.along;
    const int i = qBound(0, int(t), qMax(0, path.nodes.size() - 2));
    cut.r = path.nodes.size() > 1 ? lerp(path.nodes[i].r, path.nodes[i + 1].r, qBound<qreal>(0, t - i, 1)) : qreal(path.nodes.value(0).r);
    cut.round = other.corner ? qMax(cut.r, other.r) : cut.r;
    if (!other.corner) {
        cut.across = QPointF(-other.dir.y(), other.dir.x());
        qreal c = dot(cut.across, cut.along);
        if (c < 0) {
            cut.across = -cut.across;
            c = -c;
        }
        cut.limit = 0.8 * other.r;
        if (c < 0.35) cut.across = QPointF(); // raspando na outra, aparar comeria um pedaço comprido
    }
    return cut;
}

/// O que sobra de uma linha quando some o trecho em volta de t, entre os dois cruzamentos.
struct Erasure {
    QVector<Path> left;        ///< os pedaços que ficam
    QVector<Samples> keep, gone;
    QVector<Cut> cuts;
};
inline Erasure eraseSpan(const Path &path, const QVector<Crossing> &all, qreal t)
{
    Erasure e;
    const Span s = spanAround(all, t, path.last());
    const auto keepPiece = [&](qreal from, qreal to) {
        const Path p = piece(path, from, to);
        if (length(p.nodes.last().p - p.nodes.first().p) > 0.5 || p.nodes.size() > 3) e.left << p;
    };
    if (s.first >= 0) {
        keepPiece(0, s.from);
        e.cuts << makeCut(path, s.from, true, all[s.first]);
    }
    if (s.second >= 0) {
        keepPiece(s.to, path.last());
        e.cuts << makeCut(path, s.to, false, all[s.second]);
    }
    for (const Path &p : qAsConst(e.left)) e.keep << flatten(p, 3.0);
    e.gone << flatten(piece(path, s.from, s.to), 3.0);
    return e;
}

/// Tira da imagem de um traço a parte que pertence ao trecho apagado, sem encostar no que fica.
class Trimmer
{
public:
    Trimmer(const QVector<Samples> &keep, const QVector<Samples> &gone, const QVector<Cut> &cuts)
        : m_cuts(cuts)
    {
        for (const Samples &s : keep) add(s, true);
        for (const Samples &s : gone) add(s, false);
    }

    /// 0 = o pedaço de imagem não muda; 1 = muda; 2 = some inteiro
    int look(const QRectF &tile) const
    {
        bool gone = false, keep = false;
        for (const Seg &s : m_segs) {
            if (s.box.intersects(tile)) (s.keep ? keep : gone) = true;
        }
        if (!gone) return 0;
        return keep ? 1 : 2;
    }

    void apply(quint8 *alpha, const QPoint &origin, int size) const
    {
        const QRectF tile(origin, QSizeF(size, size));
        QVector<const Seg*> keep, gone;
        for (const Seg &s : m_segs) {
            if (s.box.intersects(tile)) (s.keep ? keep : gone) << &s;
        }
        if (gone.isEmpty()) return;
        for (int y = 0; y < size; y++) {
            quint8 *row = alpha + y * size;
            for (int x = 0; x < size; x++) {
                if (!row[x]) continue;
                const QPointF c(origin.x() + x + 0.5, origin.y() + y + 0.5);
                const qreal dg = best(gone, c, false);
                const qreal dk = best(keep, c, false);
                if (dg > 2.5 && dk <= dg) continue; // nem chega perto do que foi apagado
                // junto de um corte, quem decide é a outra linha
                const Cut *cut = nullptr;
                qreal near2 = 1e18;
                for (const Cut &k : m_cuts) {
                    const QPointF v = c - k.p;
                    const qreal d2 = dot(v, v), reach = 1.7 * qMax(k.r, k.round) + 2.5;
                    if (d2 < near2 && d2 < reach * reach) {
                        near2 = d2;
                        cut = &k;
                    }
                }
                const int a = row[x];
                int left;
                if (cut) {
                    const QPointF v = c - cut->p;
                    qreal stays = qMax(-dot(v, cut->along), cut->round - length(v));
                    if (!cut->across.isNull()) stays = qMin(stays, cut->limit - dot(v, cut->across));
                    left = int(a * qBound<qreal>(0, stays + 0.5, 1) + 0.5);
                    // a mesma linha pode passar por aqui outra vez
                    left = qMax(left, qMin(a, cover(best(keep, c, true))));
                } else {
                    left = dk <= dg ? a : qMin(a, cover(dk));
                }
                row[x] = quint8(left);
            }
        }
    }

private:
    struct Seg {
        QPointF a, b;
        float ra, rb;
        bool keep, nearCut;
        QRectF box;
    };

    void add(const Samples &s, bool keep)
    {
        for (int i = 0; i < qMax(1, s.size() - 1) && !s.isEmpty(); i++) {
            const Sample &x = s[i], &y = s[qMin(i + 1, s.size() - 1)];
            const qreal m = qMax(x.r, y.r) + 3;
            bool nearCut = false;
            if (keep) {
                for (const Cut &k : qAsConst(m_cuts)) nearCut |= distanceToSegment(k.p, x.p, y.p) < 0.6 * k.r + 1.5;
            }
            m_segs << Seg{x.p, y.p, x.r, y.r, keep, nearCut, QRectF(x.p, y.p).normalized().adjusted(-m, -m, m, m)};
        }
    }
    static qreal best(const QVector<const Seg*> &segs, const QPointF &c, bool skipCuts)
    {
        qreal d = 1e9;
        for (const Seg *s : segs) {
            if (skipCuts && s->nearCut) continue;
            qreal u = 0;
            const qreal dist = distanceToSegment(c, s->a, s->b, &u);
            d = qMin(d, dist - lerp<qreal>(s->ra, s->rb, u));
        }
        return d;
    }
    static int cover(qreal d) { return int(255 * qBound<qreal>(0, 0.5 - d, 1) + 0.5); }

    QVector<Cut> m_cuts;
    QVector<Seg> m_segs;
};

/// Mede a grossura que a tinta teve em cada ponto. alphaAt devolve de 0 a 255.
inline void measure(Path *path, const std::function<int(int, int)> &alphaAt, qreal most)
{
    const int n = path->nodes.size();
    QVector<float> r(n, 0);
    for (int i = 0; i < n; i++) {
        const QPointF p = path->nodes[i].p;
        const QPointF along = unit(n > 1 ? path->nodes[qMin(i + 1, n - 1)].p - path->nodes[qMax(i - 1, 0)].p : QPointF(1, 0));
        const QPointF side(-along.y(), along.x());
        qreal reach[2] = {0, 0};
        for (int s = 0; s < 2; s++) {
            const QPointF dir = s ? -side : side;
            for (qreal d = 0; d <= most; d += 0.5) {
                const QPointF q = p + dir * d;
                const int a = alphaAt(qFloor(q.x()), qFloor(q.y()));
                if (a < 110) break;
                reach[s] = d + 0.25;
            }
        }
        r[i] = float((reach[0] + reach[1]) / 2);
    }
    // onde a linha passa por cima dela mesma a medida estoura: vale a dos vizinhos
    for (int i = 0; i < n; i++) {
        QVector<float> around;
        for (int k = qMax(0, i - 4); k <= qMin(n - 1, i + 4); k++) around << r[k];
        std::nth_element(around.begin(), around.begin() + around.size() / 2, around.end());
        const float middle = around[around.size() / 2];
        path->nodes[i].r = qMax(0.5f, qMin(r[i], middle * 1.5f + 0.5f));
    }
}

// ---------------------------------------------------------------------------
// Corrigir
// ---------------------------------------------------------------------------
/// Quebra trechos compridos, para uma reta também poder ser curvada.
inline Path dense(const Path &path, qreal most = 14)
{
    Path out;
    out.filled = path.filled;
    if (path.nodes.size() < 2) return path;
    for (int i = 0; i + 1 < path.nodes.size(); i++) {
        const int parts = qBound(1, int(std::ceil(segmentLength(path.nodes[i], path.nodes[i + 1]) / most)), 2000);
        for (int k = 0; k < parts; k++) {
            const Path one = piece(path, i + qreal(k) / parts, i + qreal(k + 1) / parts);
            if (out.nodes.isEmpty()) {
                out.nodes = one.nodes;
            } else {
                out.nodes.last().out = one.nodes.first().out;
                out.nodes << one.nodes.last();
            }
        }
    }
    return out;
}

inline QVector<qreal> walked(const Path &path)
{
    QVector<qreal> s(path.nodes.size(), 0);
    for (int i = 1; i < s.size(); i++) s[i] = s[i - 1] + segmentLength(path.nodes[i - 1], path.nodes[i]);
    return s;
}

/// Puxa a linha por um ponto. O efeito some até `reach` de cada lado; a ponta fica no lugar,
/// a não ser que seja ela a puxada.
inline Path pull(const Path &path, qreal t, const QPointF &delta, qreal reach)
{
    Path out = path;
    const int n = out.nodes.size();
    if (n == 1) {
        out.nodes[0].p += delta;
        return out;
    }
    const QVector<qreal> s = walked(out);
    const int i = qBound(0, int(t), n - 2);
    const qreal at = lerp(s[i], s[i + 1], qBound<qreal>(0, t - i, 1)), all = s.last();
    const qreal tip = qMin(reach * 0.06, all * 0.06);
    const qreal back = at > tip ? qMin(reach, at) : reach;
    const qreal ahead = all - at > tip ? qMin(reach, all - at) : reach;
    const auto weight = [&](qreal x) {
        const qreal d = x < at ? (at - x) / qMax<qreal>(1e-6, back) : (x - at) / qMax<qreal>(1e-6, ahead);
        return d >= 1 ? 0.0 : 0.5 + 0.5 * std::cos(M_PI * d);
    };
    for (int k = 0; k < n; k++) {
        Node &x = out.nodes[k];
        const qreal w = weight(s[k]);
        if (!x.in.isNull()) x.in += delta * (weight(s[k] - length(x.in)) - w);
        if (!x.out.isNull()) x.out += delta * (weight(s[k] + length(x.out)) - w);
        x.p += delta * w;
    }
    return out;
}

inline qreal brushWeight(const QPointF &p, const QPointF &a, const QPointF &b, qreal radius)
{
    const qreal d = distanceToSegment(p, a, b) / qMax<qreal>(1e-6, radius);
    return d >= 1 ? 0.0 : 0.5 + 0.5 * std::cos(M_PI * d);
}

/// Engrossa (factor > 1) ou afina onde a caneta passa.
inline bool thicken(Path *path, const QPointF &a, const QPointF &b, qreal radius, qreal factor)
{
    bool changed = false;
    for (Node &n : path->nodes) {
        const qreal w = brushWeight(n.p, a, b, radius);
        if (w <= 0) continue;
        const float width = float(qBound<qreal>(0.05, n.width * (1 + (factor - 1) * w), 12));
        n.r *= width / n.width;
        n.width = width;
        changed = true;
    }
    // a grossura muda aos poucos de um ponto para o outro; sem isto, passadas repetidas deixam calombos
    for (int pass = 0; changed && pass < 2; pass++) {
        for (int i = 1; i + 1 < path->nodes.size(); i++) {
            Node &n = path->nodes[i];
            if (brushWeight(n.p, a, b, radius) <= 0) continue;
            const float even = 0.5f * n.width + 0.25f * (path->nodes[i - 1].width + path->nodes[i + 1].width);
            n.r *= even / n.width;
            n.width = even;
        }
    }
    return changed;
}

/// Para onde vai o ponto p quando a caneta empurra de a até b. Quem está bem embaixo dela vai junto; daí
/// até `radius` o efeito some aos poucos. Em passos curtos, para a linha nunca dobrar sobre si mesma.
inline QPointF pushed(QPointF p, const QPointF &a, const QPointF &b, qreal radius, qreal strength)
{
    if (distanceToSegment(p, a, b) >= radius) return p;
    const int steps = qBound(1, int(std::ceil(length(b - a) / qMax<qreal>(0.5, radius * 0.2))), 400);
    const QPointF step = (b - a) / steps;
    for (int k = 0; k < steps; k++) {
        const QPointF c = a + step * k;
        p += step * (strength * brushWeight(p, c, c, radius));
    }
    return p;
}

inline bool samePlace(const Path &a, const Path &b)
{
    if (a.nodes.size() != b.nodes.size()) return false;
    for (int i = 0; i < a.nodes.size(); i++) if (length(a.nodes[i].p - b.nodes[i].p) > 1e-3) return false;
    return true;
}

/// Empurra a linha. `base` é o caminho de antes da correção: onde este ganha pontos novos, ele também
/// ganha, para os dois continuarem ponto a ponto. Falso se a caneta não encostou.
inline bool push(Path *path, Path *base, const QPointF &a, const QPointF &b, qreal radius, qreal strength)
{
    const int n = path->nodes.size();
    if (n == 0 || base->nodes.size() != n || a == b) return false;
    const qreal most = qBound<qreal>(3, radius / 8, 24); // trecho comprido não teria onde curvar
    QVector<int> parts(n, 1);
    bool touched = n == 1 && distanceToSegment(path->nodes[0].p, a, b) < radius, split = false;
    for (int i = 0; i + 1 < n; i++) {
        const qreal len = segmentLength(path->nodes[i], path->nodes[i + 1]);
        const int looks = qBound(2, int(std::ceil(len / (radius * 0.5))), 400);
        bool close = false;
        for (int k = 0; k <= looks && !close; k++) close = distanceToSegment(pointAt(*path, i + qreal(k) / looks), a, b) < radius * 1.1;
        if (!close) continue;
        touched = true;
        parts[i] = qBound(1, int(std::ceil(len / most)), 2000);
        split |= parts[i] > 1;
    }
    if (!touched) return false;
    if (split) {
        const auto finer = [&](const Path &from) {
            Path out = from;
            out.nodes = {from.nodes[0]};
            for (int i = 0; i + 1 < n; i++) {
                if (parts[i] == 1) {
                    out.nodes.last().out = from.nodes[i].out;
                    out.nodes << from.nodes[i + 1];
                    continue;
                }
                for (int k = 0; k < parts[i]; k++) {
                    const Path one = piece(from, i + qreal(k) / parts[i], i + qreal(k + 1) / parts[i]);
                    out.nodes.last().out = one.nodes.first().out;
                    out.nodes << one.nodes.last();
                }
            }
            return out;
        };
        *path = finer(*path);
        *base = finer(*base);
    }
    bool changed = false;
    QVector<Node> &nodes = path->nodes;
    // a reta não tem alças; sem elas viraria uma sequência de quinas
    for (int i = 0; i + 1 < nodes.size(); i++) {
        if (!isStraight(nodes[i], nodes[i + 1]) || nodes[i].p == nodes[i + 1].p) continue;
        if (distanceToSegment(nodes[i].p, a, b) >= radius && distanceToSegment(nodes[i + 1].p, a, b) >= radius) continue;
        nodes[i].out = (nodes[i + 1].p - nodes[i].p) / 3;
        nodes[i + 1].in = -nodes[i].out;
    }
    for (Node &x : nodes) {
        const QPointF p = pushed(x.p, a, b, radius, strength);
        const QPointF in = pushed(x.p + x.in, a, b, radius, strength) - p, out = pushed(x.p + x.out, a, b, radius, strength) - p;
        changed |= length(p - x.p) > 1e-6 || length(in - x.in) > 1e-6 || length(out - x.out) > 1e-6;
        x.p = p;
        x.in = in;
        x.out = out;
    }
    return changed;
}

/// De um ponto em volta da linha de agora para o mesmo lugar em volta da linha de antes: a mesma altura do
/// caminho e o mesmo lado. É assim que o que a borracha comeu acompanha uma linha entortada.
class Counterpart
{
public:
    Counterpart(const Path &now, const Path &before) : m_now(flatten(now, 4))
    {
        for (const Sample &s : qAsConst(m_now)) {
            m_before << pointAt(before, s.t);
            const auto width = [&s](const Path &p) {
                const int i = qBound(0, int(s.t), qMax(0, p.nodes.size() - 2));
                return p.nodes.size() < 2 ? qreal(p.nodes.value(0).width)
                                          : lerp<qreal>(p.nodes[i].width, p.nodes[i + 1].width, qBound<qreal>(0, s.t - i, 1));
            };
            m_scale << width(before) / qMax<qreal>(0.01, width(now));
        }
    }
    /// os trechos que podem ser o mais perto de algum ponto de `area`
    QVector<int> around(const QRectF &area) const
    {
        QVector<int> out;
        qreal best = 1e18;
        const QPointF c = area.center();
        const qreal half = length(area.bottomRight() - c);
        QVector<qreal> d(m_now.size());
        for (int i = 0; i + 1 < m_now.size(); i++) {
            d[i] = distanceToSegment(c, m_now[i].p, m_now[i + 1].p);
            best = qMin(best, d[i]);
        }
        for (int i = 0; i + 1 < m_now.size(); i++) if (d[i] <= best + 2 * half) out << i;
        return out;
    }
    QPointF back(const QPointF &p, const QVector<int> &among) const
    {
        if (m_now.size() < 2) return m_now.isEmpty() ? p : p - m_now[0].p + m_before[0];
        qreal best = 1e18, u = 0;
        int at = 0;
        for (int i : among) {
            const QPointF e = m_now[i + 1].p - m_now[i].p;
            const qreal k = qBound<qreal>(0, dot(p - m_now[i].p, e) / qMax<qreal>(1e-12, dot(e, e)), 1);
            const qreal d = length(p - m_now[i].p - e * k);
            if (d >= best) continue;
            best = d;
            u = k;
            at = i;
        }
        const QPointF along = unit(m_now[at + 1].p - m_now[at].p), v = p - lerp(m_now[at].p, m_now[at + 1].p, u);
        const QPointF old = m_before[at + 1] - m_before[at], was = length(old) > 1e-9 ? unit(old) : along;
        const qreal scale = lerp(m_scale[at], m_scale[at + 1], u);
        return lerp(m_before[at], m_before[at + 1], u) + (was * dot(v, along) + QPointF(-was.y(), was.x()) * cross(along, v)) * scale;
    }

private:
    Samples m_now;
    QVector<QPointF> m_before;
    QVector<qreal> m_scale;
};

/// alças que deixam a passagem macia em cada ponto, a partir dos vizinhos
inline void soften(Path *path, int i)
{
    const int n = path->nodes.size();
    Node &x = path->nodes[i];
    if (i == 0 || i == n - 1) {
        const Node &y = path->nodes[i == 0 ? qMin(1, n - 1) : n - 2];
        const QPointF third = (y.p - x.p) / 3;
        (i == 0 ? x.out : x.in) = third;
        return;
    }
    const QPointF before = path->nodes[i - 1].p, after = path->nodes[i + 1].p;
    const QPointF along = unit(after - before);
    x.in = along * (-length(x.p - before) / 3);
    x.out = along * (length(after - x.p) / 3);
}

/// Tira o tremido onde a caneta passa. As pontas ficam no lugar.
inline bool smooth(Path *path, const QPointF &a, const QPointF &b, qreal radius, qreal strength)
{
    const int n = path->nodes.size();
    if (n < 3) return false;
    const QVector<Node> old = path->nodes;
    const QVector<qreal> s = walked(*path);
    // a média de um trecho em volta do ponto i, medido andando pela linha. Perto da ponta o trecho
    // encurta, e ela fica no lugar. Cada ponto vale pelo pedaço de linha que representa.
    struct Mean { QPointF p; qreal width = 0, pressure = 0; };
    const auto mean = [&](int i, const std::function<Mean(int)> &at) {
        const qreal reach = qMin(radius * 0.5, qMin(s[i] - s[0], s[n - 1] - s[i])) + 1e-6;
        Mean sum;
        qreal all = 0;
        const auto add = [&](int k) {
            const qreal d = qAbs(s[k] - s[i]);
            if (d >= reach) return false;
            const qreal m = (1 - d / reach) * (s[qMin(k + 1, n - 1)] - s[qMax(k - 1, 0)]);
            const Mean v = at(k);
            sum.p += v.p * m;
            sum.width += v.width * m;
            sum.pressure += v.pressure * m;
            all += m;
            return true;
        };
        for (int k = i; k >= 0 && add(k); k--) {}
        for (int k = i + 1; k < n && add(k); k++) {}
        if (all <= 1e-9) return at(i);
        sum.p /= all;
        sum.width /= all;
        sum.pressure /= all;
        return sum;
    };
    // quanto cada ponto sairia do lugar com a média simples
    QVector<Mean> moved(n);
    for (int i = 1; i < n - 1; i++) {
        if (brushWeight(old[i].p, a, b, radius * 1.6) <= 0) continue;
        const Mean m = mean(i, [&](int k) { return Mean{old[k].p, old[k].width, old[k].pressure}; });
        moved[i] = Mean{m.p - old[i].p, m.width - old[i].width, m.pressure - old[i].pressure};
    }
    bool changed = false;
    QVector<bool> touched(n, false);
    for (int i = 1; i < n - 1; i++) {
        const qreal w = brushWeight(old[i].p, a, b, radius) * strength;
        if (w <= 0) continue;
        // a parte que os vizinhos também andam é a curva do desenho, não o tremido: essa fica
        const Mean curve = mean(i, [&](int k) { return moved[k]; });
        Node &x = path->nodes[i];
        x.p = old[i].p + (moved[i].p - curve.p) * w;
        x.width = float(qMax<qreal>(0.02, old[i].width + (moved[i].width - curve.width) * w));
        x.pressure = float(qBound<qreal>(0, old[i].pressure + (moved[i].pressure - curve.pressure) * w, 1));
        touched[i] = changed = true;
    }
    if (!changed) return false;
    for (int i = 0; i < n; i++) {
        if (touched[i] || (i && touched[i - 1]) || (i + 1 < n && touched[i + 1])) soften(path, i);
    }
    return true;
}

inline Path reversed(const Path &path)
{
    Path out = path;
    std::reverse(out.nodes.begin(), out.nodes.end());
    const double from = path.nodes.isEmpty() ? 0 : path.nodes.first().time, to = path.nodes.isEmpty() ? 0 : path.nodes.last().time;
    for (Node &n : out.nodes) {
        std::swap(n.in, n.out);
        n.time = from + to - n.time;
    }
    return out;
}

/// Liga o fim de A ao começo de B com uma curva que segue a direção das duas pontas.
inline Path join(const Path &a, const Path &b)
{
    Path out = a;
    out.shape = out.filled = false;
    if (a.nodes.isEmpty() || b.nodes.isEmpty()) return a.nodes.isEmpty() ? b : a;
    Node &end = out.nodes.last();
    const Node &start = b.nodes.first();
    const qreal gap = length(start.p - end.p);
    const auto tangent = [](const Path &p, bool atEnd) {
        const Samples s = flatten(p, 1.5);
        if (s.size() < 2) return QPointF();
        const int n = s.size(), k = qMin(n - 1, 4);
        return atEnd ? unit(s[n - 1].p - s[n - 1 - k].p) : unit(s[k].p - s[0].p);
    };
    const QPointF ta = tangent(a, true), tb = tangent(b, false);
    const double shift = end.time + qMax<double>(1, gap) - start.time;
    if (gap < 0.75) {
        end.out = start.out;
        for (int i = 1; i < b.nodes.size(); i++) {
            out.nodes << b.nodes[i];
            out.nodes.last().time += shift;
        }
        return out;
    }
    // as pontas costumam terminar fininhas; a emenda não pode sumir
    const int na = a.nodes.size();
    const float pa = a.nodes[qMax(0, na - 6)].pressure, pb = b.nodes[qMin(b.nodes.size() - 1, 5)].pressure;
    const float least = 0.75f * qMin(pa, pb);
    for (int i = qMax(0, na - 6); i < na; i++) out.nodes[i].pressure = qMax(out.nodes[i].pressure, least);
    end.out = ta * (gap / 3);
    for (int i = 0; i < b.nodes.size(); i++) {
        Node n = b.nodes[i];
        n.time += shift;
        if (i < 6) n.pressure = qMax(n.pressure, least);
        if (i == 0) n.in = tb * (-gap / 3);
        out.nodes << n;
    }
    out = dense(out, 14);
    return out;
}

inline Path mapped(const Path &path, const QTransform &t)
{
    Path out = path;
    const float k = float(std::sqrt(qAbs(t.m11() * t.m22() - t.m12() * t.m21())));
    const QPointF zero = t.map(QPointF());
    for (Node &n : out.nodes) {
        n.p = t.map(n.p);
        if (!n.in.isNull()) n.in = t.map(n.in) - zero;
        if (!n.out.isNull()) n.out = t.map(n.out) - zero;
        n.width *= k;
        n.r *= k;
    }
    return out;
}

/// Os poucos pontos que contam a forma da linha, para mostrar como alças.
inline QVector<qreal> keyPoints(const Samples &s, qreal tolerance)
{
    QVector<int> keep;
    if (s.isEmpty()) return {};
    QVector<QPair<int, int>> todo{{0, s.size() - 1}};
    keep << 0 << s.size() - 1;
    while (!todo.isEmpty()) {
        const auto x = todo.takeLast();
        qreal far_ = 0;
        int at = -1;
        for (int i = x.first + 1; i < x.second; i++) {
            const qreal d = distanceToSegment(s[i].p, s[x.first].p, s[x.second].p);
            if (d > far_) {
                far_ = d;
                at = i;
            }
        }
        if (at < 0 || far_ < tolerance) continue;
        keep << at;
        todo << qMakePair(x.first, at) << qMakePair(at, x.second);
    }
    std::sort(keep.begin(), keep.end());
    keep.erase(std::unique(keep.begin(), keep.end()), keep.end());
    QVector<qreal> t;
    for (int i : qAsConst(keep)) t << s[i].t;
    return t;
}

/// Caminho de uma forma pronta (retângulo, elipse, polígono)
inline QVector<Path> fromPainterPath(const QPainterPath &source)
{
    QVector<Path> out;
    for (int i = 0; i < source.elementCount(); i++) {
        const QPainterPath::Element e = source.elementAt(i);
        Node n;
        if (e.type == QPainterPath::MoveToElement) {
            out << Path();
            out.last().shape = true;
            n.p = e;
            out.last().nodes << n;
        } else if (e.type == QPainterPath::LineToElement && !out.isEmpty()) {
            n.p = e;
            n.time = out.last().nodes.size() * 10;
            out.last().nodes << n;
        } else if (e.type == QPainterPath::CurveToElement && !out.isEmpty() && i + 2 < source.elementCount()) {
            const QPointF c1 = e, c2 = source.elementAt(i + 1), p = source.elementAt(i + 2);
            out.last().nodes.last().out = c1 - out.last().nodes.last().p;
            n.p = p;
            n.in = c2 - p;
            n.time = out.last().nodes.size() * 10;
            out.last().nodes << n;
            i += 2;
        }
    }
    return out;
}

inline QPainterPath toPainterPath(const Path &path)
{
    QPainterPath out;
    if (path.nodes.isEmpty()) return out;
    out.moveTo(path.nodes[0].p);
    for (int i = 0; i + 1 < path.nodes.size(); i++) {
        const Node &a = path.nodes[i], &b = path.nodes[i + 1];
        if (isStraight(a, b)) out.lineTo(b.p);
        else out.cubicTo(a.p + a.out, b.p + b.in, b.p);
    }
    return out;
}

} // namespace NanquimLine

#endif // NANQUIM_LINE_GEOMETRY_H
