/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "NanquimFrameTool.h"

#include <QCheckBox>
#include <QComboBox>
#include <QElapsedTimer>
#include <QGridLayout>
#include <QLabel>
#include <QPainter>
#include <QSignalBlocker>

#include <KConfigGroup>
#include <KSharedConfig>
#include <klocalizedstring.h>

#include <KoCanvasBase.h>
#include <KoColorBackground.h>
#include <KoIcon.h>
#include <KoPathShape.h>
#include <KoPointerEvent.h>
#include <KoShapeController.h>
#include <KoShapeStroke.h>
#include <KoToolFactoryBase.h>
#include <KoToolRegistry.h>

#include <KisDocument.h>
#include <KisView.h>
#include <KisViewManager.h>
#include <commands/kis_image_layer_add_command.h>
#include <kis_canvas2.h>
#include <kis_cursor.h>
#include <kis_group_layer.h>
#include <kis_icon_utils.h>
#include <kis_image.h>
#include <kis_shape_layer.h>

#include "kis_tool.h"

namespace NanquimFrame
{

// Os nomes identificam a camada e a tampa ao reabrir o arquivo: não são traduzidos
const char *const LAYER_NAME = "Requadros";
const char *const COVER_NAME = "Calha";
const char *const FRAME_NAME = "Quadro";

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
    m_mode = Mode(qBound(0, cfg.readEntry("frameMode", int(Cut)), ModeCount - 1));
    m_gutter = Size(qBound(0, cfg.readEntry("frameGutter", int(Medium)), SizeCount - 1));
    m_border = Size(qBound(int(Thin), cfg.readEntry("frameBorder", int(Medium)), SizeCount - 1));
    m_linked = cfg.readEntry("frameLinked", true);
}

void Options::save() const
{
    KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
    cfg.writeEntry("frameMode", int(m_mode));
    cfg.writeEntry("frameGutter", int(m_gutter));
    cfg.writeEntry("frameBorder", int(m_border));
    cfg.writeEntry("frameLinked", m_linked);
    cfg.sync();  // no Android o app costuma ser encerrado sem aviso
}

void Options::setMode(Mode mode)
{
    if (m_mode == mode) return;
    m_mode = mode;
    save();
    Q_EMIT changed();
}

void Options::setGutter(Size size)
{
    if (m_gutter == size) return;
    m_gutter = size;
    save();
    Q_EMIT changed();
}

void Options::setBorder(Size size)
{
    if (m_border == size) return;
    m_border = size;
    save();
    Q_EMIT changed();
}

void Options::setLinked(bool on)
{
    if (m_linked == on) return;
    m_linked = on;
    save();
    Q_EMIT changed();
}

// ---------------------------------------------------------------------------
// Medidas, na mesma proporção da janela de arranjos prontos
// ---------------------------------------------------------------------------
Gutter gutterFor(const QSizeF &page)
{
    const qreal scale[] = {0, 0.6, 1.0, 1.6};
    const qreal k = scale[Options::instance()->gutter()];
    return Gutter {page.width() * 0.015 * k, page.width() * 0.025 * k};
}

qreal borderFor(const QSizeF &page)
{
    const qreal share[] = {0.0012, 0.0012, 0.0024, 0.0045};
    return qMax(2.0, qMin(page.width(), page.height()) * share[Options::instance()->border()]);
}

QRectF innerFor(const QSizeF &page)
{
    const qreal m = page.width() * 0.07;
    const qreal v = m * (page.height() / page.width() > 1.2 ? 1.0 : 0.7);
    return QRectF(m, v, page.width() - 2 * m, page.height() - 2 * v);
}

// ---------------------------------------------------------------------------
// Os quadros da página, lidos da camada "Requadros"
// ---------------------------------------------------------------------------
class Page
{
public:
    explicit Page(KisViewManager *vm) : m_vm(vm)
    {
        KisDocument *doc = vm ? vm->document() : nullptr;
        if (doc) m_image = doc->image();
        if (!m_image) return;
        m_layer = findLayer(m_image->root());
        if (!m_layer) return;
        for (KoShape *s : m_layer->shapes()) {
            KoPathShape *path = dynamic_cast<KoPathShape*>(s);
            if (!path || !path->isVisible()) continue;
            if (path->name() == QLatin1String(COVER_NAME)) {
                m_cover = path;
                path->setSelectable(false);   // o SVG não guarda isso
                continue;
            }
            const QList<QPolygonF> parts = toPixels(path).toSubpathPolygons();
            if (parts.isEmpty() || !path->stroke()) continue;
            const Polygon p = cleaned(parts.first());
            if (p.size() < 3 || area(p) < 16) continue;
            polygons << p;
            m_shapes << path;
        }
    }

