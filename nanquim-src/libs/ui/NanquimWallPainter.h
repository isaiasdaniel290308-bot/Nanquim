/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_WALL_PAINTER_H
#define NANQUIM_WALL_PAINTER_H

#include <array>
#include <functional>
#include "NanquimScene3dGeometry.h"

/**
 * Desenha o que está preso em uma parede da Cena 3D: janelas recuadas, vitrines, vergas,
 * pilastras, cintas e mísulas.
 *
 * Uma janela fica atrás do plano da parede e uma verga encosta nela, então nada disso precisa
 * entrar na ordenação de faces da cena: basta desenhar logo depois da parede. Assim um prédio com
 * 400 janelas custa à ordenação o mesmo que uma caixa.
 *
 * O detalhe segue o tamanho no papel: longe, a janela vira uma mancha de vidro; de perto ganha
 * vão, caixilho e peitoril. É o que evita o amontoado de riscos nos prédios do fundo.
 */
namespace NanquimScene3d
{

struct WallStyle {
    bool lines = true;       // passada com traço
    bool fills = true;       // passada com preenchimento (na camada de linhas, preencher = apagar o que está atrás)
    bool stamp = false;      // saída para a página, sem cor
    bool shade = false;      // na página, com sombra leve
    bool fast = false;       // câmera girando: traço de 1 px, que o Qt desenha sem calcular contorno
    double stroke = 1.0;     // espessura base do traço
    double unit = 1.0;       // quantos pixels da saída valem um da prévia
    double detail = 1.0;     // maior = mais detalhe na mesma distância
    QColor main, sub, shadeColor;
    QColor glassLine;        // caixilho sobre vidro escuro, na prévia colorida
    Vec3 sun;
    std::function<QColor(FaceTone, double)> color;
};

class WallPainter
{
public:
    WallPainter(QPainter &painter, const ProjectedFrame &frame, const WallStyle &style, const Face3D &wall)
        : g(painter), pf(frame), st(style), f(wall)
    {
        const Vec3 d = pf.camPos - f.wo;
        camU = dot3(d, f.wu);
        camV = dot3(d, f.wv);
        camO = pf.toCam(f.wo);
        cU = {dot3(f.wu, pf.right), dot3(f.wu, pf.up), dot3(f.wu, pf.fwd)};
        cV = {dot3(f.wv, pf.right), dot3(f.wv, pf.up), dot3(f.wv, pf.fwd)};
        cN = {dot3(f.normal, pf.right), dot3(f.normal, pf.up), dot3(f.normal, pf.fwd)};
        curved = pf.fisheye > 0.02;
        wallShade = shadeOf(f.normal);
    }

    // Desenha as peças do pedaço [u0,u1) x [v0,v1) da parede. Uma peça que passa de um pedaço para
    // outro fica com o mais perto da câmera, que é pintado por último e senão a cobriria.
    // Uma parede grande é pintada em pedaços, e cada vão ou relevo sai inteiro no pedaço mais perto do
    // pé da câmera na parede
    static bool owns(double camU, double camV, double u0, double u1, double v0, double v1, double a0, double a1, double b0, double b1)
    {
        const double u = qBound(qMin(a0 + 0.01, a1), camU, qMax(a1 - 0.01, a0 + 0.01));
        const double v = qBound(qMin(b0 + 0.01, b1), camV, qMax(b1 - 0.01, b0 + 0.01));
        return u >= u0 && u < u1 && v >= v0 && v < v1;
    }

    void paint(double u0, double u1, double v0, double v1)
    {
        const double big = 1e6;
        if (u0 <= 0.001) u0 = -big;
        if (v0 <= 0.001) v0 = -big;
        if (u1 >= f.ww - 0.001) u1 = big;
        if (v1 >= f.wh - 0.001) v1 = big;
        auto inside = [&](double a0, double a1, double b0, double b1) { return owns(camU, camV, u0, u1, v0, v1, a0, a1, b0, b1); };

        mainLines.clear();
        subLines.clear();
        glassLines.clear();
        for (const Opening &o : f.openings) {
            if (inside(o.u0, o.u1, o.v0, o.v1)) opening(o);
        }
        flushLines();

        items.clear();
        for (const Relief &r : f.reliefs) {
            if (!inside(r.u0, r.u1, r.v0, r.v1)) continue;
            Item it;
            it.r = &r;
            if (measure(r, it)) items.push_back(it);
        }
        orderItems();
        for (int k : qAsConst(order)) relief(items[k]);
        flushLines();
    }

private:
    struct P2 {
        double x, y;
    };
    struct Item {
        const Relief *r = nullptr;
        QRectF box;
        double across = 0.0, along = 0.0; // menor e maior lado, em pixels da prévia
    };
    static constexpr int MAXP = 40;

    QPainter &g;
    const ProjectedFrame &pf;
    const WallStyle &st;
    const Face3D &f;
    Vec3 camO, cU, cV, cN;
    double camU = 0.0, camV = 0.0, wallShade = 0.8;
    bool curved = false;
    QVector<QLineF> mainLines, subLines, glassLines;
    bool onGlass = false;    // os traços finos de agora caem sobre vidro ou porta escuros
    QVector<Item> items;
    QVector<int> order;

