/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "NanquimLines.h"
#include "NanquimLinesHook.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDomDocument>
#include <QMutex>
#include <QSemaphore>
#include <QThread>
#include <QWeakPointer>
#include <QThreadPool>

#include <KConfigGroup>
#include <KSharedConfig>
#include <klocalizedstring.h>

#include <KoColorConversionTransformation.h>
#include <KoColorProfile.h>
#include <KoColorSpace.h>
#include <KoColorSpaceRegistry.h>
#include <KoCompositeOp.h>
#include <KoCompositeOpRegistry.h>
#include <KoProperties.h>

#include <KisGlobalResourcesInterface.h>
#include <KisRegion.h>
#include <KisRunnableBasedStrokeStrategy.h>
#include <KisRunnableStrokeJobUtils.h>
#include <KisRunnableStrokeJobsInterface.h>
#include <brushengine/kis_paint_information.h>
#include <brushengine/kis_paintop_preset.h>
#include <brushengine/kis_paintop_settings.h>
#include <kis_annotation.h>
#include <kis_command_utils.h>
#include <kis_datamanager.h>
#include <kis_image.h>
#include <kis_indirect_painting_support.h>
#include <kis_layer_utils.h>
#include <kis_node.h>
#include <kis_paint_device.h>
#include <kis_perspectivetransform_worker.h>
#include <kis_paint_layer.h>
#include <kis_painter.h>
#include <kis_pixel_selection.h>
#include <kis_post_execution_undo_adapter.h>
#include <kis_selection.h>
#include <kis_transaction.h>
#include <kis_undo_adapter.h>

#include "kis_resources_snapshot.h"
#include "strokes/KisFreehandStrokeInfo.h"
#include "strokes/freehand_stroke.h"
#include "KisAsynchronousStrokeUpdateHelper.h"

Q_DECLARE_METATYPE(NanquimLine::StateSP)

namespace NanquimLine
{

const char *const PROPERTY = "nanquim-tracos";
// o ícone na lista de camadas olha esta marca: ela não muda a cada traço, e dá para ler de outra linha
const char *const MARK = "nanquim-traco";
const char *const ARCHIVE = "nanquim-tracos";
const int AREA = TILE * TILE;

inline int mul255(int a, int b)
{
    const int c = a * b + 128;
    return (c + (c >> 8)) >> 8;
}

// Divide o trabalho sem nunca esperar por uma vaga: quem chama também trabalha, e só espera por
// ajudantes que já começaram. O QtConcurrent do Qt 5 trava quando uma divisão acontece dentro de outra.
template <class F> void parallel(int count, F f)
{
    static QThreadPool *s_helpers = []() {
        QThreadPool *pool = new QThreadPool();
        pool->setMaxThreadCount(qMax(1, QThread::idealThreadCount() - 1));
        return pool;
    }();
    QAtomicInt next(0);
    const auto work = [&]() {
        for (int i = next.fetchAndAddRelaxed(1); i < count; i = next.fetchAndAddRelaxed(1)) f(i);
    };
    const auto done = std::make_shared<QSemaphore>(); // o ajudante ainda mexe nele quando esta função já saiu
    int helpers = 0;
    while (helpers < qMin(count - 1, s_helpers->maxThreadCount())
           && s_helpers->tryStart([&work, done]() { work(); done->release(); })) helpers++;
    work();
    done->acquire(helpers);
}

// ---------------------------------------------------------------------------
// Imagem de cada linha: quadradinhos compactados. Um inteiro cheio cabe em 1 byte.
// ---------------------------------------------------------------------------
QByteArray packed(const quint8 *data, int size)
{
    const quint8 first = data[0];
    if ((first == 0 || first == 255) && std::all_of(data, data + size, [first](quint8 v) { return v == first; })) {
        return first ? QByteArray(1, '\1') : QByteArray();
    }
    return QByteArray(1, '\2') + qCompress(data, size, 1);
}

QByteArray unpacked(const QByteArray &data, int size)
{
    if (data.isEmpty()) return QByteArray(size, '\0');
    if (data[0] == '\1') return QByteArray(size, char(0xff));
    QByteArray out = qUncompress(reinterpret_cast<const uchar*>(data.constData()) + 1, data.size() - 1);
    if (out.size() != size) out = QByteArray(size, '\0'); // arquivo estragado: some o pedaço, não o programa
    return out;
}

int tileBytes(const Line &line)
{
    if (!line.pixels) return AREA;
    const int points = AREA * int(line.pixels->pixelSize());
    return line.kind == Line::Patch ? points + AREA : points;
}

quint64 newLineId()
{
    static QAtomicInteger<quint64> s_next(1);
    return s_next.fetchAndAddRelaxed(1);
}

void Line::prepare()
{
    samples = flatten(path, 3.0);
    box = boundsOf(samples, 1);
}

int State::strokes() const
{
    return int(std::count_if(items.constBegin(), items.constEnd(), [](const LineSP &l) { return l->editable(); }));
}

// ---------------------------------------------------------------------------
// Onde o estado mora
// ---------------------------------------------------------------------------
QMutex &stateMutex()
{
    static QMutex s_mutex;
    return s_mutex;
}

StateSP stateOf(KisNodeSP node)
{
    if (!node) return StateSP();
    QMutexLocker lock(&stateMutex());
    return node->nodeProperties().property(PROPERTY).value<StateSP>();
}

void setState(KisNodeSP node, StateSP state)
{
    if (!node) return;
    QMutexLocker lock(&stateMutex());
    // direto na propriedade: avisar a lista de camadas a cada traço só gastaria tempo
    KoProperties &all = const_cast<KoProperties&>(node->nodeProperties());
    if (all.property(MARK).toBool() != bool(state)) all.setProperty(MARK, bool(state));
    all.setProperty(PROPERTY, QVariant::fromValue(state));
}

bool isLineLayer(KisNodeSP node)
{
    return node && node->inherits("KisPaintLayer") && !stateOf(node).isNull();
}

bool hasChosen(KisNodeSP node)
{
    const QSet<quint64> &ids = Options::instance()->chosen();
    const StateSP state = ids.isEmpty() ? StateSP() : stateOf(node);
    return state && std::any_of(state->items.constBegin(), state->items.constEnd(), [&](const LineSP &l) { return ids.contains(l->id); });
}

bool hasLines(KisNodeSP node)
{
    const StateSP state = isLineLayer(node) ? stateOf(node) : StateSP();
    return state && state->strokes() > 0;
}

void makeLineLayer(KisNodeSP node, StateSP state)
{
    setState(node, state ? state : StateSP(new State()));
}

class StateCommand : public KUndo2Command
{
public:
    StateCommand(KisNodeSP node, StateSP before, StateSP after, KUndo2Command *parent = nullptr)
        : KUndo2Command(parent), m_node(node), m_before(before), m_after(after) {}
    void redo() override
    {
        setState(m_node, m_after);
        Options::instance()->notifyLines();
    }
    void undo() override
    {
        setState(m_node, m_before);
        Options::instance()->notifyLines();
    }

private:
    KisNodeSP m_node;
    StateSP m_before, m_after;
};

KUndo2Command *keepLinesCommand(KisNodeSP node)
{
    KUndo2Command *cmd = new StateCommand(node, StateSP(), StateSP(new State()));
    cmd->setText(kundo2_i18n("Virar camada de traço"));
    return cmd;
}

KUndo2Command *forgetLinesCommand(KisNodeSP node)
{
    KUndo2Command *cmd = new StateCommand(node, stateOf(node), StateSP());
    cmd->setText(kundo2_i18n("Virar camada comum"));
    return cmd;
}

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
    m_eraser = EraserMode(qBound(0, cfg.readEntry("lineEraser", int(EraseToCrossing)), EraserModeCount - 1));
    m_mode = EditMode(qBound(0, cfg.readEntry("lineMode", int(Pull)), EditModeCount - 1));
    m_reach = qBound(0, cfg.readEntry("lineReach", 1), 2);
}

void Options::save() const
{
    KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
    cfg.writeEntry("lineEraser", int(m_eraser));
    cfg.writeEntry("lineMode", int(m_mode));
    cfg.writeEntry("lineReach", m_reach);
    cfg.sync(); // no Android o app costuma ser encerrado sem aviso
}

void Options::setMode(EditMode mode)
{
    if (m_mode == mode) return;
    m_mode = mode;
    save();
    Q_EMIT changed();
}

void Options::setReach(int reach)
{
    if (m_reach == reach) return;
    m_reach = reach;
    save();
    Q_EMIT changed();
}

void Options::choose(const QSet<quint64> &ids)
{
    if (m_chosen == ids) return;
    m_chosen = ids;
    Q_EMIT changed();
}

void Options::setEraser(EraserMode mode)
{
    if (m_eraser == mode) return;
    m_eraser = mode;
    save();
    Q_EMIT changed();
}

// ---------------------------------------------------------------------------
// Pincéis
// ---------------------------------------------------------------------------
QHash<QByteArray, QWeakPointer<const Pen>> &pens()
{
    static QHash<QByteArray, QWeakPointer<const Pen>> s_pens;
    return s_pens;
}
QMutex &penMutex()
{
    static QMutex s_mutex;
    return s_mutex;
}

PenSP penFor(KisPaintOpPresetSP preset)
{
    if (!preset || !preset->settings()) return PenSP();
    // o resumo dos ajustes basta para saber se já temos este pincel; o completo leva as pontas junto
    const QByteArray id = QCryptographicHash::hash(preset->settings()->toXML().toUtf8(), QCryptographicHash::Md5);
    {
        QMutexLocker lock(&penMutex());
        if (PenSP known = pens().value(id).toStrongRef()) return known;
    }
    QDomDocument doc;
    QDomElement root = doc.createElement(QStringLiteral("Preset"));
    preset->toXML(doc, root);
    doc.appendChild(root);
    QSharedPointer<Pen> pen(new Pen());
    pen->id = id;
    pen->xml = qCompress(doc.toByteArray(-1), 6);
    pen->name = preset->name();
    pen->size = preset->settings()->paintOpSize();
    QMutexLocker lock(&penMutex());
    pens().insert(id, pen);
    return pen;
}

// Os pincéis já montados, com pontas e texturas dentro. Montar lê o banco de recursos do Krita, que só
// a linha da tela pode usar; daí em diante qualquer linha pinta com a cópia.
QHash<QByteArray, KisPaintOpPresetSP> &readyBrushes()
{
    static QHash<QByteArray, KisPaintOpPresetSP> s_ready;
    return s_ready;
}

bool prepareBrush(const PenSP &pen)
{
    if (!pen) return false;
    {
        QMutexLocker lock(&penMutex());
        const auto known = readyBrushes().constFind(pen->id);
        if (known != readyBrushes().constEnd()) return bool(*known);
    }
    KIS_SAFE_ASSERT_RECOVER_RETURN_VALUE(QThread::currentThread() == qApp->thread(), false);
    KisPaintOpPresetSP ready;
    QDomDocument doc;
    if (doc.setContent(qUncompress(pen->xml))) {
        KisPaintOpPresetSP preset(new KisPaintOpPreset(QString()));
        preset->fromXML(doc.documentElement(), KisGlobalResourcesInterface::instance());
        // o pincel que segue o degradê escolhido no app não dá para refazer: aquele degradê pode nem existir mais
        if (preset->settings() && preset->requiredCanvasResources().isEmpty()) {
            ready = preset->cloneWithResourcesSnapshot(KisGlobalResourcesInterface::instance(), nullptr, nullptr);
        }
    }
    QMutexLocker lock(&penMutex());
    if (readyBrushes().size() > 48) readyBrushes().clear(); // cada um guarda as próprias pontas
    readyBrushes().insert(pen->id, ready);
    return bool(ready);
}

void prepareBrushes(const StateSP &state)
{
    if (!state) return;
    QSet<const Pen*> seen;
    for (const LineSP &l : state->items) {
        if (!l->pen || seen.contains(l->pen.data())) continue;
        seen.insert(l->pen.data());
        prepareBrush(l->pen);
    }
}

KisPaintOpPresetSP presetOf(const PenSP &pen)
{
    if (!pen) return KisPaintOpPresetSP();
    if (QThread::currentThread() == qApp->thread() && !prepareBrush(pen)) return KisPaintOpPresetSP();
    QMutexLocker lock(&penMutex());
    const KisPaintOpPresetSP ready = readyBrushes().value(pen->id);
    return ready ? ready->clone().dynamicCast<KisPaintOpPreset>() : KisPaintOpPresetSP();
}

bool brushWorks(KisPaintOpPresetSP preset)
{
    if (!preset) return true;
    const QString op = preset->paintOp().id();
    return op != QLatin1String("colorsmudge") && op != QLatin1String("duplicate") && op != QLatin1String("filter")
            && op != QLatin1String("deformbrush") && op != QLatin1String("mypaintbrush");
}

QString refusal(KisNodeSP node, KisPaintOpPresetSP preset)
{
    if (!isLineLayer(node) || brushWorks(preset)) return QString();
    return i18n("Este pincel mistura a tinta de baixo e não vira linha. Use uma camada comum ou outro pincel.");
}