    bool isValid() const { return m_image; }
    bool isLocked() const { return m_layer && !m_layer->isEditable(false); }
    bool isHidden() const { return m_layer && !m_layer->visible(true); }
    bool hasCover() const { return m_cover; }
    QSizeF size() const { return m_image->size(); }

    /**
     * Troca quadros num passo só do desfazer. O índice em replaced diz de qual
     * quadro vem a borda; -1 usa a borda das opções.
     */
    void commit(const QVector<int> &removed, const QVector<QPair<Polygon, int>> &added, bool cover, const KUndo2MagicString &text)
    {
        QVector<Polygon> after;
        for (int i = 0; i < polygons.size(); i++) if (!removed.contains(i)) after << polygons[i];
        for (const auto &a : added) after << a.first;

        QList<KoShape*> fresh, old;
        for (const auto &a : added) {
            KoPathShape *shape = toShape(outline(a.first), FRAME_NAME);
            shape->setStroke(a.second >= 0 ? m_shapes[a.second]->stroke() : border());
            shape->setZIndex(10);
            fresh << shape;
        }
        for (int i : removed) old << m_shapes[i];
        if (m_cover) old << m_cover;
        if (cover && !after.isEmpty()) {
            KoPathShape *shape = toShape(outside(QRectF(QPointF(), size()), after), COVER_NAME);
            shape->setFillRule(Qt::OddEvenFill);
            shape->setBackground(QSharedPointer<KoShapeBackground>(new KoColorBackground(Qt::white)));
            shape->setZIndex(-10);
            shape->setSelectable(false);
            fresh.prepend(shape);
        }

        KisCanvas2 *canvas = m_vm->canvasBase();
        if (!m_layer) {
            if (fresh.isEmpty()) return;
            KisShapeLayerSP layer = new KisShapeLayer(m_vm->document()->shapeController(), m_image,
                                                      QString::fromUtf8(LAYER_NAME), OPACITY_OPAQUE_U8);
            for (KoShape *s : fresh) layer->addShape(s);
            // quem desenha continua na camada em que estava
            canvas->addCommand(new KisImageLayerAddCommand(
                m_image, layer, m_image->root(), m_image->root()->lastChild(),
                KisImageLayerAddCommand::Flags(KisImageLayerAddCommand::DoRedoUpdates)
                    | KisImageLayerAddCommand::DoUndoUpdates | KisImageLayerAddCommand::DontActivateOnAddition));
            return;
        }
        KUndo2Command *cmd = new KUndo2Command(text);
        if (!fresh.isEmpty()) canvas->shapeController()->addShapesDirect(fresh, m_layer, cmd);
        if (!old.isEmpty()) canvas->shapeController()->removeShapes(old, cmd);
        canvas->addCommand(cmd);
    }

    KoShapeStrokeModelSP border() const
    {
        QSharedPointer<KoShapeStroke> stroke(new KoShapeStroke(borderFor(size()) / m_image->xRes(), Qt::black));
        stroke->setJoinStyle(Qt::MiterJoin);
        return stroke;
    }

    QVector<Polygon> polygons;

private:
    static KisShapeLayer *findLayer(KisNodeSP parent)
    {
        for (KisNodeSP n = parent->lastChild(); n; n = n->prevSibling()) {
            KisShapeLayer *layer = qobject_cast<KisShapeLayer*>(n.data());
            if (layer && n->name() == QString::fromUtf8(LAYER_NAME)) return layer;
            if (KisShapeLayer *inside = findLayer(n)) return inside;
        }
        return nullptr;
    }