    double shadeOf(const Vec3 &n) const { return qBound(0.0, dot3(n, st.sun) * 0.54 + 0.46, 1.0); }
    Vec3 cam(double u, double v, double w) const { return camO + cU * u + cV * v + cN * w; }
    double px(const QPointF &a, const QPointF &b) const { return std::hypot(a.x() - b.x(), a.y() - b.y()) / st.unit; }

    // Projeta um polígono de pontos da câmera, recortado na frente dela. Devolve quantos pontos.
    int project(const Vec3 *c, int n, P2 *out) const
    {
        Vec3 clip[MAXP];
        int m = 0;
        for (int i = 0; i < n && m < MAXP - 2; ++i) {
            const Vec3 &cur = c[i], &prev = c[(i + n - 1) % n];
            const bool in = cur.z >= ProjectedFrame::NEAR_Z, was = prev.z >= ProjectedFrame::NEAR_Z;
            if (in != was) clip[m++] = prev + (cur - prev) * ((ProjectedFrame::NEAR_Z - prev.z) / (cur.z - prev.z));
            if (in) clip[m++] = cur;
        }
        if (m < 3) return 0;
        int k = 0;
        for (int i = 0; i < m; ++i) {
            const Vec3 &a = clip[i], &b = clip[(i + 1) % m];
            const Vec3 d = b - a;
            // olho de peixe: lado comprido vira curva
            const int steps = curved ? qBound(1, int(std::sqrt(dot3(d, d)) / 1.6) + 1, 8) : 1;
            for (int s = 0; s < steps && k < MAXP; ++s) {
                const QPointF q = pf.camToScreen(a + d * (double(s) / steps));
                out[k++] = {q.x(), q.y()};
            }
        }
        return k;
    }

    // Recorte de convexo por convexo (Sutherland-Hodgman)
    static int clipTo(const P2 *poly, int n, const P2 *win, int wn, P2 *out)
    {
        double area = 0.0;
        for (int i = 0; i < wn; ++i) area += win[i].x * win[(i + 1) % wn].y - win[(i + 1) % wn].x * win[i].y;
        const double o = area >= 0.0 ? 1.0 : -1.0;
        P2 a[MAXP * 2], b[MAXP * 2];
        std::copy(poly, poly + n, a);
        for (int e = 0; e < wn && n > 0; ++e) {
            const P2 &p = win[e], &q = win[(e + 1) % wn];
            const double ex = q.x - p.x, ey = q.y - p.y;
            int m = 0;
            for (int i = 0; i < n; ++i) {
                const P2 &c = a[i], &d = a[(i + n - 1) % n];
                const double sc = o * (ex * (c.y - p.y) - ey * (c.x - p.x));
                const double sd = o * (ex * (d.y - p.y) - ey * (d.x - p.x));
                if ((sc >= 0.0) != (sd >= 0.0) && m < MAXP * 2 - 2) {
                    const double t = sd / (sd - sc);
                    b[m++] = {d.x + (c.x - d.x) * t, d.y + (c.y - d.y) * t};
                }
                if (sc >= 0.0 && m < MAXP * 2 - 1) b[m++] = c;
            }
            n = m;
            std::copy(b, b + n, a);
        }
        std::copy(a, a + n, out);
        return n;
    }

    static bool clipLine(P2 &a, P2 &b, const P2 *win, int wn)
    {
        double area = 0.0;
        for (int i = 0; i < wn; ++i) area += win[i].x * win[(i + 1) % wn].y - win[(i + 1) % wn].x * win[i].y;
        const double o = area >= 0.0 ? 1.0 : -1.0;
        double t0 = 0.0, t1 = 1.0;
        for (int e = 0; e < wn; ++e) {
            const P2 &p = win[e], &q = win[(e + 1) % wn];
            const double ex = q.x - p.x, ey = q.y - p.y;
            const double sa = o * (ex * (a.y - p.y) - ey * (a.x - p.x));
            const double sb = o * (ex * (b.y - p.y) - ey * (b.x - p.x));
            if (sa < 0.0 && sb < 0.0) return false;
            if (sa < 0.0) t0 = qMax(t0, sa / (sa - sb));
            else if (sb < 0.0) t1 = qMin(t1, sa / (sa - sb));
        }
        if (t1 <= t0) return false;
        const P2 d{b.x - a.x, b.y - a.y};
        const P2 a0 = a;
        a = {a0.x + d.x * t0, a0.y + d.y * t0};
        b = {a0.x + d.x * t1, a0.y + d.y * t1};
        return true;
    }

