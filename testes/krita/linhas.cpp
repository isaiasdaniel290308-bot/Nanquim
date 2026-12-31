// Teste da camada de traço com o motor de verdade do Krita: pinta, apaga, desfaz, salva e mede.
// Compila contra a cópia local do Krita (ver docs/COMO-TRABALHAR-NO-NANQUIM.md).
#include "NanquimLines.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QDir>
#include <QFile>
#include <QPainter>
#include <cstdio>
#include <random>

#include <KoCanvasResourceProvider.h>
#include <KoColorSpaceRegistry.h>
#include <KoCompositeOpRegistry.h>
#include <KisGlobalResourcesInterface.h>
#include <KisViewManager.h>
#include <brushengine/kis_paint_information.h>
#include <brushengine/kis_paintop_preset.h>
#include <brushengine/kis_paintop_registry.h>
#include <brushengine/kis_paintop_settings.h>
#include <KoColorConversionTransformation.h>
#include <kis_annotation.h>
#include <kis_filter_strategy.h>
#include <kis_image.h>
#include <kis_paint_device.h>
#include <kis_paint_layer.h>
#include <kis_painter.h>
#include <kis_meta_data_merge_strategy_registry.h>
#include <kis_processing_applicator.h>
#include <processing/kis_mirror_processing_visitor.h>
#include <kis_undo_stores.h>
#include <kis_group_layer.h>

#include "KisAsynchronousStrokeUpdateHelper.h"
#include "kis_resources_snapshot.h"
#include "strokes/KisFreehandStrokeInfo.h"
#include "strokes/freehand_stroke.h"

using namespace NanquimLine;
static int s_errors = 0;
static void check(bool ok, const char *what)
{
    std::printf("   %s  %s\n", ok ? "ok  " : "ERRO", what);
    std::fflush(stdout);
    if (!ok) s_errors++;
}

struct Page {
    KisSurrogateUndoStore *undo = new KisSurrogateUndoStore();
    KisImageSP image;
    KisPaintLayerSP lines, plain;
    KoCanvasResourceProvider rm;
    KisPaintOpPresetSP brush;

    Page(int w, int h, KisPaintOpPresetSP preset) : brush(preset)
    {
        const KoColorSpace *cs = KoColorSpaceRegistry::instance()->rgb8();
        image = new KisImage(undo, w, h, cs, "teste");
        lines = new KisPaintLayer(image, "tracos", OPACITY_OPAQUE_U8, cs);
        plain = new KisPaintLayer(image, "comum", OPACITY_OPAQUE_U8, cs);
        makeLineLayer(lines);
        image->addNode(plain);
        image->addNode(lines);
        KisViewManager::initializeResourceManager(&rm);
        QVariant v;
        v.setValue(KoColor(Qt::black, cs));
        rm.setResource(KoCanvasResource::ForegroundColor, v);
        v.setValue(KoColor(Qt::white, cs));
        rm.setResource(KoCanvasResource::BackgroundColor, v);
        v.setValue(preset);
        rm.setResource(KoCanvasResource::CurrentPaintOpPreset, v);
        rm.setResource(KoCanvasResource::CurrentCompositeOp, QString(COMPOSITE_OVER));
        rm.setResource(KoCanvasResource::Opacity, 1.0);
        rm.setResource(KoCanvasResource::MirrorHorizontal, false);
        rm.setResource(KoCanvasResource::MirrorVertical, false);
        rm.setResource(KoCanvasResource::EraserMode, false);
    }
    void stroke(KisNodeSP node, const QVector<QPointF> &p, bool erase = false, bool wait = true)
    {
        rm.setResource(KoCanvasResource::EraserMode, erase);
        KisResourcesSnapshotSP res = new KisResourcesSnapshot(image, node, &rm);
        KisStrokeStrategy *s = newStroke(res, {new KisFreehandStrokeInfo()}, kundo2_noi18n("traço"), 0);
        KisStrokeId id = image->startStroke(s);
        KisPaintInformation last;
        for (int i = 0; i < p.size(); i++) {
            const qreal t = qreal(i) / qMax(1, p.size() - 1);
            KisPaintInformation pi(p[i], erase ? 1.0 : 0.25 + 0.75 * std::sin(M_PI * t), 0, 0, 0, 0, 1, i * 8, 1);
            if (i) image->addJob(id, new FreehandStrokeStrategy::Data(0, last, pi));
            else if (p.size() == 1) image->addJob(id, new FreehandStrokeStrategy::Data(0, pi));
            last = pi;
        }
        image->addJob(id, new KisAsynchronousStrokeUpdateHelper::UpdateData(true));
        image->endStroke(id);
        if (wait) image->waitForDone();
    }
};