    QTransform pixelsPerPoint() const { return QTransform::fromScale(m_image->xRes(), m_image->yRes()); }
    QPainterPath toPixels(KoPathShape *s) const
    {
        return pixelsPerPoint().map(s->absoluteTransformation().map(s->outline()));
    }
    KoPathShape *toShape(const QPainterPath &pixels, const char *name) const
    {
        KoPathShape *shape = KoPathShape::createShapeFromPainterPath(pixelsPerPoint().inverted().map(pixels));
        shape->setName(QString::fromUtf8(name));
        return shape;
    }

    KisViewManager *m_vm;
    KisImageSP m_image;
    KisShapeLayer *m_layer {nullptr};
    KoPathShape *m_cover {nullptr};
    QVector<KoPathShape*> m_shapes;
};

QVector<int> everyIndex(const Page &page)
{
    QVector<int> all;
    for (int i = 0; i < page.polygons.size(); i++) all << i;
    return all;
}

bool applyBorder(KisViewManager *vm)
{
    Page page(vm);
    if (!page.isValid() || page.isLocked() || page.polygons.isEmpty()) return false;
    QVector<QPair<Polygon, int>> added;
    for (const Polygon &p : qAsConst(page.polygons)) added << qMakePair(p, -1);
    page.commit(everyIndex(page), added, page.hasCover(), kundo2_i18n("Borda dos requadros"));
    return true;
}

bool hasCover(KisViewManager *vm)
{
    const Page page(vm);
    return page.isValid() && page.hasCover();
}

bool setCover(KisViewManager *vm, bool on)
{
    Page page(vm);
    if (!page.isValid() || page.isLocked() || (on && page.polygons.isEmpty())) return false;
    if (page.hasCover() != on) page.commit({}, {}, on, kundo2_i18n("Tapar fora dos requadros"));
    Options::instance()->touch();
    return true;
}

void refreshCover(KisViewManager *vm)
{
    Page page(vm);
    if (page.isValid() && page.hasCover() && !page.isLocked()) {
        page.commit({}, {}, true, kundo2_i18n("Tapar fora dos requadros"));
    }
}

// ---------------------------------------------------------------------------
// Ferramenta
// ---------------------------------------------------------------------------
class Tool : public KisTool
{
public:
    explicit Tool(KoCanvasBase *canvas)
        : KisTool(canvas, KisCursor::crossCursor())
    {
        setObjectName(QLatin1String(TOOL_ID));
        QObject::connect(Options::instance(), &Options::changed, this, [this]() {
            m_corners.clear();
            m_grip = Grip();
            repaintAll();
        });
    }

    void activate(const QSet<KoShape*> &shapes) override
    {
        KisTool::activate(shapes);
        m_corners.clear();
        m_active = true;
        repaintAll();
        Options::instance()->touch();
    }

    void deactivate() override
    {
        m_corners.clear();
        m_hand.clear();
        m_frames.clear();
        m_grip = Grip();
        m_active = false;
        repaintAll();
        if (mode() != KisTool::HOVER_MODE) setMode(KisTool::HOVER_MODE);
        KisTool::deactivate();
    }

    QWidget *createOptionWidget() override;

    void mouseMoveEvent(KoPointerEvent *event) override
    {
        // chega também durante o arrasto: aí quem manda é continuePrimaryAction
        if (mode() == KisTool::PAINT_MODE) return;
        m_pointer = convertToPixelCoord(event);
        const Mode m = Options::instance()->mode();
        if (m == Corners && !m_corners.isEmpty()) {
            m_pointer = cornerPoint(m_pointer);
            repaintAll();
        } else if (m == Adjust || m == Erase) {
            const Page page(manager());
            const Grip g = page.isValid() ? find(page.polygons, m_pointer) : Grip();
            if (g.kind != m_grip.kind || g.frame != m_grip.frame || g.index != m_grip.index) {
                m_grip = g;
                repaintAll();
            }
        }
    }