    void fill(const P2 *p, int n, FaceTone tone, double shade, bool convex = true)
    {
        if (n < 3 || !st.fills) return;
        QPointF q[MAXP * 2];
        for (int i = 0; i < n; ++i) q[i] = QPointF(p[i].x, p[i].y);
        g.setPen(Qt::NoPen);
        if (st.stamp) {
            g.setCompositionMode(QPainter::CompositionMode_Source);
            if (st.shade && shade < 0.54) {
                g.setBrush(QColor(st.shadeColor.red(), st.shadeColor.green(), st.shadeColor.blue(), qBound(20, qRound((0.54 - shade) * 170.0), 105)));
            } else {
                g.setBrush(QColor(0, 0, 0, 0));
            }
            g.drawPolygon(q, n);
            g.setCompositionMode(QPainter::CompositionMode_SourceOver);
        } else {
            g.setBrush(st.color(tone, shade));
            if (convex) g.drawConvexPolygon(q, n);
            else g.drawPolygon(q, n);
        }
    }

    // Ponta redonda só faz diferença em traço grosso, e custa caro nas milhares de linhas de uma rua
    QPen pen(const QColor &c, double width) const
    {
        if (st.fast) return QPen(c, 1, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin);
        const double w = width * st.stroke;
        return inkPen(c, w);
    }

    void outline(const P2 *p, int n, double width)
    {
        if (!st.lines || n < 2) return;
        QPointF q[MAXP * 2];
        for (int i = 0; i < n; ++i) q[i] = QPointF(p[i].x, p[i].y);
        g.setPen(pen(st.main, width));
        strokeLoop(g, q, n);
    }

    void flushLines()
    {
        if (st.lines && !subLines.isEmpty()) {
            g.setPen(pen(st.sub, 0.80));
            g.drawLines(subLines.constData(), subLines.size());
        }
        if (st.lines && !mainLines.isEmpty()) {
            g.setPen(pen(st.main, 1.10));
            g.drawLines(mainLines.constData(), mainLines.size());
        }
        if (st.lines && !glassLines.isEmpty()) {
            g.setPen(pen(st.glassLine, 0.95));
            g.drawLines(glassLines.constData(), glassLines.size());
        }
        subLines.clear();
        mainLines.clear();
        glassLines.clear();
    }

    // Traço no plano da parede (w = 0) ou no fundo do vão, recortado pelo contorno da abertura
    void line(double u0, double v0, double u1, double v1, double w, const P2 *win, int wn, bool strong)
    {
        if (!st.lines) return;
        Vec3 a = cam(u0, v0, w), b = cam(u1, v1, w);
        if (a.z < ProjectedFrame::NEAR_Z && b.z < ProjectedFrame::NEAR_Z) return;
        if (a.z < ProjectedFrame::NEAR_Z) a = a + (b - a) * ((ProjectedFrame::NEAR_Z - a.z) / (b.z - a.z));
        else if (b.z < ProjectedFrame::NEAR_Z) b = b + (a - b) * ((ProjectedFrame::NEAR_Z - b.z) / (a.z - b.z));
        const Vec3 d = b - a;
        const int steps = curved ? qBound(1, int(std::sqrt(dot3(d, d)) / 1.6) + 1, 8) : 1;
        QPointF prev = pf.camToScreen(a);
        for (int s = 1; s <= steps; ++s) {
            const QPointF cur = pf.camToScreen(a + d * (double(s) / steps));
            P2 p{prev.x(), prev.y()}, q{cur.x(), cur.y()};
            if (!win || clipLine(p, q, win, wn)) (strong ? mainLines : onGlass ? glassLines : subLines).push_back(QLineF(p.x, p.y, q.x, q.y));
            prev = cur;
        }
    }

    // Contorno da abertura em u,v (anti-horário), com o arco no alto quando houver
    static int rimOf(double u0, double u1, double v0, double v1, double rise, P2 *out)
    {
        out[0] = {u0, v0};
        out[1] = {u1, v0};
        if (rise < 0.02) {
            out[2] = {u1, v1};
            out[3] = {u0, v1};
            return 4;
        }
        constexpr int SEG = 8;
        const double c = (u0 + u1) * 0.5, h = (u1 - u0) * 0.5;
        const double r = qMin(rise, h);
        // arco de círculo que passa pelos dois cantos com a flecha pedida
        const double R = (h * h + r * r) / (2.0 * r), cy = v1 - R, a0 = std::asin(qMin(1.0, h / R));
        for (int i = 0; i <= SEG; ++i) {
            const double a = a0 - 2.0 * a0 * i / SEG;
            out[2 + i] = {c + std::sin(a) * R, cy + std::cos(a) * R};
        }
        return SEG + 3;
    }

    int projectUv(const P2 *uv, int n, double w, P2 *out) const
    {
        Vec3 c[MAXP];
        for (int i = 0; i < n; ++i) c[i] = cam(uv[i].x, uv[i].y, w);
        return project(c, n, out);
    }

