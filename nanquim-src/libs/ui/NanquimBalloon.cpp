/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "NanquimBalloon.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QGridLayout>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSharedPointer>
#include <QSignalBlocker>
#include <QTransform>

#include <KConfigGroup>
#include <KSharedConfig>
#include <klocalizedstring.h>

#include <KoCanvasBase.h>
#include <KoCanvasResourceProvider.h>
#include <KoCanvasResourcesIds.h>
#include <KoColor.h>
#include <KoColorSpace.h>
#include <KoColorSpaceRegistry.h>
#include <KoCompositeOp.h>
#include <KoCompositeOpRegistry.h>
#include <KoIcon.h>
#include <KoPointerEvent.h>
#include <KoToolRegistry.h>

#include <KisOptimizedBrushOutline.h>
#include <KisRunnableStrokeJobData.h>
#include <KisRunnableStrokeJobUtils.h>
#include <KisRunnableStrokeJobsInterface.h>
#include <KisViewManager.h>
#include <kis_algebra_2d.h>
#include <kis_canvas2.h>
#include <kis_command_utils.h>
#include <kis_cursor.h>
#include <kis_distance_information.h>
#include <kis_group_layer.h>
#include <kis_icon_utils.h>
#include <kis_image.h>
#include <kis_image_signal_router.h>
#include <kis_indirect_painting_support.h>
#include <kis_node_commands_adapter.h>
#include <kis_node_manager.h>
#include <kis_paint_device.h>
#include <kis_paint_layer.h>
#include <kis_pixel_selection.h>
#include <kis_selection.h>
#include <kis_transaction.h>
#include <krita_utils.h>
#include <commands/kis_image_layer_add_command.h>

#include "KisAsynchronousStrokeUpdateHelper.h"
#include "KisToolPaintFactoryBase.h"
#include "kis_resources_snapshot.h"
#include "kis_smoothing_options.h"
#include "kis_tool_freehand.h"
#include "kis_tool_freehand_helper.h"
#include "kis_tool_utils.h"
#include "strokes/KisFreehandStrokeInfo.h"
#include "strokes/freehand_stroke.h"