// ---------------------------------------------------------------------------
// Juntar as linhas numa imagem
// ---------------------------------------------------------------------------
QRect tileRect(KisPaintDeviceSP dev, qint64 key)
{
    return QRect(tileCol(key) * TILE + dev->x(), tileRow(key) * TILE + dev->y(), TILE, TILE);
}

void blend(const KoColorSpace *cs, quint8 *dst, const KoColorSpace *srcCs, const quint8 *src, int srcStride,
           const quint8 *mask, const QString &op, qreal opacity, const QBitArray &flags)
{
    KoCompositeOp::ParameterInfo p;
    p.dstRowStart = dst;
    p.dstRowStride = TILE * int(cs->pixelSize());
    p.srcRowStart = src;
    p.srcRowStride = srcStride;
    p.maskRowStart = mask;
    p.maskRowStride = mask ? TILE : 0;
    p.rows = TILE;
    p.cols = TILE;
    p.setOpacityAndAverage(float(opacity), float(opacity));
    p.flow = 1.0f;
    p.channelFlags = flags;
    cs->bitBlt(srcCs, p, cs->compositeOp(op), KoColorConversionTransformation::internalRenderingIntent(),
               KoColorConversionTransformation::internalConversionFlags());
}

void addLine(const Line &line, const QByteArray &tile, const KoColorSpace *cs, quint8 *dst)
{
    const QByteArray data = unpacked(tile, tileBytes(line));
    const quint8 *src = reinterpret_cast<const quint8*>(data.constData());
    if (line.kind == Line::Patch) {
        const int size = int(cs->pixelSize());
        if (!line.pixels) return;
        const quint8 *which = src + AREA * int(line.pixels->pixelSize());
        if (*line.pixels == *cs) {
            for (int i = 0; i < AREA; i++) {
                if (which[i]) memcpy(dst + i * size, src + i * size, size);
            }
        } else {
            QByteArray same(AREA * size, '\0');
            line.pixels->convertPixelsTo(src, reinterpret_cast<quint8*>(same.data()), cs, AREA,
                                         KoColorConversionTransformation::internalRenderingIntent(),
                                         KoColorConversionTransformation::internalConversionFlags());
            for (int i = 0; i < AREA; i++) {
                if (which[i]) memcpy(dst + i * size, same.constData() + i * size, size);
            }
        }
    } else if (line.pixels) {
        blend(cs, dst, line.pixels, src, TILE * int(line.pixels->pixelSize()), nullptr, line.op, line.opacity, line.flags);
    } else {
        KoColor color(line.color);
        color.convertTo(cs);
        blend(cs, dst, cs, color.data(), 0, src, line.op, line.opacity, line.flags);
    }
}

QByteArray emptyTile(KisPaintDeviceSP dev)
{
    const int size = int(dev->pixelSize());
    const KoColor base = dev->defaultPixel();
    QByteArray out(AREA * size, '\0');
    for (int i = 0; i < AREA; i++) memcpy(out.data() + i * size, base.data(), size);
    return out;
}

QByteArray composed(const State &state, const KoColorSpace *cs, const QByteArray &empty, qint64 key)
{
    QByteArray dst = empty;
    for (const LineSP &line : state.items) {
        const auto it = line->tiles.constFind(key);
        if (it != line->tiles.constEnd()) addLine(*line, *it, cs, reinterpret_cast<quint8*>(dst.data()));
    }
    return dst;
}

void compose(const State &state, KisPaintDeviceSP dev, const QVector<qint64> &keys)
{
    const QByteArray empty = emptyTile(dev);
    const KoColorSpace *cs = dev->colorSpace();
    parallel(keys.size(), [&](int i) {
        const QByteArray tile = composed(state, cs, empty, keys[i]);
        dev->writeBytes(reinterpret_cast<const quint8*>(tile.constData()), tileRect(dev, keys[i]));
    });
}

QVector<qint64> changedTiles(const StateSP &a, const StateSP &b)
{
    if (a == b) return {};
    QSet<const Line*> old;
    if (a) for (const LineSP &l : a->items) old.insert(l.data());
    QSet<qint64> keys;
    const auto take = [&](const Line &l) {
        for (auto it = l.tiles.constBegin(); it != l.tiles.constEnd(); ++it) keys.insert(it.key());
    };
    if (b) {
        for (const LineSP &l : b->items) {
            if (!old.remove(l.data())) take(*l);
        }
    }
    for (const Line *l : qAsConst(old)) take(*l);
    return QVector<qint64>(keys.constBegin(), keys.constEnd());
}

// ---------------------------------------------------------------------------
// O que um traço deixou, ainda aberto
// ---------------------------------------------------------------------------
struct Raw {
    QHash<qint64, QByteArray> alpha;  ///< já com a seleção
    QHash<qint64, QByteArray> pixels; ///< só enquanto não se sabe se é de uma cor só
    const KoColorSpace *cs = nullptr;
    bool uniform = true;

    int at(int x, int y) const
    {
        const qint64 key = tileKey(x >> 6, y >> 6);
        if (key != m_key || !m_tile) {
            const auto it = alpha.constFind(key);
            m_key = key;
            m_tile = it == alpha.constEnd() ? nullptr : it->constData();
            if (!m_tile) return 0;
        }
        return quint8(m_tile[(y & 63) * TILE + (x & 63)]);
    }
    void forget() const { m_tile = nullptr; }

private:
    mutable qint64 m_key = -1;
    mutable const char *m_tile = nullptr;
};

bool oneColor(const KoColorSpace *cs, const quint8 *px, const quint8 *alpha, const KoColor &color)
{
    KoColor want(color);
    want.convertTo(cs);
    const quint8 *w = want.data();
    const QList<KoChannelInfo*> channels = cs->channels();
    const bool bytes = std::all_of(channels.constBegin(), channels.constEnd(), [](KoChannelInfo *c) {
        return c->channelValueType() == KoChannelInfo::UINT8;
    });
    if (bytes) {
        const int size = int(cs->pixelSize());
        for (KoChannelInfo *c : channels) {
            if (c->channelType() == KoChannelInfo::ALPHA) continue;
            const int at = c->pos();
            for (int i = 0; i < AREA; i++) {
                if (alpha[i] > 24 && qAbs(int(px[i * size + at]) - int(w[at])) > 3) return false;
            }
        }
        return true;
    }
    const KoColorSpace *rgb = KoColorSpaceRegistry::instance()->rgb8();
    QVector<quint8> eight(AREA * 4);
    cs->convertPixelsTo(px, eight.data(), rgb, AREA, KoColorConversionTransformation::internalRenderingIntent(),
                        KoColorConversionTransformation::internalConversionFlags());
    KoColor same(color);
    same.convertTo(rgb);
    return oneColor(rgb, eight.constData(), alpha, same);
}

/// lê um quadradinho do traço à parte. Falso se não tem tinta ali.
bool readRaw(KisPaintDeviceSP stroke, KisSelectionSP selection, const QRect &rect, const KoColor &color,
             QByteArray *alpha, QByteArray *pixels, bool *uniform)
{
    const KoColorSpace *cs = stroke->colorSpace();
    pixels->resize(AREA * int(cs->pixelSize()));
    alpha->resize(AREA);
    quint8 *px = reinterpret_cast<quint8*>(pixels->data()), *a = reinterpret_cast<quint8*>(alpha->data());
    stroke->readBytes(px, rect);
    cs->copyOpacityU8(px, a, AREA);
    const auto any = [&]() { return std::any_of(a, a + AREA, [](quint8 v) { return v != 0; }); };
    if (!any()) return false;
    if (selection) {
        QByteArray chosen(AREA, '\0');
        selection->projection()->readBytes(reinterpret_cast<quint8*>(chosen.data()), rect);
        const quint8 *s = reinterpret_cast<const quint8*>(chosen.constData());
        for (int i = 0; i < AREA; i++) a[i] = quint8(mul255(a[i], s[i]));
        if (!any()) return false;
        cs->applyAlphaU8Mask(px, s, AREA);
    }
    *uniform = oneColor(cs, px, a, color);
    return true;
}

QVector<qint64> tilesOf(KisPaintDeviceSP stroke, KisPaintDeviceSP layer, KisSelectionSP selection)
{
    QSet<qint64> keys;
    const QRect limit = selection ? selection->selectedRect() : QRect();
    const QVector<QRect> rects = stroke->region().rects();
    for (QRect rc : rects) {
        if (selection) rc &= limit;
        if (rc.isEmpty()) continue;
        rc.translate(-layer->x(), -layer->y());
        for (int row = rc.top() >> 6; row <= rc.bottom() >> 6; row++) {
            for (int col = rc.left() >> 6; col <= rc.right() >> 6; col++) keys.insert(tileKey(col, row));
        }
    }
    return QVector<qint64>(keys.constBegin(), keys.constEnd());
}

/// o que a linha herda do pincel na hora
struct Ink {
    KoColor color, back;
    QString op;
    float opacity = 1;
    QBitArray flags;
    PenSP pen;
    qreal size = 0;
    bool whole = false; ///< a tinta é toda desta linha, sem seleção nem espelho no meio
};

/// de que grupo é cada ponto da imagem, pelo caminho mais perto
class Groups
{
public:
    explicit Groups(const QVector<Samples> &groups) : m_groups(groups) {}

    /// `strict`: cada ponto fica com um grupo só. Senão, onde dois passam por cima um do outro os
    /// dois ficam com tinta (duas linhas espelhadas que se cruzam no eixo).
    QVector<QByteArray> split(const QByteArray &alpha, qint64 key, bool strict) const
    {
        const int n = m_groups.size();
        QVector<QByteArray> out(n);
        const QPointF origin(tileCol(key) * TILE, tileRow(key) * TILE);
        const QRectF tile(origin, QSizeF(TILE, TILE));
        struct Seg { QPointF a, b; float ra, rb; int g; };
        QVector<Seg> close;
        QVector<bool> here(n, false);
        for (int g = 0; g < n; g++) {
            const Samples &s = m_groups[g];
            for (int i = 0; i < qMax(1, s.size() - 1) && !s.isEmpty(); i++) {
                const Sample &x = s[i], &y = s[qMin(i + 1, s.size() - 1)];
                const qreal m = qMax(x.r, y.r) + 4;
                if (!QRectF(x.p, y.p).normalized().adjusted(-m, -m, m, m).intersects(tile)) continue;
                close << Seg{x.p, y.p, x.r, y.r, g};
                here[g] = true;
            }
        }
        const int count = int(std::count(here.constBegin(), here.constEnd(), true));
        if (count == 0) {
            // respingo longe de todos: fica com o mais perto
            const QPointF c = tile.center();
            int best = 0;
            qreal d = 1e18;
            for (int g = 0; g < n; g++) {
                const Hit h = nearest(m_groups[g], c);
                if (h.distance < d) {
                    d = h.distance;
                    best = g;
                }
            }
            out[best] = alpha;
            return out;
        }
        if (count == 1) {
            out[here.indexOf(true)] = alpha;
            return out;
        }
        for (int g = 0; g < n; g++) if (here[g]) out[g] = QByteArray(AREA, '\0');
        QVector<qreal> d(n);
        for (int i = 0; i < AREA; i++) {
            const int a = quint8(alpha[i]);
            if (!a) continue;
            const QPointF c = origin + QPointF(i % TILE + 0.5, i / TILE + 0.5);
            d.fill(1e9);
            for (const Seg &s : qAsConst(close)) {
                qreal u = 0;
                const qreal dist = distanceToSegment(c, s.a, s.b, &u);
                d[s.g] = qMin(d[s.g], dist - lerp<qreal>(s.ra, s.rb, u));
            }
            const int best = int(std::min_element(d.constBegin(), d.constEnd()) - d.constBegin());
            out[best][i] = char(a);
            if (strict) continue;
            for (int g = 0; g < n; g++) {
                if (g == best || !here[g]) continue;
                out[g][i] = char(qMin(a, int(255 * qBound<qreal>(0, 0.5 - d[g], 1) + 0.5)));
            }
        }
        return out;
    }

private:
    QVector<Samples> m_groups;
};

int imageBytes(const Line &line)
{
    int n = 0;
    for (const QByteArray &t : line.tiles) n += t.size();
    return n;
}

/// As linhas de um traço: uma por caminho (o espelho faz duas, o pincel múltiplo faz várias).
// a soma das imagens de uma linha, para saber depois se alguém mexeu nelas
quint64 sealOf(const Line &line)
{
    quint64 sum = 1;
    for (auto it = line.tiles.constBegin(); it != line.tiles.constEnd(); ++it) {
        sum += quint64(qHash(it.key(), 7)) * (quint64(qHash(*it, 11)) * 2 + 1);
    }
    return sum ? sum : 1;
}