    void pane(double u0, double u1, double v0, double v1, double w, const P2 *win, int wn, FaceTone tone, double shade)
    {
        const P2 uv[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
        P2 s[MAXP], c[MAXP * 2];
        const int n = projectUv(uv, 4, w, s);
        if (n < 3) return;
        fill(c, clipTo(s, n, win, wn, c), tone, shade);
    }

    void frame(double u0, double u1, double v0, double v1, double w, const P2 *win, int wn, bool strong)
    {
        line(u0, v0, u1, v0, w, win, wn, strong);
        line(u1, v0, u1, v1, w, win, wn, strong);
        line(u1, v1, u0, v1, w, win, wn, strong);
        line(u0, v1, u0, v0, w, win, wn, strong);
    }

    void opening(const Opening &o)
    {
        P2 uv[MAXP], rim[MAXP];
        const int n = rimOf(o.u0, o.u1, o.v0, o.v1, o.rise, uv);
        const int rn = projectUv(uv, n, 0.0, rim);
        if (rn < 3) return;
        double minX = 1e18, maxX = -1e18, minY = 1e18, maxY = -1e18;
        for (int i = 0; i < rn; ++i) {
            minX = qMin(minX, rim[i].x); maxX = qMax(maxX, rim[i].x);
            minY = qMin(minY, rim[i].y); maxY = qMax(maxY, rim[i].y);
        }
        if (!pf.viewRect.adjusted(-30, -30, 30, 30).intersects(QRectF(minX, minY, maxX - minX, maxY - minY))) return;

        // tamanho no papel: a menor medida manda, por andar nas colunas de janelas
        const double um = (o.u0 + o.u1) * 0.5, vm = (o.v0 + o.v1) * 0.5;
        const Vec3 mid = cam(um, vm, 0.0);
        const double z = qMax(ProjectedFrame::NEAR_Z, mid.z);
        const double perM = pf.pxPerUnit / z / st.unit; // pixels por metro de frente
        const double hPx = perM * (o.v1 - o.v0) / (o.kind == OpStrip ? qMax<int>(1, o.rows) : 1);
        const double wPx = qMax(maxX - minX, 1.0) / st.unit;
        const double e = qMin(hPx, wPx) * st.detail;
        const double w = -o.depth;
        const double glass = qBound(0.0, wallShade * 0.7, 1.0);

        if (e < (st.fast ? 12.0 : 5.0)) { // longe, ou com a câmera girando: só a mancha e o contorno
            fill(rim, rn, o.tone, glass);
            if (o.kind == OpStrip) strip(o, w * 0.4, rim, rn, e);
            if (st.lines && e >= 2.4) {
                for (int i = 0; i < rn; ++i) subLines.push_back(QLineF(rim[i].x, rim[i].y, rim[(i + 1) % rn].x, rim[(i + 1) % rn].y));
            }
            return;
        }

        // laterais do vão que a câmera enxerga
        fill(rim, rn, o.tone, glass);
        for (int i = 0; i < n; ++i) {
            const P2 &a = uv[i], &b = uv[(i + 1) % n];
            const P2 in{-(b.y - a.y), b.x - a.x}; // normal para dentro da abertura
            if ((camU - a.x) * in.x + (camV - a.y) * in.y <= 0.0) continue;
            const Vec3 c[4] = {cam(a.x, a.y, 0.0), cam(b.x, b.y, 0.0), cam(b.x, b.y, w), cam(a.x, a.y, w)};
            P2 s[MAXP], k[MAXP * 2];
            const int sn = project(c, 4, s);
            if (sn < 3) continue;
            const Vec3 nrm = norm3(f.wu * in.x + f.wv * in.y);
            fill(k, clipTo(s, sn, rim, rn, k), f.tone, qBound(0.0, shadeOf(nrm) * 0.72, 1.0));
        }
        P2 back[MAXP], seen[MAXP * 2];
        const int bn = projectUv(uv, n, w, back);
        const int sn = bn >= 3 ? clipTo(back, bn, rim, rn, seen) : 0;
        if (sn >= 3) fill(seen, sn, o.tone, glass);

        const double top = o.v1 - o.rise;
        if (o.blind > 0 && o.kind <= OpTriple && e >= 9.0) {
            const double vb = o.v1 - (o.v1 - o.v0) * o.blind * 0.1;
            pane(o.u0, o.u1, vb, o.v1, w, rim, rn, ToneCurtain, wallShade);
            line(o.u0, vb, o.u1, vb, w, rim, rn, false);
        }
        if (o.kind == OpStrip) strip(o, w, rim, rn, e);

        // contorno do fundo do vão (só aparece onde o vão tem fundura na tela)
        if (st.lines && bn >= 3) {
            for (int i = 0; i < n; ++i) line(uv[i].x, uv[i].y, uv[(i + 1) % n].x, uv[(i + 1) % n].y, w, rim, rn, false);
        }
        onGlass = !st.stamp && (o.tone == ToneWindow || o.tone == ToneDoor || o.tone == ToneSteelDark);
        caixilho(o, top, w, rim, rn, e);
        onGlass = false;
        if (st.lines) {
            for (int i = 0; i < rn; ++i) (o.soft ? subLines : mainLines).push_back(QLineF(rim[i].x, rim[i].y, rim[(i + 1) % rn].x, rim[(i + 1) % rn].y));
        }
    }

    // Peitoris metálicos entre os andares de uma coluna de janelas
    void strip(const Opening &o, double w, const P2 *rim, int rn, double e)
    {
        const int rows = qMax<int>(1, o.rows);
        const double fl = (o.v1 - o.v0) / rows;
        const bool fine = e >= 12.0;
        for (int r = 0; r < rows; ++r) {
            const double y = o.v0 + r * fl;
            if (e >= 1.6) {
                pane(o.u0, o.u1, y, y + fl * 0.34, w, rim, rn, o.spandrel, wallShade * 0.85);
                line(o.u0, y + fl * 0.34, o.u1, y + fl * 0.34, w, rim, rn, false);
            }
            if (e >= 4.0) line(o.u0, y, o.u1, y, w, rim, rn, false);
            if (o.seed && e >= 7.0) {
                // persianas em alturas diferentes: é o que tira a cara de prédio vazio
                for (int c = 0; c < o.cols; ++c) {
                    const quint32 h = (quint32(o.seed) * 7919u + quint32(r) * 104729u + quint32(c) * 1299709u) * 2654435761u >> 24;
                    if (h > 78) continue;
                    const double a = o.u0 + (o.u1 - o.u0) * c / o.cols, b = o.u0 + (o.u1 - o.u0) * (c + 1) / o.cols;
                    const double drop = h < 14 ? 0.62 : (0.18 + (h % 5) * 0.07);
                    pane(a, b, y + fl * (1.0 - drop), y + fl, w, rim, rn, ToneCurtain, wallShade);
                    if (fine) line(a, y + fl * (1.0 - drop), b, y + fl * (1.0 - drop), w, rim, rn, false);
                }
            }
            if (!fine) continue;
            for (int c = 1; c < o.cols; ++c) {
                const double u = o.u0 + (o.u1 - o.u0) * c / o.cols;
                line(u, y + fl * 0.34, u, y + fl, w, rim, rn, false);
            }
            if (e >= 22.0) line(o.u0, y + fl * 0.67, o.u1, y + fl * 0.67, w, rim, rn, false);
        }
    }

    void caixilho(const Opening &o, double top, double w, const P2 *rim, int rn, double e)
    {
        if (!st.lines || e < 9.0) return;
        const double u0 = o.u0, u1 = o.u1, v0 = o.v0, v1 = o.v1, wd = u1 - u0, hd = v1 - v0, um = (u0 + u1) * 0.5;
        const double meet = v0 + (top - v0) * 0.5 + o.rise * 0.3; // encontro das duas folhas
        const bool mid = e >= 15.0, near = e >= 30.0;
        const double fr = qMin(0.06, wd * 0.07);
        switch (o.kind) {
        case OpSash:
        case OpSash2:
        case OpSash6:
            line(u0, meet, u1, meet, w, rim, rn, false);
            if (near) {
                line(u0, meet - 0.05, u1, meet - 0.05, w, rim, rn, false);
                line(u0 + fr, v0, u0 + fr, v1, w, rim, rn, false);
                line(u1 - fr, v0, u1 - fr, v1, w, rim, rn, false);
                line(u0, v0 + fr * 1.4, u1, v0 + fr * 1.4, w, rim, rn, false);
            }
            if (mid && o.kind == OpSash2) line(um, v0, um, v1, w, rim, rn, false);
            if (mid && o.kind == OpSash6) {
                for (int c = 1; c < 3; ++c) line(u0 + wd * c / 3.0, meet, u0 + wd * c / 3.0, v1, w, rim, rn, false);
                line(u0, (meet + v1) * 0.5, u1, (meet + v1) * 0.5, w, rim, rn, false);
            }
            break;
        case OpSteel:
            if (!mid) {
                line(um, v0, um, v1, w, rim, rn, false);
                line(u0, v0 + hd * 0.5, u1, v0 + hd * 0.5, w, rim, rn, false);
                break;
            }
            for (int c = 1; c < o.cols; ++c) line(u0 + wd * c / o.cols, v0, u0 + wd * c / o.cols, v1, w, rim, rn, false);
            for (int r = 1; r < o.rows; ++r) line(u0, v0 + hd * r / o.rows, u1, v0 + hd * r / o.rows, w, rim, rn, false);
            break;
        case OpPlate:
            for (int c = 1; c < o.cols; ++c) line(u0 + wd * c / o.cols, v0, u0 + wd * c / o.cols, v1, w, rim, rn, false);
            for (int r = 1; r < o.rows; ++r) line(u0, v0 + hd * r / o.rows, u1, v0 + hd * r / o.rows, w, rim, rn, false);
            break;
        case OpTriple:
            for (double c : {0.24, 0.76}) line(u0 + wd * c, v0, u0 + wd * c, v1, w, rim, rn, false);
            if (mid) {
                line(u0, meet, u0 + wd * 0.24, meet, w, rim, rn, false);
                line(u0 + wd * 0.76, meet, u1, meet, w, rim, rn, false);
            }
            break;
        case OpShop: {
            const double base = v0 + qMin(0.55, hd * 0.2), tr = v1 - qMin(0.6, hd * 0.2);
            line(u0, base, u1, base, w, rim, rn, false);
            line(u0, tr, u1, tr, w, rim, rn, false);
            const int c = qMax<int>(2, o.cols), door = c / 2;
            for (int i = 1; i < c; ++i) {
                const double u = u0 + wd * i / c;
                line(u, (i == door || i == door + 1) ? v0 : base, u, v1, w, rim, rn, false);
            }
            if (near) { // puxador da porta e reflexo no vidro
                const double du = u0 + wd * (door + 0.82) / c;
                line(du, v0 + 0.95, du, v0 + 1.35, w, rim, rn, true);
                const double gu = u0 + wd * 0.5 / c;
                line(gu - 0.18, base + 0.35, gu + 0.22, base + 1.05, w, rim, rn, false);
                line(gu - 0.02, base + 0.30, gu + 0.30, base + 0.85, w, rim, rn, false);
            }
            break;
        }
        case OpDoor:
        case OpDoubleDoor: {
            const double tr = o.rise > 0.02 ? top : v1 - hd * 0.18;
            line(u0, tr, u1, tr, w, rim, rn, false);
            const int leaves = o.kind == OpDoubleDoor ? 2 : 1;
            if (leaves == 2) line(um, v0, um, tr, w, rim, rn, false);
            if (!mid) break;
            for (int k = 0; k < leaves; ++k) {
                const double a = u0 + wd * k / leaves, b = a + wd / leaves, in = (b - a) * 0.18;
                frame(a + in, b - in, v0 + (tr - v0) * 0.08, v0 + (tr - v0) * 0.40, w, rim, rn, false);
                frame(a + in, b - in, v0 + (tr - v0) * 0.48, v0 + (tr - v0) * 0.93, w, rim, rn, false);
                if (tr - v0 > 1.6) { // maçaneta, do lado de dentro do par ou à direita
                    const double kx = leaves == 2 && k == 0 ? b - 0.07 : leaves == 2 ? a + 0.07 : b - 0.09, ky = v0 + 0.98;
                    frame(kx - 0.022, kx + 0.022, ky - 0.05, ky + 0.05, w, rim, rn, false);
                }
            }
            break;
        }
        case OpRollDown:
        case OpLouver: {
            const int nl = mid ? qBound(4, int(hd / (o.kind == OpLouver ? 0.22 : 0.17)), 26) : 4;
            for (int i = 1; i < nl; ++i) line(u0, v0 + hd * i / nl, u1, v0 + hd * i / nl, w, rim, rn, false);
            break;
        }
        default:
            break;
        }
    }

    // ---- relevos -----------------------------------------------------------------------------

    static int shapeOf(const Relief &r, P2 *uv)
    {
        const double u0 = r.u0, u1 = r.u1, v0 = r.v0, v1 = r.v1, um = (u0 + u1) * 0.5;
        switch (r.kind) {
        case RePediment:
            uv[0] = {u0, v0};
            uv[1] = {u1, v0};
            uv[2] = {um, v1};
            return 3;
        case ReStar:
            for (int i = 0; i < 8; ++i) {
                const double a = 2.0 * M_PI * (i + 0.5) / 8.0;
                uv[i] = {um + std::cos(a) * (u1 - u0) * 0.5, (v0 + v1) * 0.5 + std::sin(a) * (v1 - v0) * 0.5};
            }
            return 8;
        case ReArchHood: {
            // faixa entre dois arcos: por fora na ida, por dentro na volta
            constexpr int SEG = 8;
            const double t = qMin(0.24, (u1 - u0) * 0.16), h = (u1 - u0) * 0.5;
            const double ri = qMax(0.03, double(r.rise)), hi = h - t;
            const double Ro = (h * h + (ri + t * 0.4) * (ri + t * 0.4)) / (2.0 * (ri + t * 0.4));
            const double Ri = (hi * hi + ri * ri) / (2.0 * ri);
            const double ao = std::asin(qMin(1.0, h / Ro)), ai = std::asin(qMin(1.0, hi / Ri));
            int n = 0;
            uv[n++] = {u1, v0};
            for (int i = 0; i <= SEG; ++i) {
                const double a = ao - 2.0 * ao * i / SEG;
                uv[n++] = {um + std::sin(a) * Ro, v1 - Ro + std::cos(a) * Ro};
            }
            uv[n++] = {u0, v0};
            uv[n++] = {u0 + t, v0};
            for (int i = SEG; i >= 0; --i) {
                const double a = ai - 2.0 * ai * i / SEG;
                uv[n++] = {um + std::sin(a) * Ri, v1 - t - Ri + std::cos(a) * Ri};
            }
            uv[n++] = {u1 - t, v0};
            return n;
        }
        default:
            uv[0] = {u0, v0};
            uv[1] = {u1, v0};
            uv[2] = {u1, v1};
            uv[3] = {u0, v1};
            return 4;
        }
    }

    bool measure(const Relief &r, Item &it) const
    {
        const Vec3 c[8] = {cam(r.u0, r.v0, 0), cam(r.u1, r.v0, 0), cam(r.u1, r.v1, 0), cam(r.u0, r.v1, 0),
                           cam(r.u0, r.v0, r.depth), cam(r.u1, r.v0, r.depth), cam(r.u1, r.v1, r.depth), cam(r.u0, r.v1, r.depth)};
        double x0 = 1e18, x1 = -1e18, y0 = 1e18, y1 = -1e18, zMin = 1e18;
        int behind = 0;
        for (const Vec3 &p : c) {
            if (p.z < ProjectedFrame::NEAR_Z) ++behind;
            zMin = qMin(zMin, p.z);
            const QPointF s = pf.camToScreen(p);
            x0 = qMin(x0, s.x()); x1 = qMax(x1, s.x());
            y0 = qMin(y0, s.y()); y1 = qMax(y1, s.y());
        }
        if (behind == 8) return false;
        it.box = behind ? pf.viewRect : QRectF(x0, y0, x1 - x0, y1 - y0);
        if (!pf.viewRect.adjusted(-30, -30, 30, 30).intersects(it.box)) return false;
        const double perM = pf.pxPerUnit / qMax(ProjectedFrame::NEAR_Z, zMin) / st.unit * st.detail;
        const double du = r.u1 - r.u0, dv = r.v1 - r.v0;
        it.across = perM * qMin(du, dv);
        it.along = perM * qMax(du, dv);
        if (r.kind == ReBricks) return perM >= 26.0;
        return it.along >= 5.0 && it.across >= (st.fast ? 1.6 : 0.7);
    }

    // Ordem entre as peças que se sobrepõem na tela: a que está do outro lado do plano que separa
    // as duas vem primeiro; empilhadas (capitel sobre pilastra), a mais fina vem primeiro.
    bool behind(const Relief &a, const Relief &b) const
    {
        constexpr double tol = 0.004;
        if (a.v0 >= b.v1 - tol) return camV < a.v0;
        if (b.v0 >= a.v1 - tol) return camV > b.v0;
        if (a.u0 >= b.u1 - tol) return camU < a.u0;
        if (b.u0 >= a.u1 - tol) return camU > b.u0;
        return a.depth < b.depth;
    }

    void orderItems()
    {
        const int n = items.size();
        order.clear();
        order.reserve(n);
        QVector<QVector<int>> before(n); // quem tem de vir antes de i
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                if (!items[i].box.intersects(items[j].box)) continue;
                if (behind(*items[i].r, *items[j].r)) before[j].push_back(i);
                else before[i].push_back(j);
            }
        }
        QVector<char> state(n, 0);
        std::function<void(int)> visit = [&](int i) {
            state[i] = 1;
            for (int j : qAsConst(before[i])) {
                if (state[j] == 0) visit(j);
            }
            order.push_back(i);
        };
        for (int i = 0; i < n; ++i) {
            if (state[i] == 0) visit(i);
        }
    }

