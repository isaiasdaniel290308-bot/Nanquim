// Teste dos requadros livres (NanquimFrameGeometry.h): cortar em qualquer ângulo
// deixa a calha certa, puxar uma borda leva o vizinho junto e nada fica torcido.
#include "NanquimFrameGeometry.h"
#include <cstdio>

using namespace NanquimFrame;

static int s_errors = 0;
static void check(bool ok, const char *what)
{
    if (!ok) { std::printf("   ERRO  %s\n", what); s_errors++; }
}

// distância entre dois quadros, medida nos pontos de um contra os lados do outro
static qreal gap(const Polygon &a, const Polygon &b)
{
    qreal best = 1e12;
    for (int k = 0; k < 2; k++) {
        const Polygon &p = k ? b : a, &q = k ? a : b;
        for (const QPointF &pt : p) for (int i = 0; i < q.size(); i++)
            best = qMin(best, distanceToSegment(pt, q[i], q[(i + 1) % q.size()]));
    }
    return best;
}

int main()
{
    const QRectF page(0, 0, 2000, 3000), inner(140, 140, 1720, 2720);
    const Gutter gutter {30, 50};
    const Polygon full = rectPolygon(inner);

    // --- cortes: deitado, em pé e inclinado ----------------------------------------
    {
        const QVector<Polygon> rows = cut(full, QLineF(100, 1000, 1900, 1000), gutter.along(QPointF(1, 0)));
        check(rows.size() == 2, "corte deitado devia dar dois quadros");
        check(rows.size() == 2 && qAbs(gap(rows[0], rows[1]) - 50) < 0.5, "calha entre faixas errada");
        const QVector<Polygon> cols = cut(full, QLineF(900, 100, 900, 2900), gutter.along(QPointF(0, 1)));
        check(cols.size() == 2 && qAbs(gap(cols[0], cols[1]) - 30) < 0.5, "calha entre colunas errada");
        for (int deg = 5; deg < 180; deg += 7) {
            const QPointF u(std::cos(qDegreesToRadians(qreal(deg))), std::sin(qDegreesToRadians(qreal(deg))));
            const QVector<Polygon> two = cut(full, QLineF(inner.center() - u * 4000, inner.center() + u * 4000), 40);
            check(two.size() == 2, "corte inclinado devia dar dois quadros");
            if (two.size() != 2) continue;
            check(qAbs(gap(two[0], two[1]) - 40) < 1.0, "calha do corte inclinado errada");
            check(qAbs(area(two[0]) + area(two[1]) + 40 * 0 - area(full)) < area(full) * 0.08, "o corte comeu quadro demais");
            for (const Polygon &p : two) for (const QPointF &q : p) {
                check(inner.adjusted(-0.5, -0.5, 0.5, 0.5).contains(q), "o corte saiu do quadro");
            }
        }
        check(cut(full, QLineF(150, 1000, 700, 1000), 50).isEmpty(), "risco curto não devia cortar");
        check(cut(full, QLineF(260, 1000, 1700, 1000), 50).size() == 2, "risco que quase atravessa devia cortar");
        check(cut(full, QLineF(0, 20, 2000, 20), 50).isEmpty(), "risco fora do quadro não devia cortar");
        check(cut(full, QLineF(500, 500, 500, 500), 50).isEmpty(), "toque sem arrastar não devia cortar");
        // quadro em U: um corte pode dar três
        const Polygon u = {{0, 0}, {300, 0}, {300, 400}, {200, 400}, {200, 100}, {100, 100}, {100, 400}, {0, 400}};
        check(cut(u, QLineF(-20, 250, 320, 250), 10).size() == 3, "quadro em U devia dar três pedaços");
    }
    // --- página inteira feita só de riscos ------------------------------------------
    {
        QVector<Polygon> frames = {full};
        const QLineF lines[] = {QLineF(0, 900, 2000, 950), QLineF(0, 1900, 2000, 1700), QLineF(1000, 950, 850, 1800), QLineF(700, 100, 760, 900)};
        for (const QLineF &l : lines) {
            QVector<Polygon> next;
            for (const Polygon &f : frames) {
                const QVector<Polygon> parts = cut(f, l, gutter.along(l.p2() - l.p1()));
                if (parts.isEmpty()) next << f; else next += parts;
            }
            frames = next;
        }
        check(frames.size() == 5, "quatro riscos deviam dar cinco quadros");
        for (int i = 0; i < frames.size(); i++) {
            check(isSimple(frames[i]), "quadro torcido depois dos cortes");
            for (int j = i + 1; j < frames.size(); j++) check(gap(frames[i], frames[j]) > 25, "dois quadros se encostaram");
        }
        const QPainterPath cover = outside(page, frames);
        check(cover.contains(QPointF(20, 20)), "a tampa não cobre a margem");
        for (const Polygon &f : frames) {
            QPointF c;
            for (const QPointF &q : f) c += q / f.size();
            check(!cover.contains(c), "a tampa cobriu um quadro");
        }
    }
    // --- o risco endireita -----------------------------------------------------------
    {
        const QLineF h = straightened(QLineF(0, 0, 1000, 60), {});
        check(qAbs(h.y2()) < 1e-6, "risco quase deitado não endireitou");
        const QLineF s = straightened(QLineF(0, 0, 1000, 200), {});
        check(qAbs(s.y2() - 200) < 1e-6, "risco inclinado de propósito foi endireitado");
        const Polygon slanted = {{0, 0}, {1000, 0}, {1000, 500}, {0, 300}};
        const QLineF p = straightened(QLineF(0, 0, 1000, 240), {slanted});
        check(qAbs(p.dy() / p.dx() - 0.2) < 1e-6, "não ficou paralelo à borda inclinada");
    }
    // --- puxar a borda leva o vizinho --------------------------------------------------
    {
        const QVector<Polygon> two = cut(full, QLineF(100, 1000, 1900, 1000), 50);
        Grip g = gripAt(two, QPointF(1000, 976), 40, 30);
        check(g.kind == Grip::Edge && g.frame == 0, "não achou a borda de baixo do quadro de cima");
        const QVector<Polygon> after = dragged(two, g, QPointF(15, 200), 50, true);
        check(qAbs(bounds(after[0]).bottom() - (975 + 200)) < 0.5, "a borda não andou");
        check(qAbs(gap(after[0], after[1]) - 50) < 0.5, "a calha mudou de largura ao puxar a borda");
        check(qAbs(bounds(after[0]).width() - inner.width()) < 0.5, "puxar para baixo mexeu na largura");
        const QVector<Polygon> alone = dragged(two, g, QPointF(0, -200), 50, false);
        check(alone[1] == two[1], "o vizinho andou com a ligação desligada");
        check(dragged(two, g, QPointF(0, 5000), 50, true) == two, "deixou um quadro virar do avesso");

        g = gripAt(two, QPointF(140, 976), 40, 30);
        check(g.kind == Grip::Corner, "não achou o canto");
        const QVector<Polygon> tilt = dragged(two, g, QPointF(0, 300), 50, true);
        check(tilt[1] != two[1] && isSimple(tilt[1]), "o canto do vizinho não acompanhou");
        check(gap(tilt[0], tilt[1]) > 40, "a calha fechou ao inclinar");

        g = gripAt(two, QPointF(1000, 500), 40, 30);
        check(g.kind == Grip::Whole && g.frame == 0, "não achou o quadro inteiro");
        check(!gripAt(two, QPointF(20, 20), 40, 30), "achou quadro onde não tem");
    }
    // --- grade desencontrada: a calha inteira anda, para os dois lados -------------------
    {
        QVector<Polygon> grid;
        const QVector<Polygon> rows = cut(full, QLineF(100, 1400, 1900, 1400), 50);
        grid += cut(rows[0], QLineF(1300, 100, 1200, 1400), 30);
        grid += cut(rows[1], QLineF(700, 1400, 640, 2900), 30);
        for (const QPointF &at : {QPointF(500, 1374), QPointF(1500, 1374), QPointF(400, 1426), QPointF(1500, 1426)}) {
            for (qreal dy : {-300.0, 260.0}) {
                const Grip g = gripAt(grid, at, 20, 20);
                check(g.kind == Grip::Edge, "não achou a borda na grade");
                const QVector<Polygon> after = dragged(grid, g, QPointF(0, dy), 50, true);
                for (int i = 0; i < 2; i++) for (int j = 2; j < 4; j++) {
                    check(gap(after[i], after[j]) > 49, "a calha da grade fechou");
                    check(qAbs(bounds(after[i]).bottom() - (1375 + dy)) < 0.5 && qAbs(bounds(after[j]).top() - (1425 + dy)) < 0.5,
                          "um pedaço da calha ficou para trás");
                }
                check(qAbs(gap(after[0], after[1]) - 30) < 0.7 && qAbs(gap(after[2], after[3]) - 30) < 0.7, "a calha inclinada mudou de largura");
            }
        }
        // puxar o canto na margem gira a calha inteira, sem quebrar em V
        for (const QPointF &at : {QPointF(140, 1375), QPointF(1860, 1375), QPointF(140, 1425), QPointF(1860, 1425)}) {
            const Grip g = gripAt(grid, at, 10, 5);
            check(g.kind == Grip::Corner, "não achou o canto na grade");
            const QVector<Polygon> after = dragged(grid, g, QPointF(0, 220), 50, true);
            check(length(after[g.frame][g.index] - (at + QPointF(0, 220))) < 0.5, "o canto não foi para onde a mão levou");
            qreal nearest = 1e9;
            for (int i = 0; i < 2; i++) for (int j = 2; j < 4; j++) nearest = qMin(nearest, gap(after[i], after[j]));
            check(nearest > 49 && nearest < 51, "a calha mudou de largura ao girar");
            check(qAbs(gap(after[0], after[1]) - 30) < 0.7 && qAbs(gap(after[2], after[3]) - 30) < 0.7, "girar mexeu nas outras calhas");
            for (const Polygon &p : after) check(isSimple(p) && p.size() == 4, "girar torceu um quadro");
        }
    }
    // --- borda ao lado de um lado inclinado: o ângulo do vizinho não muda ---------------
    {
        const Polygon p = {{0, 0}, {1000, 0}, {800, 500}, {0, 500}};
        const Polygon q = withMovedEdge(p, 2, 100);  // lado de baixo
        const QPointF before = unit(p[2] - p[1]), now = unit(q[2] - q[1]);
        check(qAbs(cross(before, now)) < 1e-6, "o lado inclinado mudou de ângulo");
    }
    // --- encaixe ----------------------------------------------------------------------
    {
        const QVector<Polygon> one = {rectPolygon(QRectF(140, 140, 700, 800))};
        const QPointF p = snapped(QPointF(875, 146), one, inner, gutter, 15);
        check(qAbs(p.x() - 870) < 1e-6 && qAbs(p.y() - 140) < 1e-6, "não encaixou na calha e na margem");
        check(snapped(QPointF(1200, 1500), one, inner, gutter, 15) == QPointF(1200, 1500), "puxou de longe");
    }
    // --- à mão: fechado, liso, sem canto inventado; cortado, ganha só os cantos do corte --
    {
        Polygon hand;
        for (int i = 0; i <= 200; i++) {
            const qreal a = 2 * M_PI * i / 205;
            hand << QPointF(1000 + 500 * std::cos(a) + 3 * std::sin(i * 1.7), 1000 + 300 * std::sin(a) + 3 * std::cos(i * 2.3));
        }
        const Polygon p = fromHand(hand);
        check(p.size() == 64 && isSimple(p), "traço à mão não virou quadro");
        check(corners(p).isEmpty(), "curva à mão ganhou canto");
        const QVector<Polygon> two = cut(p, QLineF(400, 1000, 1600, 1000), 30);
        check(two.size() == 2 && corners(two[0]).size() == 2 && corners(two[1]).size() == 2, "corte de quadro curvo");
        check(fromHand({QPointF(0, 0), QPointF(1, 1)}).isEmpty(), "toque virou quadro à mão");
        check(corners(full).size() == 4, "retângulo devia ter quatro cantos");
    }
    std::printf(s_errors ? "   requadros: %d erro(s)\n" : "   ok  requadros: cortes, calhas, borda com vizinho, encaixe e mão livre\n", s_errors);
    return s_errors ? 1 : 0;
}