    void paint(QPainter &gc, const KoViewConverter &) override
    {
        if (!m_active) return;
        gc.save();
        gc.setRenderHint(QPainter::Antialiasing);
        const Mode m = Options::instance()->mode();
        const bool busy = mode() == KisTool::PAINT_MODE;
        const Page page(manager());
        if (!page.isValid()) { gc.restore(); return; }

        if (m == Cut && busy && m_hand.size() > 1) {
            const QLineF line = cutLine(page.polygons);
            const QVector<Polygon> base = cutBase(page);
            const qreal gap = gutterFor(page.size()).along(line.p2() - line.p1());
            // mostra os quadros como vão ficar; sem corte, só o risco
            bool any = false;
            for (const Polygon &f : base) {
                const QVector<Polygon> parts = NanquimFrame::cut(f, line, gap);
                for (const Polygon &p : parts) drawOutline(gc, outline(p));
                any |= !parts.isEmpty();
            }
            QPainterPath path;
            path.moveTo(line.p1());
            path.lineTo(line.p2());
            drawOutline(gc, path, any ? 0.45 : 1.0);
        } else if ((m == Rect || m == Hand) && busy && m_hand.size() > 1) {
            drawOutline(gc, m == Rect ? outline(rectPolygon(handRect())) : openPath(m_hand));
        } else if (m == Corners && !m_corners.isEmpty()) {
            Polygon pts = m_corners;
            pts << m_pointer;
            drawOutline(gc, openPath(pts));
            for (int i = 0; i < m_corners.size(); i++) drawHandle(gc, m_corners[i], i == 0);
        } else if (m == Adjust) {
            const QVector<Polygon> &frames = busy ? m_frames : page.polygons;
            for (const Polygon &f : frames) {
                if (busy) drawOutline(gc, outline(f));
                for (int i : corners(f)) drawHandle(gc, f[i], false);
            }
            if (m_grip && m_grip.frame < frames.size()) {
                const Polygon &f = frames[m_grip.frame];
                if (m_grip.kind == Grip::Corner && m_grip.index < f.size()) drawHandle(gc, f[m_grip.index], true);
                if (m_grip.kind == Grip::Edge && m_grip.index < f.size()) {
                    QPainterPath path;
                    path.moveTo(f[m_grip.index]);
                    path.lineTo(f[(m_grip.index + 1) % f.size()]);
                    drawOutline(gc, path);
                }
                if (m_grip.kind == Grip::Whole) drawOutline(gc, outline(f), 0.6);
            }
        } else if (m == Erase && m_grip && m_grip.frame < page.polygons.size()) {
            gc.fillPath(pixelToView(outline(page.polygons[m_grip.frame])), QColor(200, 40, 40, 70));
        }
        gc.restore();
    }

protected:
    void beginPrimaryAction(KoPointerEvent *event) override
    {
        const Page page(manager());
        if (!page.isValid()) { event->ignore(); return; }
        if (page.isLocked() || page.isHidden()) {
            manager()->showFloatingMessage(page.isLocked() ? i18n("A camada Requadros está travada.")
                                                           : i18n("A camada Requadros está escondida."),
                                           KisIconUtils::loadIcon("object-locked"));
            event->ignore();
            return;
        }
        setMode(KisTool::PAINT_MODE);
        const QPointF p = convertToPixelCoord(event);
        m_pointer = p;
        m_hand.clear();
        m_hand << (Options::instance()->mode() == Rect ? snap(p, page) : p);
        switch (Options::instance()->mode()) {
        case Adjust:
            m_grip = find(page.polygons, p);
            m_start = m_frames = page.polygons;
            break;
        case Erase:
            m_grip = find(page.polygons, p);
            break;
        case Corners:
            m_pointer = cornerPoint(p);
            break;
        default:
            break;
        }
        repaintAll();
    }

    void continuePrimaryAction(KoPointerEvent *event) override
    {
        CHECK_MODE_SANITY_OR_RETURN(KisTool::PAINT_MODE);
        const QPointF p = convertToPixelCoord(event);
        m_pointer = p;
        const Page page(manager());
        if (!page.isValid()) return;
        switch (Options::instance()->mode()) {
        case Corners:
            m_pointer = cornerPoint(p);
            break;
        case Rect:
            m_hand << snap(p, page);
            break;
        case Adjust:
            m_hand << p;
            if (m_grip) {
                const Gutter g = gutterFor(page.size());
                m_frames = dragged(m_start, m_grip, dragDelta(page), g.largest(), Options::instance()->linked());
            }
            break;
        default:
            m_hand << p;
            break;
        }
        repaintAll();
    }

