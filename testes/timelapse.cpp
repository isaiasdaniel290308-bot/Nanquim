// Gravação do time-lapse: o que é lido é o que foi desenhado, o desfazer some do vídeo,
// um arquivo cortado continua valendo, e o vídeo tem a duração e a forma pedidas.
#include "NanquimTimelapseFile.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <cstdio>

using namespace NanquimTimelapse;
static int s_bad = 0;
#define CHECK(x) do { if (!(x)) { s_bad++; printf("   FALHOU linha %d: %s\n", __LINE__, #x); } } while (0)

static Writer::Source from(const QImage &page)
{
    return [&page](const QRect &r, QRgb *to) {
        for (int y = r.top(); y <= r.bottom(); y++, to += r.width()) {
            memcpy(to, reinterpret_cast<const QRgb *>(page.constScanLine(y)) + r.left(), size_t(r.width()) * 4);
        }
    };
}

static int worst(const QImage &a, const QImage &b)
{
    if (a.size() != b.size()) return 999;
    int d = 0;
    for (int y = 0; y < a.height(); y++) for (int x = 0; x < a.width(); x++) {
        d = qMax(d, qAbs(qGray(a.pixel(x, y)) - qGray(b.pixel(x, y))));
    }
    return d;
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QTemporaryDir dir;
    const QString path = dir.filePath("a.nqtl");
    const std::atomic<bool> go{false};

    // página transparente de 4000 × 5600, traços pretos
    QImage page(4000, 5600, QImage::Format_ARGB32);
    page.fill(Qt::transparent);
    Writer writer(path);
    const QSize reduced = recordedSize(page.size());
    CHECK(reduced == QSize(1143, 1600));
    CHECK(writer.capture(page.size(), QByteArray(), from(page), 1000));
    QVector<QImage> truth{writer.canvas().copy()};
    const auto stroke = [&](int i) {
        const QPoint a(300 + i * 97 % 3300, 200 + i * 211 % 5000), b(a + QPoint(350, 260));
        { QPainter g(&page); g.setRenderHint(QPainter::Antialiasing); g.setPen(QPen(i % 7 ? Qt::black : Qt::red, 14, Qt::SolidLine, Qt::RoundCap)); g.drawLine(a, b); }
        QByteArray grid(blocksAcross(reduced.width()) * blocksAcross(reduced.height()), '\0');
        markBlocks(grid, page.size(), reduced, QRect(a, b).adjusted(-8, -8, 8, 8));
        return grid;
    };
    double ms = 0;
    for (int i = 1; i <= 300; i++) {
        const QByteArray grid = stroke(i);
        QElapsedTimer t; t.start();
        CHECK(writer.capture(page.size(), grid, from(page), quint32(1000 + i * 3)));
        ms += t.nsecsElapsed() / 1e6;
        // o que foi marcado basta: a página inteira conferida de novo não acha mais nada
        if (i % 50 == 0) CHECK(!writer.capture(page.size(), QByteArray(), from(page), 1));
        truth << writer.canvas().copy();
    }
    printf("   gravar um traço: %.2f ms em média; 300 traços: %.0f KB\n", ms / 300, QFileInfo(path).size() / 1024.0);
    CHECK(QFileInfo(path).size() < 4 * 1024 * 1024);
    {
        Reader r;
        CHECK(r.open(path));
        CHECK(r.frames().size() == 301);
        for (int i : {300, 0, 150, 151, 149, 299, 7, 300}) CHECK(worst(r.page(i), truth[i]) < 60);
        CHECK(workSeconds(r.frames()) == 900);
        QElapsedTimer t; t.start();
        for (int i = 0; i <= 300; i++) r.page(i);
        printf("   ler do começo ao fim: %.2f ms por passo\n", t.nsecsElapsed() / 1e6 / 301);
    }

    // desfazer: a página volta a ser igual, e o vai e volta sai do vídeo
    const QImage before = page.copy();
    const QByteArray grid = stroke(900);
    CHECK(writer.capture(page.size(), grid, from(page), 3000));
    page = before;
    CHECK(writer.capture(page.size(), grid, from(page), 3003));
    CHECK(writer.capture(page.size(), stroke(901), from(page), 3006));
    {
        Reader r;
        CHECK(r.open(path));
        CHECK(r.frames().size() == 304);
        const QVector<int> kept = keptFrames(r.frames(), true);
        CHECK(kept.size() == 302 && kept.last() == 303 && kept[300] == 300);
        CHECK(keptFrames(r.frames(), false).size() == 304);
        for (int seconds : {15, 30, 60}) {
            Options o; o.seconds = seconds;
            const QVector<int> p = plan(r.frames(), o);
            CHECK(p.size() == seconds * FPS);
            CHECK(p.first() == 0 && p.last() == 303 && std::is_sorted(p.begin(), p.end()));
            o.startFinished = true;
            CHECK(plan(r.frames(), o).size() == seconds * FPS && plan(r.frames(), o).first() == 303);
        }
        Options all; all.seconds = 0;
        CHECK(plan(r.frames(), all).size() == 302 * 3 + 60);
    }

    // a sessão seguinte continua no mesmo arquivo, mesmo com o fim cortado
    {
        QFile f(path);
        CHECK(f.open(QIODevice::ReadWrite) && f.resize(f.size() - 100));
        f.close();
        Writer again(path);
        CHECK(again.capture(page.size(), QByteArray(), from(page), 5000));
        CHECK(again.capture(page.size(), stroke(950), from(page), 5003));
        Reader r;
        CHECK(r.open(path));
        CHECK(r.frames().size() == 305);
        CHECK(worst(r.page(304), again.canvas()) < 60);
        // girar ou cortar a página recomeça com outro tamanho
        const QImage wide = page.copy(0, 0, 3000, 2000);
        CHECK(again.capture(wide.size(), QByteArray(), from(wide), 5010));
    }

    // resumir
    {
        QImage lastPage;
        { Reader r; r.open(path); lastPage = r.page(r.frames().size() - 1).copy(); }
        CHECK(condense(path, go));
        Reader r;
        CHECK(r.open(path));
        printf("   resumir: %lld KB em %d passos\n", qlonglong(QFileInfo(path).size() / 1024), r.frames().size());
        CHECK(r.frames().size() < 160);
        CHECK(worst(r.page(r.frames().size() - 1), lastPage) < 60);
        CHECK(!condense(path, go));   // com alguém lendo, não troca o arquivo
    }

    // gravação antiga: um JPEG por quadro
    {
        QStringList names;
        QImage old(1130, 1600, QImage::Format_RGB32);
        old.fill(Qt::white);
        for (int i = 0; i < 12; i++) {
            { QPainter g(&old); g.fillRect(100 + i * 60, 300, 40, 700, Qt::black); }
            names << dir.filePath(QStringLiteral("frame_%1.jpg").arg(i, 6, 10, QLatin1Char('0')));
            CHECK(old.save(names.last(), "JPG", 82));
        }
        const QString to = dir.filePath("b.nqtl");
        CHECK(convertOld(names, to, go));
        Reader r;
        CHECK(r.open(to) && r.frames().size() == 12);
        CHECK(!r.frames()[5].key && r.frames()[5].blocks < 400);
        CHECK(worst(r.page(11), old) < 80);
    }

    // forma e tamanho do vídeo
    Look look;
    CHECK(videoSize(reduced, look) == QSize(1080, 1504) || videoSize(reduced, look) == QSize(1080, 1520));
    look.shape = Tall; CHECK(videoSize(reduced, look) == QSize(1080, 1920));
    look.shape = Square; CHECK(videoSize(reduced, look) == QSize(1080, 1080));
    look.shape = Portrait; CHECK(videoSize(reduced, look) == QSize(1080, 1344));
    look.shape = Wide; CHECK(videoSize(reduced, look) == QSize(1920, 1080));
    look.shape = Classic; CHECK(videoSize(reduced, look) == QSize(1440, 1080));
    look.size = 720; look.shape = Tall; CHECK(videoSize(reduced, look) == QSize(720, 1280));
    look = Look();
    {
        const QSize v = videoSize(reduced, look);
        CHECK(canvasRect(reduced, v, look) == QRect(QPoint(0, 0), v));
        QImage red(reduced, QImage::Format_RGB32);
        red.fill(QColor(200, 30, 30));
        look.shape = Wide;
        const QSize wide = videoSize(reduced, look);
        const QImage frame = compose(red, wide, look, wide);
        CHECK(frame.pixel(10, 500) == qRgb(0, 0, 0) && frame.pixel(960, 500) == qRgb(200, 30, 30));
        QByteArray yuv(wide.width() * wide.height() * 3 / 2, '\0');
        toYuv(frame, reinterpret_cast<uchar *>(yuv.data()));
        const uchar *d = reinterpret_cast<const uchar *>(yuv.constData());
        CHECK(d[0] == 16 && qAbs(d[500 * 1920 + 960] - 72) <= 2);
        // de volta para RGB, a cor é a mesma
        const double Y = (d[500 * 1920 + 960] - 16) / 219.0;
        const double U = (d[1920 * 1080 + 250 * 960 + 480] - 128) / 224.0, V = (d[1920 * 1080 * 5 / 4 + 250 * 960 + 480] - 128) / 224.0;
        CHECK(qAbs((Y + 1.5748 * V) * 255 - 200) < 4);
        CHECK(qAbs((Y - 0.1873 * U - 0.4681 * V) * 255 - 30) < 4);
        CHECK(qAbs((Y + 1.8556 * U) * 255 - 30) < 5);
    }

    // o original e a cópia recuperada viram uma gravação só
    {
        const QString one = dir.filePath("um.nqtl"), two = dir.filePath("dois.nqtl"), both = dir.filePath("junto.nqtl");
        QImage p(800, 600, QImage::Format_ARGB32);
        const auto fill = [&p](int v) { p.fill(QColor(v, v, v)); };
        QVector<QImage> shots;
        { Writer w(one); for (int i = 0; i < 6; i++) { fill(250 - i * 20); CHECK(w.capture(p.size(), QByteArray(), from(p), quint32(100 + i * 10))); shots << w.canvas().copy(); } }
        QVector<QImage> later;
        { Writer w(two); for (int i = 0; i < 4; i++) { fill(100 - i * 20); CHECK(w.capture(p.size(), QByteArray(), from(p), quint32(135 + i * 10))); later << w.canvas().copy(); } }
        CHECK(join(one, two, both));
        {
            Reader r;
            CHECK(r.open(both));
            CHECK(r.frames().size() == 8);   // 4 do original até 130 s, e os 4 da cópia
            for (int i = 0; i < 4 && r.frames().size() == 8; i++) CHECK(worst(r.page(i), shots[i]) < 6 && worst(r.page(4 + i), later[i]) < 6);
        }
        const auto steps = [&both]() { QFile f(both); return f.open(QIODevice::ReadOnly) ? scan(f).size() : -1; };
        CHECK(join(one, one, both) && steps() == 6);        // a cópia já trazia tudo: nada repete
        CHECK(join(one, QString(), both) && steps() == 6);
        CHECK(join(QString(), two, both) && steps() == 4);
        CHECK(!join(QString(), dir.filePath("nada"), both));
    }

    printf(s_bad ? "   %d falhas\n" : "   tudo certo\n", s_bad);
    return s_bad ? 1 : 0;
}