namespace NanquimBalloon
{

// Os nomes identificam um balão ao reabrir o arquivo, por isso não são traduzidos
const char *const INK_NAME = "Linha";
const char *const FILL_NAME = "Fundo";
const char *const COLOR_NAME = "Cor";
const char *const GROUP_NAME = "Balão";

// ---------------------------------------------------------------------------
// Opções
// ---------------------------------------------------------------------------
Options *Options::instance()
{
    static Options *s_instance = new Options();
    return s_instance;
}

Options::Options()
{
    const KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
    m_kind = Kind(qBound(0, cfg.readEntry("balloonKind", int(Pen)), KindCount - 1));
    m_meet = Meet(qBound(0, cfg.readEntry("balloonMeet", int(Join)), MeetCount - 1));
    m_fill = FillColor(qBound(0, cfg.readEntry("balloonFill", int(White)), FillColorCount - 1));
}

void Options::save() const
{
    KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
    cfg.writeEntry("balloonKind", int(m_kind));
    cfg.writeEntry("balloonMeet", int(m_meet));
    cfg.writeEntry("balloonFill", int(m_fill));
    cfg.sync();  // no Android o app costuma ser encerrado sem aviso
}

void Options::setKind(Kind kind)
{
    if (m_kind == kind) return;
    m_kind = kind;
    save();
    Q_EMIT changed();
}

void Options::setMeet(Meet meet)
{
    if (m_meet == meet) return;
    m_meet = meet;
    save();
    Q_EMIT changed();
}

void Options::setFillColor(FillColor fill)
{
    if (m_fill == fill) return;
    m_fill = fill;
    save();
    Q_EMIT changed();
}

void Options::setStartsNew(bool on)
{
    if (m_startsNew == on) return;
    m_startsNew = on;
    Q_EMIT changed();
}

// ---------------------------------------------------------------------------
// O balão na árvore de camadas
// ---------------------------------------------------------------------------
struct Layers {
    KisNodeSP group;
    KisNodeSP ink;
    KisNodeSP fill;
    explicit operator bool() const { return group && ink && fill; }
};

KisNodeSP paintChild(KisNodeSP group, const char *name)
{
    for (KisNodeSP n = group->lastChild(); n; n = n->prevSibling()) {
        if (n->name() == QString::fromUtf8(name) && n->inherits("KisPaintLayer")) return n;
    }
    return KisNodeSP();
}

/// o balão de que esta camada faz parte (ela mesma, ou o grupo em volta)
Layers layersOf(KisNodeSP node)
{
    Layers found;
    for (KisNodeSP n = node; n; n = n->parent()) {
        if (!n->inherits("KisGroupLayer") || !n->parent()) continue;
        found.group = n;
        found.ink = paintChild(n, INK_NAME);
        found.fill = paintChild(n, FILL_NAME);
        return found.ink && found.fill ? found : Layers();
    }
    return found;
}

int countBalloons(KisNodeSP node)
{
    int total = 0;
    for (KisNodeSP n = node->firstChild(); n; n = n->nextSibling()) {
        if (!n->inherits("KisGroupLayer")) continue;
        if (n->name().startsWith(QString::fromUtf8(GROUP_NAME))) total++;
        total += countBalloons(n);
    }
    return total;
}

bool addColorLayer(KisViewManager *vm)
{
    if (!vm || !vm->image()) return false;
    const Layers balloon = layersOf(vm->activeNode());
    if (!balloon) return false;
    KisImageSP image = vm->image();
    KisPaintLayerSP layer = new KisPaintLayer(image, QString::fromUtf8(COLOR_NAME), OPACITY_OPAQUE_U8);
    layer->disableAlphaChannel(true);
    // logo abaixo da linha: por cima de outras camadas de cor que já existam
    KisNodeSP above = balloon.ink->prevSibling();
    KisNodeCommandsAdapter adapter(vm);
    adapter.addNode(layer, balloon.group, above ? above : balloon.fill);
    return true;
}

// ---------------------------------------------------------------------------
// Um traço de balão, do toque da caneta até a junção
// ---------------------------------------------------------------------------
struct Work {
    // camadas (novas ainda não estão na imagem: entram no começo do traço)
    Layers layers;
    bool isNew {false};
    KisNodeSP parent;
    KisNodeSP above;
    KisNodeSP active;          // a camada em que a pessoa estava, para o desfazer voltar a ela

    Meet meet {Join};
    KoColor fillColor;
    bool erase {false};
    bool eraseInside {false};  // borracha com uma forma arrastada apaga o miolo também

    // escrito na tela antes do fim do traço ir para a fila; lido só depois
    QVector<QPainterPath> fills;
    QVector<QTransform> mirrors;
};
using WorkSP = QSharedPointer<Work>;

// Ao desfazer, o grupo sai da imagem enquanto a limpeza do desenho ainda está
// na fila, e sobrava tinta na tela. Este comando é o último do desfazer e
// refaz só a área do balão, a partir da camada de baixo. Também devolve a
// camada ativa: sem isso, desfazer o primeiro balão deixava nenhuma escolhida.
class RefreshOnUndo : public KUndo2Command
{
public:
    RefreshOnUndo(KisImageWSP image, const Work &work, const QRect &area, KUndo2Command *command)
        : KUndo2Command(command), m_image(image), m_parent(work.parent), m_below(work.above)
        , m_active(work.active), m_area(area)
    {
    }
    void undo() override
    {
        KisNodeSP from = m_below ? m_below : m_parent->firstChild();
        (from ? from : m_parent)->setDirty(m_area);
        KisImageSP image = m_image.toStrongRef();
        if (image && m_active) {
            image->signalRouter()->emitNotification(ComplexNodeReselectionSignal(m_active, KisNodeList()));
        }
    }

private:
    KisImageWSP m_image;
    KisNodeSP m_parent;
    KisNodeSP m_below;
    KisNodeSP m_active;
    QRect m_area;
};

class Stroke : public FreehandStrokeStrategy
{
public:
    Stroke(KisResourcesSnapshotSP resources, const QVector<KisFreehandStrokeInfo*> &infos,
           const KUndo2MagicString &name, WorkSP work)
        : FreehandStrokeStrategy(resources, infos, name)
        , m_image(resources->image())
        , m_opacity(resources->opacity())
        , m_work(work)
    {
    }