QVector<LineSP> linesFrom(const Raw &raw, QVector<Path> paths, const Ink &ink)
{
    Line base;
    base.color = ink.color;
    base.back = ink.back;
    base.op = ink.op;
    base.opacity = ink.opacity;
    base.flags = ink.flags;
    base.pen = ink.pen;
    base.pixels = raw.uniform ? nullptr : raw.cs;

    QVector<Samples> groups;
    for (Path &p : paths) {
        raw.forget();
        measure(&p, [&](int x, int y) { return raw.at(x, y); }, ink.size * 0.8 + 6);
        groups << flatten(p, 3.0);
    }
    const QList<qint64> keys = raw.alpha.keys();
    QVector<Line> lines(qMax(1, paths.size()), base);
    QVector<QVector<QByteArray>> parts(keys.size());
    const Groups sorter(groups);
    parallel(keys.size(), [&](int i) {
        const QByteArray &alpha = raw.alpha[keys[i]];
        QVector<QByteArray> split = lines.size() > 1 ? sorter.split(alpha, keys[i], false) : QVector<QByteArray>{alpha};
        for (QByteArray &a : split) {
            if (a.isEmpty()) continue;
            if (raw.uniform) {
                a = packed(reinterpret_cast<const quint8*>(a.constData()), AREA);
            } else {
                QByteArray px = raw.pixels[keys[i]];
                quint8 *p = reinterpret_cast<quint8*>(px.data());
                if (split.size() > 1) {
                    const int size = int(raw.cs->pixelSize());
                    for (int k = 0; k < AREA; k++) raw.cs->setOpacity(p + k * size, quint8(a[k]), 1);
                }
                a = packed(p, px.size());
            }
        }
        parts[i] = split;
    });
    QVector<LineSP> out;
    for (int g = 0; g < lines.size(); g++) {
        QSharedPointer<Line> line(new Line(lines[g]));
        line->id = newLineId();
        if (g < paths.size()) line->path = paths[g];
        for (int i = 0; i < keys.size(); i++) {
            if (!parts[i].value(g).isEmpty()) line->tiles.insert(keys[i], parts[i][g]);
        }
        line->prepare();
        if (ink.whole) line->seal = sealOf(*line);
        if (!line->tiles.isEmpty()) out << line;
    }
    return out;
}

// ---------------------------------------------------------------------------
// Apagar
// ---------------------------------------------------------------------------
QByteArray faded(const Line &line, const QByteArray &tile, const quint8 *erase, bool *changed)
{
    QByteArray data = unpacked(tile, tileBytes(line));
    quint8 *d = reinterpret_cast<quint8*>(data.data());
    if (!line.pixels) {
        for (int i = 0; i < AREA; i++) {
            if (!erase[i] || !d[i]) continue;
            d[i] = quint8(mul255(d[i], 255 - erase[i]));
            *changed = true;
        }
    } else {
        QVector<quint8> had(AREA);
        line.pixels->copyOpacityU8(d, had.data(), AREA);
        for (int i = 0; i < AREA && !*changed; i++) *changed = erase[i] && had[i];
        if (*changed) line.pixels->applyInverseAlphaU8Mask(d, erase, AREA);
    }
    if (!*changed) return tile;
    if (line.kind == Line::Stroke && line.pixels) {
        QVector<quint8> left(AREA);
        line.pixels->copyOpacityU8(d, left.data(), AREA);
        if (std::all_of(left.constBegin(), left.constEnd(), [](quint8 v) { return v == 0; })) return QByteArray();
    }
    return packed(d, data.size());
}

/// separa a imagem de uma linha entre os caminhos que sobraram
QVector<LineSP> divided(const Line &line, const QVector<Path> &paths)
{
    QVector<LineSP> out;
    if (paths.size() <= 1) {
        QSharedPointer<Line> one(new Line(line));
        one->path = paths.value(0);
        one->prepare();
        if (!one->tiles.isEmpty()) out << one;
        return out;
    }
    QVector<Samples> groups;
    for (const Path &p : paths) groups << flatten(p, 3.0);
    const Groups sorter(groups);
    QVector<QSharedPointer<Line>> lines;
    for (int i = 0; i < paths.size(); i++) {
        lines << QSharedPointer<Line>(new Line(line));
        lines[i]->tiles.clear();
        lines[i]->path = paths[i];
        if (i) lines[i]->id = newLineId();
    }
    for (auto it = line.tiles.constBegin(); it != line.tiles.constEnd(); ++it) {
        if (!line.pixels) {
            const QVector<QByteArray> split = sorter.split(unpacked(*it, AREA), it.key(), true);
            for (int g = 0; g < split.size(); g++) {
                if (split[g].isEmpty()) continue;
                const QByteArray p = packed(reinterpret_cast<const quint8*>(split[g].constData()), AREA);
                if (!p.isEmpty()) lines[g]->tiles.insert(it.key(), p);
            }
        } else {
            QByteArray px = unpacked(*it, tileBytes(line));
            QByteArray alpha(AREA, '\0');
            line.pixels->copyOpacityU8(reinterpret_cast<quint8*>(px.data()), reinterpret_cast<quint8*>(alpha.data()), AREA);
            const QVector<QByteArray> split = sorter.split(alpha, it.key(), true);
            const int size = int(line.pixels->pixelSize());
            for (int g = 0; g < split.size(); g++) {
                if (split[g].isEmpty()) continue;
                QByteArray mine = px;
                bool any = false;
                for (int k = 0; k < AREA; k++) {
                    any |= split[g][k] != 0;
                    line.pixels->setOpacity(reinterpret_cast<quint8*>(mine.data()) + k * size, quint8(split[g][k]), 1);
                }
                if (any) lines[g]->tiles.insert(it.key(), packed(reinterpret_cast<const quint8*>(mine.constData()), mine.size()));
            }
        }
    }
    for (const QSharedPointer<Line> &l : qAsConst(lines)) {
        l->prepare();
        if (!l->tiles.isEmpty()) out << l;
    }
    return out;
}

/// passa a borracha numa linha: a imagem perde a tinta e o caminho perde o trecho
QVector<LineSP> erasedLine(const LineSP &line, const Raw &eraser)
{
    QSharedPointer<Line> copy;
    for (auto it = line->tiles.constBegin(); it != line->tiles.constEnd(); ++it) {
        const auto e = eraser.alpha.constFind(it.key());
        if (e == eraser.alpha.constEnd()) continue;
        bool changed = false;
        const QByteArray tile = faded(*line, *it, reinterpret_cast<const quint8*>(e->constData()), &changed);
        if (!changed) continue;
        if (!copy) copy.reset(new Line(*line));
        if (tile.isEmpty()) copy->tiles.remove(it.key());
        else copy->tiles[it.key()] = tile;
    }
    if (!copy) return {line};
    if (copy->tiles.isEmpty()) return {};
    if (!line->editable()) return {copy};

    QVector<Path> left;
    bool cut = false;
    int from = -1;
    const Samples &s = line->samples;
    for (int i = 0; i <= s.size(); i++) {
        const bool gone = i == s.size() || eraser.at(qFloor(s[i].p.x()), qFloor(s[i].p.y())) >= 128;
        if (i < s.size()) cut |= gone;
        if (!gone && from < 0) from = i;
        if (gone && from >= 0) {
            if (s.size() == 1 || i - from > 1) left << piece(line->path, s[from].t, s[i - 1].t);
            from = -1;
        }
    }
    if (!cut) return {copy};
    return divided(*copy, left);
}

StateSP erasedWith(const StateSP &state, const Raw &eraser)
{
    QVector<QVector<LineSP>> results(state->items.size());
    parallel(results.size(), [&](int i) {
        const LineSP &line = state->items[i];
        bool touched = false;
        if (line->tiles.size() < eraser.alpha.size()) {
            for (auto it = line->tiles.constBegin(); it != line->tiles.constEnd() && !touched; ++it) touched = eraser.alpha.contains(it.key());
        } else {
            for (auto it = eraser.alpha.constBegin(); it != eraser.alpha.constEnd() && !touched; ++it) touched = line->tiles.contains(it.key());
        }
        // cópia por tarefa: Raw::at guarda o último quadradinho lido
        results[i] = touched ? erasedLine(line, Raw(eraser)) : QVector<LineSP>{line};
    });
    QSharedPointer<State> out(new State());
    out->items.reserve(state->items.size());
    for (const QVector<LineSP> &r : qAsConst(results)) out->items += r;
    return out;
}

/// a borracha redonda, para o que não tem caminho (restos e pintura de fora)
Raw capsule(const QPointF &a, const QPointF &b, qreal radius)
{
    Raw out;
    const QRectF box = QRectF(a, b).normalized().adjusted(-radius - 1, -radius - 1, radius + 1, radius + 1);
    for (int row = qFloor(box.top()) >> 6; row <= qFloor(box.bottom()) >> 6; row++) {
        for (int col = qFloor(box.left()) >> 6; col <= qFloor(box.right()) >> 6; col++) {
            QByteArray tile(AREA, '\0');
            bool any = false;
            for (int i = 0; i < AREA; i++) {
                const QPointF c(col * TILE + i % TILE + 0.5, row * TILE + i / TILE + 0.5);
                const int v = int(255 * qBound<qreal>(0, radius + 0.5 - distanceToSegment(c, a, b), 1));
                tile[i] = char(v);
                any |= v > 0;
            }
            if (any) out.alpha.insert(tileKey(col, row), tile);
        }
    }
    return out;
}

StateSP erasedToCrossing(StateSP state, const QPointF &a, const QPointF &b, qreal radius, bool whole)
{
    const QRectF reach = QRectF(a, b).normalized().adjusted(-radius - 1, -radius - 1, radius + 1, radius + 1);
    struct Touch { int index; Hit hit; };
    QVector<Touch> touched;
    bool loose = false;
    for (int i = 0; i < state->items.size(); i++) {
        const Line &line = *state->items[i];
        if (!line.editable()) {
            loose = true;
            continue;
        }
        if (!line.box.intersects(reach)) continue;
        const Hit h = nearest(line.samples, a, b);
        if (h.valid() && h.distance <= radius + 0.6 * h.r) touched << Touch{i, h};
    }
    QHash<int, QVector<LineSP>> changes;
    if (loose) {
        const Raw eraser = capsule(a, b, radius);
        for (int i = 0; i < state->items.size(); i++) {
            const LineSP &line = state->items[i];
            if (line->editable()) continue;
            const QVector<LineSP> left = erasedLine(line, eraser);
            if (left.size() != 1 || left[0] != line) changes.insert(i, left);
        }
    }
    for (const Touch &touch : qAsConst(touched)) {
        const Line &line = *state->items[touch.index];
        if (whole) {
            changes.insert(touch.index, {});
            continue;
        }
        const Grid grid(line.samples);
        QVector<Crossing> all;
        addCrossings(line.samples, grid, line.samples, true, &all);
        bool shared = false; // a caneta está em cima do próprio cruzamento: qual das duas linhas?
        for (int i = 0; i < state->items.size(); i++) {
            const Line &other = *state->items[i];
            if (i == touch.index || !other.editable() || !other.box.intersects(line.box)) continue;
            const int before = all.size();
            addCrossings(line.samples, grid, other.samples, false, &all);
            for (int k = before; k < all.size(); k++) {
                const bool both = std::any_of(touched.constBegin(), touched.constEnd(), [i](const Touch &t) { return t.index == i; });
                shared |= both && distanceToSegment(all[k].p, a, b) <= radius + all[k].r + line.path.nodes.first().r;
            }
        }
        if (shared) continue;
        const Erasure cut = eraseSpan(line.path, all, touch.hit.t);
        if (cut.left.isEmpty()) {
            changes.insert(touch.index, {});
            continue;
        }
        const Trimmer trimmer(cut.keep, cut.gone, cut.cuts);
        Line rest(line);
        for (auto it = line.tiles.constBegin(); it != line.tiles.constEnd(); ++it) {
            const QPoint origin(tileCol(it.key()) * TILE, tileRow(it.key()) * TILE);
            const int look = trimmer.look(QRectF(origin, QSizeF(TILE, TILE)));
            if (look == 0) continue;
            if (look == 2) {
                rest.tiles.remove(it.key());
                continue;
            }
            // a máscara do que fica vira a borracha do resto: vale para linha de uma cor e de várias
            QByteArray mask = QByteArray(AREA, char(0xff));
            if (!line.pixels) {
                mask = unpacked(*it, AREA);
                trimmer.apply(reinterpret_cast<quint8*>(mask.data()), origin, TILE);
                const QByteArray p = packed(reinterpret_cast<const quint8*>(mask.constData()), AREA);
                if (p.isEmpty()) rest.tiles.remove(it.key());
                else rest.tiles[it.key()] = p;
            } else {
                trimmer.apply(reinterpret_cast<quint8*>(mask.data()), origin, TILE);
                for (int i = 0; i < AREA; i++) mask[i] = char(255 - quint8(mask[i]));
                bool changed = false;
                const QByteArray p = faded(line, *it, reinterpret_cast<const quint8*>(mask.constData()), &changed);
                if (p.isEmpty()) rest.tiles.remove(it.key());
                else rest.tiles[it.key()] = p;
            }
        }
        changes.insert(touch.index, divided(rest, cut.left));
    }
    if (changes.isEmpty()) return state;
    QSharedPointer<State> out(new State());
    for (int i = 0; i < state->items.size(); i++) {
        const auto it = changes.constFind(i);
        if (it == changes.constEnd()) out->items << state->items[i];
        else out->items += *it;
    }
    return out;
}