    void relief(const Item &it)
    {
        const Relief &r = *it.r;
        if (r.kind == ReBricks) {
            bricks(r);
            return;
        }
        if (r.kind == ReBalcony) {
            balcony(r, it);
            return;
        }
        // fina demais no papel: um traço no lugar da caixa
        if (it.across < 2.0) {
            const bool flat = (r.u1 - r.u0) >= (r.v1 - r.v0);
            if (r.kind == RePediment || r.kind == ReArchHood || r.kind == ReStar) return;
            if (flat) line(r.u0, r.v0, r.u1, r.v0, r.depth, nullptr, 0, it.across >= 1.3);
            else line((r.u0 + r.u1) * 0.5, r.v0, (r.u0 + r.u1) * 0.5, r.v1, r.depth, nullptr, 0, it.across >= 1.3);
            flushLines();
            return;
        }
        P2 uv[MAXP];
        const int n = shapeOf(r, uv);
        const double width = it.across >= 7.0 ? 1.05 : 0.85;
        const bool ends = !r.openEnds;
        for (int i = 0; i < n; ++i) {
            const P2 &a = uv[i], &b = uv[(i + 1) % n];
            const P2 out{b.y - a.y, -(b.x - a.x)};
            if ((camU - a.x) * out.x + (camV - a.y) * out.y <= 0.0) continue;
            const Vec3 c[4] = {cam(a.x, a.y, 0.0), cam(b.x, b.y, 0.0), cam(b.x, b.y, r.depth), cam(a.x, a.y, r.depth)};
            P2 s[MAXP];
            const int sn = project(c, 4, s);
            if (sn < 3) continue;
            fill(s, sn, r.tone, shadeOf(norm3(f.wu * out.x + f.wv * out.y)));
            const bool flat = (r.u1 - r.u0) >= (r.v1 - r.v0);
            const bool isEnd = r.kind == ReBox && (flat ? std::abs(b.x - a.x) < 1e-6 : std::abs(b.y - a.y) < 1e-6);
            if (it.across >= 3.2 && (ends || !isEnd)) {
                if (r.openEnds) {
                    line(a.x, a.y, b.x, b.y, 0.0, nullptr, 0, true);
                    flushLines();
                } else {
                    outline(s, sn, width * 0.9);
                }
            }
        }
        P2 s[MAXP];
        const int sn = projectUv(uv, n, r.depth, s);
        if (sn < 3) return;
        fill(s, sn, r.tone, wallShade, r.kind != ReArchHood);
        if (r.openEnds) {
            if ((r.u1 - r.u0) >= (r.v1 - r.v0)) {
                line(r.u0, r.v0, r.u1, r.v0, r.depth, nullptr, 0, true);
                line(r.u0, r.v1, r.u1, r.v1, r.depth, nullptr, 0, true);
            } else {
                line(r.u0, r.v0, r.u0, r.v1, r.depth, nullptr, 0, true);
                line(r.u1, r.v0, r.u1, r.v1, r.depth, nullptr, 0, true);
            }
        } else {
            outline(s, sn, width);
        }
        if (it.across >= 9.0 && r.kind == ReSign) {
            const double m = qMin(0.10, (r.v1 - r.v0) * 0.16);
            frame(r.u0 + m, r.u1 - m, r.v0 + m, r.v1 - m, r.depth, nullptr, 0, false);
        }
        if (r.rows > 0 && it.across >= 6.0) {
            for (int i = 1; i <= r.rows; ++i) {
                const double v = r.v0 + (r.v1 - r.v0) * i / (r.rows + 1);
                line(r.u0, v, r.u1, v, r.depth, nullptr, 0, false);
            }
        }
        if (r.kind == ReStar && it.across >= 8.0) {
            const double c = (r.u0 + r.u1) * 0.5, m = (r.v0 + r.v1) * 0.5;
            line(r.u0, m, r.u1, m, r.depth, nullptr, 0, false);
            line(c, r.v0, c, r.v1, r.depth, nullptr, 0, false);
        }
        flushLines();
    }