    ~Stroke() override { qDeleteAll(m_layerCommands); }

    // a prévia de baixa resolução não conhece a junção
    KisStrokeStrategy *createLodClone(int) override { return nullptr; }

    void initStrokeCallback() override
    {
        if (m_work->isNew) {
            QVector<KisRunnableStrokeJobData*> jobs;
            KritaUtils::addJobSequential(jobs, [this]() { addLayers(); });
            runnableJobsInterface()->addRunnableJobs(jobs);
        }
        FreehandStrokeStrategy::initStrokeCallback();
    }

    void cancelStrokeCallback() override
    {
        const QRect area = targetDevice() ? targetDevice()->region().boundingRect() : QRect();
        FreehandStrokeStrategy::cancelStrokeCallback();
        if (m_layerCommands.isEmpty()) return;
        while (!m_layerCommands.isEmpty()) {
            KUndo2Command *cmd = m_layerCommands.takeLast();
            cmd->undo();
            delete cmd;
        }
        RefreshOnUndo(m_image, *m_work, area, nullptr).undo();
    }

protected:
    bool forcesIndirectPainting() const override { return true; }

    void mergeIndirectStroke(KisNodeSP node, KisIndirectPaintingSupport *indirect,
                             KUndo2Command *parentCommand,
                             QVector<KisRunnableStrokeJobData*> *jobs) override
    {
        struct Shared {
            KisPaintDeviceSP stroke;
            KisSelectionSP selection;
            QScopedPointer<KisTransaction> ink;
            QScopedPointer<KisTransaction> fill;
        };
        QSharedPointer<Shared> shared(new Shared);
        shared->stroke = indirect->temporaryTarget();
        shared->selection = activeSelection();

        KisPaintDeviceSP ink = m_work->layers.ink->paintDevice();
        KisPaintDeviceSP fill = m_work->layers.fill->paintDevice();
        WorkSP work = m_work;
        const qreal opacity = m_opacity;

        QRect area = shared->stroke->region().boundingRect();
        if (!work->erase || work->eraseInside) {
            for (const QPainterPath &p : qAsConst(work->fills)) {
                area |= p.boundingRect().toAlignedRect().adjusted(-1, -1, 1, 1);
            }
        }
        if (shared->selection) area &= shared->selection->selectedRect();

        // criar as camadas e desenhar nelas é um passo só no desfazer
        if (!m_layerCommands.isEmpty()) new RefreshOnUndo(m_image, *m_work, area, parentCommand);
        for (KUndo2Command *cmd : qAsConst(m_layerCommands)) {
            new KisCommandUtils::SkipFirstRedoWrapper(cmd, parentCommand);
        }
        m_layerCommands.clear();

        KritaUtils::addJobBarrier(*jobs, [shared, ink, fill, parentCommand]() {
            shared->ink.reset(new KisTransaction(ink, parentCommand));
            shared->fill.reset(new KisTransaction(fill, parentCommand));
        });
        if (!area.isEmpty()) {
            const QVector<QRect> patches = KritaUtils::splitRectIntoPatches(area, QSize(256, 256));
            for (const QRect &rc : patches) {
                KritaUtils::addJobConcurrent(*jobs, [shared, ink, fill, work, opacity, rc]() {
                    mergePatch(rc, ink, fill, shared->stroke, shared->selection, opacity, *work);
                });
            }
        }
        // o traço à parte só sai de cena quando nenhuma atualização o está lendo
        KritaUtils::addJobBarrierExclusive(*jobs, [shared, indirect, node, work, area]() mutable {
            indirect->setTemporaryTarget(nullptr);
            indirect->setTemporarySelection(nullptr);
            indirect->setTemporaryCompositeOp(COMPOSITE_OVER);
            indirect->setTemporaryOpacity(OPACITY_OPAQUE_F);
            indirect->setTemporaryChannelFlags(QBitArray());
            shared->ink->endAndTake();
            shared->fill->endAndTake();
            // o Fundo está embaixo: refazer a pilha dele para cima já traz a
            // Linha, a não ser que ela tenha máscara ou estilo para recalcular
            work->layers.fill->setDirty(area);
            KisLayer *inkLayer = qobject_cast<KisLayer*>(work->layers.ink.data());
            if (node->firstChild() || (inkLayer && inkLayer->layerStyle())) node->setDirty(area);
        });
    }

private:
    void addLayers()
    {
        using Add = KisImageLayerAddCommand;
        const Layers &l = m_work->layers;
        // sem pedir atualização: nascem vazias, e o desfazer já limpa o desenho antes
        const Add::Flags quiet(Add::DontActivateOnAddition), activate(Add::None);
        m_layerCommands << new Add(m_image, l.group, m_work->parent, m_work->above, quiet)
                        << new Add(m_image, l.fill, l.group, KisNodeSP(), quiet)
                        << new Add(m_image, l.ink, l.group, l.fill, activate);
        for (KUndo2Command *cmd : qAsConst(m_layerCommands)) cmd->redo();
    }