// ---------------------------------------------------------------------------
// Conferir com a página: outra ferramenta pode ter mexido na camada
// ---------------------------------------------------------------------------
struct Watch {
    KisNodeWSP node;
    StateSP state;
    KisPaintDeviceSP copy; ///< divide a memória com a camada; serve para achar o que mudou
    int sequence = -1;
};
QMutex &watchMutex()
{
    static QMutex s_mutex;
    return s_mutex;
}
QHash<const KisNode*, Watch> &watches()
{
    static QHash<const KisNode*, Watch> s_watches;
    return s_watches;
}

KisPaintDeviceSP sharedCopy(KisPaintDeviceSP dev)
{
    KisPaintDeviceSP copy = new KisPaintDevice(dev->colorSpace());
    copy->makeCloneFromRough(dev, dev->extent());
    return copy;
}

void remember(KisNodeSP node, StateSP state, KisPaintDeviceSP copy)
{
    QMutexLocker lock(&watchMutex());
    QHash<const KisNode*, Watch> &all = watches();
    for (auto it = all.begin(); it != all.end();) {
        if (!it->node.isValid()) it = all.erase(it);
        else ++it;
    }
    all.insert(node.data(), Watch{KisNodeWSP(node), state, copy, node->paintDevice()->sequenceNumber()});
}

/// A camada estava conferida e só estes quadradinhos mudaram: a conferência continua valendo.
struct Follow {
    bool valid = false;
    KisPaintDeviceSP copy;
};
Follow followBefore(KisNodeSP node, StateSP state)
{
    QMutexLocker lock(&watchMutex());
    const auto it = watches().constFind(node.data());
    if (it == watches().constEnd() || it->state != state || it->sequence != node->paintDevice()->sequenceNumber()) return Follow();
    return Follow{true, it->copy};
}
void followAfter(KisNodeSP node, StateSP state, const Follow &follow, const QVector<qint64> &keys)
{
    if (!follow.valid) return;
    KisDataManagerSP from = node->paintDevice()->dataManager(), to = KisPaintDeviceSP(follow.copy)->dataManager();
    for (qint64 key : keys) to->bitBltRough(from.data(), QRect(tileCol(key) * TILE, tileRow(key) * TILE, TILE, TILE));
    remember(node, state, follow.copy);
}

QSet<qint64> tilesIn(KisPaintDeviceSP dev)
{
    QSet<qint64> keys;
    const QVector<QRect> rects = dev->region().rects();
    for (QRect rc : rects) {
        rc.translate(-dev->x(), -dev->y());
        for (int row = rc.top() >> 6; row <= rc.bottom() >> 6; row++) {
            for (int col = rc.left() >> 6; col <= rc.right() >> 6; col++) keys.insert(tileKey(col, row));
        }
    }
    return keys;
}

/// um quadradinho em RGB de 8 bits, para comparar o que se vê
QByteArray plainRgb(const KoColorSpace *cs, const QByteArray &px)
{
    QByteArray out(AREA * 4, '\0');
    cs->convertPixelsTo(reinterpret_cast<const quint8*>(px.constData()), reinterpret_cast<quint8*>(out.data()), KoColorSpaceRegistry::instance()->rgb8(),
                        AREA, KoColorConversionTransformation::internalRenderingIntent(), KoColorConversionTransformation::internalConversionFlags());
    return out;
}

StateSP synced(KisNodeSP node)
{
    StateSP state = stateOf(node);
    KisPaintDeviceSP dev = node->paintDevice();
    if (!state || !dev) return state;
    Watch watch;
    {
        QMutexLocker lock(&watchMutex());
        watch = watches().value(node.data());
    }
    if (watch.copy && watch.state == state && watch.sequence == dev->sequenceNumber()) return state;

    QSet<qint64> keys = tilesIn(dev);
    if (watch.copy) {
        // só o que mudou desde a última conferência: os quadradinhos iguais dividem a mesma memória
        keys |= tilesIn(watch.copy);
        const QPoint moved(dev->x() - watch.copy->x(), dev->y() - watch.copy->y());
        if (moved.isNull()) {
            KisDataManagerSP now = dev->dataManager(), then = watch.copy->dataManager();
            for (auto it = keys.begin(); it != keys.end();) {
                KisTileSP a = now->getTile(tileCol(*it), tileRow(*it), false), b = then->getTile(tileCol(*it), tileRow(*it), false);
                if (a->tileData() == b->tileData()) it = keys.erase(it);
                else ++it;
            }
        }
        const QVector<qint64> other = changedTiles(watch.state, state);
        for (qint64 key : other) keys.insert(key);
    } else {
        for (const LineSP &l : state->items) {
            for (auto it = l->tiles.constBegin(); it != l->tiles.constEnd(); ++it) keys.insert(it.key());
        }
    }

    const QVector<qint64> list(keys.constBegin(), keys.constEnd());
    const KoColorSpace *cs = dev->colorSpace();
    const int size = int(cs->pixelSize());
    const QByteArray empty = emptyTile(dev);
    QVector<QByteArray> erase(list.size()), patch(list.size());
    parallel(list.size(), [&](int i) {
        QByteArray real(AREA * size, '\0');
        dev->readBytes(reinterpret_cast<quint8*>(real.data()), tileRect(dev, list[i]));
        const QByteArray model = composed(*state, cs, empty, list[i]);
        if (real == model) return;
        const QByteArray a = plainRgb(cs, real), m = plainRgb(cs, model);
        QByteArray gone(AREA, '\0'), which(AREA, '\0');
        bool anyGone = false, anyNew = false;
        for (int k = 0; k < AREA; k++) {
            const quint8 *pa = reinterpret_cast<const quint8*>(a.constData()) + k * 4, *pm = reinterpret_cast<const quint8*>(m.constData()) + k * 4;
            const int aa = pa[3], am = pm[3];
            const int color = qMax(qAbs(pa[0] - pm[0]), qMax(qAbs(pa[1] - pm[1]), qAbs(pa[2] - pm[2]))) * qMin(aa, am) / 255;
            if (qAbs(aa - am) <= 2 && color <= 3) continue;
            if (aa < am && (aa <= 8 || color <= 6)) {
                gone[k] = char(255 - aa * 255 / am);
                anyGone = true;
            } else {
                which[k] = char(0xff);
                anyNew = true;
            }
        }
        if (anyGone) erase[i] = gone;
        if (anyNew) {
            const QByteArray both = real + which;
            patch[i] = packed(reinterpret_cast<const quint8*>(both.constData()), both.size());
        }
    });
    Raw eraser;
    QSharedPointer<Line> added(new Line());
    for (int i = 0; i < list.size(); i++) {
        if (!erase[i].isEmpty()) eraser.alpha.insert(list[i], erase[i]);
        if (!patch[i].isEmpty()) added->tiles.insert(list[i], patch[i]);
    }
    if (!eraser.alpha.isEmpty()) state = erasedWith(state, eraser);
    if (!added->tiles.isEmpty()) {
        added->kind = Line::Patch;
        added->id = newLineId();
        added->pixels = cs;
        QSharedPointer<State> next(new State(*state));
        next->items << added;
        state = next;
    }
    remember(node, state, sharedCopy(dev));
    return state;
}

int worstDifference(KisNodeSP node)
{
    const StateSP state = stateOf(node);
    KisPaintDeviceSP dev = node->paintDevice();
    QSet<qint64> keys = tilesIn(dev);
    for (const LineSP &l : state->items) {
        for (auto it = l->tiles.constBegin(); it != l->tiles.constEnd(); ++it) keys.insert(it.key());
    }
    const QByteArray empty = emptyTile(dev);
    int worst = 0;
    for (qint64 key : qAsConst(keys)) {
        QByteArray real(AREA * int(dev->pixelSize()), '\0');
        dev->readBytes(reinterpret_cast<quint8*>(real.data()), tileRect(dev, key));
        const QByteArray a = plainRgb(dev->colorSpace(), real), b = plainRgb(dev->colorSpace(), composed(*state, dev->colorSpace(), empty, key));
        for (int i = 0; i < AREA; i++) {
            const quint8 *p = reinterpret_cast<const quint8*>(a.constData()) + i * 4, *q = reinterpret_cast<const quint8*>(b.constData()) + i * 4;
            worst = qMax(worst, qAbs(p[3] - q[3]));
            // a cor de um ponto transparente não aparece: não conta
            for (int c = 0; c < 3; c++) worst = qMax(worst, qAbs(p[c] - q[c]) * qMin(p[3], q[3]) / 255);
        }
    }
    return worst;
}

// ---------------------------------------------------------------------------
// Mudar ao vivo
// ---------------------------------------------------------------------------
LiveEdit::LiveEdit(KisNodeSP node)
    : m_node(node)
    , m_dev(node->paintDevice())
    , m_before(stateOf(node))
    , m_now(synced(node))
    , m_transaction(new KisTransaction(node->paintDevice()))
{
}

LiveEdit::~LiveEdit() = default;

void LiveEdit::show(StateSP next)
{
    if (!next || next == m_now) return;
    const QVector<qint64> keys = changedTiles(m_now, next);
    m_now = next;
    if (keys.isEmpty()) return;
    m_touched = true;
    compose(*next, m_dev, keys);
    QVector<QRect> dirty;
    for (qint64 key : keys) dirty << tileRect(m_dev, key);
    m_node->setDirty(dirty);
}

bool LiveEdit::commit(KisPostExecutionUndoAdapter *undo, const KUndo2MagicString &name)
{
    if (!m_transaction) return false;
    if (!m_touched || changedTiles(m_before, m_now).isEmpty()) {
        revert();
        return false;
    }
    KUndo2CommandSP parent(new KUndo2Command(name));
    KisCommandUtils::CompositeCommand *wrapper = new KisCommandUtils::CompositeCommand(parent.data());
    wrapper->addCommand(m_transaction->endAndTake());
    m_transaction.reset();
    new StateCommand(m_node, m_before, m_now, parent.data());
    parent->redo();
    if (undo) undo->addCommand(parent);
    remember(m_node, m_now, sharedCopy(m_dev));
    return true;
}

void LiveEdit::revert()
{
    if (!m_transaction) return;
    m_transaction->revert(); // também pede para a página se refazer
    m_transaction.reset();
}

// ---------------------------------------------------------------------------
// O traço da caneta
// ---------------------------------------------------------------------------
Node nodeFrom(const KisPaintInformation &pi, const QPointF &offset)
{
    Node n;
    n.p = pi.pos() - offset;
    n.pressure = float(pi.pressure());
    n.xTilt = float(pi.xTilt());
    n.yTilt = float(pi.yTilt());
    n.rotation = float(pi.rotation());
    n.tangential = float(pi.tangentialPressure());
    n.speed = float(pi.drawingSpeed());
    n.time = pi.currentTime();
    n.width = float(pi.widthFactor());
    return n;
}

KisPaintInformation infoFrom(const Node &n)
{
    KisPaintInformation pi(n.p, n.pressure, n.xTilt, n.yTilt, n.rotation, n.tangential, 1.0, n.time, n.speed);
    pi.setWidthFactor(n.width);
    return pi;
}

/// anota por onde o pincel passou, do jeito que o motor recebeu
class Recorder
{
public:
    void setOffset(const QPointF &offset) { m_offset = offset; }

    void take(const FreehandStrokeStrategy::Data &d)
    {
        using Data = FreehandStrokeStrategy::Data;
        const int id = d.strokeInfoId;
        switch (d.type) {
        case Data::POINT:
            reach(id, d.pi1);
            break;
        case Data::LINE:
            reach(id, d.pi1);
            append(id, nodeFrom(d.pi2, m_offset));
            break;
        case Data::CURVE: {
            reach(id, d.pi1);
            Path &p = m_open[id];
            Node n = nodeFrom(d.pi2, m_offset);
            p.nodes.last().out = d.control1 - m_offset - p.nodes.last().p;
            n.in = d.control2 - m_offset - n.p;
            if (p.nodes.last().out.isNull() && n.in.isNull()) n.in = (p.nodes.last().p - n.p) / 3;
            append(id, n);
            break;
        }
        case Data::POLYLINE:
        case Data::POLYGON: {
            QPainterPath path;
            if (!d.points.isEmpty()) path.moveTo(d.points.first());
            for (int i = 1; i < d.points.size(); i++) path.lineTo(d.points[i]);
            if (d.type == Data::POLYGON) path.closeSubpath();
            shape(path);
            break;
        }
        case Data::RECT: {
            QPainterPath path;
            path.addRect(d.rect);
            shape(path);
            break;
        }
        case Data::ELLIPSE: {
            QPainterPath path;
            path.addEllipse(d.rect);
            shape(path);
            break;
        }
        case Data::PAINTER_PATH:
        case Data::QPAINTER_PATH:
        case Data::QPAINTER_PATH_FILL:
            shape(d.path);
            break;
        }
    }

