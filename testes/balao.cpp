// Teste da ferramenta Balão (NanquimBalloonShapes.h): as formas ficam onde a mão
// arrastou, e a conta que junta duas formas não deixa linha dentro nem buraco fora.
#include "NanquimBalloonShapes.h"
#include <QImage>
#include <QPainter>
#include <cstdio>

using namespace NanquimBalloon;

static int s_errors = 0;
static void check(bool ok, const char *what)
{
    if (!ok) { std::printf("   ERRO  %s\n", what); s_errors++; }
}

// um balão em miniatura: as duas camadas, só com a opacidade
struct Canvas {
    static const int W = 240, H = 200;
    QVector<quint8> ink = QVector<quint8>(W * H, 0), fill = QVector<quint8>(W * H, 0);

    static QVector<quint8> render(const QPainterPath &p, qreal pen)
    {
        QImage im(W, H, QImage::Format_ARGB32_Premultiplied);
        im.fill(0);
        QPainter g(&im);
        g.setRenderHint(QPainter::Antialiasing);
        if (pen > 0) g.strokePath(p, QPen(Qt::white, pen, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        else g.fillPath(p, Qt::white);
        g.end();
        QVector<quint8> out(W * H);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) out[y * W + x] = quint8(qAlpha(im.pixel(x, y)));
        return out;
    }
    // o mesmo que Stroke::mergePatch faz com as camadas de verdade
    void add(const Shape &s, Meet meet, qreal pen = 5)
    {
        const QVector<quint8> newInk = render(s.line, pen), shape = render(s.fill, 0);
        const int n = W * H;
        QVector<quint8> keep(n), cut(n);
        meetMasks(meet, n, ink.constData(), fill.constData(), newInk.constData(), shape.constData(), keep.data(), cut.data());
        for (int i = 0; i < n; i++) {
            const int a = mul255(newInk[i], keep[i]);
            const int rest = mul255(ink[i], 255 - cut[i]);
            ink[i] = quint8(a + mul255(rest, 255 - a));
            fill[i] = quint8(shape[i] + mul255(fill[i], 255 - shape[i]));
        }
    }
    int inkAt(int x, int y) const { return ink[y * W + x]; }
    int fillAt(int x, int y) const { return fill[y * W + x]; }
};

static Shape ellipse(qreal cx, qreal cy, qreal rx, qreal ry)
{
    return buildShape(Ellipse, {QPointF(cx - rx, cy - ry), QPointF(cx + rx, cy + ry)});
}

int main()
{
    // --- juntar: a linha some onde uma entra na outra ---------------------------
    {
        Canvas c;
        c.add(ellipse(90, 100, 50, 40), Join);
        c.add(ellipse(150, 100, 50, 40), Join);
        check(c.inkAt(140, 100) == 0, "juntar: sobrou a linha da primeira dentro da segunda");
        check(c.inkAt(100, 100) == 0, "juntar: sobrou a linha da segunda dentro da primeira");
        check(c.inkAt(40, 100) == 255 && c.inkAt(200, 100) == 255, "juntar: faltou contorno do lado de fora");
        check(c.fillAt(120, 100) == 255, "juntar: buraco no fundo do encontro");
        // o contorno de fora não pode ter falha: todo ponto da borda do fundo tem tinta por perto
        int gaps = 0;
        for (int y = 3; y < Canvas::H - 3; y++) for (int x = 3; x < Canvas::W - 3; x++) {
            if (c.fillAt(x, y) < 128 || (c.fillAt(x - 1, y) >= 128 && c.fillAt(x + 1, y) >= 128
                                         && c.fillAt(x, y - 1) >= 128 && c.fillAt(x, y + 1) >= 128)) continue;
            int best = 0;
            for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) best = qMax(best, c.inkAt(x + dx, y + dy));
            if (best < 200) gaps++;
        }
        check(gaps == 0, "juntar: falha no contorno");
    }
    // --- a ordem não importa ao juntar ------------------------------------------
    {
        Canvas a, b;
        a.add(ellipse(90, 100, 50, 40), Join); a.add(ellipse(150, 100, 50, 40), Join);
        b.add(ellipse(150, 100, 50, 40), Join); b.add(ellipse(90, 100, 50, 40), Join);
        int far = 0;
        for (int i = 0; i < a.ink.size(); i++) far += qAbs(a.ink[i] - b.ink[i]) > 40 ? 1 : 0;
        check(far == 0, "juntar: o resultado mudou com a ordem das formas");
    }
    // --- na frente e atrás -------------------------------------------------------
    {
        Canvas c;
        c.add(ellipse(90, 100, 50, 40), Join);
        c.add(ellipse(150, 100, 50, 40), Above);
        check(c.inkAt(100, 100) == 255, "na frente: a forma nova perdeu o contorno");
        check(c.inkAt(140, 100) == 0, "na frente: a de baixo apareceu por cima");
        Canvas d;
        d.add(ellipse(90, 100, 50, 40), Join);
        d.add(ellipse(150, 100, 50, 40), Below);
        check(d.inkAt(140, 100) == 255, "atrás: a forma da frente perdeu o contorno");
        check(d.inkAt(100, 100) == 0, "atrás: a nova apareceu por cima");
        check(d.inkAt(200, 100) == 255, "atrás: faltou o pedaço que sobra para fora");
    }
    // --- formas dentro da caixa arrastada ---------------------------------------
    for (Kind k : {Ellipse, Box, Cloud, Burst}) {
        for (const QRectF &r : {QRectF(20, 30, 180, 120), QRectF(60, 10, 40, 170), QRectF(10, 80, 220, 30)}) {
            const Shape s = buildShape(k, {r.bottomRight(), r.topLeft()});  // arrastar ao contrário também vale
            const QRectF b = s.fill.boundingRect();
            const qreal slack = 0.08 * qMax(r.width(), r.height());
            check(r.adjusted(-slack, -slack, slack, slack).contains(b), "forma passou da caixa arrastada");
            check(b.width() > r.width() * 0.75 && b.height() > r.height() * 0.75, "forma muito menor que a caixa");
            check(s.fill.contains(r.center()), "forma sem miolo no centro");
        }
        check(buildShape(k, {QPointF(5, 5), QPointF(6, 6)}).isEmpty(), "toque sem arrastar criou uma forma");
    }
    // --- rabicho: largo na raiz, fino na ponta, sem linha na raiz ----------------
    {
        QVector<QPointF> hand;
        for (int i = 0; i <= 60; i++) hand << QPointF(120 + 40 * std::sin(i * 0.03), 60 + i * 2.0);
        const Shape s = buildShape(Tail, hand);
        check(!s.isEmpty(), "rabicho vazio");
        check(QLineF(s.fill.pointAtPercent(0), hand.first()).length() > 8, "rabicho sem largura na raiz");
        qreal tip = 1e9;
        for (int i = 0; i <= 200; i++) tip = qMin(tip, QLineF(s.line.pointAtPercent(i / 200.0), hand.last()).length());
        check(tip < 3, "a ponta do rabicho não chegou onde a mão parou");
        Canvas c;
        c.add(ellipse(120, 60, 70, 40), Join, 4);
        c.add(s, Join, 4);
        check(c.inkAt(142, 99) == 0 && c.fillAt(142, 99) == 255, "o rabicho não abriu passagem no balão");
    }
    // --- bolinhas: três, separadas e cada vez menores ----------------------------
    {
        const Shape s = buildShape(Bubbles, {QPointF(20, 20), QPointF(60, 60), QPointF(100, 100), QPointF(150, 150)});
        const QList<QPolygonF> parts = s.fill.toSubpathPolygons();
        check(parts.size() == 3, "deviam ser três bolinhas");
        for (int i = 1; i < parts.size(); i++) {
            check(parts[i].boundingRect().width() < parts[i - 1].boundingRect().width(), "bolinha maior que a anterior");
            check(!parts[i].boundingRect().intersects(parts[i - 1].boundingRect().adjusted(6, 6, -6, -6)), "bolinhas grudadas");
        }
    }
    // --- a caneta fecha só o que está quase fechado ------------------------------
    {
        QPainterPath nearly, open;
        nearly.arcMoveTo(20, 20, 100, 80, 0); nearly.arcTo(20, 20, 100, 80, 0, 345);
        open.arcMoveTo(20, 20, 100, 80, 0); open.arcTo(20, 20, 100, 80, 0, 200);
        check(shouldCloseLine(nearly), "elipse quase fechada ficou aberta");
        check(!shouldCloseLine(open), "traço aberto foi fechado");
        check(!shouldCloseLine(QPainterPath()), "caminho vazio");
    }
    std::printf(s_errors ? "   balão: %d erro(s)\n" : "   ok  balão: juntar, na frente, atrás, 6 formas, rabicho e fechamento\n", s_errors);
    return s_errors ? 1 : 0;
}