    static void compose(const KoColorSpace *dstCs, quint8 *dst, const KoColorSpace *srcCs, const quint8 *src,
                        int srcStride, const quint8 *mask, const QSize &size, const QString &op, qreal opacity)
    {
        KoCompositeOp::ParameterInfo p;
        p.dstRowStart = dst;
        p.dstRowStride = size.width() * int(dstCs->pixelSize());
        p.srcRowStart = src;
        p.srcRowStride = srcStride;
        p.maskRowStart = mask;
        p.maskRowStride = size.width();
        p.rows = size.height();
        p.cols = size.width();
        p.setOpacityAndAverage(float(opacity), float(opacity));
        p.flow = 1.0f;
        dstCs->bitBlt(srcCs, p, dstCs->compositeOp(op), KoColorConversionTransformation::internalRenderingIntent(),
                      KoColorConversionTransformation::internalConversionFlags());
    }

    static void mergePatch(const QRect &rc, KisPaintDeviceSP inkDev, KisPaintDeviceSP fillDev,
                           KisPaintDeviceSP strokeDev, KisSelectionSP selection, qreal opacity, const Work &work)
    {
        const int n = rc.width() * rc.height();
        const KoColorSpace *inkCs = inkDev->colorSpace();
        const KoColorSpace *fillCs = fillDev->colorSpace();
        const KoColorSpace *strokeCs = strokeDev->colorSpace();

        // miolo novo
        QVector<quint8> shape(n, 0);
        const bool usesShape = !work.erase || work.eraseInside;
        if (usesShape && !work.fills.isEmpty()) {
            QImage image(rc.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(0);
            QPainter gc(&image);
            gc.setRenderHint(QPainter::Antialiasing);
            gc.translate(-rc.topLeft());
            for (const QPainterPath &p : work.fills) gc.fillPath(p, Qt::white);
            gc.end();
            for (int y = 0; y < rc.height(); y++) {
                const QRgb *line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
                quint8 *out = shape.data() + y * rc.width();
                for (int x = 0; x < rc.width(); x++) out[x] = quint8(qAlpha(line[x]));
            }
        }

        // tinta nova
        QVector<quint8> stroke(n * int(strokeCs->pixelSize()));
        strokeDev->readBytes(stroke.data(), rc);
        QVector<quint8> newInk(n);
        strokeCs->copyOpacityU8(stroke.data(), newInk.data(), n);
        if (opacity < 1.0) {
            const int o = qRound(opacity * 255);
            for (quint8 &a : newInk) a = quint8(mul255(a, o));
        }

        QVector<quint8> selected;
        if (selection) {
            selected.resize(n);
            selection->projection()->readBytes(selected.data(), rc);
            for (int i = 0; i < n; i++) {
                shape[i] = quint8(mul255(shape[i], selected[i]));
                newInk[i] = quint8(mul255(newInk[i], selected[i]));
            }
        }

        auto any = [](const QVector<quint8> &v) {
            return std::any_of(v.constBegin(), v.constEnd(), [](quint8 a) { return a != 0; });
        };
        const bool hasShape = any(shape), hasInk = any(newInk);
        if (!hasShape && !hasInk) return;

        QVector<quint8> ink(n * int(inkCs->pixelSize())), fill(n * int(fillCs->pixelSize()));
        inkDev->readBytes(ink.data(), rc);
        fillDev->readBytes(fill.data(), rc);

        if (work.erase) {
            for (int i = 0; i < n; i++) newInk[i] = qMax(newInk[i], shape[i]);
            inkCs->applyInverseAlphaU8Mask(ink.data(), newInk.constData(), n);
            fillCs->applyInverseAlphaU8Mask(fill.data(), newInk.constData(), n);
            inkDev->writeBytes(ink.constData(), rc);
            fillDev->writeBytes(fill.constData(), rc);
            return;
        }

        QVector<quint8> oldInk(n), oldFill(n), keep(n), cut(n);
        inkCs->copyOpacityU8(ink.data(), oldInk.data(), n);
        fillCs->copyOpacityU8(fill.data(), oldFill.data(), n);
        meetMasks(work.meet, n, oldInk.constData(), oldFill.constData(), newInk.constData(), shape.constData(),
                  keep.data(), cut.data());
        if (selection) {
            for (int i = 0; i < n; i++) keep[i] = quint8(mul255(keep[i], selected[i]));
        }

        const QString op = work.meet == Below ? COMPOSITE_BEHIND : COMPOSITE_OVER;
        if (hasShape && work.meet != Below) inkCs->applyInverseAlphaU8Mask(ink.data(), cut.constData(), n);
        if (hasInk) {
            compose(inkCs, ink.data(), strokeCs, stroke.constData(), rc.width() * int(strokeCs->pixelSize()),
                    keep.constData(), rc.size(), op, opacity);
        }
        inkDev->writeBytes(ink.constData(), rc);
        if (hasShape) {
            KoColor color(work.fillColor);
            color.convertTo(fillCs);
            compose(fillCs, fill.data(), fillCs, color.data(), 0, shape.constData(), rc.size(), op, 1.0);
            fillDev->writeBytes(fill.constData(), rc);
        }
    }

    KisImageWSP m_image;
    qreal m_opacity;
    WorkSP m_work;
    QVector<KUndo2Command*> m_layerCommands;
};

// guarda por onde a caneta passou, já com a suavização, para virar o miolo
class Helper : public KisToolFreehandHelper
{
public:
    using KisToolFreehandHelper::KisToolFreehandHelper;