    QVector<Path> paths() const
    {
        QVector<Path> out = m_done;
        for (const Path &p : m_open) if (!p.isEmpty()) out << p;
        return out;
    }
    void setFilled(bool on) { m_filled = on; }

private:
    void reach(int id, const KisPaintInformation &pi)
    {
        Path &p = m_open[id];
        const Node n = nodeFrom(pi, m_offset);
        if (p.isEmpty()) p.nodes << n;
        else if (length(p.nodes.last().p - n.p) > 0.75) {
            m_done << p;
            p = Path();
            p.nodes << n;
        }
    }
    void append(int id, const Node &n) { m_open[id].nodes << n; }
    void shape(const QPainterPath &path)
    {
        QVector<Path> all = fromPainterPath(path.translated(-m_offset));
        for (Path &p : all) p.filled = m_filled;
        m_done += all;
    }

    QMap<int, Path> m_open;
    QVector<Path> m_done;
    QPointF m_offset;
    bool m_filled = false;
};

/// Pinta à parte e, no fim, entrega o que pintou em vez de juntar com a camada.
class Captured : public FreehandStrokeStrategy
{
public:
    Captured(KisResourcesSnapshotSP resources, const QVector<KisFreehandStrokeInfo*> &infos, const KUndo2MagicString &name, Flags flags)
        : FreehandStrokeStrategy(resources, infos, name, flags)
        , m_res(resources)
        , m_infos(infos)
    {
    }

protected:
    bool forcesIndirectPainting() const override { return true; }
    bool keepsBuildUp() const override { return true; }

    static void clear(KisIndirectPaintingSupport *indirect)
    {
        indirect->setTemporaryTarget(nullptr);
        indirect->setTemporarySelection(nullptr);
        indirect->setTemporaryCompositeOp(COMPOSITE_OVER);
        indirect->setTemporaryOpacity(OPACITY_OPAQUE_F);
        indirect->setTemporaryChannelFlags(QBitArray());
    }

    KisResourcesSnapshotSP m_res;
    QVector<KisFreehandStrokeInfo*> m_infos; ///< os pincéis só existem enquanto o traço corre
};

class PenStroke : public Captured
{
public:
    PenStroke(KisResourcesSnapshotSP resources, const QVector<KisFreehandStrokeInfo*> &infos, const KUndo2MagicString &name, Flags flags)
        : Captured(resources, infos, name, flags)
        , m_erase(resources->compositeOpId() == COMPOSITE_ERASE)
    {
        KisPaintDeviceSP dev = resources->currentNode()->paintDevice();
        m_offset = QPoint(dev->x(), dev->y());
        m_recorder.setOffset(m_offset);
    }

    void doStrokeCallback(KisStrokeJobData *data) override
    {
        if (const Data *d = dynamic_cast<Data*>(data)) {
            if (!m_seen) {
                m_seen = true;
                KisPainter *painter = m_infos.first()->painter;
                m_recorder.setFilled(painter->fillStyle() != KisPainter::FillStyleNone);
                if (painter->hasMirroring()) {
                    const QVector<QPointF> o = painter->calculateAllMirroredPoints(QPointF(0, 0)),
                            x = painter->calculateAllMirroredPoints(QPointF(1, 0)), y = painter->calculateAllMirroredPoints(QPointF(0, 1));
                    for (int i = 0; i < o.size(); i++) {
                        const QTransform t(x[i].x() - o[i].x(), x[i].y() - o[i].y(), y[i].x() - o[i].x(), y[i].y() - o[i].y(), o[i].x(), o[i].y());
                        if (!t.isIdentity()) m_mirrors << QTransform::fromTranslate(m_offset.x(), m_offset.y()) * t * QTransform::fromTranslate(-m_offset.x(), -m_offset.y());
                    }
                }
            }
            m_recorder.take(*d);
        }
        Captured::doStrokeCallback(data);
    }

protected:
    void mergeIndirectStroke(KisNodeSP node, KisIndirectPaintingSupport *indirect, KUndo2Command *parentCommand,
                             QVector<KisRunnableStrokeJobData*> *jobs) override
    {
        struct Shared {
            KisPaintDeviceSP dev, stroke;
            KisSelectionSP selection;
            QScopedPointer<KisTransaction> transaction;
            QVector<qint64> keys;
            QVector<QByteArray> alpha, pixels;
            QVector<char> uniform, used;
            StateSP before, after;
            QVector<LineSP> added;
            Follow follow;
        };
        QSharedPointer<Shared> s(new Shared);
        s->dev = node->paintDevice();
        s->stroke = indirect->temporaryTarget();
        s->selection = activeSelection();
        s->keys = tilesOf(s->stroke, s->dev, s->selection);
        s->alpha.resize(s->keys.size());
        s->pixels.resize(s->keys.size());
        s->uniform.fill(1, s->keys.size());
        s->used.fill(0, s->keys.size());

        Ink ink;
        ink.color = m_res->currentFgColor();
        ink.back = m_res->currentBgColor();
        ink.op = m_res->compositeOpId();
        ink.opacity = m_res->needsIndirectPainting() ? float(m_res->opacity()) : 1.0f;
        ink.flags = m_res->channelLockFlags();

        KisPaintOpPresetSP preset = m_res->currentPaintOpPreset();
        QVector<Path> paths = m_recorder.paths();
        const int drawn = paths.size();
        for (const QTransform &t : qAsConst(m_mirrors)) {
            for (int i = 0; i < drawn; i++) paths << mapped(paths[i], t);
        }
        const bool erase = m_erase;

        KritaUtils::addJobBarrier(*jobs, [s, node, parentCommand, erase]() mutable {
            // a borracha precisa da conta certa antes de separar as linhas
            const StateSP old = stateOf(node);
            s->before = erase ? synced(node) : old;
            s->follow = followBefore(node, s->before);
            s->transaction.reset(new KisTransaction(s->dev, parentCommand));
        });
        const int CHUNK = 6;
        for (int from = 0; from < s->keys.size(); from += CHUNK) {
            KritaUtils::addJobConcurrent(*jobs, [s, from, ink]() {
                for (int i = from; i < qMin(from + CHUNK, s->keys.size()); i++) {
                    bool uniform = true;
                    s->used[i] = readRaw(s->stroke, s->selection, tileRect(s->dev, s->keys[i]), ink.color, &s->alpha[i], &s->pixels[i], &uniform);
                    s->uniform[i] = uniform;
                }
            });
        }
        KritaUtils::addJobBarrier(*jobs, [s, ink, paths, preset, erase]() mutable {
            Raw raw;
            raw.cs = s->stroke->colorSpace();
            for (int i = 0; i < s->keys.size(); i++) {
                if (!s->used[i]) continue;
                raw.alpha.insert(s->keys[i], s->alpha[i]);
                raw.uniform &= s->uniform[i] != 0;
            }
            if (erase) {
                if (ink.opacity < 1) {
                    for (QByteArray &a : raw.alpha) {
                        for (char &c : a) c = char(mul255(quint8(c), qRound(ink.opacity * 255)));
                    }
                }
                s->after = raw.alpha.isEmpty() ? s->before : erasedWith(s->before, raw);
                return;
            }
            if (!raw.uniform) {
                for (int i = 0; i < s->keys.size(); i++) if (s->used[i]) raw.pixels.insert(s->keys[i], s->pixels[i]);
            }
            s->pixels.clear();
            ink.pen = penFor(preset);
            ink.size = ink.pen ? ink.pen->size : 0;
            if (s->selection) clipPaths(&paths, raw);
            ink.whole = !s->selection && paths.size() == 1;
            s->added = linesFrom(raw, paths, ink);
            QSharedPointer<State> next(new State(*s->before));
            next->items += s->added;
            s->after = next;
        });
        for (int from = 0; from < s->keys.size(); from += CHUNK) {
            KritaUtils::addJobConcurrent(*jobs, [s, from, erase]() {
                const KoColorSpace *cs = s->dev->colorSpace();
                const QByteArray empty = erase ? emptyTile(s->dev) : QByteArray();
                for (int i = from; i < qMin(from + CHUNK, s->keys.size()); i++) {
                    if (!s->used[i]) continue;
                    const QRect rect = tileRect(s->dev, s->keys[i]);
                    QByteArray px;
                    if (erase) {
                        px = composed(*s->after, cs, empty, s->keys[i]);
                    } else {
                        // a linha nova está por cima de tudo: basta somar no que já está na página
                        px.resize(AREA * int(cs->pixelSize()));
                        s->dev->readBytes(reinterpret_cast<quint8*>(px.data()), rect);
                        for (const LineSP &line : qAsConst(s->added)) {
                            const auto it = line->tiles.constFind(s->keys[i]);
                            if (it != line->tiles.constEnd()) addLine(*line, *it, cs, reinterpret_cast<quint8*>(px.data()));
                        }
                    }
                    s->dev->writeBytes(reinterpret_cast<const quint8*>(px.constData()), rect);
                }
            });
        }
        // o traço à parte só sai de cena quando nenhuma atualização o está lendo
        KritaUtils::addJobBarrierExclusive(*jobs, [s, node, indirect, parentCommand]() mutable {
            clear(indirect);
            s->transaction->endAndTake();
            new StateCommand(node, stateOf(node), s->after, parentCommand);
            setState(node, s->after);
            Options::instance()->notifyLines();
            followAfter(node, s->after, s->follow, s->keys);
            QVector<QRect> dirty;
            for (qint64 key : qAsConst(s->keys)) dirty << tileRect(s->dev, key);
            node->setDirty(dirty);
        });
    }

private:
    /// o que a seleção escondeu não é linha
    static void clipPaths(QVector<Path> *paths, const Raw &raw)
    {
        QVector<Path> out;
        for (const Path &p : qAsConst(*paths)) {
            const Samples s = flatten(p, 3.0);
            int from = -1;
            bool cut = false;
            QVector<Path> left;
            for (int i = 0; i <= s.size(); i++) {
                const bool gone = i == s.size() || raw.at(qFloor(s[i].p.x()), qFloor(s[i].p.y())) < 8;
                if (i < s.size()) cut |= gone;
                if (!gone && from < 0) from = i;
                if (gone && from >= 0) {
                    if (s.size() == 1 || i - from > 1) left << piece(p, s[from].t, s[i - 1].t);
                    from = -1;
                }
            }
            if (cut && !p.filled) out += left;
            else out << p;
        }
        if (!out.isEmpty()) *paths = out;
    }

    const bool m_erase;
    QPoint m_offset;
    bool m_seen = false;
    QVector<QTransform> m_mirrors;
    Recorder m_recorder;
};

// ---------------------------------------------------------------------------
// Borracha até o cruzamento e do traço inteiro
// ---------------------------------------------------------------------------
class CrossingEraser : public KisRunnableBasedStrokeStrategy
{
public:
    CrossingEraser(KisResourcesSnapshotSP resources, const QVector<KisFreehandStrokeInfo*> &infos, const KUndo2MagicString &name, bool whole)
        : KisRunnableBasedStrokeStrategy(QLatin1String("NANQUIM_LINE_ERASER"), name)
        , m_res(resources), m_infos(infos), m_whole(whole)
    {
        KisPaintOpPresetSP preset = resources->currentPaintOpPreset();
        m_radius = preset && preset->settings() ? qMax<qreal>(1.5, preset->settings()->paintOpSize() * 0.5) : 4.0;
        // o tamanho grande de borracha comum apagaria meia página de linhas
        m_radius = qMin<qreal>(m_radius, 24 / qMax<qreal>(0.05, resources->effectiveZoom()));
        KisPaintDeviceSP dev = resources->currentNode()->paintDevice();
        m_offset = QPoint(dev->x(), dev->y());
        enableJob(JOB_INIT);
        enableJob(JOB_FINISH);
        enableJob(JOB_CANCEL, true, KisStrokeJobData::SEQUENTIAL, KisStrokeJobData::EXCLUSIVE);
        enableJob(JOB_DOSTROKE);
    }
    ~CrossingEraser() override { qDeleteAll(m_infos); }

    void initStrokeCallback() override { m_edit.reset(new LiveEdit(m_res->currentNode())); }

    void doStrokeCallback(KisStrokeJobData *data) override
    {
        using Data = FreehandStrokeStrategy::Data;
        if (dynamic_cast<KisAsynchronousStrokeUpdateHelper::UpdateData*>(data)) return;
        const Data *d = dynamic_cast<Data*>(data);
        if (!d) {
            KisRunnableBasedStrokeStrategy::doStrokeCallback(data);
            return;
        }
        QVector<QPointF> points;
        if (d->type == Data::POINT) points << d->pi1.pos();
        else if (d->type == Data::LINE || d->type == Data::CURVE) points << d->pi1.pos() << d->pi2.pos();
        else for (const Sample &s : flatten(fromPainterPath(d->path).value(0))) points << s.p;
        for (int i = 0; i < points.size(); i++) {
            const QPointF a = points[qMax(0, i - 1)] - m_offset, b = points[i] - m_offset;
            if (i == 0 && points.size() > 1) continue;
            m_edit->show(erasedToCrossing(m_edit->now(), a, b, m_radius, m_whole));
        }
    }

    void finishStrokeCallback() override
    {
        if (!m_edit) return;
        m_edit->commit(m_res->postExecutionUndoAdapter(), m_whole ? kundo2_i18n("Apagar traço") : kundo2_i18n("Apagar até o cruzamento"));
        m_edit.reset();
    }
    void cancelStrokeCallback() override
    {
        if (m_edit) m_edit->revert();
        m_edit.reset();
    }

private:
    KisResourcesSnapshotSP m_res;
    QVector<KisFreehandStrokeInfo*> m_infos;
    QScopedPointer<LiveEdit> m_edit;
    QPoint m_offset;
    qreal m_radius;
    bool m_whole;
};

