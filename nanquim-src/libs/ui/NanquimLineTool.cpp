/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "NanquimLineTool.h"

#include <QComboBox>
#include <QGridLayout>
#include <QLabel>
#include <QMutex>
#include <QPainter>
#include <QPushButton>
#include <QTimer>

#include <klocalizedstring.h>

#include <KoCanvasBase.h>
#include <KoIcon.h>
#include <KoPointerEvent.h>
#include <KoToolFactoryBase.h>
#include <KoToolRegistry.h>

#include <KisViewManager.h>
#include <brushengine/kis_paintop_preset.h>
#include <commands/kis_image_layer_add_command.h>
#include <kis_canvas2.h>
#include <kis_canvas_resource_provider.h>
#include <kis_cursor.h>
#include <kis_icon_utils.h>
#include <kis_image.h>
#include <kis_node_manager.h>
#include <kis_paint_device.h>
#include <kis_paint_layer.h>
#include <kis_random_accessor_ng.h>
#include <kis_selection.h>
#include <kis_undo_adapter.h>

#include "NanquimLines.h"
#include "kis_tool.h"

namespace NanquimLine
{

KisNodeSP activeLineLayer(KisViewManager *vm)
{
    KisNodeSP node = vm ? vm->activeNode() : KisNodeSP();
    return isLineLayer(node) && !node->isAnimated() ? node : KisNodeSP();
}

bool addLineLayer(KisViewManager *vm)
{
    KisImageSP image = vm ? KisImageSP(vm->image()) : KisImageSP();
    if (!image) return false;
    KisNodeSP active = vm->activeNode();
    while (active && !active->inherits("KisLayer")) active = active->parent();
    KisNodeSP parent = active && active->parent() ? active->parent() : KisNodeSP(image->root());
    KisNodeSP above = active && active->parent() ? active : parent->lastChild();

    int number = 1;
    QSet<QString> names;
    std::function<void(KisNodeSP)> visit = [&](KisNodeSP n) {
        names.insert(n->name());
        for (KisNodeSP c = n->firstChild(); c; c = c->nextSibling()) visit(c);
    };
    visit(image->root());
    while (names.contains(i18n("Traço %1", number))) number++;

    KisPaintLayerSP layer = new KisPaintLayer(image, i18n("Traço %1", number), OPACITY_OPAQUE_U8, image->colorSpace());
    makeLineLayer(layer);
    KUndo2Command *cmd = new KisImageLayerAddCommand(image, layer, parent, above);
    cmd->setText(kundo2_i18n("Nova camada de traço"));
    image->undoAdapter()->addCommand(cmd);
    attach(image);
    return true;
}

/// uma correção que já sabe o que fazer: entra e sai num passo só
void editOnce(KisImageSP image, KisNodeSP node, const KUndo2MagicString &name, const EditStep &step)
{
    prepareBrushes(stateOf(node));
    KisStrokeId id = image->startStroke(newEdit(node, image->postExecutionUndoAdapter(), name));
    image->addJob(id, newEditStep(step));
    image->endStroke(id);
}

bool chooseForTransform(KisViewManager *vm)
{
    KisNodeSP node = activeLineLayer(vm);
    if (!node) return false;
    KisSelectionSP selection = vm->selection();
    const bool all = !selection || selection->selectedExactRect().isEmpty();
    KisRandomConstAccessorSP mark = all ? KisRandomConstAccessorSP() : selection->projection()->createRandomConstAccessorNG();
    const QPointF off(node->paintDevice()->x(), node->paintDevice()->y());
    QSet<quint64> ids;
    for (const LineSP &l : stateOf(node)->items) {
        if (!l->editable()) continue;
        int inside = 0;
        for (const Sample &s : l->samples) {
            if (all) break;
            const QPointF p = s.p + off;
            mark->moveTo(qFloor(p.x()), qFloor(p.y()));
            inside += *mark->rawDataConst() > 127;
        }
        if (all || inside * 2 >= l->samples.size()) ids.insert(l->id); // a maior parte dela
    }
    if (ids.isEmpty()) return false;
    Options::instance()->setMode(Pick);
    Options::instance()->choose(ids);
    return true;
}

bool applyToChosen(KisViewManager *vm, ChosenAction action)
{
    KisNodeSP node = activeLineLayer(vm);
    if (!node) return false;
    KisImageSP image = vm->image();
    Options *o = Options::instance();
    if (action == ChooseNone) {
        o->choose({});
        return true;
    }
    const StateSP state = stateOf(node);
    if (action == ChooseAll) {
        QSet<quint64> all;
        for (const LineSP &l : state->items) if (l->editable()) all.insert(l->id);
        o->choose(all);
        return !all.isEmpty();
    }
    const QSet<quint64> ids = o->chosen();
    if (std::none_of(state->items.constBegin(), state->items.constEnd(), [&](const LineSP &l) { return ids.contains(l->id); })) return false;
    if (!node->isEditable()) {
        vm->showFloatingMessage(i18n("Esta camada está travada ou escondida."), KisIconUtils::loadIcon("object-locked"));
        return false;
    }

    const auto chosenOf = [ids](const StateSP &s) {
        QVector<LineSP> out;
        for (const LineSP &l : s->items) if (ids.contains(l->id) && l->editable()) out << l;
        return out;
    };
    switch (action) {
    case Remove:
        editOnce(image, node, kundo2_i18n("Apagar linhas"), [ids](const StateSP &, const StateSP &now) {
            QHash<quint64, QVector<LineSP>> gone;
            for (quint64 id : ids) gone.insert(id, {});
            return replaced(now, gone);
        });
        o->choose({});
        break;
    case Duplicate: {
        // a cópia nasce um pouco ao lado e já escolhida, pronta para mover
        const QPoint step(qMax(12, image->width() / 60), qMax(12, image->width() / 60));
        QHash<quint64, quint64> fresh;
        for (const LineSP &l : chosenOf(state)) fresh.insert(l->id, newLineId());
        editOnce(image, node, kundo2_i18n("Duplicar linhas"), [chosenOf, step, fresh](const StateSP &, const StateSP &now) {
            QVector<LineSP> copies;
            for (const LineSP &l : chosenOf(now)) {
                QSharedPointer<Line> c(new Line(*shifted(*l, step)));
                c->id = fresh.value(l->id);
                copies << c;
            }
            return replaced(now, {}, copies);
        });
        QSet<quint64> next;
        for (quint64 id : fresh) next.insert(id);
        o->choose(next);
        break;
    }
    case UseColor: {
        const KoColor color = vm->canvasResourceProvider()->fgColor();
        editOnce(image, node, kundo2_i18n("Trocar a cor da linha"), [chosenOf, color](const StateSP &, const StateSP &now) {
            QHash<quint64, QVector<LineSP>> next;
            QVector<QPair<LineSP, Path>> again;
            for (const LineSP &l : chosenOf(now)) {
                QSharedPointer<Line> c(new Line(*l));
                c->color = color;
                if (l->pixels) again << qMakePair(LineSP(c), l->path); // tinta de várias cores: só pintando de novo
                else next.insert(l->id, {c});
            }
            const QVector<LineSP> fresh = redrawnAll(again);
            for (const LineSP &l : fresh) next.insert(l->id, {l});
            return replaced(now, next);
        });
        break;
    }
    case UseBrush: {
        KisPaintOpPresetSP preset = vm->canvasResourceProvider()->currentPreset();
        if (!brushWorks(preset)) {
            vm->showFloatingMessage(refusal(node, preset), QIcon());
            return false;
        }
        const PenSP pen = penFor(preset);
        if (!prepareBrush(pen)) {
            vm->showFloatingMessage(i18n("Este pincel usa o degradê escolhido no app e não serve para refazer linhas."), QIcon());
            return false;
        }
        editOnce(image, node, kundo2_i18n("Trocar o pincel da linha"), [chosenOf, pen](const StateSP &, const StateSP &now) {
            QVector<QPair<LineSP, Path>> again;
            for (const LineSP &l : chosenOf(now)) {
                QSharedPointer<Line> c(new Line(*l));
                c->pen = pen;
                again << qMakePair(LineSP(c), l->path);
            }
            QHash<quint64, QVector<LineSP>> next;
            const QVector<LineSP> fresh = redrawnAll(again);
            for (const LineSP &l : fresh) next.insert(l->id, {l});
            return replaced(now, next);
        });
        break;
    }
    default:
        break;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Ferramenta
// ---------------------------------------------------------------------------
struct Found { // a linha embaixo da caneta, e em que ponto dela
    quint64 id = 0;
    qreal t = 0;
    bool atEnd = false;
    explicit operator bool() const { return id != 0; }
};

class Tool : public KisTool
{
public:
    explicit Tool(KoCanvasBase *canvas)
        : KisTool(canvas, KisCursor::crossCursor())
    {
        setObjectName(QLatin1String(TOOL_ID));
        QObject::connect(Options::instance(), &Options::changed, this, [this]() {
            m_hover = Found();
            repaintAll();
        });
        QObject::connect(Options::instance(), &Options::linesChanged, this, [this]() { if (m_active) repaintAll(); });
        m_lag.setSingleShot(true);
        QObject::connect(&m_lag, &QTimer::timeout, this, [this]() {
            const QSharedPointer<Live> live = m_pushing.toStrongRef();
            if (!live || live->painted.loadAcquire() >= m_lagMark) return;
            m_lagging = true;
            repaintAll();
        });
    }

    void activate(const QSet<KoShape*> &shapes) override
    {
        KisTool::activate(shapes);
        m_active = true;
        m_hover = Found();
        Q_EMIT Options::instance()->changed();
        if (!activeLineLayer(manager())) needsLayer();
    }

    void deactivate() override
    {
        cancelLive();
        dropPushed();
        m_active = false;
        m_lasso.clear();
        m_hover = Found();
        repaintAll();
        if (mode() != KisTool::HOVER_MODE) setMode(KisTool::HOVER_MODE);
        KisTool::deactivate();
    }

    QWidget *createOptionWidget() override;

    // desfazer não solta as linhas escolhidas: dá para tentar outro tamanho logo em seguida
    void requestUndoDuringStroke() override { if (m_live) cancelLive(); }
    void requestStrokeCancellation() override
    {
        if (m_live) cancelLive();
        else if (!Options::instance()->chosen().isEmpty()) Options::instance()->choose({});
    }

    // Delete apaga as escolhidas. Sem nenhuma, não faz nada: o normal do Krita limparia a camada inteira.
    void deleteSelection() override
    {
        if (hasChosen(activeLineLayer(manager()))) applyToChosen(manager(), Remove);
    }

    void mouseMoveEvent(KoPointerEvent *event) override
    {
        if (mode() == KisTool::PAINT_MODE) return; // aí quem manda é continuePrimaryAction
        m_pointer = convertToPixelCoord(event);
        const EditMode m = Options::instance()->mode();
        const Found f = m == Join ? findEnd(m_pointer) : (m == Pull || m == Pick) ? find(m_pointer) : Found();
        if (isBrush(m) || f.id != m_hover.id || (f.id && qAbs(f.t - m_hover.t) > 0.05)) {
            m_hover = f;
            repaintAll();
        }
    }

    void paint(QPainter &gc, const KoViewConverter &) override
    {
        KisNodeSP node = m_active ? activeLineLayer(manager()) : KisNodeSP();
        if (!node) return;
        gc.save();
        gc.setRenderHint(QPainter::Antialiasing);
        const StateSP state = stateOf(node);
        const QPointF off = offset(node);
        // muitas linhas de uma vez: o caminho delas anda com a caneta, e a tinta chega em seguida
        if (m_lagging && isBehind(m_pushing)) {
            for (const Pushed &p : qAsConst(m_pushed)) drawTrack(gc, p.samples, off, 0.8);
        }
        const EditMode m = Options::instance()->mode();
        const bool busy = mode() == KisTool::PAINT_MODE;

        if (m == Pull) {
            if (busy && m_grab) {
                const Path p = pull(m_dense, m_denseT, m_pointer - m_press, reachPixels());
                drawTrack(gc, flatten(near_(p), 3), off, 1.0);
                drawHandle(gc, pointAt(p, m_denseT) + off, true);
            } else if (const LineSP l = lineById(state, m_hover.id)) {
                drawTrack(gc, l->samples, off, 0.35);
                drawTrack(gc, flatten(within(*l, m_hover.t), 3), off, 0.9);
                drawHandle(gc, pointAt(l->path, m_hover.t) + off, false);
            }
        } else if (isBrush(m)) {
            const qreal r = brushPixels() / pixelsPerViewUnit();
            const QPointF c = pixelToView(m_pointer);
            gc.setBrush(Qt::NoBrush);
            gc.setPen(QPen(QColor(20, 22, 26, 200), 3.5));
            gc.drawEllipse(c, r, r);
            gc.setPen(QPen(Qt::white, 1.5));
            gc.drawEllipse(c, r, r);
        } else if (m == Join) {
            const qreal close = 220 * pixelsPerViewUnit();
            for (const LineSP &l : state->items) {
                if (!l->editable() || l->path.nodes.size() < 2) continue;
                for (const QPointF &p : {l->path.nodes.first().p, l->path.nodes.last().p}) {
                    if (length(p + off - m_pointer) < close) drawHandle(gc, p + off, false);
                }
            }
            if (busy && m_grab) {
                QPainterPath path;
                path.moveTo(endPoint(state, m_grab) + off);
                path.lineTo(m_hover ? endPoint(state, m_hover) + off : m_pointer);
                drawOutline(gc, path, 0.9);
            }
            if (m_hover) drawHandle(gc, endPoint(state, m_hover) + off, true);
        } else if (m == Pick) {
            const QSet<quint64> &ids = Options::instance()->chosen();
            const QTransform t = busy && m_grip ? dragTransform() : QTransform();
            int drawn = 0;
            for (const LineSP &l : state->items) {
                if (!ids.contains(l->id) || !l->editable()) continue;
                if (++drawn > 400) break; // o resto aparece pela caixa
                drawTrack(gc, l->samples, off, 0.95, t);
            }
            if (m_hover && !busy && !ids.contains(m_hover.id)) {
                if (const LineSP l = lineById(state, m_hover.id)) drawTrack(gc, l->samples, off, 0.45);
            }
            const QRectF box = chosenBox(state);
            if (!box.isEmpty()) drawBox(gc, box, off, t);
            if (m_lasso.size() > 1) {
                QPainterPath path;
                path.addPolygon(QPolygonF(m_lasso));
                drawOutline(gc, path);
            }
        }
        gc.restore();
    }

protected:
    void beginPrimaryAction(KoPointerEvent *event) override
    {
        KisNodeSP node = activeLineLayer(manager());
        if (!node) {
            needsLayer();
            event->ignore();
            return;
        }
        if (!node->isEditable()) {
            manager()->showFloatingMessage(node->visible() ? i18n("Esta camada está travada.") : i18n("Esta camada está escondida."),
                                           KisIconUtils::loadIcon("object-locked"));
            event->ignore();
            return;
        }
        setMode(KisTool::PAINT_MODE);
        m_press = m_pointer = convertToPixelCoord(event);
        m_moved = false;
        m_grab = Found();
        m_grip = None;
        const StateSP state = stateOf(node);
        switch (Options::instance()->mode()) {
        case Pull:
            m_grab = find(m_press);
            if (const LineSP l = lineById(state, m_grab.id)) {
                if (!prepareBrush(l->pen)) {
                    m_grab = Found();
                    manager()->showFloatingMessage(i18n("Esta linha segue o degradê do pincel. Dá para apagar e mover, mas não puxar."), QIcon(), 3200);
                    break;
                }
                m_dense = dense(l->path);
                m_denseT = nearest(flatten(m_dense, 2), m_press - offset(node)).t;
            }
            break;
        case Thicker:
        case Thinner:
        case Smoother:
            prepareBrushes(state);
            startLive(node, Options::instance()->mode() == Smoother ? kundo2_i18n("Suavizar linha")
                          : Options::instance()->mode() == Thicker ? kundo2_i18n("Engrossar linha") : kundo2_i18n("Afinar linha"));
            brushTo(node, m_press, event->pressure());
            break;
        case Push:
            dropPushed();
            m_last = m_press;
            m_lines = state;
            // a tinta da passada anterior ainda pode estar chegando: esta começa de onde aquela vai terminar
            for (auto it = m_planned.begin(); it != m_planned.end();) it = isBehind(it->live) ? it + 1 : m_planned.erase(it);
            break;
        case Join:
            m_grab = m_hover = findEnd(m_press);
            break;
        case Pick:
            m_grip = gripAt(state, offset(node), m_press);
            if (m_grip == None) m_lasso = {m_press};
            break;
        default:
            break;
        }
        repaintAll();
    }

    void continuePrimaryAction(KoPointerEvent *event) override
    {
        CHECK_MODE_SANITY_OR_RETURN(KisTool::PAINT_MODE);
        const QPointF before = m_pointer;
        m_pointer = convertToPixelCoord(event);
        KisNodeSP node = activeLineLayer(manager());
        if (!node) return;
        m_moved |= length(m_pointer - m_press) > 4 * pixelsPerViewUnit();
        switch (Options::instance()->mode()) {
        case Pull:
            if (m_grab && m_moved) pullTo(node, m_pointer - m_press);
            break;
        case Thicker:
        case Thinner:
        case Smoother:
            if (length(m_pointer - before) > 0) brushTo(node, m_pointer, event->pressure());
            break;
        case Push:
            pushTo(node, m_pointer, event->pressure());
            break;
        case Join:
            m_hover = findEnd(m_pointer, m_grab);
            break;
        case Pick:
            if (!m_lasso.isEmpty() && length(m_pointer - m_lasso.last()) > 2 * pixelsPerViewUnit()) m_lasso << m_pointer;
            break;
        default:
            break;
        }
        repaintAll();
    }

    void endPrimaryAction(KoPointerEvent *event) override
    {
        Q_UNUSED(event);
        CHECK_MODE_SANITY_OR_RETURN(KisTool::PAINT_MODE);
        setMode(KisTool::HOVER_MODE);
        KisNodeSP node = activeLineLayer(manager());
        if (node) {
            switch (Options::instance()->mode()) {
            case Join: finishJoin(node); break;
            case Pick: finishPick(node); break;
            default: break;
            }
        }
        endLive();
        m_grab = Found();
        m_grip = None;
        m_lasso.clear();
        m_hover = Found();
        repaintAll();
    }

private:
    enum Grip { None, Whole, Corner0, Corner1, Corner2, Corner3, Side0, Side1, Side2, Side3, Turn };

    KisViewManager *manager() const { return static_cast<KisCanvas2*>(canvas())->viewManager(); }
    static QPointF offset(KisNodeSP node) { return QPointF(node->paintDevice()->x(), node->paintDevice()->y()); }

    void needsLayer()
    {
        manager()->showFloatingMessage(i18n("Escolha uma camada de traço. Só ela guarda cada linha para corrigir depois."), QIcon(), 3200);
    }

    qreal pixelsPerViewUnit() const
    {
        return qMax(1e-3, length(viewToPixel(QPointF(100, 0)) - viewToPixel(QPointF(0, 0))) / 100);
    }
    static bool isBrush(EditMode m) { return m == Thicker || m == Thinner || m == Smoother || m == Push; }
    // o alcance acompanha o zoom: de perto, corrige detalhe; de longe, a linha inteira
    qreal reachPixels() const
    {
        const qreal view[] = {60, 160, 420};
        return view[Options::instance()->reach()] * pixelsPerViewUnit();
    }
    qreal brushPixels() const
    {
        // para moldar um rosto ou uma mão, o pincel de empurrar precisa ser maior que o de engrossar
        const qreal view[] = {18, 40, 90}, wide[] = {32, 75, 170};
        return (Options::instance()->mode() == Push ? wide : view)[Options::instance()->reach()] * pixelsPerViewUnit();
    }

    Found find(const QPointF &p) const
    {
        KisNodeSP node = activeLineLayer(manager());
        if (!node) return Found();
        const QPointF q = p - offset(node);
        const qreal reach = 16 * pixelsPerViewUnit();
        const QRectF area(q - QPointF(reach, reach), QSizeF(2 * reach, 2 * reach));
        const StateSP state = stateOf(node);
        Found best;
        qreal distance = reach;
        for (const LineSP &l : state->items) {
            if (!l->editable() || !l->box.intersects(area)) continue;
            const Hit h = nearest(l->samples, q);
            const qreal d = qMax<qreal>(0, h.distance - h.r);
            if (d <= distance) { // empate: a de cima
                distance = d;
                best.id = l->id;
                best.t = h.t;
            }
        }
        return best;
    }

    Found findEnd(const QPointF &p, const Found &except = Found()) const
    {
        KisNodeSP node = activeLineLayer(manager());
        if (!node) return Found();
        const QPointF q = p - offset(node);
        const StateSP state = stateOf(node);
        Found best;
        qreal distance = 40 * pixelsPerViewUnit();
        for (const LineSP &l : state->items) {
            if (!l->editable() || l->path.nodes.size() < 2) continue;
            for (int end = 0; end < 2; end++) {
                if (l->id == except.id && bool(end) == except.atEnd) continue;
                const qreal d = length((end ? l->path.nodes.last() : l->path.nodes.first()).p - q);
                if (d < distance) {
                    distance = d;
                    best = Found{l->id, end ? l->path.last() : 0, bool(end)};
                }
            }
        }
        return best;
    }
    static QPointF endPoint(const StateSP &state, const Found &f)
    {
        const LineSP l = lineById(state, f.id);
        return l ? (f.atEnd ? l->path.nodes.last() : l->path.nodes.first()).p : QPointF();
    }

    // ---- correção ao vivo: a tela não espera a página -------------------------------
    struct Live {
        QMutex mutex;
        bool fresh = false;
        QPointF delta;                    // puxar
        struct Pass { QPointF a, b; qreal amount; };
        QVector<Pass> passes;             // os modos que são um pincel
        QHash<quint64, ReshapeSP> work;   // só a correção mexe aqui
        struct Moved { Path start, base, path; };
        QHash<quint64, Moved> moved;      // empurrar: os caminhos novos que ainda não foram pintados
        QAtomicInt sent {0}, painted {0}; // empurrar: até onde a caneta foi e até onde a tinta chegou
    };

    void startLive(KisNodeSP node, const KUndo2MagicString &name)
    {
        KisImageSP img = image();
        m_shared.reset(new Live());
        m_live = img->startStroke(newEdit(node, img->postExecutionUndoAdapter(), name));
    }
    void endLive()
    {
        if (KisImageSP img = image()) if (m_live) img->endStroke(m_live);
        m_live.clear();
        m_shared.reset();
    }
    void cancelLive()
    {
        if (KisImageSP img = image()) if (m_live) img->cancelStroke(m_live);
        m_live.clear();
        m_shared.reset();
    }

    void pullTo(KisNodeSP node, const QPointF &delta)
    {
        if (!m_live) startLive(node, kundo2_i18n("Puxar linha"));
        QSharedPointer<Live> live = m_shared;
        {
            QMutexLocker lock(&live->mutex);
            live->delta = delta;
            live->fresh = true;
        }
        const quint64 id = m_grab.id;
        const Path base = m_dense;
        const qreal t = m_denseT, reach = reachPixels();
        image()->addJob(m_live, newEditStep([live, id, base, t, reach](const StateSP &before, const StateSP &now) {
            QPointF d;
            {
                // se a caneta já andou mais, este passo já nasceu velho
                QMutexLocker lock(&live->mutex);
                if (!live->fresh) return now;
                live->fresh = false;
                d = live->delta;
            }
            ReshapeSP &work = live->work[id];
            if (!work) {
                work.reset(new Reshape());
                work->from = lineById(before, id);
                work->base = base;
            }
            if (!work->from) return now;
            work->path = pull(base, t, d, reach);
            const LineSP next = reshaped({work}).first();
            return next ? replaced(now, {{id, {next}}}) : now;
        }));
    }

    void brushTo(KisNodeSP node, const QPointF &p, qreal pressure)
    {
        if (!m_live) return;
        const EditMode m = Options::instance()->mode();
        const qreal walked = length(p - m_last) / pixelsPerViewUnit();
        const bool first = m_press == p && !m_moved;
        const qreal step = first ? 8 : walked;
        QSharedPointer<Live> live = m_shared;
        const QPointF off = offset(node);
        {
            QMutexLocker lock(&live->mutex);
            const qreal force = 0.35 + pressure;
            const qreal amount = m == Smoother ? qMin(0.7, 0.03 * step * force) : std::exp((m == Thicker ? 0.25 : -0.25) * step / (brushPixels() / pixelsPerViewUnit()) * force);
            live->passes << Live::Pass{(first ? p : m_last) - off, p - off, amount};
        }
        m_last = p;
        const qreal radius = brushPixels();
        image()->addJob(m_live, newEditStep([live, radius, m](const StateSP &before, const StateSP &now) {
            QVector<Live::Pass> passes;
            {
                QMutexLocker lock(&live->mutex);
                passes.swap(live->passes);
            }
            if (passes.isEmpty()) return now;
            QVector<ReshapeSP> again;
            for (const LineSP &l : now->items) {
                if (!l->editable()) continue;
                bool changed = false;
                ReshapeSP work = live->work.value(l->id);
                for (const Live::Pass &s : qAsConst(passes)) {
                    const QRectF area = QRectF(s.a, s.b).normalized().adjusted(-radius, -radius, radius, radius);
                    if (!l->box.intersects(area)) continue;
                    if (!work) {
                        work.reset(new Reshape());
                        work->from = lineById(before, l->id);
                        if (!work->from) work->from = l;
                        work->base = dense(work->from->path, 8);
                        work->path = work->base;
                    }
                    changed |= m == Smoother ? smooth(&work->path, s.a, s.b, radius, s.amount)
                                             : thicken(&work->path, s.a, s.b, radius, s.amount);
                }
                if (!changed) continue;
                live->work[l->id] = work;
                again << work;
            }
            if (again.isEmpty()) return now;
            QHash<quint64, QVector<LineSP>> next;
            const QVector<LineSP> fresh = reshaped(again);
            for (const LineSP &l : fresh) if (l) next.insert(l->id, {l});
            return replaced(now, next);
        }));
    }

    // ---- empurrar: a conta é feita aqui, na hora; só pintar fica para depois -----------
    struct Pushed {
        Path start, base, path;
        Samples samples;
        QRectF box;
    };
    struct Planned {
        QWeakPointer<Live> live;
        Path path;
    };
    /// falta tinta chegar. Desfeita a correção, ninguém mais segura o `Live`, e não falta nada.
    static bool isBehind(const QWeakPointer<Live> &live)
    {
        const QSharedPointer<Live> l = live.toStrongRef();
        return l && l->painted.loadAcquire() < l->sent.loadAcquire();
    }
    void dropPushed()
    {
        m_lag.stop();
        m_lagging = false;
        m_pushed.clear();
        m_pushing.clear();
        m_lines.clear();
    }
    void pushTo(KisNodeSP node, const QPointF &p, qreal pressure)
    {
        const QPointF off = offset(node), a = m_last - off, b = p - off;
        if (!m_lines || length(b - a) < 0.5 * pixelsPerViewUnit()) return;
        m_last = p;
        const qreal radius = brushPixels(), strength = qBound<qreal>(0.2, 0.3 + pressure, 1);
        const QRectF area = QRectF(a, b).normalized().adjusted(-radius, -radius, radius, radius);
        QHash<quint64, Live::Moved> moved;
        for (const LineSP &l : m_lines->items) {
            if (!l->editable()) continue;
            const auto had = m_pushed.constFind(l->id);
            const auto plan = m_planned.constFind(l->id);
            const bool fresh = had == m_pushed.constEnd(), planned = plan != m_planned.constEnd();
            if (!(!fresh ? had->box : planned ? boundsOf(flatten(plan->path, 16)) : l->box).intersects(area)) continue;
            const Path start = !fresh ? had->start : planned ? plan->path : l->path;
            Pushed next = fresh ? Pushed{start, start, start, {}, {}} : *had;
            if (!push(&next.path, &next.base, a, b, radius, strength)) continue;
            next.samples = flatten(next.path, qMax<qreal>(2, 3 * pixelsPerViewUnit()));
            next.box = boundsOf(next.samples);
            m_pushed.insert(l->id, next);
            moved.insert(l->id, Live::Moved{next.start, next.base, next.path});
        }
        if (moved.isEmpty()) return;
        if (!m_live) {
            prepareBrushes(m_lines);
            startLive(node, kundo2_i18n("Empurrar linhas"));
            m_pushing = m_shared;
        }
        QSharedPointer<Live> live = m_shared;
        for (auto it = moved.constBegin(); it != moved.constEnd(); ++it) m_planned.insert(it.key(), Planned{live, it->path});
        int step = 0;
        {
            QMutexLocker lock(&live->mutex);
            step = live->sent.fetchAndAddRelease(1) + 1;
            for (auto it = moved.constBegin(); it != moved.constEnd(); ++it) live->moved.insert(it.key(), *it);
        }
        if (!m_lag.isActive() && !m_lagging) {
            m_lagMark = step;
            m_lag.start(80);
        }
        image()->addJob(m_live, newEditStep([live](const StateSP &before, const StateSP &now) {
            int upTo = 0;
            QHash<quint64, Live::Moved> moved;
            {
                QMutexLocker lock(&live->mutex);
                upTo = live->sent.loadAcquire();
                moved.swap(live->moved);
            }
            QVector<ReshapeSP> again;
            for (auto it = moved.constBegin(); it != moved.constEnd(); ++it) {
                ReshapeSP &work = live->work[it.key()];
                if (!work) {
                    work.reset(new Reshape());
                    const LineSP from = lineById(before, it.key());
                    if (from && samePlace(from->path, it->start)) work->from = from;
                }
                if (!work->from) continue; // a linha mudou por fora no meio do caminho
                work->base = it->base;
                work->path = it->path;
                again << work;
            }
            QHash<quint64, QVector<LineSP>> next;
            const QVector<LineSP> fresh = again.isEmpty() ? QVector<LineSP>() : reshaped(again);
            for (const LineSP &l : fresh) if (l) next.insert(l->id, {l});
            live->painted.storeRelease(upTo);
            return next.isEmpty() ? now : replaced(now, next);
        }));
    }

    // ---- puxar: o que aparece por cima ------------------------------------------------
    Path near_(const Path &p) const
    {
        const QVector<qreal> s = walked(p);
        const int i = qBound(0, int(m_denseT), qMax(0, s.size() - 1));
        int a = i, b = i;
        while (a > 0 && s[i] - s[a] < reachPixels()) a--;
        while (b < s.size() - 1 && s[b] - s[i] < reachPixels()) b++;
        return piece(p, a, b);
    }
    Path within(const Line &l, qreal t) const
    {
        const Samples &s = l.samples;
        int i = 0;
        while (i + 1 < s.size() && s[i].t < t) i++;
        qreal left = reachPixels(), right = left;
        int a = i, b = i;
        while (a > 0 && left > 0) { left -= length(s[a].p - s[a - 1].p); a--; }
        while (b + 1 < s.size() && right > 0) { right -= length(s[b + 1].p - s[b].p); b++; }
        return piece(l.path, s.value(a).t, s.value(b).t);
    }

    // ---- ligar ------------------------------------------------------------------------
    void finishJoin(KisNodeSP node)
    {
        const StateSP state = stateOf(node);
        Found a = m_grab, b = m_hover;
        if (!m_moved) {
            // toque no vão: as duas pontas mais perto dele
            a = findEnd(m_press);
            b = a ? findEnd(m_press, a) : Found();
        }
        if (!a || !b || (a.id == b.id && a.atEnd == b.atEnd)) {
            if (m_moved || a) manager()->showFloatingMessage(i18n("Arraste de uma ponta até a outra, ou toque no vão entre elas."), QIcon(), 2200);
            return;
        }
        editOnce(image(), node, kundo2_i18n("Ligar linhas"), [a, b](const StateSP &, const StateSP &now) {
            const LineSP la = lineById(now, a.id), lb = lineById(now, b.id);
            if (!la || !lb) return now;
            Path joined;
            if (la == lb) {
                // fechar a linha: ela volta ao próprio começo
                Path start;
                start.nodes << la->path.nodes.first();
                start.nodes.first().in = start.nodes.first().out = QPointF();
                const int n = la->path.nodes.size();
                if (n < 3) return now;
                start = piece(la->path, 0, qMin<qreal>(0.35, la->path.last()));
                joined = join(la->path, start);
            } else {
                Path pa = a.atEnd ? la->path : reversed(la->path), pb = b.atEnd ? reversed(lb->path) : lb->path;
                // pincéis de tamanhos diferentes: a parte de B mantém a grossura que tinha
                if (la->pen != lb->pen && la->pen->size > 0) {
                    const float k = float(lb->pen->size / la->pen->size);
                    for (Node &x : pb.nodes) x.width *= k;
                }
                joined = join(pa, pb);
            }
            const LineSP next = redrawn(*la, joined);
            if (!next) return now;
            QHash<quint64, QVector<LineSP>> change{{la->id, {next}}};
            if (la != lb) change.insert(lb->id, {});
            return replaced(now, change);
        });
    }

    // ---- escolher -----------------------------------------------------------------------
    QRectF chosenBox(const StateSP &state) const
    {
        QRectF box;
        const QSet<quint64> &ids = Options::instance()->chosen();
        if (ids.isEmpty()) return box;
        for (const LineSP &l : state->items) if (ids.contains(l->id) && l->editable()) box |= l->box;
        return box;
    }
    static QPointF corner(const QRectF &b, int i)
    {
        return i == 0 ? b.topLeft() : i == 1 ? b.topRight() : i == 2 ? b.bottomRight() : b.bottomLeft();
    }
    static QPointF side(const QRectF &b, int i) { return (corner(b, i) + corner(b, (i + 1) % 4)) / 2; } ///< cima, direita, baixo, esquerda
    bool hasSide(const QRectF &b, int i) const { return (i % 2 ? b.height() : b.width()) > 72 * pixelsPerViewUnit(); }
    bool turnBelow(const QRectF &box) const // em cima não cabe: a alça de girar desce
    {
        KisNodeSP node = activeLineLayer(manager());
        const qreal arm = 34 * pixelsPerViewUnit();
        return node && box.top() + offset(node).y() < arm && box.bottom() + offset(node).y() + arm < image()->height();
    }
    QPointF turnHandle(const QRectF &box) const
    {
        const qreal arm = 34 * pixelsPerViewUnit();
        return QPointF(box.center().x(), turnBelow(box) ? box.bottom() + arm : box.top() - arm);
    }

    Grip gripAt(const StateSP &state, const QPointF &off, const QPointF &p)
    {
        m_box = chosenBox(state);
        if (m_box.isEmpty()) return None;
        const QPointF q = p - off;
        const qreal s = pixelsPerViewUnit();
        Grip best = None;
        qreal distance = 22 * s;
        const auto offer = [&](Grip grip, const QPointF &at) {
            if (length(q - at) >= distance) return;
            distance = length(q - at);
            best = grip;
        };
        offer(Turn, turnHandle(m_box));
        for (int i = 0; i < 4; i++) {
            offer(Grip(Corner0 + i), corner(m_box, i));
            if (hasSide(m_box, i)) offer(Grip(Side0 + i), side(m_box, i));
        }
        if (best != None) return best;
        const Found f = find(p);
        if (f && Options::instance()->chosen().contains(f.id)) return Whole;
        // dentro da caixa também move, a não ser que haja outra linha embaixo da caneta
        return m_box.contains(q) && !f ? Whole : None;
    }
    QTransform dragTransform() const
    {
        const QPointF d = m_pointer - m_press;
        if (m_grip == Whole) return QTransform::fromTranslate(std::round(d.x()), std::round(d.y()));
        KisNodeSP node = activeLineLayer(manager());
        const QPointF off = node ? offset(node) : QPointF();
        QTransform t;
        if (m_grip == Turn) {
            const QPointF c = m_box.center();
            const QPointF a = m_press - off - c, b = m_pointer - off - c;
            qreal angle = std::atan2(cross(a, b), dot(a, b)) * 180 / M_PI;
            if (qAbs(std::remainder(angle, 45)) < 3) angle = std::round(angle / 45) * 45;
            t.translate(c.x(), c.y());
            t.rotate(angle);
            t.translate(-c.x(), -c.y());
        } else if (m_grip >= Corner0 && m_grip <= Corner3) {
            const QPointF fixed = corner(m_box, (m_grip - Corner0 + 2) % 4), from = corner(m_box, m_grip - Corner0) - fixed;
            const qreal k = qMax<qreal>(0.05, dot(from + d, from) / qMax<qreal>(1, dot(from, from)));
            t.translate(fixed.x(), fixed.y());
            t.scale(k, k);
            t.translate(-fixed.x(), -fixed.y());
        } else if (m_grip >= Side0 && m_grip <= Side3) {
            // no meio de um lado: estica só nessa direção
            const int i = m_grip - Side0;
            const bool upright = i % 2 == 0;
            const QPointF fixed = side(m_box, (i + 2) % 4), from = side(m_box, i) - fixed;
            const qreal k = qMax<qreal>(0.05, dot(from + d, from) / qMax<qreal>(1, dot(from, from)));
            t.translate(fixed.x(), fixed.y());
            t.scale(upright ? 1 : k, upright ? k : 1);
            t.translate(-fixed.x(), -fixed.y());
        }
        return t;
    }

    void finishPick(KisNodeSP node)
    {
        Options *o = Options::instance();
        const StateSP state = stateOf(node);
        if (m_grip != None && m_moved) {
            const QTransform t = dragTransform();
            const QSet<quint64> ids = o->chosen();
            const bool moveOnly = m_grip == Whole;
            if (t.isIdentity()) return;
            // com todas as linhas escolhidas, o que outra ferramenta pintou na camada vai junto
            const bool all = std::all_of(state->items.constBegin(), state->items.constEnd(),
                                         [&](const LineSP &l) { return !l->editable() || ids.contains(l->id); });
            QVector<quint64> order;
            for (const LineSP &l : state->items) if (l->editable() && ids.contains(l->id)) order << l->id;
            if (!moveOnly && order.size() > 150) {
                manager()->showFloatingMessage(i18n("Refazendo %1 linhas no tamanho novo.", order.size()), QIcon(), 4000);
            }
            // em levas: numa página cheia dá para ver as linhas chegando, em vez de esperar tudo parado
            const int batch = moveOnly ? order.size() + 1 : 48;
            prepareBrushes(state);
            KisImageSP img = image();
            KisStrokeId id = img->startStroke(newEdit(node, img->postExecutionUndoAdapter(), moveOnly ? kundo2_i18n("Mover linhas")
                                                      : m_grip == Turn ? kundo2_i18n("Girar linhas") : kundo2_i18n("Mudar o tamanho das linhas")));
            for (int from = 0; from < order.size(); from += batch) {
                const QSet<quint64> part = [&]() {
                    QSet<quint64> p;
                    for (int i = from; i < qMin(order.size(), from + batch); i++) p.insert(order[i]);
                    return p;
                }();
                const bool rest = all && from == 0;
                img->addJob(id, newEditStep([t, part, rest, moveOnly](const StateSP &, const StateSP &now) {
                    QVector<LineSP> old;
                    for (const LineSP &l : now->items) if (l->editable() ? part.contains(l->id) : rest) old << l;
                    QVector<LineSP> fresh;
                    if (moveOnly) for (const LineSP &l : qAsConst(old)) fresh << shifted(*l, QPoint(qRound(t.dx()), qRound(t.dy())));
                    else fresh = remade(old, t);
                    QHash<quint64, QVector<LineSP>> next;
                    for (const LineSP &l : qAsConst(fresh)) next.insert(l->id, {l});
                    return replaced(now, next);
                }));
            }
            img->endStroke(id);
            return;
        }
        if (!m_moved) {
            const Found f = find(m_press);
            if (!f) {
                o->choose({});
                return;
            }
            // um toque escolhe; outro toque na mesma linha solta; as outras continuam escolhidas
            QSet<quint64> ids = o->chosen();
            if (ids.contains(f.id)) ids.remove(f.id);
            else ids.insert(f.id);
            o->choose(ids);
            return;
        }
        if (m_lasso.size() > 2) {
            const QPolygonF area = QPolygonF(m_lasso).translated(-offset(node));
            QPainterPath shape;
            shape.addPolygon(area);
            const QRectF bounds = area.boundingRect();
            QSet<quint64> ids;
            for (const LineSP &l : state->items) {
                if (!l->editable() || !l->box.intersects(bounds)) continue;
                int inside = 0;
                for (const Sample &s : l->samples) inside += bounds.contains(s.p) && shape.contains(s.p);
                if (inside * 2 >= l->samples.size()) ids.insert(l->id); // a maior parte dela
            }
            o->choose(ids);
        }
    }

    // ---- desenho por cima da página -------------------------------------------------------
    void drawTrack(QPainter &gc, const Samples &s, const QPointF &off, qreal strength, const QTransform &t = QTransform()) const
    {
        if (s.isEmpty()) return;
        QPainterPath path;
        path.moveTo(t.map(s[0].p) + off);
        for (int i = 1; i < s.size(); i++) path.lineTo(t.map(s[i].p) + off);
        if (s.size() == 1) path.lineTo(t.map(s[0].p) + off + QPointF(0.01, 0));
        drawOutline(gc, path, strength);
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
    void drawBox(QPainter &gc, const QRectF &box, const QPointF &off, const QTransform &t) const
    {
        QPainterPath path;
        path.moveTo(t.map(box.topLeft()) + off);
        for (int i = 1; i < 4; i++) path.lineTo(t.map(corner(box, i)) + off);
        path.closeSubpath();
        const QPointF top = t.map(QPointF(box.center().x(), turnBelow(box) ? box.bottom() : box.top())) + off, turn = t.map(turnHandle(box)) + off;
        path.moveTo(top);
        path.lineTo(turn);
        drawOutline(gc, path, 0.7);
        for (int i = 0; i < 4; i++) {
            drawHandle(gc, t.map(corner(box, i)) + off, false);
            if (hasSide(box, i)) drawHandle(gc, t.map(side(box, i)) + off, false);
        }
        drawHandle(gc, turn, false);
    }

    void repaintAll()
    {
        KisImageSP img = image();
        if (!img) return;
        const qreal m = 60 * pixelsPerViewUnit();
        updateCanvasPixelRect(QRectF(img->bounds()).adjusted(-m, -m, m, m));
    }

    bool m_active {false}, m_moved {false};
    QPointF m_pointer, m_press, m_last;
    Found m_hover, m_grab;
    Path m_dense;
    qreal m_denseT {0};
    KisStrokeId m_live;
    QSharedPointer<Live> m_shared;
    // empurrar
    StateSP m_lines;                    // as linhas de quando a caneta encostou
    QHash<quint64, Pushed> m_pushed;    // as que já andaram, onde estão agora
    QHash<quint64, Planned> m_planned;  // onde cada linha vai estar quando a tinta chegar
    QWeakPointer<Live> m_pushing;       // continua valendo depois de soltar, até a tinta chegar
    QTimer m_lag;
    int m_lagMark {0};
    bool m_lagging {false};
    QVector<QPointF> m_lasso;
    Grip m_grip {None};
    QRectF m_box;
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
    KisViewManager *vm = manager();

    const auto combo = [&](const QString &label, const QStringList &items, void (*apply)(int)) {
        QComboBox *box = new QComboBox(w);
        box->addItems(items);
        QObject::connect(box, QOverload<int>::of(&QComboBox::activated), box, apply);
        const int row = grid->rowCount();
        grid->addWidget(new QLabel(label, w), row, 0);
        grid->addWidget(box, row, 1);
        return box;
    };
    QComboBox *mode = combo(i18n("Modo"), {i18n("Puxar"), i18n("Engrossar"), i18n("Afinar"), i18n("Suavizar"), i18n("Ligar pontas"), i18n("Escolher"), i18n("Empurrar")}, // na ordem de EditMode
                            [](int i) { Options::instance()->setMode(EditMode(i)); });
    QComboBox *reach = combo(i18n("Alcance"), {i18n("Curto"), i18n("Médio"), i18n("Longo")}, [](int i) { Options::instance()->setReach(i); });
    QComboBox *eraser = combo(i18n("Borracha"), {i18n("Normal"), i18n("Até o cruzamento"), i18n("Traço inteiro")},
                              [](int i) { Options::instance()->setEraser(EraserMode(i)); });

    QWidget *actions = new QWidget(w);
    QGridLayout *l = new QGridLayout(actions);
    l->setContentsMargins(0, 8, 0, 0);
    const auto button = [&](const QString &label, ChosenAction action, int at) {
        QPushButton *b = new QPushButton(label, actions);
        QObject::connect(b, &QPushButton::clicked, vm, [vm, action]() { applyToChosen(vm, action); });
        l->addWidget(b, at / 2, at % 2);
    };
    button(i18n("Escolher todas"), ChooseAll, 0);
    button(i18n("Duplicar"), Duplicate, 1);
    button(i18n("Usar a cor atual"), UseColor, 2);
    button(i18n("Usar o pincel atual"), UseBrush, 3);
    button(i18n("Apagar"), Remove, 4);
    button(i18n("Soltar"), ChooseNone, 5);
    grid->addWidget(actions, grid->rowCount(), 0, 1, 2);
    grid->setRowStretch(grid->rowCount(), 1);

    const auto sync = [mode, reach, eraser, actions]() {
        const Options *o = Options::instance();
        mode->setCurrentIndex(o->mode());
        reach->setCurrentIndex(o->reach());
        eraser->setCurrentIndex(o->eraser());
        actions->setVisible(o->mode() == Pick);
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
        setToolTip(i18n("Corrigir linha: puxa, empurra, engrossa e liga as linhas de uma camada de traço"));
        setSection(ToolBoxSection::Shape);
        setIconName(koIconNameCStr("nanquim_line"));
        setPriority(22);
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

} // namespace NanquimLine
