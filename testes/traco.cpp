// Teste da camada de traço (NanquimLineGeometry.h): cortar no cruzamento não deixa sobra nem
// encosta no que fica, e corrigir a linha não solta as pontas.
#include "NanquimLineGeometry.h"
#include <QImage>
#include <QPainter>
#include <cstdio>

using namespace NanquimLine;

static int s_errors = 0;
static void check(bool ok, const char *what)
{
    if (!ok) { std::printf("   ERRO  %s\n", what); s_errors++; }
}

static const int W = 640, H = 512;
using Mask = QVector<quint8>;

static Mask ink(const Path &p, qreal pen)
{
    QImage im(W, H, QImage::Format_ARGB32_Premultiplied);
    im.fill(0);
    QPainter g(&im);
    g.setRenderHint(QPainter::Antialiasing);
    g.strokePath(toPainterPath(p), QPen(Qt::white, pen, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    g.end();
    Mask out(W * H);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) out[y * W + x] = quint8(qAlpha(im.pixel(x, y)));
    return out;
}
static void measureIn(Path *p, const Mask &m)
{
    measure(p, [&](int x, int y) { return x < 0 || y < 0 || x >= W || y >= H ? 0 : int(m[y * W + x]); }, 60);
}
static Mask trimmed(Mask m, const Trimmer &t)
{
    for (int ty = 0; ty < H; ty += 64) {
        for (int tx = 0; tx < W; tx += 64) {
            quint8 tile[64 * 64];
            for (int y = 0; y < 64; y++) memcpy(tile + y * 64, m.constData() + (ty + y) * W + tx, 64);
            const int look = t.look(QRectF(tx, ty, 64, 64));
            if (look == 2) memset(tile, 0, sizeof tile);
            if (look == 1) t.apply(tile, QPoint(tx, ty), 64);
            for (int y = 0; y < 64; y++) memcpy(m.data() + (ty + y) * W + tx, tile + y * 64, 64);
        }
    }
    return m;
}
static Path wave(QPointF a, QPointF b, qreal bend, int n = 12)
{
    Path p;
    const QPointF side(-(b - a).y(), (b - a).x());
    for (int i = 0; i <= n; i++) {
        const qreal t = qreal(i) / n;
        Node x;
        x.p = lerp(a, b, t) + side * (bend * std::sin(M_PI * t));
        x.time = i * 10;
        p.nodes << x;
    }
    for (int i = 0; i <= n; i++) soften(&p, i);
    return p;
}

// apaga A em volta de t, até os cruzamentos com os outros
struct Erased { QVector<Path> left; Mask mask; };
static Erased eraseAt(const Path &a, const Mask &ma, const QVector<Path> &others, qreal t)
{
    const Samples sa = flatten(a);
    const Grid grid(sa);
    QVector<Crossing> all;
    addCrossings(sa, grid, sa, true, &all);
    for (const Path &o : others) addCrossings(sa, grid, flatten(o), false, &all);
    const Erasure cut = eraseSpan(a, all, t);
    Erased e;
    e.left = cut.left;
    e.mask = trimmed(ma, Trimmer(cut.keep, cut.gone, cut.cuts));
    return e;
}

int main()
{
    // ---- o pedaço de uma curva passa pelos mesmos lugares
    {
        const Path p = wave({40, 300}, {600, 220}, 0.25);
        const Path a = piece(p, 0, 4.37), b = piece(p, 4.37, 9.81), c = piece(p, 9.81, p.last());
        qreal worst = 0;
        const Samples whole = flatten(p, 0.5);
        for (const Path *part : {&a, &b, &c})
            for (const Sample &s : flatten(*part, 3)) worst = qMax(worst, nearest(whole, s.p).distance);
        check(worst < 0.05, "o pedaço da curva sai do lugar");
        check(length(a.nodes.last().p - b.nodes.first().p) < 1e-6 && length(b.nodes.last().p - c.nodes.first().p) < 1e-6,
              "os pedaços não se encontram");
    }
    // ---- a sobra some até o cruzamento, em qualquer ângulo e grossura
    int cases = 0;
    qreal worstLeft = 0;
    int worstKept = 0;
    for (int angle = 25; angle <= 155; angle += 13) {
        for (qreal pa : {3.0, 8.0, 18.0}) {
            for (qreal pb : {5.0, 12.0}) {
                const qreal k = angle * M_PI / 180;
                Path a = wave({60, 256}, {420, 256}, 0.0);
                const QPointF mid(330, 256), dir(std::cos(k), std::sin(k));
                Path b = wave(mid - dir * 190, mid + dir * 190, 0.03);
                const Mask ma = ink(a, pa), mb = ink(b, pb);
                measureIn(&a, ma);
                measureIn(&b, mb);
                check(qAbs(a.nodes[5].r - pa / 2) < 0.8, "a grossura medida não bate");
                const Erased e = eraseAt(a, ma, {b}, a.last() - 0.4);
                check(e.left.size() == 1, "devia sobrar um pedaço só");
                // do lado de fora da outra linha não pode sobrar tinta de A que B não cubra
                const Samples sb = flatten(b, 1);
                const QPointF at = e.left[0].nodes.last().p;
                for (int y = 0; y < H; y++) {
                    for (int x = 0; x < W; x++) {
                        const QPointF c(x + 0.5, y + 0.5);
                        const int i = y * W + x;
                        if (!ma[i] && !e.mask[i]) continue;
                        const Hit h = nearest(sb, c);
                        const bool outside = cross(dir, c - pointAt(b, h.t)) * (dir.y() > 0 ? -1 : 1) > 0;
                        if (outside && h.distance > pb / 2 + 1.5 && c.x() > at.x() - 60) {
                            // raspando, o corte é limitado; aí a sobra fica no máximo com a grossura da linha
                            const bool flush = angle >= 55 && angle <= 125;
                            if (flush) worstLeft = qMax(worstLeft, qreal(e.mask[i]));
                        }
                        // o que fica não muda nem um ponto
                        if (c.x() < at.x() - 2.2 * pa - pb - 6) worstKept = qMax(worstKept, qAbs(int(e.mask[i]) - int(ma[i])));
                    }
                }
                cases++;
            }
        }
    }
    check(worstLeft == 0, "sobrou tinta do outro lado do cruzamento");
    check(worstKept == 0, "a parte que fica mudou");
    std::printf("   apagar até o cruzamento: %d casos, sobra %g, mudança no que fica %d\n", cases, worstLeft, worstKept);

    // ---- as duas sobras de um cruzamento apagadas, uma depois da outra: o canto sai cheio
    int bitten = 0, over = 0;
    for (int angle : {50, 70, 90, 110, 130}) {
        for (qreal pa : {4.0, 9.0, 20.0}) {
            const qreal pb = 12, k = angle * M_PI / 180;
            Path a = wave({60, 256}, {420, 256}, 0.0);
            const QPointF mid(330, 256), dir(std::cos(k), std::sin(k));
            Path b = wave(mid - dir * 190, mid + dir * 190, 0.0);
            const Mask ma = ink(a, pa), mb = ink(b, pb);
            measureIn(&a, ma);
            measureIn(&b, mb);
            const Erased first = eraseAt(a, ma, {b}, a.last() - 0.4);
            const Erased second = eraseAt(b, mb, {first.left[0]}, b.last() - 0.4);
            check(second.left.size() == 1, "a segunda sobra devia deixar um pedaço");
            // o certo: A cortada rente ao meio de B; B vira ali, com o canto redondo da mais grossa
            const qreal ra = first.left[0].nodes.last().r, rb = second.left[0].nodes.last().r, round = qMax(ra, rb);
            const QPointF side = QPointF(-dir.y(), dir.x()) * (dir.y() > 0 ? -1 : 1);
            for (int y = 180; y < 340; y++) for (int x = 250; x < 410; x++) {
                const int i = y * W + x;
                const QPointF c(x + 0.5, y + 0.5);
                const int all = qMax(first.mask[i], second.mask[i]);
                const qreal inA = qMax(qAbs(c.y() - 256) - ra, dot(c - mid, side));
                const qreal inB = qMin(distanceToSegment(c, b.nodes.first().p, mid) - rb, qMax(length(c - mid) - round, qAbs(dot(c - mid, side)) - rb));
                const qreal d = qMin(inA, inB);
                if (d < -1.5 && all < 200) bitten++;
                if (d > 1.8 && all > 8) over++;
            }
        }
    }
    check(bitten == 0, "o canto ficou mordido");
    check(over == 0, "passou do canto");
    std::printf("   cantos: %d pontos faltando, %d passando\n", bitten, over);

    // ---- uma linha que dá a volta: apagar o rabo não abre buraco onde ela passa por cima dela
    {
        Path a;
        for (int i = 0; i <= 40; i++) {
            Node n;
            const qreal t = i / 40.0 * 2 * M_PI * 1.25 + M_PI * 0.75;
            n.p = QPointF(320, 256) + QPointF(std::cos(t), std::sin(t)) * (120 + i * 0.0);
            if (i > 34) n.p += QPointF(1, 0.35) * (i - 34) * 14;
            n.time = i * 10;
            a.nodes << n;
        }
        for (int i = 0; i < a.nodes.size(); i++) soften(&a, i);
        const Mask ma = ink(a, 10);
        measureIn(&a, ma);
        const Samples sa = flatten(a);
        QVector<Crossing> self;
        addCrossings(sa, Grid(sa), sa, true, &self);
        check(self.size() >= 2, "não achou a volta da linha");
        const Erased e = eraseAt(a, ma, {}, a.last() - 0.3);
        // o que fica, desenhado de novo, tem que estar inteiro
        int hole = 0;
        const Mask whole = ink(e.left.value(0), 8);
        for (int i = 0; i < W * H; i++) if (whole[i] == 255 && e.mask[i] < 200) hole++;
        check(hole < 40, "abriu buraco na volta da linha");
        std::printf("   volta: %d cruzamentos, buraco de %d pontos\n", self.size(), hole);
    }
    // ---- fio que nasce na borda de outro conta como cruzamento
    {
        Path a = wave({100, 200}, {500, 200}, 0), b = wave({300, 206}, {320, 400}, 0.05);
        Mask ma = ink(a, 14), mb = ink(b, 6);
        measureIn(&a, ma);
        measureIn(&b, mb);
        const Samples sa = flatten(a);
        QVector<Crossing> all;
        addCrossings(sa, Grid(sa), flatten(b), false, &all);
        check(all.size() == 1 && qAbs(pointAt(a, all[0].t).x() - 300) < 4, "a ponta encostada devia contar uma vez");
    }
    // ---- puxar
    {
        const Path p = wave({60, 256}, {580, 256}, 0.1, 40);
        const Path q = pull(p, 20, QPointF(0, -40), 200);
        check(length(q.nodes[20].p - p.nodes[20].p - QPointF(0, -40)) < 1e-6, "o ponto puxado não veio junto");
        check(length(q.nodes.first().p - p.nodes.first().p) < 1e-6 && length(q.nodes.last().p - p.nodes.last().p) < 1e-6, "a ponta se mexeu");
        const Path e = pull(p, p.last(), QPointF(10, 30), 200);
        check(length(e.nodes.last().p - p.nodes.last().p - QPointF(10, 30)) < 1e-6, "a ponta puxada não veio");
        const Path near1 = pull(p, 3, QPointF(0, 30), 400);
        check(length(near1.nodes.first().p - p.nodes.first().p) < 1e-6, "puxar perto da ponta soltou a ponta");
    }
    // ---- suavizar tira o tremido e não encolhe a linha
    {
        Path p = wave({60, 256}, {580, 256}, 0.1, 80);
        const Path clean = p;
        for (int i = 1; i < 80; i++) p.nodes[i].p += QPointF(0, i % 2 ? 2.5 : -2.5);
        const auto rough = [&](const Path &x) {
            qreal s = 0;
            for (int i = 1; i < 80; i++) s += qAbs((x.nodes[i - 1].p.y() + x.nodes[i + 1].p.y()) / 2 - x.nodes[i].p.y());
            return s / 79;
        };
        const qreal before = rough(p);
        for (int i = 0; i < 12; i++) smooth(&p, {60, 256}, {580, 256}, 200, 0.6);
        check(rough(p) < before * 0.1, "suavizar não tirou o tremido");
        qreal off = 0;
        for (const Node &n : p.nodes) off = qMax(off, nearest(flatten(clean), n.p).distance);
        check(off < 4, "suavizar tirou a linha do lugar");
    }
    // ---- engrossar só onde a caneta passa
    {
        Path p = wave({60, 256}, {580, 256}, 0, 40);
        check(thicken(&p, {320, 256}, {320, 256}, 60, 2.0), "engrossar não pegou");
        check(qAbs(p.nodes[20].width - 2) < 0.15 && p.nodes[5].width == 1, "engrossou no lugar errado");
    }
    // ---- empurrar: a linha vai com a caneta, sem quina, sem dobrar e sem cruzar a vizinha
    {
        Path line; // reta de dois pontos, o pior caso: não tem onde curvar
        line.nodes = {wave({60, 256}, {580, 256}, 0, 1).nodes.first(), wave({60, 256}, {580, 256}, 0, 1).nodes.last()};
        const Path before = line;
        Path base = line;
        check(push(&line, &base, {320, 250}, {320, 310}, 80, 1), "empurrar não pegou no meio de uma reta comprida");
        check(line.nodes.size() == base.nodes.size() && line.nodes.size() > 6, "a reta não ganhou pontos");
        qreal low = 0, outside = 0, corner = 1, drift = 0;
        for (const Sample &x : flatten(line, 1)) {
            low = qMax(low, x.p.y() - 256);
            if (qAbs(x.p.x() - 320) > 82) outside = qMax(outside, qAbs(x.p.y() - 256));
        }
        const Samples fine = flatten(line, 1);
        for (int i = 6; i + 6 < fine.size(); i += 3) corner = qMin(corner, dot(unit(fine[i].p - fine[i - 6].p), unit(fine[i + 6].p - fine[i].p)));
        for (const Sample &x : flatten(base, 1)) drift = qMax(drift, nearest(flatten(before, 1), x.p).distance);
        check(low > 45 && low < 61, "a linha não foi com a caneta");
        check(outside < 0.5, "mexeu fora do pincel");
        check(corner > 0.8, "empurrar deixou quina");
        check(drift < 0.01, "ganhar pontos mudou a linha de antes");

        Path still = before, stillBase = before;
        check(!push(&still, &stillBase, {320, 400}, {330, 420}, 80, 1) && still.nodes.size() == 2, "pegou uma linha longe");
        check(!push(&still, &stillBase, {320, 256}, {320, 256}, 80, 1) && still.nodes.size() == 2, "o toque parado mexeu na linha");

        // duas linhas vizinhas, com a caneta indo e voltando por cima das duas
        Path up = wave({60, 250}, {580, 250}, 0.02, 30), down = wave({60, 262}, {580, 262}, 0.02, 30), b1 = up, b2 = down;
        QPointF pen(200, 200);
        for (int k = 1; k <= 60; k++) {
            const QPointF to(200 + k * 4, 256 + 70 * std::sin(k * 0.45));
            push(&up, &b1, pen, to, 60, 0.8);
            push(&down, &b2, pen, to, 60, 0.8);
            pen = to;
        }
        const Samples s1 = flatten(up, 1), s2 = flatten(down, 1);
        bool crossed = false;
        for (int i = 0; i + 1 < s1.size(); i++) {
            for (int k = 0; k + 1 < s2.size(); k++) crossed |= bool(QLineF(s1[i].p, s1[i + 1].p).intersects(QLineF(s2[k].p, s2[k + 1].p), nullptr) == QLineF::BoundedIntersection);
        }
        check(!crossed, "as linhas vizinhas se cruzaram");
        check(up.nodes.size() < 900, "pontos demais depois de muitas passadas");
        std::printf("   empurrar 60 vezes: de 31 para %d pontos\n", int(up.nodes.size()));

        // cada lugar em volta da linha entortada volta para o seu lugar na de antes
        const Counterpart where(line, base);
        const QVector<int> among = where.around(QRectF(256, 256, 64, 64));
        qreal wrong = 0;
        for (const Sample &x : flatten(line, 3)) {
            if (!QRectF(256, 256, 64, 64).contains(x.p)) continue;
            wrong = qMax(wrong, length(where.back(x.p, among) - pointAt(base, x.t)));
        }
        check(wrong < 0.6, "o lugar da mordida da borracha saiu errado");
        const Counterpart same(base, base);
        const QPointF probe(300, 262);
        check(length(same.back(probe, same.around(QRectF(256, 256, 64, 64))) - probe) < 1e-6, "sem mexer, o lugar deveria ser o mesmo");
    }
    // ---- ligar
    {
        const Path a = wave({60, 256}, {250, 256}, 0.1), b = wave({300, 250}, {560, 300}, 0.1);
        const Path j = join(a, b);
        qreal biggest = 0;
        const Samples s = flatten(j, 1);
        for (int i = 1; i < s.size(); i++) biggest = qMax(biggest, length(s[i].p - s[i - 1].p));
        check(biggest < 33 && length(j.nodes.first().p - a.nodes.first().p) < 1e-6 && length(j.nodes.last().p - b.nodes.last().p) < 1e-6,
              "a emenda não ligou as pontas");
        bool time = true;
        for (int i = 1; i < j.nodes.size(); i++) time &= j.nodes[i].time >= j.nodes[i - 1].time;
        check(time, "o tempo andou para trás na emenda");
        const Path r = reversed(a);
        check(length(r.nodes.first().p - a.nodes.last().p) < 1e-9 && r.nodes.last().time >= r.nodes.first().time, "inverter a linha falhou");
    }
    // ---- transformar e formas prontas
    {
        const Path p = wave({60, 256}, {250, 256}, 0.1);
        const Path q = mapped(p, QTransform::fromScale(2, 2));
        check(qAbs(q.nodes[3].width - 2) < 1e-6 && length(q.nodes[3].p - p.nodes[3].p * 2) < 1e-6, "ampliar a linha falhou");
        QPainterPath e;
        e.addEllipse(100, 100, 200, 120);
        const QVector<Path> f = fromPainterPath(e);
        check(f.size() == 1 && f[0].nodes.size() == 5 && toPainterPath(f[0]).boundingRect() == e.boundingRect(), "a elipse mudou");
        check(keyPoints(flatten(p), 2).size() >= 3, "poucos pontos de ajuste");
    }
    std::printf(s_errors ? "   %d erros\n" : "   tudo certo\n", s_errors);
    return s_errors ? 1 : 0;
}