KisStrokeStrategy *newStroke(KisResourcesSnapshotSP resources, const QVector<KisFreehandStrokeInfo*> &infos,
                             const KUndo2MagicString &name, int flags)
{
    const FreehandStrokeStrategy::Flags f(flags);
    KisNodeSP node = resources->currentNode();
    // com quadros de animação cada quadro teria as suas linhas; por enquanto, pinta como camada comum
    if (!isLineLayer(node) || node->isAnimated() || !brushWorks(resources->currentPaintOpPreset())) {
        return new FreehandStrokeStrategy(resources, infos, name, f);
    }
    attach(resources->image());
    const EraserMode mode = Options::instance()->eraser();
    if (resources->compositeOpId() == COMPOSITE_ERASE && mode != EraseNormal) {
        return new CrossingEraser(resources, infos, name, mode == EraseWhole);
    }
    return new PenStroke(resources, infos, name, f);
}

// ---------------------------------------------------------------------------
// Oficina: uma imagem escondida onde uma linha é pintada de novo com o pincel dela
// ---------------------------------------------------------------------------
class Workshop
{
public:
    static Workshop *instance()
    {
        static Workshop *s_instance = new Workshop();
        return s_instance;
    }
    KisImageSP take()
    {
        m_free.acquire();
        QMutexLocker lock(&m_mutex);
        return m_images.takeLast();
    }
    void give(KisImageSP image)
    {
        QMutexLocker lock(&m_mutex);
        m_images << image;
        m_free.release();
    }

private:
    Workshop()
    {
        const int count = qBound(1, QThread::idealThreadCount() / 2, 4);
        for (int i = 0; i < count; i++) {
            m_images << new KisImage(nullptr, 20000, 20000, KoColorSpaceRegistry::instance()->rgb8(), QStringLiteral("nanquim-tracos"));
        }
        m_free.release(count);
    }
    QVector<KisImageSP> m_images;
    QSemaphore m_free;
    QMutex m_mutex;
};

class Redraw : public Captured
{
public:
    struct Result { KisPaintDeviceSP device; };
    Redraw(KisResourcesSnapshotSP resources, const QVector<KisFreehandStrokeInfo*> &infos, QSharedPointer<Result> result)
        : Captured(resources, infos, KUndo2MagicString(), None), m_result(result) {}
    KisStrokeStrategy *createLodClone(int) override { return nullptr; }

protected:
    void mergeIndirectStroke(KisNodeSP, KisIndirectPaintingSupport *indirect, KUndo2Command *,
                             QVector<KisRunnableStrokeJobData*> *jobs) override
    {
        QSharedPointer<Result> result = m_result;
        KritaUtils::addJobBarrierExclusive(*jobs, [indirect, result]() {
            result->device = indirect->temporaryTarget();
            clear(indirect);
        });
    }

private:
    QSharedPointer<Result> m_result;
};

LineSP redrawn(const Line &from, const Path &path)
{
    KisPaintOpPresetSP preset = presetOf(from.pen);
    if (!preset || path.isEmpty()) return LineSP();
    const KoColorSpace *cs = from.pixels ? from.pixels : KoColorSpaceRegistry::instance()->rgb8();
    KisImageSP image = Workshop::instance()->take();
    QSharedPointer<Redraw::Result> result(new Redraw::Result);
    {
        KisPaintLayerSP layer = new KisPaintLayer(image, QStringLiteral("traço"), OPACITY_OPAQUE_U8, cs);
        KisResourcesSnapshotSP res = new KisResourcesSnapshot(image, layer);
        res->setBrush(preset);
        res->setFGColorOverride(from.color);
        res->setBGColorOverride(from.back);
        // a opacidade do traço entra ao juntar; aqui sai a tinta cheia, como na primeira vez
        if (!res->needsIndirectPainting()) res->setOpacity(preset->settings()->paintOpOpacity());
        if (path.filled) res->setFillStyle(KisPainter::FillStyleForegroundColor);
        KisStrokeId id = image->startStroke(new Redraw(res, {new KisFreehandStrokeInfo()}, result));
        using Data = FreehandStrokeStrategy::Data;
        if (path.shape) {
            image->addJob(id, new Data(0, Data::PAINTER_PATH, toPainterPath(path)));
        } else if (path.nodes.size() == 1) {
            image->addJob(id, new Data(0, infoFrom(path.nodes[0])));
        } else {
            for (int i = 0; i + 1 < path.nodes.size(); i++) {
                const Node &a = path.nodes[i], &b = path.nodes[i + 1];
                if (isStraight(a, b)) image->addJob(id, new Data(0, infoFrom(a), infoFrom(b)));
                else image->addJob(id, new Data(0, infoFrom(a), a.p + a.out, b.p + b.in, infoFrom(b)));
            }
        }
        image->addJob(id, new KisAsynchronousStrokeUpdateHelper::UpdateData(true));
        image->endStroke(id);
        image->waitForDone();
    }
    Workshop::instance()->give(image);
    if (!result->device) return LineSP();

    Raw raw;
    raw.cs = result->device->colorSpace();
    const QVector<qint64> keys = tilesOf(result->device, result->device, KisSelectionSP());
    for (qint64 key : keys) {
        QByteArray alpha, pixels;
        bool uniform = true;
        if (!readRaw(result->device, KisSelectionSP(), tileRect(result->device, key), from.color, &alpha, &pixels, &uniform)) continue;
        raw.alpha.insert(key, alpha);
        raw.pixels.insert(key, pixels);
        raw.uniform &= uniform;
    }
    Ink ink;
    ink.color = from.color;
    ink.back = from.back;
    ink.op = from.op;
    ink.opacity = from.opacity;
    ink.flags = from.flags;
    ink.pen = from.pen;
    ink.size = from.pen->size * 4;
    ink.whole = true;
    const QVector<LineSP> lines = linesFrom(raw, {path}, ink);
    if (lines.isEmpty()) return LineSP();
    QSharedPointer<Line> out(new Line(*lines.first()));
    out->id = from.id;
    return out;
}

QVector<LineSP> redrawnAll(const QVector<QPair<LineSP, Path>> &lines)
{
    QVector<LineSP> out(lines.size());
    parallel(lines.size(), [&](int i) {
        out[i] = redrawn(*lines[i].first, lines[i].second);
        if (!out[i]) out[i] = lines[i].first;
    });
    return out;
}

LineSP shifted(const Line &line, const QPoint &delta)
{
    QSharedPointer<Line> out(new Line(line));
    for (Node &n : out->path.nodes) n.p += delta;
    out->prepare();
    out->tiles.clear();
    // a pintura de fora tem duas partes: os pontos e quais deles valem
    const int bytes = tileBytes(line), points = line.kind == Line::Patch ? bytes - AREA : bytes;
    QHash<qint64, QByteArray> loose;
    for (auto it = line.tiles.constBegin(); it != line.tiles.constEnd(); ++it) {
        const QByteArray data = unpacked(*it, bytes);
        const int left = tileCol(it.key()) * TILE + delta.x(), top = tileRow(it.key()) * TILE + delta.y();
        for (int y = 0; y < TILE; y++) {
            const int py = top + y;
            for (int x = 0; x < TILE;) {
                const int px = left + x, run = qMin(TILE - x, TILE - (px & 63));
                QByteArray &to = loose[tileKey(px >> 6, py >> 6)];
                if (to.isEmpty()) to = QByteArray(bytes, '\0');
                for (int part = 0; part < bytes; part = points + (part ? AREA : 0)) {
                    const int size = part ? 1 : points / AREA;
                    memcpy(to.data() + part + ((py & 63) * TILE + (px & 63)) * size, data.constData() + part + (y * TILE + x) * size, run * size);
                }
                x += run;
            }
        }
    }
    for (auto it = loose.constBegin(); it != loose.constEnd(); ++it) {
        const QByteArray p = packed(reinterpret_cast<const quint8*>(it->constData()), bytes);
        if (!p.isEmpty()) out->tiles.insert(it.key(), p);
    }
    out->seal = line.seal && line.seal == sealOf(line) ? sealOf(*out) : 0;
    return out;
}

// ---------------------------------------------------------------------------
// Mudar de tamanho sem borrar. Esticar os pontos de uma linha amolece a borda; aqui ela é pintada de
// novo, com o pincel e o caminho dela, no tamanho pedido. Só que pintar de novo também traria de volta
// o que a borracha comeu: por isso a linha é pintada uma vez no tamanho antigo, e a diferença para a
// imagem guardada vira uma máscara que acompanha a mudança.
// ---------------------------------------------------------------------------
QByteArray alphaOf(const Line &line, qint64 key)
{
    const auto it = line.tiles.constFind(key);
    if (it == line.tiles.constEnd()) return QByteArray();
    const QByteArray data = unpacked(*it, tileBytes(line));
    if (!line.pixels) return data;
    QByteArray out(AREA, '\0');
    const int size = int(line.pixels->pixelSize());
    for (int i = 0; i < AREA; i++) out[i] = char(line.pixels->opacityU8(reinterpret_cast<const quint8*>(data.constData()) + i * size));
    return out;
}

class Bites
{
public:
    /// `kept` é a imagem guardada; `whole`, a mesma linha pintada de novo no mesmo lugar
    Bites(const Line &kept, const Line &whole)
    {
        QSet<qint64> keys;
        for (auto it = whole.tiles.constBegin(); it != whole.tiles.constEnd(); ++it) keys.insert(it.key());
        for (auto it = kept.tiles.constBegin(); it != kept.tiles.constEnd(); ++it) keys.insert(it.key());
        for (qint64 key : qAsConst(keys)) {
            const QByteArray k = alphaOf(kept, key), w = alphaOf(whole, key);
            for (int i = 0; i < AREA; i++) {
                const int a = k.isEmpty() ? 0 : quint8(k[i]), b = w.isEmpty() ? 0 : quint8(w[i]);
                m_ink += b > 24;
                m_gone += b - a > 24;
                m_extra += a - b > 48;
            }
            m_kept.insert(key, k);
            m_whole.insert(key, w);
        }
        if (!any() || loose()) return;
        for (qint64 key : qAsConst(keys)) {
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) build(tileKey(tileCol(key) + dx, tileRow(key) + dy));
            }
        }
        m_kept.clear();
        m_whole.clear();
    }
    /// a borracha tirou alguma coisa
    bool any() const { return m_gone > 4; }
    /// o pincel sorteia: pintar de novo dá outro desenho, e não dá para comparar
    bool loose() const { return m_extra * 50 > m_ink; }

    /// quanto fica no ponto p (0 a 1)
    qreal at(const QPointF &p) const
    {
        const qreal x = p.x() - 0.5, y = p.y() - 0.5;
        const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
        const qreal u = x - x0, v = y - y0;
        return ((1 - v) * ((1 - u) * value(x0, y0) + u * value(x0 + 1, y0)) + v * ((1 - u) * value(x0, y0 + 1) + u * value(x0 + 1, y0 + 1))) / 255.0;
    }

private:
    enum { PAD = 4, WIDE = TILE + 2 * PAD };
    static int pick(const QHash<qint64, QByteArray> &from, int x, int y)
    {
        const auto it = from.constFind(tileKey(x >> 6, y >> 6));
        return it == from.constEnd() || it->isEmpty() ? 0 : quint8(it->at((y & 63) * TILE + (x & 63)));
    }
    int value(int x, int y) const
    {
        const auto it = m_mask.constFind(tileKey(x >> 6, y >> 6));
        return it == m_mask.constEnd() ? 255 : quint8(it->at((y & 63) * TILE + (x & 63)));
    }
    void build(qint64 key)
    {
        if (m_mask.contains(key)) return;
        const int left = tileCol(key) * TILE - PAD, top = tileRow(key) * TILE - PAD;
        QVector<int> now(WIDE * WIDE, -1);
        bool cut = false;
        for (int y = 0; y < WIDE; y++) {
            for (int x = 0; x < WIDE; x++) {
                const int w = pick(m_whole, left + x, top + y);
                if (w <= 24) continue; // na beirada a conta não vale nada: ela copia o vizinho, logo abaixo
                const int k = pick(m_kept, left + x, top + y);
                now[y * WIDE + x] = w - k <= 8 ? 255 : k * 255 / w;
                cut |= w - k > 8;
            }
        }
        if (!cut) return; // inteiro
        for (int pass = 0; pass < PAD; pass++) {
            const QVector<int> old = now;
            for (int y = 0; y < WIDE; y++) {
                for (int x = 0; x < WIDE; x++) {
                    if (old[y * WIDE + x] >= 0) continue;
                    int sum = 0, count = 0;
                    for (int j = qMax(0, y - 1); j <= qMin(WIDE - 1, y + 1); j++) {
                        for (int i = qMax(0, x - 1); i <= qMin(WIDE - 1, x + 1); i++) {
                            if (old[j * WIDE + i] < 0) continue;
                            sum += old[j * WIDE + i];
                            count++;
                        }
                    }
                    if (count) now[y * WIDE + x] = sum / count;
                }
            }
        }
        QByteArray out(AREA, char(0xff));
        for (int y = 0; y < TILE; y++) {
            for (int x = 0; x < TILE; x++) {
                const int m = now[(y + PAD) * WIDE + x + PAD];
                if (m >= 0) out[y * TILE + x] = char(m);
            }
        }
        m_mask.insert(key, out);
    }

    QHash<qint64, QByteArray> m_kept, m_whole, m_mask;
    qint64 m_ink = 0, m_gone = 0, m_extra = 0;
};