    void begin(WorkSP work)
    {
        m_work = work;
        m_path = QPainterPath();
        m_pressure = 0;
        m_samples = 0;
    }

protected:
    KisStrokeStrategy *createStrokeStrategy(KisResourcesSnapshotSP resources,
                                            const QVector<KisFreehandStrokeInfo*> &infos,
                                            const KUndo2MagicString &name) override
    {
        return new Stroke(resources, infos, name, m_work);
    }

    void strokeIsEnding() override
    {
        if (!m_work || m_path.elementCount() < 3) return;
        if (!m_work->erase && shouldCloseLine(m_path)) {
            // as duas pontas chegam finas; a emenda não pode sumir
            const qreal least = 0.4 * m_pressure / qMax(1, m_samples);
            KisPaintInformation from = m_last, to = m_first;
            from.setPressure(qMax(from.pressure(), least));
            to.setPressure(qMax(to.pressure(), least));
            KisToolFreehandHelper::paintLine(from, to);
        }
        m_path.closeSubpath();
        // só aqui: num caminho vazio, escolher a regra já cria um ponto em (0, 0)
        m_path.setFillRule(Qt::WindingFill);
        for (const QTransform &t : qAsConst(m_work->mirrors)) m_work->fills << t.map(m_path);
    }

    void paintAt(const KisPaintInformation &pi) override
    {
        reach(pi);
        KisToolFreehandHelper::paintAt(pi);
    }

    void paintLine(const KisPaintInformation &a, const KisPaintInformation &b) override
    {
        reach(a);
        m_path.lineTo(b.pos());
        sample(b);
        KisToolFreehandHelper::paintLine(a, b);
    }