    void endPrimaryAction(KoPointerEvent *event) override
    {
        Q_UNUSED(event);
        CHECK_MODE_SANITY_OR_RETURN(KisTool::PAINT_MODE);
        setMode(KisTool::HOVER_MODE);
        Page page(manager());
        if (page.isValid()) {
            switch (Options::instance()->mode()) {
            case Cut: finishCut(page); break;
            case Rect: {
                const QRectF r = handRect();
                const qreal least = 12 * pixelsPerViewUnit();
                if (r.width() > least && r.height() > least) add(page, rectPolygon(r));
                break;
            }
            case Hand: {
                const Polygon p = fromHand(m_hand);
                if (p.size() > 3 && isSimple(p) && area(p) > std::pow(24 * pixelsPerViewUnit(), 2)) {
                    add(page, p);
                } else if (m_hand.size() > 4) {
                    say(i18n("Desenhe o contorno do quadro sem cruzar a linha."));
                }
                break;
            }
            case Corners: finishCorner(page); break;
            case Adjust: finishAdjust(page); break;
            case Erase:
                if (m_grip) page.commit({m_grip.frame}, {}, page.hasCover(), kundo2_i18n("Apagar requadro"));
                m_grip = Grip();
                break;
            default: break;
            }
        }
        m_hand.clear();
        m_frames.clear();
        m_start.clear();
        repaintAll();
    }

private:
    KisViewManager *manager() const { return static_cast<KisCanvas2*>(canvas())->viewManager(); }

    void say(const QString &text) { manager()->showFloatingMessage(text, QIcon(), 2200); }

    /// quantos pixels da página cabem num ponto da tela, no zoom atual
    qreal pixelsPerViewUnit() const
    {
        return qMax(1e-3, length(viewToPixel(QPointF(100, 0)) - viewToPixel(QPointF(0, 0))) / 100);
    }

    QPointF snap(const QPointF &p, const Page &page, int skip = -1) const
    {
        return snapped(p, page.polygons, innerFor(page.size()), gutterFor(page.size()), 10 * pixelsPerViewUnit(), skip);
    }

    Grip find(const QVector<Polygon> &frames, const QPointF &p) const
    {
        const qreal s = pixelsPerViewUnit();
        if (Options::instance()->mode() == Erase) return gripAt(frames, p, 0, 0);
        return gripAt(frames, p, 28 * s, 20 * s);
    }

    QRectF handRect() const { return QRectF(m_hand.first(), m_hand.last()).normalized(); }

    // --- cortar ---------------------------------------------------------------
    QLineF cutLine(const QVector<Polygon> &frames) const { return straightened(QLineF(m_hand.first(), m_hand.last()), frames); }

    // página sem quadros: o primeiro risco divide a página inteira, dentro da margem
    static QVector<Polygon> cutBase(const Page &page)
    {
        return page.polygons.isEmpty() ? QVector<Polygon>({rectPolygon(innerFor(page.size()))}) : page.polygons;
    }

    void finishCut(Page &page)
    {
        if (m_hand.size() < 2) return;
        const QLineF line = cutLine(page.polygons);
        if (line.length() < 12 * pixelsPerViewUnit()) return;
        const qreal gap = gutterFor(page.size()).along(line.p2() - line.p1());
        const bool blank = page.polygons.isEmpty();
        const QVector<Polygon> base = cutBase(page);
        QVector<int> removed;
        QVector<QPair<Polygon, int>> added;
        for (int i = 0; i < base.size(); i++) {
            const QVector<Polygon> parts = NanquimFrame::cut(base[i], line, gap);
            if (parts.isEmpty()) continue;
            if (!blank) removed << i;
            for (const Polygon &p : parts) added << qMakePair(p, blank ? -1 : i);
        }
        if (added.isEmpty()) {
            say(i18n("Risque o quadro de um lado ao outro para cortar."));
            return;
        }
        page.commit(removed, added, page.hasCover(), kundo2_i18n("Cortar requadro"));
    }