/// `next` com as mordidas da borracha. `back` recebe um quadradinho e devolve uma função que leva cada
/// ponto dele de volta ao lugar que tinha na linha de antes.
template <class Back> LineSP bitten(const LineSP &next, const Bites &bites, Back back)
{
    QSharedPointer<Line> out(new Line(*next));
    const int bytes = tileBytes(*next);
    for (auto it = out->tiles.begin(); it != out->tiles.end();) {
        const int left = tileCol(it.key()) * TILE, top = tileRow(it.key()) * TILE;
        const auto place = back(QRectF(left, top, TILE, TILE));
        QByteArray data = unpacked(*it, bytes), mask(AREA, char(0xff));
        const int size = out->pixels ? int(out->pixels->pixelSize()) : 1;
        bool touched = false;
        for (int y = 0; y < TILE; y++) {
            for (int x = 0; x < TILE; x++) {
                const quint8 *px = reinterpret_cast<const quint8*>(data.constData()) + (y * TILE + x) * size;
                if (!(out->pixels ? out->pixels->opacityU8(px) : *px)) continue;
                const qreal m = bites.at(place(QPointF(left + x + 0.5, top + y + 0.5)));
                if (m >= 0.999) continue;
                mask[y * TILE + x] = char(qRound(m * 255));
                touched = true;
            }
        }
        if (touched) {
            if (out->pixels) {
                out->pixels->applyAlphaU8Mask(reinterpret_cast<quint8*>(data.data()), reinterpret_cast<const quint8*>(mask.constData()), AREA);
            } else {
                for (int i = 0; i < AREA; i++) data[i] = char(quint8(data[i]) * quint8(mask[i]) / 255);
            }
            *it = packed(reinterpret_cast<const quint8*>(data.constData()), bytes);
        }
        if (it->isEmpty()) it = out->tiles.erase(it);
        else ++it;
    }
    return out;
}

/// ainda está como saiu do pincel, sem precisar pintar de novo para saber
bool untouched(const Line &line) { return line.seal && line.seal == sealOf(line); }

/// A linha pintada de novo depois da transformação, com as mordidas da borracha. `loose`: o pincel
/// sorteia, então ela sai com outros grãos (e sem as mordidas). Nulo se não deu para pintar.
LineSP remadeLine(const Line &from, const QTransform &t, bool *loose = nullptr)
{
    const LineSP next = redrawn(from, mapped(from.path, t));
    if (!next) return LineSP();
    if (!loose && untouched(from)) return next;
    const LineSP whole = redrawn(from, from.path);
    if (!whole) return LineSP();
    const Bites bites(from, *whole);
    if (loose) *loose = bites.loose();
    bool ok = false;
    const QTransform back = t.inverted(&ok);
    if (!ok || !bites.any() || bites.loose()) return next;
    return bitten(next, bites, [&back](const QRectF &) { return [&back](const QPointF &p) { return back.map(p); }; });
}

QHash<qint64, QByteArray> tilesFrom(KisPaintDeviceSP pixels, KisPaintDeviceSP which, const QPoint &offset)
{
    QHash<qint64, QByteArray> out;
    const QRect area = (which ? which->extent() : pixels->extent()).translated(-offset);
    if (area.isEmpty()) return out;
    const int size = int(pixels->pixelSize());
    for (int row = area.top() >> 6; row <= area.bottom() >> 6; row++) {
        for (int col = area.left() >> 6; col <= area.right() >> 6; col++) {
            const QRect rect = QRect(col * TILE, row * TILE, TILE, TILE).translated(offset);
            QByteArray data(AREA * size, '\0');
            pixels->readBytes(reinterpret_cast<quint8*>(data.data()), rect);
            if (which) {
                QByteArray mark(AREA, '\0');
                which->readBytes(reinterpret_cast<quint8*>(mark.data()), rect);
                for (char &m : mark) m = quint8(m) >= 128 ? char(0xff) : '\0';
                if (std::all_of(mark.constBegin(), mark.constEnd(), [](char m) { return !m; })) continue;
                data += mark;
            }
            const QByteArray p = packed(reinterpret_cast<const quint8*>(data.constData()), data.size());
            if (!p.isEmpty()) out.insert(tileKey(col, row), p);
        }
    }
    return out;
}

/// a imagem da linha esticada como uma camada comum; `pixels` transforma uma imagem que está em `offset`
LineSP resampled(const Line &from, const QTransform &local, const QPoint &offset, const std::function<void(KisPaintDeviceSP)> &pixels)
{
    const KoColorSpace *alpha = KoColorSpaceRegistry::instance()->alpha8(), *cs = from.pixels ? from.pixels : alpha;
    const int points = AREA * int(cs->pixelSize());
    KisPaintDeviceSP image = new KisPaintDevice(cs), which = from.kind == Line::Patch ? new KisPaintDevice(alpha) : nullptr;
    for (auto it = from.tiles.constBegin(); it != from.tiles.constEnd(); ++it) {
        const QByteArray data = unpacked(*it, tileBytes(from));
        const QRect rect = QRect(tileCol(it.key()) * TILE, tileRow(it.key()) * TILE, TILE, TILE).translated(offset);
        image->writeBytes(reinterpret_cast<const quint8*>(data.constData()), rect);
        if (which) which->writeBytes(reinterpret_cast<const quint8*>(data.constData()) + points, rect);
    }
    pixels(image);
    if (which) pixels(which);
    QSharedPointer<Line> to(new Line(from));
    to->tiles = tilesFrom(image, which, offset);
    to->path = mapped(from.path, local);
    to->prepare();
    return to;
}

QVector<LineSP> reshaped(const QVector<ReshapeSP> &lines)
{
    QVector<LineSP> out(lines.size());
    parallel(lines.size(), [&](int i) {
        Reshape &r = *lines[i];
        if (!r.checked) {
            r.checked = true;
            if (!untouched(*r.from)) {
                if (const LineSP whole = redrawn(*r.from, r.from->path)) {
                    const QSharedPointer<const Bites> bites(new Bites(*r.from, *whole));
                    if (bites->any() && !bites->loose()) r.bites = bites;
                }
            }
        }
        const LineSP next = redrawn(*r.from, r.path);
        if (!next || !r.bites || r.base.nodes.size() != r.path.nodes.size()) {
            out[i] = next;
            return;
        }
        const Counterpart counterpart(r.path, r.base);
        out[i] = bitten(next, *r.bites, [&counterpart](const QRectF &tile) {
            const QVector<int> among = counterpart.around(tile);
            return [&counterpart, among](const QPointF &p) { return counterpart.back(p, among); };
        });
    });
    return out;
}

QVector<LineSP> remade(const QVector<LineSP> &lines, const QTransform &t)
{
    QVector<LineSP> out(lines.size());
    parallel(lines.size(), [&](int i) {
        const Line &from = *lines[i];
        if (from.editable()) out[i] = remadeLine(from, t);
        if (!out[i]) {
            out[i] = resampled(from, t, QPoint(), [&t](KisPaintDeviceSP image) {
                KisPerspectiveTransformWorker(image, t, false, nullptr).run();
            });
        }
    });
    return out;
}

// ---------------------------------------------------------------------------
// A imagem inteira girou, espelhou ou mudou de tamanho. Meia volta, um quarto de volta e espelho só
// trocam os pontos de lugar, e cada linha leva a própria imagem junto. No resto, ela é pintada de novo.
// Pincel que sorteia ou com textura de papel vai esticado: pintado de novo, mudaria de cara.
// ---------------------------------------------------------------------------
bool transformLayer(KisNode *layer, const QTransform &t, const std::function<void(KisPaintDeviceSP)> &pixels, KisUndoAdapter *undo)
{
    KisNodeSP node(layer);
    if (!isLineLayer(node) || node->isAnimated()) return false;
    KisPaintDeviceSP dev = node->paintDevice();
    const StateSP before = stateOf(node), now = synced(node);
    const QPoint offset(dev->x(), dev->y());
    const QTransform local = QTransform::fromTranslate(offset.x(), offset.y()) * t * QTransform::fromTranslate(-offset.x(), -offset.y());
    const auto whole = [](qreal v) { return qAbs(v - std::round(v)) < 1e-6 && qAbs(v) < 1.5; };
    const bool exact = whole(t.m11()) && whole(t.m12()) && whole(t.m21()) && whole(t.m22());

    QVector<LineSP> moved(now->items.size());
    parallel(moved.size(), [&](int i) {
        const Line &from = *now->items[i];
        if (!exact && from.editable()) {
            const KisPaintOpPresetSP brush = presetOf(from.pen);
            bool loose = false;
            if (brush && !brush->settings()->getBool("Texture/Pattern/Enabled", false)) moved[i] = remadeLine(from, local, &loose);
            if (loose) moved[i] = LineSP();
        }
        if (!moved[i]) moved[i] = resampled(from, local, offset, pixels);
    });
    QSharedPointer<State> next(new State());
    for (const LineSP &l : qAsConst(moved)) if (!l->tiles.isEmpty()) next->items << l;

    KisTransaction transaction(dev);
    dev->clear();
    QSet<qint64> keys;
    for (const LineSP &l : qAsConst(next->items)) {
        for (auto it = l->tiles.constBegin(); it != l->tiles.constEnd(); ++it) keys.insert(it.key());
    }
    compose(*next, dev, QVector<qint64>(keys.constBegin(), keys.constEnd()));
    transaction.commit(undo);
    undo->addCommand(new StateCommand(node, before, next));
    remember(node, next, sharedCopy(dev));
    return true;
}

// "Mesclar com a de baixo": as linhas das duas, na mesma ordem. Se a soma não der exatamente o que o
// Krita pintou, a próxima conferência acerta a diferença.
void mergeLayers(KisNode *to, KisNode *below, KisNode *above)
{
    const auto plain = [](KisNode *n) { return n->opacity() == OPACITY_OPAQUE_U8 && n->compositeOpId() == COMPOSITE_OVER && !n->firstChild(); };
    QVector<KisNode*> from{below};
    if (above) from << above;
    QSharedPointer<State> all(new State());
    const QPoint offset(to->paintDevice()->x(), to->paintDevice()->y());
    for (KisNode *n : from) {
        if (!isLineLayer(n) || n->isAnimated() || !plain(n)) return;
        const QPoint delta = QPoint(n->paintDevice()->x(), n->paintDevice()->y()) - offset;
        const StateSP state = synced(n);
        for (const LineSP &l : state->items) {
            QSharedPointer<Line> own(new Line(delta.isNull() ? *l : *shifted(*l, delta)));
            own->id = newLineId(); // uma camada duplicada tem os mesmos números da original
            all->items << own;
        }
    }
    makeLineLayer(to, all);
}

LineSP lineById(const StateSP &state, quint64 id)
{
    if (state) for (const LineSP &l : state->items) if (l->id == id) return l;
    return LineSP();
}

StateSP replaced(const StateSP &state, const QHash<quint64, QVector<LineSP>> &lines, const QVector<LineSP> &extra)
{
    QSharedPointer<State> out(new State());
    for (const LineSP &l : state->items) {
        const auto it = lines.constFind(l->id);
        if (it == lines.constEnd()) out->items << l;
        else out->items += *it;
    }
    out->items += extra;
    return out;
}

// ---------------------------------------------------------------------------
// Correção em andamento
// ---------------------------------------------------------------------------
class EditStroke : public KisRunnableBasedStrokeStrategy
{
public:
    struct Step : KisStrokeJobData {
        explicit Step(const EditStep &s) : KisStrokeJobData(SEQUENTIAL), step(s) {}
        EditStep step;
    };

    EditStroke(KisNodeSP node, KisPostExecutionUndoAdapter *undo, const KUndo2MagicString &name)
        : KisRunnableBasedStrokeStrategy(QLatin1String("NANQUIM_LINE_EDIT"), name), m_node(node), m_undo(undo)
    {
        enableJob(JOB_INIT);
        enableJob(JOB_FINISH);
        enableJob(JOB_CANCEL, true, KisStrokeJobData::SEQUENTIAL, KisStrokeJobData::EXCLUSIVE);
        enableJob(JOB_DOSTROKE);
    }
    void initStrokeCallback() override { m_edit.reset(new LiveEdit(m_node)); }
    void doStrokeCallback(KisStrokeJobData *data) override
    {
        if (Step *s = dynamic_cast<Step*>(data)) {
            if (!m_start) m_start = m_edit->now(); // já conferido com a página
            m_edit->show(s->step(m_start, m_edit->now()));
        } else {
            KisRunnableBasedStrokeStrategy::doStrokeCallback(data);
        }
    }
    void finishStrokeCallback() override
    {
        if (m_edit) m_edit->commit(m_undo, name());
        m_edit.reset();
    }
    void cancelStrokeCallback() override
    {
        if (m_edit) m_edit->revert();
        m_edit.reset();
    }

private:
    KisNodeSP m_node;
    KisPostExecutionUndoAdapter *m_undo;
    QScopedPointer<LiveEdit> m_edit;
    StateSP m_start;
};