    void paintBezierCurve(const KisPaintInformation &a, const QPointF &c1, const QPointF &c2,
                          const KisPaintInformation &b) override
    {
        reach(a);
        m_path.cubicTo(c1, c2, b.pos());
        sample(b);
        KisToolFreehandHelper::paintBezierCurve(a, c1, c2, b);
    }

private:
    void reach(const KisPaintInformation &pi)
    {
        if (m_path.elementCount() == 0) {
            m_path.moveTo(pi.pos());
            m_first = pi;
            sample(pi);
        } else if (m_path.currentPosition() != pi.pos()) {
            m_path.lineTo(pi.pos());
        }
    }

    void sample(const KisPaintInformation &pi)
    {
        m_last = pi;
        m_pressure += pi.pressure();
        m_samples++;
    }

    WorkSP m_work;
    QPainterPath m_path;
    KisPaintInformation m_first;
    KisPaintInformation m_last;
    qreal m_pressure {0};
    int m_samples {0};
};

// ---------------------------------------------------------------------------
// Ferramenta
// ---------------------------------------------------------------------------
class Tool : public KisToolFreehand
{
public:
    explicit Tool(KoCanvasBase *canvas)
        : KisToolFreehand(canvas, KisCursor::load("tool_freehand_cursor.xpm", 2, 2), kundo2_i18n("Balão"))
    {
        setObjectName(QLatin1String(TOOL_ID));
        m_helper = new Helper(paintingInformationBuilder(), canvas->resourceManager(), kundo2_i18n("Balão"));
        resetHelper(m_helper);
        connect(m_helper, SIGNAL(requestExplicitUpdateOutline()), SLOT(explicitUpdateOutline()));
    }

    void paint(QPainter &gc, const KoViewConverter &converter) override
    {
        KisToolFreehand::paint(gc, converter);
        if (m_preview.isEmpty()) return;
        KisOptimizedBrushOutline outline;
        outline.addPath(m_preview);
        paintToolOutline(&gc, pixelToView(outline));
    }

    QWidget *createOptionWidget() override;

protected:
    void beginPrimaryAction(KoPointerEvent *event) override
    {
        requestUpdateOutline(event->point, event);
        KisImageSP img = image();
        if (!img || !currentPaintOpPreset() || m_helper->isRunning()) {
            event->ignore();
            return;
        }
        m_work = prepare(img);
        if (!m_work) {
            event->ignore();
            return;
        }
        setMode(KisTool::PAINT_MODE);
        manager()->disableControls();

        m_dragging = Options::instance()->kind() != Pen;
        if (m_dragging) {
            m_hand.clear();
            m_hand << convertToPixelCoord(event);
        } else {
            // a suavização pode ter mudado nas configurações desde o último traço
            m_helper->setSmoothness(KisSmoothingOptionsSP(new KisSmoothingOptions(true)));
            m_helper->begin(m_work);
            m_helper->initPaint(event, convertToPixelCoord(event), img, m_work->layers.ink, img.data());
        }
    }

    void doStroke(KoPointerEvent *event) override
    {
        if (!m_dragging) {
            KisToolFreehand::doStroke(event);
            return;
        }
        m_hand << convertToPixelCoord(event);
        setPreview(buildShape(Options::instance()->kind(), m_hand).line);
    }

    void endStroke() override
    {
        if (!m_dragging) {
            KisToolFreehand::endStroke();
        } else {
            m_dragging = false;
            setPreview(QPainterPath());
            paintShape(buildShape(Options::instance()->kind(), m_hand));
            m_hand.clear();
        }
        m_work.clear();
        Options::instance()->setStartsNew(false);
    }

private:
    KisViewManager *manager() const { return static_cast<KisCanvas2*>(canvas())->viewManager(); }

    void setPreview(const QPainterPath &path)
    {
        const qreal margin = 4.0;
        QRectF dirty = m_preview.boundingRect() | path.boundingRect();
        m_preview = path;
        if (!dirty.isEmpty()) updateCanvasPixelRect(dirty.adjusted(-margin, -margin, margin, margin));
    }

