/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_BALLOON_SHAPES_H
#define NANQUIM_BALLOON_SHAPES_H

// ---------------------------------------------------------------------------
// Balão: as formas e a conta que junta uma forma nova com o que já existe.
// Só depende do Qt, para o teste (testes/balao.cpp) rodar sem o Krita.
//
// Um balão tem duas camadas: Linha (a tinta) e Fundo (o miolo). A forma nova
// traz a tinta dela (os toques do pincel) e o miolo dela (o caminho fechado).
// ---------------------------------------------------------------------------

#include <QLineF>
#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <QVector>
#include <QtGlobal>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace NanquimBalloon
{

enum Kind { Pen, Ellipse, Box, Cloud, Burst, Tail, Bubbles, KindCount };

// o que acontece quando a forma nova encosta no que já está no balão
enum Meet {
    Join,   // vira uma forma só: a linha some onde uma entra na outra
    Above,  // fica na frente e tapa o que está embaixo, com o contorno inteiro
    Below,  // fica atrás: só aparece o que sobra para fora
    MeetCount
};

struct Shape {
    QPainterPath fill;  // miolo, sempre fechado
    QPainterPath line;  // por onde passa a tinta (o rabicho não tem linha na raiz)
    bool isEmpty() const { return fill.isEmpty() && line.isEmpty(); }
};

// ---- encontro -------------------------------------------------------------

inline int mul255(int a, int b)
{
    const int t = a * b + 128;
    return (t + (t >> 8)) >> 8;
}

/**
 * Para cada ponto: quanto da tinta nova fica (keep), quanto da tinta velha sai
 * (cut) e quanto de miolo novo entra (fill). Entradas de 0 a 255:
 *   oldInk, oldFill: opacidade da Linha e do Fundo antes da forma nova
 *   newInk: tinta da forma nova; shape: miolo da forma nova
 */
inline void meetMasks(Meet meet, int n,
                      const quint8 *oldInk, const quint8 *oldFill,
                      const quint8 *newInk, const quint8 *shape,
                      quint8 *keep, quint8 *cut)
{
    for (int i = 0; i < n; i++) {
        const int inside = mul255(shape[i], 255 - newInk[i]);       // miolo novo, sem a linha nova
        switch (meet) {
        case Join:
            keep[i] = quint8(255 - mul255(oldFill[i], 255 - oldInk[i])); // some no miolo velho
            cut[i] = quint8(inside);
            break;
        case Above:
            keep[i] = 255;
            cut[i] = quint8(inside);
            break;
        default:
            keep[i] = quint8(255 - oldFill[i]);
            cut[i] = 0;
            break;
        }
    }
}

// ---- formas ---------------------------------------------------------------

inline QPainterPath closedPolygon(const QVector<QPointF> &pts)
{
    QPainterPath p;
    if (pts.size() < 3) return p;
    p.addPolygon(QPolygonF(pts));
    p.closeSubpath();
    return p;
}

// nuvem: gomos iguais em volta de uma elipse, com a ponta dos gomos na caixa
inline QPainterPath cloudPath(const QRectF &r)
{
    const qreal peak = 1.0 / 1.16;  // o gomo passa 16% da elipse que liga os vales
    const QPointF c = r.center();
    const qreal rx = r.width() / 2 * peak, ry = r.height() / 2 * peak;
    const qreal around = M_PI * (3 * (rx + ry) - std::sqrt((3 * rx + ry) * (rx + 3 * ry)));
    const int bumps = qBound(8, qRound(around / qMax<qreal>(1.0, 0.62 * qMin(rx, ry))), 18);

    // vales espaçados pelo comprimento da elipse, não pelo ângulo: numa nuvem
    // larga os gomos das pontas sairiam espremidos
    QVector<qreal> len(721);
    QPointF prev(rx, 0);
    len[0] = 0;
    for (int i = 1; i <= 720; i++) {
        const qreal a = 2 * M_PI * i / 720;
        const QPointF p(rx * std::cos(a), ry * std::sin(a));
        len[i] = len[i - 1] + QLineF(prev, p).length();
        prev = p;
    }
    auto angleAt = [&](qreal share) {
        const qreal want = share * len[720];
        const int i = int(std::lower_bound(len.constBegin(), len.constEnd(), want) - len.constBegin());
        return 2 * M_PI * qBound(0, i, 720) / 720;
    };
    QPainterPath path;
    for (int i = 0; i <= bumps; i++) {
        const qreal a = angleAt(qreal(i) / bumps);
        const QPointF p(c.x() + rx * std::cos(a), c.y() + ry * std::sin(a));
        if (i == 0) {
            path.moveTo(p);
            continue;
        }
        const QPointF from = path.currentPosition();
        const qreal am = angleAt((i - 0.5) / bumps);
        const QPointF mid(c.x() + rx * std::cos(am), c.y() + ry * std::sin(am));
        QPointF out = mid - (from + p) / 2;
        const QPointF radial(mid.x() - c.x(), mid.y() - c.y());
        out = radial * 0.215 + out;   // altura do gomo (uma cúbica chega a 3/4 do controle)
        path.cubicTo(from + out * 1.333, p + out * 1.333, p);
    }
    path.closeSubpath();
    return path;
}

// grito: pontas alternadas, de tamanhos diferentes mas sempre as mesmas
inline QPainterPath burstPath(const QRectF &r)
{
    const QPointF c = r.center();
    const qreal rx = r.width() / 2, ry = r.height() / 2;
    const int points = 16;
    QVector<QPointF> pts;
    for (int i = 0; i < points * 2; i++) {
        const qreal a = M_PI * (i + 0.35 * std::sin(i * 2.4)) / points;
        const qreal k = (i % 2 == 0) ? (0.88 + 0.06 * ((i * 7) % 3)) : 0.68;
        pts << QPointF(c.x() + rx * k * std::cos(a), c.y() + ry * k * std::sin(a));
    }
    return closedPolygon(pts);
}

// caminho da mão alisado e com pontos a distâncias iguais
inline QVector<QPointF> evenPath(const QVector<QPointF> &raw, int count)
{
    QVector<QPointF> pts;
    for (const QPointF &p : raw) {
        if (pts.isEmpty() || QLineF(pts.last(), p).length() > 0.5) pts << p;
    }
    if (pts.size() < 2) return pts;
    for (int pass = 0; pass < 3; pass++) {
        QVector<QPointF> s = pts;
        for (int i = 1; i + 1 < pts.size(); i++) s[i] = (pts[i - 1] + pts[i] * 2 + pts[i + 1]) / 4;
        pts = s;
    }
    QVector<qreal> len(pts.size());
    len[0] = 0;
    for (int i = 1; i < pts.size(); i++) len[i] = len[i - 1] + QLineF(pts[i - 1], pts[i]).length();
    const qreal total = len.last();
    if (total <= 0) return QVector<QPointF>();
    QVector<QPointF> out;
    int k = 1;
    for (int i = 0; i < count; i++) {
        const qreal want = total * i / (count - 1);
        while (k + 1 < pts.size() && len[k] < want) k++;
        const qreal seg = len[k] - len[k - 1];
        out << pts[k - 1] + (pts[k] - pts[k - 1]) * (seg > 0 ? qBound(0.0, (want - len[k - 1]) / seg, 1.0) : 0.0);
    }
    return out;
}

inline qreal pathLength(const QVector<QPointF> &pts)
{
    qreal t = 0;
    for (int i = 1; i < pts.size(); i++) t += QLineF(pts[i - 1], pts[i]).length();
    return t;
}

// largura da raiz do rabicho: acompanha o comprimento, sem ficar fina nem larga demais
inline qreal tailWidth(qreal length)
{
    return length * 0.30;
}

// rabicho: nasce largo onde a caneta tocou (dentro do balão) e afina até a
// ponta, seguindo a curva da mão. A raiz fica sem linha.
inline Shape tailShape(const QVector<QPointF> &hand)
{
    Shape s;
    const QVector<QPointF> mid = evenPath(hand, 28);
    if (mid.size() < 3) return s;
    const qreal half = tailWidth(pathLength(mid)) / 2;
    if (half < 0.5) return s;
    QVector<QPointF> left, right;
    const int n = mid.size();
    for (int i = 0; i < n; i++) {
        const QPointF d = mid[qMin(n - 1, i + 1)] - mid[qMax(0, i - 1)];
        const qreal l = std::hypot(d.x(), d.y());
        const QPointF normal = l > 0 ? QPointF(-d.y() / l, d.x() / l) : QPointF();
        const qreal t = qreal(i) / (n - 1);
        const qreal w = half * std::pow(1.0 - t, 0.9);
        left << mid[i] + normal * w;
        right << mid[i] - normal * w;
    }
    auto smooth = [](QPainterPath &p, const QVector<QPointF> &v, bool start) {
        if (start) p.moveTo(v.first()); else p.lineTo(v.first());
        for (int i = 1; i + 1 < v.size(); i++) p.quadTo(v[i], (v[i] + v[i + 1]) / 2);
        p.lineTo(v.last());
    };
    QVector<QPointF> back = right;
    std::reverse(back.begin(), back.end());
    smooth(s.line, left, true);
    smooth(s.line, back, false);
    s.fill = s.line;
    s.fill.closeSubpath();
    return s;
}

// bolinhas de pensamento: três, cada vez menores, no caminho da mão
inline Shape bubblesShape(const QVector<QPointF> &hand)
{
    Shape s;
    const QVector<QPointF> mid = evenPath(hand, 41);
    if (mid.size() < 3) return s;
    const qreal total = pathLength(mid);
    const qreal radius[] = {total * 0.15, total * 0.10, total * 0.06};
    if (radius[2] < 0.5) return s;
    const qreal gap = (total - 2 * (radius[0] + radius[1] + radius[2])) / 2;
    qreal at = 0;
    for (qreal r : radius) {
        at += r;
        const QPointF c = mid[qBound(0, qRound(at / total * 40), 40)];
        s.fill.addEllipse(c, r, r * 0.86);
        at += r + gap;
    }
    s.line = s.fill;
    return s;
}

/// Forma arrastada de hand.first() até hand.last() (a Caneta não passa por aqui)
inline Shape buildShape(Kind kind, const QVector<QPointF> &hand)
{
    Shape s;
    if (hand.size() < 2) return s;
    if (kind == Tail) return tailShape(hand);
    if (kind == Bubbles) return bubblesShape(hand);

    const QRectF r = QRectF(hand.first(), hand.last()).normalized();
    if (r.width() < 3 || r.height() < 3) return s;
    switch (kind) {
    case Box: s.fill.addRect(r); break;
    case Cloud: s.fill = cloudPath(r); break;
    case Burst: s.fill = burstPath(r); break;
    default: s.fill.addEllipse(r); break;
    }
    s.line = s.fill;
    return s;
}

/**
 * Traço da caneta: fecha sozinho quando a mão quase voltou ao começo. Traço
 * bem aberto (um rabicho, uma manga, uma mecha) ganha o miolo, mas a boca
 * fica sem linha.
 */
inline bool shouldCloseLine(const QPainterPath &stroke)
{
    if (stroke.elementCount() < 3) return false;
    const QPointF a = stroke.elementAt(0), b = stroke.currentPosition();
    const QRectF box = stroke.controlPointRect();
    const qreal size = std::hypot(box.width(), box.height());
    return size > 0 && QLineF(a, b).length() < size * 0.25;
}

} // namespace NanquimBalloon

#endif // NANQUIM_BALLOON_SHAPES_H