KisStrokeStrategy *newEdit(KisNodeSP node, KisPostExecutionUndoAdapter *undo, const KUndo2MagicString &name)
{
    return new EditStroke(node, undo, name);
}

KisStrokeJobData *newEditStep(const EditStep &step) { return new EditStroke::Step(step); }

// ---------------------------------------------------------------------------
// No arquivo
// ---------------------------------------------------------------------------
const quint32 MAGIC = 0x4e515431; // NQT1

/// colunas de inteiros, byte a byte: os números vizinhos se parecem e o zlib aproveita
QByteArray packPath(const Path &path)
{
    const int n = path.nodes.size(), fields = 15;
    QVector<qint32> v(n * fields);
    qint32 last[fields] = {0};
    for (int i = 0; i < n; i++) {
        const Node &x = path.nodes[i];
        const double raw[fields] = {x.p.x() * 64, x.p.y() * 64, x.in.x() * 64, x.in.y() * 64, x.out.x() * 64, x.out.y() * 64,
                                    x.pressure * 32767.0, x.xTilt * 64.0, x.yTilt * 64.0, x.rotation * 64.0, x.tangential * 32767.0,
                                    x.speed * 256.0, x.time * 16, x.width * 4096.0, x.r * 256.0};
        for (int f = 0; f < fields; f++) {
            const qint32 q = qint32(qBound(-2.0e9, std::round(raw[f]), 2.0e9));
            v[f * n + i] = q - last[f];
            last[f] = q;
        }
    }
    QByteArray bytes(v.size() * 4, '\0');
    for (int i = 0; i < v.size(); i++) {
        const quint32 z = (quint32(v[i]) << 1) ^ quint32(v[i] >> 31);
        for (int b = 0; b < 4; b++) bytes[b * v.size() + i] = char(z >> (8 * b));
    }
    return qCompress(bytes, 6);
}

Path unpackPath(const QByteArray &data, int n)
{
    Path out;
    const int fields = 15;
    const QByteArray bytes = qUncompress(data);
    if (n < 0 || n > 4000000 || bytes.size() != n * fields * 4) return out;
    const int total = n * fields;
    out.nodes.resize(n);
    qint32 last[fields] = {0};
    for (int i = 0; i < n; i++) {
        double q[fields];
        for (int f = 0; f < fields; f++) {
            const int at = f * n + i;
            quint32 z = 0;
            for (int b = 0; b < 4; b++) z |= quint32(quint8(bytes[b * total + at])) << (8 * b);
            last[f] += qint32(z >> 1) ^ -qint32(z & 1);
            q[f] = last[f];
        }
        Node &x = out.nodes[i];
        x.p = QPointF(q[0], q[1]) / 64;
        x.in = QPointF(q[2], q[3]) / 64;
        x.out = QPointF(q[4], q[5]) / 64;
        x.pressure = float(q[6] / 32767);
        x.xTilt = float(q[7] / 64);
        x.yTilt = float(q[8] / 64);
        x.rotation = float(q[9] / 64);
        x.tangential = float(q[10] / 32767);
        x.speed = float(q[11] / 256);
        x.time = q[12] / 16;
        x.width = float(q[13] / 4096);
        x.r = float(q[14] / 256);
    }
    return out;
}

QByteArray written(const QVector<QPair<QUuid, StateSP>> &layers)
{
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_5_12);
    out << MAGIC << quint32(layers.size());
    QVector<PenSP> allPens;
    QHash<const Pen*, int> penIndex;
    QStringList colors;
    QHash<QString, int> colorIndex;
    const auto colorId = [&](const KoColor &c) {
        const QString xml = c.toXML();
        const auto it = colorIndex.constFind(xml);
        if (it != colorIndex.constEnd()) return *it;
        colors << xml;
        colorIndex.insert(xml, colors.size() - 1);
        return colors.size() - 1;
    };
    QByteArray body;
    QDataStream b(&body, QIODevice::WriteOnly);
    b.setVersion(QDataStream::Qt_5_12);
    // a cor quase sempre é a mesma da linha anterior; escrever o XML dela é o que mais pesa
    KoColor lastColor, lastBack;
    int lastColorId = -1, lastBackId = -1;
    for (const auto &layer : layers) {
        b << layer.first << quint32(layer.second->items.size());
        for (const LineSP &l : layer.second->items) {
            int pen = -1;
            if (l->pen) {
                const auto it = penIndex.constFind(l->pen.data());
                pen = it != penIndex.constEnd() ? *it : allPens.size();
                if (pen == allPens.size()) {
                    allPens << l->pen;
                    penIndex.insert(l->pen.data(), pen);
                }
            }
            if (lastColorId < 0 || !(lastColor == l->color)) {
                lastColor = l->color;
                lastColorId = colorId(l->color);
            }
            if (lastBackId < 0 || !(lastBack == l->back)) {
                lastBack = l->back;
                lastBackId = colorId(l->back);
            }
            b << quint8(l->kind) << qint32(pen) << qint32(lastColorId) << qint32(lastBackId) << l->op << l->opacity << l->flags;
            const bool pixels = l->pixels;
            b << pixels;
            if (pixels) {
                b << l->pixels->colorModelId().id() << l->pixels->colorDepthId().id()
                  << (l->pixels->profile() ? l->pixels->profile()->name() : QString());
            }
            b << l->path.shape << l->path.filled << qint32(l->path.nodes.size()) << packPath(l->path);
            b << quint32(l->tiles.size());
            for (auto it = l->tiles.constBegin(); it != l->tiles.constEnd(); ++it) b << it.key() << *it;
        }
    }
    out << quint32(allPens.size());
    for (const PenSP &p : qAsConst(allPens)) out << p->id << p->xml << p->name << double(p->size);
    out << colors;
    out.writeRawData(body.constData(), body.size());
    return bytes;
}

QVector<QPair<QUuid, StateSP>> readBack(const QByteArray &bytes)
{
    QVector<QPair<QUuid, StateSP>> layers;
    QDataStream in(bytes);
    in.setVersion(QDataStream::Qt_5_12);
    quint32 magic = 0, count = 0, penCount = 0;
    in >> magic >> count >> penCount;
    if (magic != MAGIC || count > 10000 || penCount > 1000000) return layers;
    QVector<PenSP> list;
    for (quint32 i = 0; i < penCount && in.status() == QDataStream::Ok; i++) {
        QSharedPointer<Pen> p(new Pen());
        double size = 0;
        in >> p->id >> p->xml >> p->name >> size;
        p->size = size;
        QMutexLocker lock(&penMutex());
        PenSP known = pens().value(p->id).toStrongRef();
        if (!known) {
            known = p;
            pens().insert(p->id, known);
        }
        list << known;
    }
    QStringList colorXml;
    in >> colorXml;
    QVector<KoColor> colors;
    for (const QString &xml : qAsConst(colorXml)) colors << KoColor::fromXML(xml);
    for (quint32 i = 0; i < count && in.status() == QDataStream::Ok; i++) {
        QUuid id;
        quint32 items = 0;
        in >> id >> items;
        QSharedPointer<State> state(new State());
        for (quint32 k = 0; k < items; k++) {
            QSharedPointer<Line> l(new Line());
            quint8 kind = 0;
            qint32 pen = -1, color = -1, back = -1, nodes = 0;
            bool pixels = false;
            QByteArray path;
            quint32 tiles = 0;
            in >> kind >> pen >> color >> back >> l->op >> l->opacity >> l->flags >> pixels;
            if (pixels) {
                QString model, depth, profile;
                in >> model >> depth >> profile;
                l->pixels = KoColorSpaceRegistry::instance()->colorSpace(model, depth, profile);
            }
            bool shape = false, filled = false;
            in >> shape >> filled >> nodes >> path >> tiles;
            if (in.status() != QDataStream::Ok) return QVector<QPair<QUuid, StateSP>>();
            l->kind = Line::Kind(kind);
            l->pen = list.value(pen);
            l->color = colors.value(color);
            l->back = colors.value(back);
            l->path = unpackPath(path, nodes);
            l->path.shape = shape;
            l->path.filled = filled;
            for (quint32 t = 0; t < tiles && in.status() == QDataStream::Ok; t++) {
                qint64 key = 0;
                QByteArray data;
                in >> key >> data;
                l->tiles.insert(key, data);
            }
            if (in.status() != QDataStream::Ok) return QVector<QPair<QUuid, StateSP>>();
            if (pixels && !l->pixels) continue; // cor que este aparelho não conhece: a imagem da camada tem o desenho
            l->id = newLineId();
            state->items << l;
        }
        QVector<QSharedPointer<Line>> raw;
        for (const LineSP &l : qAsConst(state->items)) raw << qSharedPointerConstCast<Line>(l);
        parallel(raw.size(), [&](int k) { raw[k]->prepare(); });
        layers << qMakePair(id, StateSP(state));
    }
    return layers;
}

/// A anotação da imagem só é montada quando o Krita copia a imagem para salvar.
// O que foi para o arquivo: as linhas como estavam na hora de salvar. Os bytes só são montados quando
// quem salva pede, numa linha própria; a tela não espera por isso no salvamento automático.
class Snapshot : public KisAnnotation
{
public:
    using Layers = QVector<QPair<QUuid, StateSP>>;
    explicit Snapshot(const Layers &layers)
        : KisAnnotation(ARCHIVE, QStringLiteral("Linhas das camadas de traço"), QByteArray()), m_layers(layers) {}
    KisAnnotation *clone() const override { return new Snapshot(m_layers); }
    const QByteArray &annotation() const override
    {
        QMutexLocker lock(&m_mutex);
        if (m_bytes.isEmpty() && !m_layers.isEmpty()) m_bytes = written(m_layers);
        return m_bytes;
    }

private:
    const Layers m_layers;
    mutable QMutex m_mutex;
    mutable QByteArray m_bytes;
};

class Archive : public KisAnnotation
{
public:
    explicit Archive(KisImageSP image) : KisAnnotation(ARCHIVE, QStringLiteral("Linhas das camadas de traço"), QByteArray()), m_image(image) {}

    KisAnnotation *clone() const override
    {
        Snapshot::Layers layers;
        if (KisImageSP image = m_image.isValid() ? m_image.toStrongRef() : KisImageSP()) {
            KisLayerUtils::recursiveApplyNodes(KisNodeSP(image->root()), [&](KisNodeSP node) {
                if (isLineLayer(node)) layers << qMakePair(node->uuid(), stateOf(node));
            });
        }
        return new Snapshot(layers);
    }

private:
    KisImageWSP m_image;
};

/// as páginas abertas que têm camada de traço
QVector<KisImageWSP> &openImages()
{
    static QVector<KisImageWSP> s_images;
    return s_images;
}

/// Um comando vai transformar uma imagem. Ele trabalha em outra linha, onde não dá para montar pincéis.
void prepareImages()
{
    if (QThread::currentThread() != qApp->thread()) return;
    for (const KisImageWSP &weak : qAsConst(openImages())) {
        if (KisImageSP image = weak.toStrongRef()) {
            KisLayerUtils::recursiveApplyNodes(KisNodeSP(image->root()), [](KisNodeSP node) { if (isLineLayer(node)) prepareBrushes(stateOf(node)); });
        }
    }
}

void attach(KisImageSP image)
{
    if (!image) return;
    KisAnnotationSP saved = image->annotation(ARCHIVE);
    if (saved && dynamic_cast<Archive*>(saved.data())) return;
    if (saved) {
        const auto layers = readBack(saved->annotation());
        for (const auto &layer : layers) {
            KisNodeSP node = KisLayerUtils::findNodeByUuid(image->root(), layer.first);
            if (node && node->inherits("KisPaintLayer") && !stateOf(node)) makeLineLayer(node, layer.second);
        }
        if (layers.isEmpty() && !saved->annotation().isEmpty()) return; // versão mais nova: não estraga
    } else {
        bool any = false;
        KisLayerUtils::recursiveApplyNodes(KisNodeSP(image->root()), [&](KisNodeSP node) { any |= isLineLayer(node); });
        if (!any) return;
    }
    KisAnnotationSP archive = new Archive(image);
    const auto at = std::find(image->beginAnnotations(), image->endAnnotations(), saved);
    if (saved && at != image->endAnnotations()) *at = archive; // addAnnotation daria a página como alterada só por abrir
    else image->addAnnotation(archive);
    QVector<KisImageWSP> &open = openImages();
    open.erase(std::remove_if(open.begin(), open.end(), [](const KisImageWSP &i) { return !i.isValid(); }), open.end());
    open << KisImageWSP(image);
    Workshop::instance(); // nasce aqui, na linha da tela
    NanquimLinesHook::transform = transformLayer;
    NanquimLinesHook::prepare = prepareImages;
    NanquimLinesHook::merge = mergeLayers;
}

} // namespace NanquimLine