    // --- desenhar ---------------------------------------------------------------
    static void add(Page &page, const Polygon &p)
    {
        page.commit({}, {qMakePair(p, -1)}, page.hasCover(), kundo2_i18n("Novo requadro"));
    }

    // canto do polígono: encaixa nas bordas, e alinha com o canto anterior
    QPointF cornerPoint(const QPointF &raw) const
    {
        const Page page(manager());
        const qreal s = pixelsPerViewUnit();
        if (!m_corners.isEmpty() && m_corners.size() >= 3 && length(raw - m_corners.first()) < 26 * s) return m_corners.first();
        QPointF p = page.isValid() ? snap(raw, page) : raw;
        for (const QPointF &c : m_corners) {
            if (p.x() == raw.x() && std::abs(raw.x() - c.x()) < 9 * s) p.setX(c.x());
            if (p.y() == raw.y() && std::abs(raw.y() - c.y()) < 9 * s) p.setY(c.y());
        }
        return p;
    }

    void finishCorner(Page &page)
    {
        const QPointF p = cornerPoint(m_pointer);
        const bool again = !m_corners.isEmpty() && length(p - m_corners.last()) < 6 * pixelsPerViewUnit()
                           && m_tap.isValid() && m_tap.elapsed() < 500;
        const bool closing = m_corners.size() >= 3 && (p == m_corners.first() || again);
        m_tap.start();
        if (!closing) {
            if (!again) m_corners << p;
            return;
        }
        const Polygon poly = cleaned(m_corners);
        m_corners.clear();
        if (poly.size() >= 3 && isSimple(poly)) add(page, poly);
        else say(i18n("As bordas do quadro se cruzaram. Tente de novo."));
    }

    // --- ajustar ------------------------------------------------------------------
    QPointF dragDelta(const Page &page) const
    {
        const QPointF raw = m_hand.last() - m_hand.first();
        if (m_grip.kind == Grip::Corner) {
            const QPointF from = m_start[m_grip.frame][m_grip.index];
            return snap(from + raw, page, m_grip.frame) - from;
        }
        if (m_grip.kind == Grip::Whole) {
            const QPointF from = bounds(m_start[m_grip.frame]).topLeft();
            return snap(from + raw, page, m_grip.frame) - from;
        }
        return raw;
    }

    void finishAdjust(Page &page)
    {
        if (!m_grip || m_frames.size() != page.polygons.size()) return;
        QVector<int> removed;
        QVector<QPair<Polygon, int>> added;
        for (int i = 0; i < m_frames.size(); i++) {
            if (m_frames[i] == page.polygons[i]) continue;
            removed << i;
            added << qMakePair(m_frames[i], i);
        }
        if (!removed.isEmpty()) page.commit(removed, added, page.hasCover(), kundo2_i18n("Ajustar requadro"));
        m_grip = Grip();
    }

    // --- desenho por cima da página --------------------------------------------------
    static QPainterPath openPath(const Polygon &pts)
    {
        QPainterPath path;
        path.addPolygon(QPolygonF(pts));
        return path;
    }