    // Laje de 15 cm e, em volta, corrimão e balaústres: a janela de trás continua aparecendo
    void balcony(const Relief &r, const Item &it)
    {
        Relief slab = r;
        slab.kind = ReBox;
        slab.v1 = r.v0 + 0.16f;
        Item s = it;
        s.r = &slab;
        s.across = it.across * 0.16 / qMax(0.2f, r.v1 - r.v0);
        relief(s);
        if (!st.lines) return;
        const double v0 = slab.v1, v1 = r.v1;
        const bool strong = it.across >= 9.0;
        line(r.u0, v1, r.u1, v1, r.depth, nullptr, 0, strong);
        for (double u : {double(r.u0), double(r.u1)}) {
            line3(u, v1, 0.0, u, v1, r.depth, strong);
            line3(u, v0, r.depth, u, v1, r.depth, strong);
        }
        if (it.across >= 12.0) {
            const int n = qBound(3, int((r.u1 - r.u0) / (it.across >= 26.0 ? 0.16 : 0.40)), 40);
            for (int i = 1; i < n; ++i) {
                const double u = r.u0 + (r.u1 - r.u0) * i / n;
                line(u, v0, u, v1, r.depth, nullptr, 0, false);
            }
            const int m = qMax(2, int(r.depth / 0.35));
            for (int i = 1; i < m; ++i) {
                const double w = r.depth * i / m;
                line(r.u0, v0, r.u0, v1, w, nullptr, 0, false);
                line(r.u1, v0, r.u1, v1, w, nullptr, 0, false);
            }
        }
        flushLines();
    }