static QVector<QPointF> curve(QPointF a, QPointF b, qreal bend, int n = 40)
{
    QVector<QPointF> p;
    const QPointF side(-(b - a).y(), (b - a).x());
    for (int i = 0; i <= n; i++) {
        const qreal t = qreal(i) / n;
        p << a + (b - a) * t + side * bend * std::sin(M_PI * t);
    }
    return p;
}
static QImage shot(KisNodeSP n, KisImageSP image) { return n->paintDevice()->convertToQImage(nullptr, image->bounds()); }
static int worst(const QImage &a, const QImage &b, double *mean = nullptr)
{
    int w = 0;
    double sum = 0;
    for (int y = 0; y < a.height(); y++) {
        const QRgb *p = reinterpret_cast<const QRgb*>(a.constScanLine(y)), *q = reinterpret_cast<const QRgb*>(b.constScanLine(y));
        for (int x = 0; x < a.width(); x++) {
            const int d = qAbs(qAlpha(p[x]) - qAlpha(q[x]));
            w = qMax(w, d);
            sum += d;
        }
    }
    if (mean) *mean = sum / a.width() / a.height();
    return w;
}

static KisPaintOpPresetSP brushOf(qreal size, const QString &file = QString())
{
    KisPaintOpPresetSP p;
    if (!file.isEmpty()) {
        p.reset(new KisPaintOpPreset(file));
        if (!p->load(KisGlobalResourcesInterface::instance())) std::printf("   (não abriu %s)\n", qPrintable(file));
    } else {
        p = KisPaintOpRegistry::instance()->defaultPreset(KoID("paintbrush"), KisGlobalResourcesInterface::instance());
        p->settings()->setProperty("PressureSize", true);
        p->settings()->setProperty("SizeUseCurve", true);
        p->settings()->setProperty("SizeSensor", "<!DOCTYPE params><params id=\"pressure\"/>");
    }
    p->settings()->setPaintOpSize(size);
    return p;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    const bool perf = argc > 1 && QByteArray(argv[1]) == "peso";
    const QString folder = qEnvironmentVariable("PINCEIS");
    const QString ink = folder + "/b)_Basic-5_Size_Opacity.kpp";
    {
        std::printf("== desenhar\n");
        Page page(900, 700, brushOf(14, ink));
        const QVector<QVector<QPointF>> strokes = {
            curve({80, 120}, {820, 180}, 0.2), curve({200, 40}, {240, 640}, -0.1), curve({700, 60}, {420, 660}, 0.15),
            curve({60, 500}, {840, 520}, 0.05), {QPointF(450, 350)}, curve({300, 300}, {330, 320}, 0.4, 12)};
        for (const auto &s : strokes) {
            page.stroke(page.lines, s);
            page.stroke(page.plain, s);
        }
        double mean = 0;
        const int d = worst(shot(page.lines, page.image), shot(page.plain, page.image), &mean);
        std::printf("   diferença para a camada comum: pior %d, média %.5f\n", d, mean);
        check(d <= 2, "a camada de traço pinta igual à comum");
        check(stateOf(page.lines)->items.size() == strokes.size() && stateOf(page.lines)->strokes() == strokes.size(), "guardou cada traço");
        check(worstDifference(page.lines) == 0, "a página é igual às linhas guardadas");
        shot(page.lines, page.image).save("/tmp/l1.png");

        std::printf("== desfazer e refazer\n");
        for (int i = 0; i < 4; i++) { page.undo->undo(); page.image->waitForDone(); }
        check(stateOf(page.lines)->items.size() == strokes.size() - 2 && worstDifference(page.lines) == 0, "desfazer leva a linha junto");
        for (int i = 0; i < 4; i++) { page.undo->redo(); page.image->waitForDone(); }
        check(stateOf(page.lines)->items.size() == strokes.size() && worstDifference(page.lines) == 0, "refazer também");
        const StateSP full = stateOf(page.lines);
        check(synced(page.lines) == full, "conferir não muda nada quando está tudo certo");

        std::printf("== pintar a linha de novo com o pincel dela\n");
        {
            const Line &l = *stateOf(page.lines)->items[0];
            const LineSP again = redrawn(l, l.path);
            check(bool(again), "refez a linha");
            if (again) {
                Page other(900, 700, page.brush);
                QSharedPointer<State> s(new State());
                s->items << again;
                LiveEdit e(other.lines);
                e.show(s);
                e.commit(nullptr, kundo2_noi18n("x"));
                Page one(900, 700, page.brush);
                one.stroke(one.plain, strokes[0]);
                const int w = worst(shot(other.lines, other.image), shot(one.plain, one.image), &mean);
                std::printf("   diferença: pior %d, média %.5f; meia grossura %.1f\n", w, mean, again->path.nodes[20].r);
                check(mean < 0.02, "a linha refeita é a mesma");
                Path thick = l.path;
                for (Node &n : thick.nodes) n.width = 2;
                const LineSP fat = redrawn(l, thick);
                check(fat && qAbs(fat->path.nodes[20].r / again->path.nodes[20].r - 2) < 0.15, "engrossar um ponto chega no pincel");
            }
        }

        std::printf("== refazer várias de uma vez\n");
        {
            QVector<QPair<LineSP, Path>> many;
            for (int i = 0; i < 60; i++) for (const LineSP &l : full->items) many << qMakePair(l, l->path);
            QElapsedTimer t;
            t.start();
            const QVector<LineSP> all = redrawnAll(many); // já travou aqui: uma divisão dentro de outra
            check(all.size() == many.size() && all[1]->tiles.size() == full->items[1]->tiles.size(), "todas voltaram");
            std::printf("   %.1f ms por linha\n", t.nsecsElapsed() / 1e6 / many.size());
        }

        std::printf("== borracha comum\n");
        Options::instance()->setEraser(EraseNormal);
        const QVector<QPointF> rub = curve({500, 20}, {520, 690}, 0);
        page.stroke(page.lines, rub, true);
        page.stroke(page.plain, rub, true);
        const int e = worst(shot(page.lines, page.image), shot(page.plain, page.image), &mean);
        std::printf("   diferença para a camada comum: pior %d, média %.5f; linhas %d\n", e, mean, stateOf(page.lines)->items.size());
        check(mean < 0.02, "a borracha apaga igual à comum");
        check(stateOf(page.lines)->items.size() > strokes.size(), "e separa as linhas que cortou");
        check(worstDifference(page.lines) == 0, "a página continua igual às linhas");
        shot(page.lines, page.image).save("/tmp/l2.png");
        page.undo->undo(); page.image->waitForDone();
        page.undo->undo(); page.image->waitForDone();
        check(stateOf(page.lines) == full && worstDifference(page.lines) == 0, "desfazer a borracha traz tudo de volta");

        std::printf("== borracha até o cruzamento\n");
        Options::instance()->setEraser(EraseToCrossing);
        page.stroke(page.lines, {strokes[0][2]}, true);
        check(stateOf(page.lines)->items.size() == strokes.size() && stateOf(page.lines) != full
              && stateOf(page.lines)->items[0]->path.nodes.size() < full->items[0]->path.nodes.size(), "tirou só a ponta");
        check(worstDifference(page.lines) == 0, "a página continua igual às linhas");
        shot(page.lines, page.image).save("/tmp/l3.png");
        page.undo->undo(); page.image->waitForDone();
        check(stateOf(page.lines) == full && worstDifference(page.lines) == 0, "desfazer traz a ponta de volta");
        Options::instance()->setEraser(EraseWhole);
        page.stroke(page.lines, {strokes[0][2]}, true);
        std::printf("   ficaram %d de %d\n", stateOf(page.lines)->items.size(), strokes.size());
        check(stateOf(page.lines)->items.size() == strokes.size() - 1 && worstDifference(page.lines) == 0, "apagar o traço inteiro");
        page.undo->undo(); page.image->waitForDone();

        std::printf("== salvar e reabrir\n");
        attach(page.image);
        page.stroke(page.lines, curve({100, 600}, {800, 420}, 0.1));
        KisImageSP copy = page.image->clone(true);
        KisAnnotationSP note = copy->annotation("nanquim-tracos");
        check(note && !note->annotation().isEmpty(), "as linhas vão no arquivo");
        if (note) {
            std::printf("   %d linhas em %d KB\n", stateOf(page.lines)->items.size(), note->annotation().size() / 1024);
            KisNodeSP n = copy->root()->lastChild();
            const StateSP before = stateOf(page.lines);
            // como num arquivo aberto: a camada volta só com a imagem
            const_cast<KisNode*>(n.data())->setNodeProperty("nanquim-tracos", QVariant());
            check(!isLineLayer(n), "camada comum antes de ler as linhas");
            attach(copy);
            const StateSP after = stateOf(n);
            check(after && after->items.size() == before->items.size() && worstDifference(n) == 0, "reabrir traz todas as linhas");
            if (after) {
                qreal off = 0;
                for (int i = 0; i < after->items.size(); i++)
                    for (int k = 0; k < after->items[i]->path.nodes.size(); k++)
                        off = qMax(off, length(after->items[i]->path.nodes[k].p - before->items[i]->path.nodes[k].p));
                check(off < 0.02, "os pontos voltam no lugar");
                const LineSP again = redrawn(*after->items[0], after->items[0]->path);
                check(again && again->tiles.size() == before->items[0]->tiles.size(), "e o pincel também");
            }
        }

        std::printf("== outra ferramenta mexe na camada\n");
        {
            Page p(600, 400, brushOf(10, ink));
            for (int i = 0; i < 5; i++) p.stroke(p.lines, curve({50, 60.0 + i * 60}, {550, 60.0 + i * 60}, 0.05));
            KisPaintDeviceSP dev = p.lines->paintDevice();
            dev->clear(QRect(250, 0, 60, 400));
            dev->fill(QRect(400, 300, 80, 80), KoColor(Qt::red, dev->colorSpace()));
            const QImage before = shot(p.lines, p.image);
            LiveEdit e(p.lines);
            int stroke = 0, patch = 0;
            for (const LineSP &l : e.now()->items) (l->kind == Line::Patch ? patch : stroke)++;
            std::printf("   %d linhas, %d pintura de fora\n", stroke, patch);
            check(stroke == 10 && patch == 1, "apagar separa as linhas e pintar vira pintura por cima");
            QSharedPointer<State> s(new State(*e.now()));
            s->items.removeFirst();
            e.show(s);
            e.commit(nullptr, kundo2_noi18n("x"));
            const QImage after = shot(p.lines, p.image);
            check(qAlpha(before.pixel(100, 68)) > 0 && qAlpha(after.pixel(100, 68)) == 0 && after.pixel(440, 340) == before.pixel(440, 340)
                  && qAlpha(after.pixel(280, 200)) == 0, "mexer numa linha não traz de volta o que foi apagado");
        }
        std::printf("== espelho e mover a camada\n");
        {
            Page p(600, 400, brushOf(10, ink));
            p.rm.setResource(KoCanvasResource::MirrorHorizontal, true);
            p.stroke(p.lines, curve({50, 60}, {400, 300}, 0.1));
            p.stroke(p.plain, curve({50, 60}, {400, 300}, 0.1));
            check(stateOf(p.lines)->items.size() == 2, "o espelho faz duas linhas");
            double m = 0;
            const int w = worst(shot(p.lines, p.image), shot(p.plain, p.image), &m);
            std::printf("   diferença: pior %d, média %.5f\n", w, m);
            check(worstDifference(p.lines) == 0 && m < 0.05, "iguais à camada comum");
            p.rm.setResource(KoCanvasResource::MirrorHorizontal, false);
            p.lines->paintDevice()->moveTo(37, -21);
            p.stroke(p.lines, curve({60, 300}, {500, 280}, 0.1));
            check(worstDifference(p.lines) == 0, "camada movida continua certa");
            Options::instance()->setEraser(EraseWhole);
            const int n = stateOf(p.lines)->items.size();
            p.stroke(p.lines, {QPointF(60 + 37 * 0, 300)}, true);
            check(stateOf(p.lines)->items.size() == n - 1, "a borracha acha a linha no lugar novo");
        }
    }
    {
        std::printf("== a imagem inteira muda\n");
        const auto fresh = [&]() {
            QSharedPointer<Page> p(new Page(900, 700, brushOf(14, ink)));
            attach(p->image); // é o que o app faz ao abrir a página
            for (const auto &s : {curve({80, 120}, {820, 180}, 0.2), curve({200, 40}, {240, 640}, -0.1), curve({700, 60}, {420, 660}, 0.15)}) {
                p->stroke(p->lines, s);
                p->stroke(p->plain, s);
            }
            KisPainter g(p->lines->paintDevice()); // tinta de fora também vai junto
            g.fill(400, 300, 60, 40, KoColor(QColor(200, 30, 30), g.device()->colorSpace()));
            g.end();
            KisPainter h(p->plain->paintDevice());
            h.fill(400, 300, 60, 40, KoColor(QColor(200, 30, 30), h.device()->colorSpace()));
            h.end();
            return p;
        };
        struct Change { const char *name; std::function<void(KisImageSP)> run; double most; };
        KisFilterStrategy *filter = KisFilterStrategyRegistry::instance()->value("Bicubic");
        const Change changes[] = {
            {"girar 90", [](KisImageSP i) { i->rotateImage(M_PI / 2); }, 0.001},
            {"girar 7", [](KisImageSP i) { i->rotateImage(7 * M_PI / 180); }, 0.5},
            {"aumentar", [&](KisImageSP i) { i->scaleImage(QSize(1350, 1050), i->xRes(), i->yRes(), filter); }, 0.5},
            {"diminuir", [&](KisImageSP i) { i->scaleImage(QSize(450, 350), i->xRes(), i->yRes(), filter); }, 1.0}, // pintadas de novo, não esticadas
            {"espelhar", [](KisImageSP i) {
                KisProcessingApplicator a(i, i->root(), KisProcessingApplicator::RECURSIVE, KisImageSignalVector(), kundo2_noi18n("x"));
                a.applyVisitor(new KisMirrorProcessingVisitor(i->bounds(), Qt::Horizontal));
                a.end();
            }, 0.001},
            {"aumentar a folha", [](KisImageSP i) { i->resizeImage(QRect(-100, -60, 1100, 800)); }, 0.001},
            {"recortar", [](KisImageSP i) { i->cropImage(QRect(150, 100, 500, 400)); }, 0.001},
            {"16 bits", [](KisImageSP i) {
                i->convertImageColorSpace(KoColorSpaceRegistry::instance()->rgb16(), KoColorConversionTransformation::internalRenderingIntent(),
                                          KoColorConversionTransformation::internalConversionFlags());
            }, 0.001},
        };
        for (const Change &c : changes) {
            auto p = fresh();
            const QImage first = shot(p->lines, p->image);
            const QSize size = p->image->size();
            c.run(p->image);
            p->image->waitForDone();
            const StateSP now = synced(p->lines);
            double mean = 0;
            const int w = worst(shot(p->lines, p->image), shot(p->plain, p->image), &mean);
            const auto ink = [](const QImage &i) {
                qint64 sum = 0;
                for (int y = 0; y < i.height(); y++) for (int x = 0; x < i.width(); x++) sum += qAlpha(i.pixel(x, y));
                return double(sum);
            };
            const double more = ink(shot(p->lines, p->image)) / ink(shot(p->plain, p->image)) - 1;
            shot(p->lines, p->image).save(QString("/tmp/m_%1_traco.png").arg(QString(c.name).replace(' ', '_')));
            shot(p->plain, p->image).save(QString("/tmp/m_%1_comum.png").arg(QString(c.name).replace(' ', '_')));
            int loose = 0;
            qreal off = 0;
            for (const LineSP &l : now->items) {
                if (!l->editable()) { loose++; continue; }
                // o meio do caminho tem que estar em cima da tinta
                const QPointF m = pointAt(l->path, l->path.last() / 2) + QPointF(p->lines->paintDevice()->x(), p->lines->paintDevice()->y());
                if (p->image->bounds().contains(m.toPoint())) off = qMax<qreal>(off, 255 - qAlpha(shot(p->lines, p->image).pixel(m.toPoint())));
            }
            std::printf("   %-18s pior %3d média %.4f, tinta %+.1f%% | %d linhas, %d de fora | falta no caminho %.0f\n", c.name, w, mean, more * 100, now->strokes(), loose, off);
            check(mean <= c.most, "igual à camada comum");
            check(now->strokes() >= 3 && loose == 1, "as linhas continuam linhas");
            check(off < 60, "o caminho acompanha a tinta");
            const auto exact = [&]() { // o que veio de fora só entra nas linhas na próxima mudança
                makeLineLayer(p->lines, synced(p->lines));
                return worstDifference(p->lines) <= 3;
            };
            check(exact(), "a página é igual às linhas");
            p->undo->undo();
            p->image->waitForDone();
            check(p->image->size() == size && worst(shot(p->lines, p->image), first) == 0, "desfazer volta tudo");
            check(synced(p->lines)->strokes() == 3 && exact(), "com as linhas também");
        }
    }
    {
        std::printf("== mudar o tamanho sem borrar\n");
        const auto sum = [](const QImage &a, const QImage &b) { // quanto da tinta de b está errada em a
            double wrong = 0, all = 0;
            for (int y = 0; y < b.height(); y++) {
                for (int x = 0; x < b.width(); x++) {
                    wrong += qAbs(qAlpha(a.pixel(x, y)) - qAlpha(b.pixel(x, y)));
                    all += qAlpha(b.pixel(x, y));
                }
            }
            return 100 * wrong / all;
        };
        const auto put = [](Page &p, const QVector<LineSP> &lines) {
            LiveEdit e(p.lines);
            QHash<quint64, QVector<LineSP>> gone;
            for (const LineSP &l : e.now()->items) gone.insert(l->id, {});
            e.show(replaced(e.now(), gone, lines));
            e.commit(nullptr, kundo2_noi18n("x"));
            return shot(p.lines, p.image);
        };
        Options::instance()->setEraser(EraseNormal);
        Page p(1000, 800, brushOf(10, ink));
        p.stroke(p.lines, curve({40, 60}, {230, 90}, 0.3));
        p.stroke(p.lines, curve({120, 20}, {100, 190}, 0.1));
        const QImage first = shot(p.lines, p.image);
        const QVector<LineSP> small_ = stateOf(p.lines)->items;
        const QTransform big = QTransform::fromScale(4, 4);
        prepareBrushes(stateOf(p.lines)); // o app faz isto antes de cada correção

        const QImage up = put(p, remade(small_, big));
        Page native(1000, 800, brushOf(40, ink)); // o mesmo desenho, feito já no tamanho grande
        QVector<QPointF> a = curve({40, 60}, {230, 90}, 0.3), b = curve({120, 20}, {100, 190}, 0.1);
        for (QPointF &q : a) q *= 4;
        for (QPointF &q : b) q *= 4;
        native.stroke(native.plain, a);
        native.stroke(native.plain, b);
        const QImage right = shot(native.plain, native.image);
        const QImage stretched = first.copy(0, 0, 250, 200).scaled(1000, 800, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        const double good = sum(up, right), bad = sum(stretched, right);
        std::printf("   4 vezes maior: errado em %.2f%% da tinta; esticando seria %.2f%%\n", good, bad);
        up.save("/tmp/maior_traco.png");
        stretched.save("/tmp/maior_comum.png");
        check(good < 0.5 && good < bad / 3, "igual a ter desenhado grande");

        QVector<LineSP> trip = small_;
        for (int i = 0; i < 6; i++) {
            trip = remade(trip, big);
            trip = remade(trip, big.inverted());
        }
        const double worn = sum(put(p, trip), first);
        std::printf("   crescer e encolher 6 vezes: errado em %.2f%%\n", worn);
        check(worn < 0.5, "ir e voltar não gasta a linha");

        put(p, small_);
        p.stroke(p.lines, curve({40, 78}, {230, 108}, 0.3), true); // raspa o lado de baixo da linha
        p.stroke(p.lines, {{110, 140}, {112, 142}}, true);
        const QImage bitten = shot(p.lines, p.image);
        const QVector<LineSP> cut = synced(p.lines)->items;
        const QVector<LineSP> large = remade(cut, big);
        const QImage grown = put(p, large);
        const double back = sum(put(p, remade(large, big.inverted())), bitten), full = sum(first, bitten);
        std::printf("   com mordidas da borracha: errado em %.2f%%; sem elas seria %.2f%%\n", back, full);
        grown.save("/tmp/maior_mordida.png");
        bitten.copy(0, 0, 250, 200).save("/tmp/mordida.png");
        check(back < full / 3, "o que a borracha comeu continua comido");

        std::printf("== empurrar: a linha entorta, volta e não gasta; a mordida vai junto\n");
        const auto pushAll = [](const QVector<LineSP> &lines, QVector<ReshapeSP> &work, QPointF from, QPointF to, qreal radius) {
            if (work.isEmpty()) {
                for (const LineSP &l : lines) {
                    ReshapeSP r(new Reshape());
                    r->from = l;
                    r->base = r->path = l->path;
                    work << r;
                }
            }
            for (const ReshapeSP &r : work) push(&r->path, &r->base, from, to, radius, 1);
            return reshaped(work);
        };
        QVector<ReshapeSP> work;
        const QVector<LineSP> bent = pushAll(small_, work, {110, 120}, {150, 165}, 55);
        const QImage moved = put(p, bent);
        bool allThere = true;
        for (const LineSP &l : bent) allThere &= bool(l);
        check(allThere && sum(moved, first) > 5, "empurrar mudou o desenho");
        // a tinta não pode ficar mais clara nem mais fina: a soma do preto muda só com o comprimento
        const auto dark = [](const QImage &i) {
            double t = 0;
            for (int y = 0; y < i.height(); y++) for (int x = 0; x < i.width(); x++) t += qAlpha(i.pixel(x, y)) / 255.0 * (255 - qGray(i.pixel(x, y))) / 255.0;
            return t;
        };
        const auto expected = [](const QVector<LineSP> &lines) { // comprimento vezes a grossura de cada pedacinho
            qreal t = 0;
            for (const LineSP &l : lines) for (int i = 0; i + 1 < l->path.nodes.size(); i++) t += segmentLength(l->path.nodes[i], l->path.nodes[i + 1]) * (l->path.nodes[i].r + l->path.nodes[i + 1].r);
            return t;
        };
        const double inkNow = dark(moved) / dark(first), inkRight = expected(bent) / expected(small_);
        std::printf("   tinta %.3f, o certo pelo comprimento seria %.3f (vezes o de antes)\n", inkNow, inkRight);
        check(qAbs(inkNow - inkRight) < 0.05, "a tinta continua com a mesma grossura e a mesma força");

        QVector<ReshapeSP> cutWork;
        const QImage cutMoved = put(p, pushAll(cut, cutWork, {110, 120}, {150, 165}, 55));
        const auto hole = [](const QImage &whole, const QImage &cut) {
            QPointF t;
            qreal all = 0;
            for (int y = 0; y < whole.height(); y++) {
                for (int x = 0; x < whole.width(); x++) {
                    const qreal d = qAlpha(whole.pixel(x, y)) - qAlpha(cut.pixel(x, y));
                    if (d < 60) continue;
                    t += QPointF(x, y) * d;
                    all += d;
                }
            }
            return all > 0 ? t / all : QPointF(-1e6, -1e6);
        };
        const QPointF was = hole(first, bitten), now = hole(moved, cutMoved), should = pushed(was, {110, 120}, {150, 165}, 55, 1);
        std::printf("   o buraco da borracha estava em %.0f,%.0f, foi para %.0f,%.0f e deveria ir para %.0f,%.0f\n", was.x(), was.y(), now.x(), now.y(), should.x(), should.y());
        check(length(now - should) < 6 && length(now - was) > 10, "a mordida acompanhou a linha empurrada");
        first.copy(0, 0, 250, 200).save("/tmp/emp0.png");
        moved.copy(0, 0, 250, 200).save("/tmp/emp1.png");
        bitten.copy(0, 0, 250, 200).save("/tmp/emp2.png");
        cutMoved.copy(0, 0, 250, 200).save("/tmp/emp3.png");
    }
    {
        std::printf("== mesclar duas camadas de traço\n");
        for (int moved = 0; moved < 2; moved++) {
            Page p(700, 500, brushOf(14, ink));
            attach(p.image);
            KisPaintLayerSP top = new KisPaintLayer(p.image, "outra", OPACITY_OPAQUE_U8, p.image->colorSpace());
            makeLineLayer(top);
            p.image->addNode(top);
            p.stroke(p.lines, curve({60, 100}, {640, 120}, 0.1));
            p.stroke(top, curve({300, 40}, {320, 460}, 0.1));
            if (moved) { top->setX(37); top->setY(-21); p.image->refreshGraphAsync(); p.image->waitForDone(); }
            KisPainter g(top->paintDevice());
            g.fill(500, 300, 50, 30, KoColor(QColor(20, 90, 200), g.device()->colorSpace()));
            g.end();
            top->setDirty();
            p.image->waitForDone();
            QImage sum = shot(p.lines, p.image);
            QPainter q(&sum);
            q.drawImage(0, 0, shot(top, p.image));
            q.end();
            p.image->mergeDown(top, KisMetaData::MergeStrategyRegistry::instance()->get("Drop"));
            p.image->waitForDone();
            KisNodeSP one = p.image->root()->lastChild();
            check(isLineLayer(one), "continua uma camada de traço");
            const StateSP st = synced(one);
            check(st->strokes() == 2 && st->items.size() == 3, "com as linhas das duas e a pintura de fora");
            check(worst(shot(one, p.image), sum) <= 1, "o desenho é a soma das duas");
            makeLineLayer(one, st);
            check(worstDifference(one) <= 2, "a página é igual às linhas");
        }
    }
    {
        std::printf("== cada pincel: igual à camada comum, e a linha refeita igual à primeira\n");
        const QStringList files = QDir(folder).entryList({"*.kpp"}, QDir::Files, QDir::Name);
        int bad = 0, refused = 0, fine = 0;
        for (const QString &file : files) {
            KisPaintOpPresetSP b = brushOf(24, folder + "/" + file);
            if (!b->settings() || !b->valid()) continue;
            if (!brushWorks(b)) { refused++; continue; }
            Page p(700, 300, b);
            const QVector<QPointF> one = curve({80, 80}, {620, 90}, 0.15), two = curve({80, 200}, {620, 130}, 0.1);
            p.stroke(p.lines, one);
            p.stroke(p.lines, two);
            p.stroke(p.plain, one);
            p.stroke(p.plain, two);
            double mean = 0, again = -1;
            const int w = worst(shot(p.lines, p.image), shot(p.plain, p.image), &mean);
            const StateSP st = stateOf(p.lines);
            const int own = worstDifference(p.lines);
            if (!st->items.isEmpty() && st->items[0]->editable()) {
                if (const LineSP r = redrawn(*st->items[0], st->items[0]->path)) {
                    Page q(700, 300, b);
                    QSharedPointer<State> s(new State());
                    s->items << r;
                    if (st->items.size() > 1) s->items << st->items[1];
                    LiveEdit e(q.lines);
                    e.show(s);
                    e.commit(nullptr, kundo2_noi18n("x"));
                    worst(shot(p.lines, p.image), shot(q.lines, q.image), &again);
                }
            }
            const bool ok = mean < 0.35 && own == 0;
            (ok ? fine : bad)++;
            if (!ok || again > 0.35 || again < 0) {
                std::printf("   %-46s pior %3d média %.3f | própria %d | refeita %.3f | %d linhas%s\n", qPrintable(file), w, mean, own, again,
                            st->items.size(), ok ? "" : "  <<<");
            }
        }
        std::printf("   %d iguais, %d diferentes, %d não servem\n", fine, bad, refused);
    }
    if (perf) {
        std::printf("== peso (A4 600 pontos por polegada)\n");
        Page page(4960, 7016, brushOf(24, ink));
        std::mt19937 rng(7);
        const auto rnd = [&](double a, double b) { return a + (b - a) * (rng() / 4294967295.0); };
        QVector<QVector<QPointF>> all;
        for (int i = 0; i < 2000; i++) {
            const QPointF a(rnd(200, 4700), rnd(200, 6800));
            all << curve(a, a + QPointF(rnd(-700, 700), rnd(-700, 700)), rnd(-0.3, 0.3), 60);
        }
        QElapsedTimer t;
        t.start();
        for (int i = 0; i < 300; i++) page.stroke(page.plain, all[i]);
        std::printf("   camada comum: %.1f ms por traço\n", t.nsecsElapsed() / 1e6 / 300);
        t.restart();
        for (int i = 0; i < 300; i++) page.stroke(page.lines, all[i]);
        std::printf("   camada de traço: %.1f ms por traço\n", t.nsecsElapsed() / 1e6 / 300);
        for (int i = 300; i < 1900; i++) page.stroke(page.lines, all[i]);
        t.restart();
        for (int i = 1900; i < 2000; i++) page.stroke(page.lines, all[i]);
        std::printf("   com 2000 linhas na página: %.1f ms por traço\n", t.nsecsElapsed() / 1e6 / 100);
        qint64 bytes = 0, nodes = 0, samples = 0;
        for (const LineSP &l : stateOf(page.lines)->items) {
            for (const QByteArray &b : l->tiles) bytes += b.size() + 40;
            nodes += l->path.nodes.size() * qint64(sizeof(Node));
            samples += l->samples.size() * qint64(sizeof(Sample));
        }
        std::printf("   memória: imagens %.1f MB, caminhos %.1f MB, pedacinhos %.1f MB\n", bytes / 1e6, nodes / 1e6, samples / 1e6);
        t.restart();
        { LiveEdit e(page.lines); e.revert(); }
        std::printf("   primeira conferência: %.0f ms\n", t.nsecsElapsed() / 1e6);
        t.restart();
        { LiveEdit e(page.lines); e.revert(); }
        std::printf("   conferência seguinte: %.0f ms\n", t.nsecsElapsed() / 1e6);
        Options::instance()->setEraser(EraseToCrossing);
        page.rm.setResource(KoCanvasResource::EffectiveZoom, 0.2);
        t.restart();
        for (int i = 0; i < 50; i++) page.stroke(page.lines, {all[i * 7][20]}, true);
        std::printf("   apagar até o cruzamento: %.1f ms por toque\n", t.nsecsElapsed() / 1e6 / 50);
        Options::instance()->setEraser(EraseNormal);
        t.restart();
        for (int i = 0; i < 20; i++) page.stroke(page.lines, all[i * 9 + 3], true);
        std::printf("   borracha comum: %.1f ms por passada\n", t.nsecsElapsed() / 1e6 / 20);
        check(worstDifference(page.lines) == 0, "a página continua igual às linhas");
        prepareBrushes(stateOf(page.lines));
        const QVector<LineSP> every = stateOf(page.lines)->items;
        t.restart();
        remade(every, QTransform::fromScale(1.2, 1.2));
        std::printf("   aumentar a página toda, %d linhas: %.0f ms\n", every.size(), t.nsecsElapsed() / 1e6);
        for (qreal radius : {160.0, 375.0, 850.0}) { // os três alcances, com a página inteira na tela
            QVector<ReshapeSP> work;
            QVector<double> ms;
            for (int k = 0; k < 12; k++) {
                const QPointF from(1500 + k * 60, 3000), to = from + QPointF(60, 20);
                t.restart();
                for (const LineSP &l : every) {
                    if (!l->editable() || !l->box.intersects(QRectF(from, to).adjusted(-radius, -radius, radius, radius))) continue;
                    ReshapeSP r;
                    for (const ReshapeSP &w : qAsConst(work)) if (w->from == l) r = w;
                    if (!r) {
                        r.reset(new Reshape());
                        r->from = l;
                        r->base = r->path = l->path;
                    }
                    if (push(&r->path, &r->base, from, to, radius, 1) && !work.contains(r)) work << r;
                }
                reshaped(work);
                ms << t.nsecsElapsed() / 1e6;
            }
            std::printf("   empurrar com pincel de %.0f: %d linhas, primeira vez %.0f ms, depois %.0f ms\n", radius, work.size(), ms.first(), ms.last());
        }
        attach(page.image);
        t.restart();
        KisAnnotationSP note = page.image->annotation("nanquim-tracos")->clone();
        std::printf("   guardar no arquivo: %.0f ms, %.1f MB\n", t.nsecsElapsed() / 1e6, note->annotation().size() / 1e6);
    }
    std::printf(s_errors ? "%d ERROS\n" : "tudo certo\n", s_errors);
    std::fflush(stdout);
    _exit(s_errors ? 1 : 0);
}