    // branco com contorno escuro: aparece em cima de qualquer desenho
    void drawOutline(QPainter &gc, const QPainterPath &pixels, qreal strength = 1.0) const
    {
        const QPainterPath path = pixelToView(pixels);
        gc.setBrush(Qt::NoBrush);
        gc.setPen(QPen(QColor(20, 22, 26, int(200 * strength)), 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        gc.drawPath(path);
        gc.setPen(QPen(QColor(255, 255, 255, int(255 * strength)), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        gc.drawPath(path);
    }

    void drawHandle(QPainter &gc, const QPointF &pixel, bool strong) const
    {
        const qreal r = strong ? 8 : 5.5;
        gc.setPen(QPen(QColor(20, 22, 26), strong ? 3 : 2));
        gc.setBrush(Qt::white);
        gc.drawEllipse(pixelToView(pixel), r, r);
    }

    void repaintAll()
    {
        KisImageSP img = image();
        if (!img) return;
        const qreal m = 40 * pixelsPerViewUnit();
        updateCanvasPixelRect(QRectF(img->bounds()).adjusted(-m, -m, m, m));
    }

    Polygon m_hand;       // caminho do arrasto, em pixels
    Polygon m_corners;    // polígono em construção
    QPointF m_pointer;
    Grip m_grip;
    QVector<Polygon> m_start, m_frames;
    QElapsedTimer m_tap;
    bool m_active {false};
};

// Opções da ferramenta no modo Clássico (no Tablet, a barra embaixo da página)
QWidget *Tool::createOptionWidget()
{
    QWidget *w = new QWidget();
    w->setObjectName(QLatin1String(TOOL_ID));
    QGridLayout *grid = new QGridLayout(w);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setColumnStretch(1, 1);
    Options *o = Options::instance();

    auto combo = [&](const QString &label, const QStringList &items, void (*apply)(int)) {
        QComboBox *box = new QComboBox(w);
        box->addItems(items);
        QObject::connect(box, QOverload<int>::of(&QComboBox::activated), box, apply);
        const int row = grid->rowCount();
        grid->addWidget(new QLabel(label, w), row, 0);
        grid->addWidget(box, row, 1);
        return box;
    };
    KisViewManager *vm = manager();
    QComboBox *mode = combo(i18n("Modo"),
                            {i18n("Cortar com um risco"), i18n("Retângulo"), i18n("Polígono"), i18n("À mão"),
                             i18n("Ajustar"), i18n("Apagar")},
                            [](int i) { Options::instance()->setMode(Mode(i)); });
    QComboBox *gutter = combo(i18n("Calha"), {i18n("Sem calha"), i18n("Fina"), i18n("Média"), i18n("Larga")},
                              [](int i) { Options::instance()->setGutter(Size(i)); });
    QComboBox *border = combo(i18n("Borda"), {i18n("Fina"), i18n("Média"), i18n("Grossa")},
                              [](int i) { Options::instance()->setBorder(Size(i + 1)); });
    QObject::connect(border, QOverload<int>::of(&QComboBox::activated), vm, [vm]() { applyBorder(vm); });

    QCheckBox *linked = new QCheckBox(i18n("Vizinhos acompanham"), w);
    linked->setToolTip(i18n("Ao puxar uma borda, o quadro do outro lado da calha vai junto"));
    QObject::connect(linked, &QCheckBox::toggled, w, [](bool on) { Options::instance()->setLinked(on); });
    grid->addWidget(linked, grid->rowCount(), 0, 1, 2);
    QCheckBox *cover = new QCheckBox(i18n("Tapar fora dos quadros"), w);
    cover->setToolTip(i18n("Esconde de branco a arte que passa da borda, sem apagar nada"));
    QObject::connect(cover, &QCheckBox::clicked, vm, [vm, cover](bool on) {
        if (!setCover(vm, on)) {
            cover->setChecked(false);
            vm->showFloatingMessage(i18n("Crie um requadro primeiro."), QIcon());
        }
    });
    grid->addWidget(cover, grid->rowCount(), 0, 1, 2);
    grid->setRowStretch(grid->rowCount(), 1);

    auto sync = [mode, gutter, border, linked, cover, vm]() {
        const Options *o = Options::instance();
        const QSignalBlocker b1(linked), b2(cover);
        mode->setCurrentIndex(o->mode());
        gutter->setCurrentIndex(o->gutter());
        border->setCurrentIndex(o->border() - 1);
        linked->setChecked(o->linked());
        cover->setChecked(hasCover(vm));
    };
    sync();
    QObject::connect(o, &Options::changed, w, sync);
    return w;
}

class Factory : public KoToolFactoryBase
{
public:
    Factory()
        : KoToolFactoryBase(QLatin1String(TOOL_ID))
    {
        setToolTip(i18n("Requadro: corta e desenha os quadros da página"));
        setSection(ToolBoxSection::Shape);
        setIconName(koIconNameCStr("nanquim_frames"));
        setPriority(21);
        setActivationShapeId("flake/always");
    }

    KoToolBase *createTool(KoCanvasBase *canvas) override { return new Tool(canvas); }
};

void registerTool()
{
    if (!KoToolRegistry::instance()->contains(QLatin1String(TOOL_ID))) {
        KoToolRegistry::instance()->add(new Factory());
    }
}

} // namespace NanquimFrame