    void line3(double u0, double v0, double w0, double u1, double v1, double w1, bool strong)
    {
        const Vec3 a = cam(u0, v0, w0), b = cam(u1, v1, w1);
        if (a.z < ProjectedFrame::NEAR_Z || b.z < ProjectedFrame::NEAR_Z) return;
        (strong ? mainLines : subLines).push_back(QLineF(pf.camToScreen(a), pf.camToScreen(b)));
    }

    // Tijolos soltos: duas ou três fiadas curtas, como se faz a nanquim para sugerir a parede toda
    void bricks(const Relief &r)
    {
        const double bw = 0.30, bh = 0.13;
        const int rows = qMax(1, int((r.v1 - r.v0) / bh)), cols = qMax(1, int((r.u1 - r.u0) / bw));
        for (int i = 0; i <= rows; ++i) {
            const int skip = (i * 7 + int(r.u0 * 10.0)) % 3;
            const double v = r.v0 + i * bh;
            const double a = r.u0 + skip * bw * 0.5, b = r.u1 - ((i * 5) % 3) * bw * 0.5;
            if (b > a) line(a, v, b, v, 0.004, nullptr, 0, false);
            if (i == rows) break;
            for (int c = 1; c < cols; ++c) {
                const double u = r.u0 + c * bw + (i % 2 ? bw * 0.5 : 0.0);
                if (u > a && u < b) line(u, v, u, v + bh, 0.004, nullptr, 0, false);
            }
        }
    }
};

} // namespace NanquimScene3d

#endif // NANQUIM_WALL_PAINTER_H