    /// decide em que balão a forma entra; cria um quando a camada ativa não é de balão
    WorkSP prepare(KisImageSP img)
    {
        Options *o = Options::instance();
        KoCanvasResourceProvider *res = canvas()->resourceManager();
        WorkSP w(new Work);
        w->meet = o->meet();
        w->erase = isEraser();
        w->eraseInside = o->kind() != Pen;

        KisNodeSP active = currentNode();
        if (!active) active = img->root();  // nenhuma camada escolhida: o balão nasce por cima de tudo
        const Layers current = layersOf(active);
        if (current && (w->erase || !o->startsNew())) {
            w->layers = current;
        } else if (w->erase) {
            manager()->showFloatingMessage(i18n("A borracha do Balão só apaga dentro de um balão."),
                                           KisIconUtils::loadIcon("object-locked"));
            return WorkSP();
        } else {
            // máscaras não têm vizinhas de camada: sobe até a camada dona
            KisNodeSP beside = current ? current.group : active;
            while (beside && beside->parent() && !beside->inherits("KisLayer")) beside = beside->parent();
            if (!beside) return WorkSP();
            const bool isRoot = !beside->parent();
            w->isNew = true;
            w->active = isRoot ? KisNodeSP() : active;
            w->parent = isRoot ? beside : beside->parent();
            // com o texto da fala selecionado, o balão nasce atrás dele
            w->above = isRoot ? beside->lastChild()
                              : (beside->inherits("KisShapeLayer") ? beside->prevSibling() : beside);
            if (w->parent != img->root() && !w->parent->isEditable(false)) {
                manager()->showFloatingMessage(KisToolUtils::nodeEditableMessage(w->parent),
                                               KisIconUtils::loadIcon("object-locked"));
                return WorkSP();
            }
            const QString name = QStringLiteral("%1 %2").arg(QString::fromUtf8(GROUP_NAME))
                                     .arg(countBalloons(img->root()) + 1);
            w->layers.group = new KisGroupLayer(img, name, OPACITY_OPAQUE_U8);
            w->layers.fill = new KisPaintLayer(img, QString::fromUtf8(FILL_NAME), OPACITY_OPAQUE_U8);
            w->layers.ink = new KisPaintLayer(img, QString::fromUtf8(INK_NAME), OPACITY_OPAQUE_U8);
        }
        if (!w->isNew) {
            for (KisNodeSP n : {w->layers.group, w->layers.ink, w->layers.fill}) {
                if (n->isEditable()) continue;
                manager()->showFloatingMessage(KisToolUtils::nodeEditableMessage(n),
                                               KisIconUtils::loadIcon("object-locked"));
                return WorkSP();
            }
        }

        switch (o->fillColor()) {
        case Background: w->fillColor = res->backgroundColor(); break;
        case Foreground: w->fillColor = res->foregroundColor(); break;
        default: w->fillColor = KoColor(Qt::white, KoColorSpaceRegistry::instance()->rgb8()); break;
        }

        // espelho ligado: o miolo acompanha as cópias da linha
        const bool h = res->resource(KoCanvasResource::MirrorHorizontal).toBool();
        const bool v = res->resource(KoCanvasResource::MirrorVertical).toBool();
        const QPointF c = KisAlgebra2D::relativeToAbsolute(img->mirrorAxesCenter(), img->bounds());
        auto flip = [c](qreal sx, qreal sy) {
            return QTransform::fromTranslate(-c.x(), -c.y()) * QTransform::fromScale(sx, sy)
                   * QTransform::fromTranslate(c.x(), c.y());
        };
        w->mirrors << QTransform();
        if (h) w->mirrors << flip(-1, 1);
        if (v) w->mirrors << flip(1, -1);
        if (h && v) w->mirrors << flip(-1, -1);
        return w;
    }

    void paintShape(const Shape &shape)
    {
        if (!m_work || shape.isEmpty()) return;
        KisImageSP img = image();
        if (!img) return;
        for (const QTransform &t : qAsConst(m_work->mirrors)) m_work->fills << t.map(shape.fill);

        KisResourcesSnapshotSP resources =
            new KisResourcesSnapshot(img, m_work->layers.ink, canvas()->resourceManager());
        resources->setStrokeStyle(KisPainter::StrokeStyleBrush);
        resources->setFillStyle(KisPainter::FillStyleNone);
        KisStrokeId id = img->startStroke(
            new Stroke(resources, {new KisFreehandStrokeInfo()}, kundo2_i18n("Balão"), m_work));
        img->addJob(id, new FreehandStrokeStrategy::Data(0, FreehandStrokeStrategy::Data::PAINTER_PATH, shape.line));
        img->addJob(id, new KisAsynchronousStrokeUpdateHelper::UpdateData(true));
        img->endStroke(id);
    }

    Helper *m_helper {nullptr};
    WorkSP m_work;
    QVector<QPointF> m_hand;
    QPainterPath m_preview;
    bool m_dragging {false};
};

// Opções da ferramenta no modo Clássico (no Tablet, a barra embaixo da página)
QWidget *Tool::createOptionWidget()
{
    QWidget *w = KisToolFreehand::createOptionWidget();
    w->setObjectName(QLatin1String(TOOL_ID));
    Options *o = Options::instance();

    auto combo = [&](const QString &label, const QStringList &items, int current, void (*apply)(int)) {
        QComboBox *box = new QComboBox(w);
        box->addItems(items);
        box->setCurrentIndex(current);
        QObject::connect(box, QOverload<int>::of(&QComboBox::activated), box, apply);
        addOptionWidgetOption(box, new QLabel(label, w));
        return box;
    };
    QComboBox *kind = combo(i18n("Forma"),
                            {i18n("Caneta"), i18n("Elipse"), i18n("Caixa"), i18n("Nuvem"), i18n("Grito"),
                             i18n("Rabicho"), i18n("Bolinhas")},
                            o->kind(), [](int i) { Options::instance()->setKind(Kind(i)); });
    QComboBox *meet = combo(i18n("Ao encostar"), {i18n("Juntar"), i18n("Ficar na frente"), i18n("Ficar atrás")},
                            o->meet(), [](int i) { Options::instance()->setMeet(Meet(i)); });
    QComboBox *fill = combo(i18n("Fundo"), {i18n("Branco"), i18n("Cor de fundo"), i18n("Cor do pincel")},
                            o->fillColor(), [](int i) { Options::instance()->setFillColor(FillColor(i)); });

    QPushButton *fresh = new QPushButton(i18n("Começar outro balão"), w);
    fresh->setCheckable(true);
    fresh->setToolTip(i18n("A próxima forma vai para um balão novo, por cima deste"));
    QObject::connect(fresh, &QPushButton::toggled, fresh, [](bool on) { Options::instance()->setStartsNew(on); });
    addOptionWidgetOption(fresh);
    QPushButton *color = new QPushButton(i18n("Camada para colorir"), w);
    color->setToolTip(i18n("Cria uma camada entre a linha e o fundo, presa ao contorno do balão"));
    KisViewManager *vm = manager();
    QObject::connect(color, &QPushButton::clicked, vm, [vm]() {
        if (!addColorLayer(vm)) vm->showFloatingMessage(i18n("Selecione um balão primeiro."), QIcon());
    });
    addOptionWidgetOption(color);

    QObject::connect(o, &Options::changed, w, [kind, meet, fill, fresh]() {
        const Options *o = Options::instance();
        kind->setCurrentIndex(o->kind());
        meet->setCurrentIndex(o->meet());
        fill->setCurrentIndex(o->fillColor());
        const QSignalBlocker block(fresh);
        fresh->setChecked(o->startsNew());
    });
    return w;
}

class Factory : public KisToolPaintFactoryBase
{
public:
    Factory()
        : KisToolPaintFactoryBase(QLatin1String(TOOL_ID))
    {
        setToolTip(i18n("Balão: desenha o contorno e preenche o fundo"));
        setSection(ToolBoxSection::Shape);
        setIconName(koIconNameCStr("nanquim_balloon"));
        setPriority(20); // depois das outras da seção: com número repetido, a ordem muda a cada abertura
        setActivationShapeId(KRITA_TOOL_ACTIVATION_ID);
    }

    KoToolBase *createTool(KoCanvasBase *canvas) override { return new Tool(canvas); }
};

void registerTool()
{
    if (!KoToolRegistry::instance()->contains(QLatin1String(TOOL_ID))) {
        KoToolRegistry::instance()->add(new Factory());
    }
}

} // namespace NanquimBalloon
