/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Janelinha que muda uma camada (ou máscara) já aplicada. A página acompanha o controle; quando a
// pessoa para, vira um passo só do desfazer, e estes ajustes passam a ser os próximos.
// Quem herda diz como ler da camada (reload), o que guardar antes (begin), como mostrar (apply) e
// qual comando desfaz (finish). A página já está com o ajuste quando o comando entra.
// ---------------------------------------------------------------------------
class NanquimLayerFloat : public NanquimFloat
{
public:
    NanquimLayerFloat(KisMainWindow *mw, const QString &id, const QString &title, const QString &closeTip)
        : NanquimFloat(mw, id, closeTip)
    {
        m_title->setText(title);
        m_live.setSingleShot(true);
        QObject::connect(&m_live, &QTimer::timeout, this, [this]() { preview(); });
        m_done.setSingleShot(true);
        QObject::connect(&m_done, &QTimer::timeout, this, [this]() { commit(); });
    }

    KisImageSP image() const { return m_image.isValid() ? m_image.toStrongRef() : KisImageSP(); }
    bool shows(KisImageSP img) const { return img && image() == img; }
    KisNodeSP node() const
    {
        KisImageSP img = image();
        KisNodeSP n = img ? KisLayerUtils::findNodeByUuid(img->root(), m_id) : KisNodeSP();
        return n && alive(n) ? n : KisNodeSP();
    }
    QUuid id() const { return m_id; }
    bool closing() const { return m_closing; }

    void open(KisImageSP img, KisNodeSP node)
    {
        commit();
        const bool first = m_id.isNull();
        m_image = img;
        m_id = node->uuid();
        reload();
        if (first) placeFirst(QSize(320, sizeHint().height()));
        settle();
    }

    // o desfazer trouxe outro ajuste
    void restored()
    {
        m_live.stop();
        m_done.stop();
        m_changing = false;
        if (node()) reload();
        syncLiveLayers(m_mw);
    }

    virtual void shown(bool) {}

protected:
    struct Row {
        QWidget *box = nullptr;
        QSlider *bar = nullptr;
        QLabel *value = nullptr;
        QString unit;
        void put(int v) const
        {
            const QSignalBlocker block(bar);
            bar->setValue(v);
            value->setText(QString::number(v) + unit);
        }
    };

    virtual bool alive(KisNodeSP) const { return true; }
    virtual void reload() = 0;
    virtual void begin() = 0;
    virtual void apply(KisNodeSP node) = 0;
    virtual KUndo2Command *finish(KisNodeSP node) = 0;
    virtual void keep() const {}

    void changed()
    {
        if (!m_changing) begin();
        m_changing = true;
        if (!m_live.isActive()) m_live.start(30);
        m_done.start(450);
    }

    void commit()
    {
        const bool late = m_live.isActive(); // o último valor ainda não chegou à página
        const bool changing = m_changing;
        m_live.stop();
        m_done.stop();
        m_changing = false;
        KisNodeSP n = changing ? node() : KisNodeSP();
        if (!n) return;
        if (late) apply(n);
        // o ajuste já está na página: entra só no histórico. O caminho comum esperaria a página inteira
        // terminar, com a tela parada
        image()->postExecutionUndoAdapter()->addCommand(KUndo2CommandSP(finish(n)));
        keep();
    }

    void closeMe() override
    {
        commit();
        m_closing = true;
        hide();
        deleteLater();
        QPointer<KisMainWindow> guard(m_mw);
        QTimer::singleShot(0, guard.data(), [guard]() { syncLiveLayers(guard); });
    }

    // ---- peças
    QButtonGroup *chips(const QStringList &names)
    {
        QButtonGroup *g = new QButtonGroup(this);
        QHBoxLayout *l = new QHBoxLayout();
        l->setSpacing(6);
        for (int i = 0; i < names.size(); ++i) l->addWidget(nqChip(names[i], m_body, g, i), 1);
        m_lay->addLayout(l);
        return g;
    }

    template <class T> void bind(QButtonGroup *g, T *data, int T::*field)
    {
        QObject::connect(g, &QButtonGroup::idClicked, this, [this, data, field](int id) {
            data->*field = id;
            changed();
        });
    }

    template <class T> Row row(const QString &label, int low, int high, const QString &unit, T *data, int T::*field)
    {
        Row r;
        r.unit = unit;
        r.box = new QWidget(m_body);
        QHBoxLayout *l = new QHBoxLayout(r.box);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(8);
        QLabel *name = nqLabel(label, "nqSmall", r.box);
        name->setFixedWidth(74);
        r.bar = new QSlider(Qt::Horizontal, r.box);
        r.bar->setRange(low, high);
        r.bar->setProperty("nanquimSliderUnit", unit);
        r.value = nqLabel(QString(), "nqSmall", r.box);
        r.value->setFixedWidth(38);
        r.value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        l->addWidget(name);
        l->addWidget(r.bar, 1);
        l->addWidget(r.value);
        m_lay->addWidget(r.box);
        QObject::connect(r.bar, &QSlider::valueChanged, this, [this, r, data, field](int v) {
            data->*field = v;
            r.value->setText(QString::number(v) + r.unit);
            changed();
        });
        return r;
    }

    // preto, branco ou a cor que está no pincel
    QButtonGroup *inks(QColor *ink)
    {
        QButtonGroup *g = chips({i18n("Preto"), i18n("Branco"), i18n("Cor do pincel")});
        QObject::connect(g, &QButtonGroup::idClicked, this, [this, ink](int id) {
            KisViewManager *vm = m_mw->viewManager();
            *ink = id == 1 ? QColor(Qt::white)
                : id == 2 && vm && vm->canvasResourceProvider() ? vm->canvasResourceProvider()->fgColor().toQColor() : QColor(Qt::black);
            changed();
        });
        return g;
    }
    static void check(QButtonGroup *g, int id)
    {
        if (QAbstractButton *b = g->button(id)) b->setChecked(true);
    }
    static int inkId(const QColor &c) { return c == QColor(Qt::black) ? 0 : c == QColor(Qt::white) ? 1 : 2; }

private:
    // numa página grande, espera a volta anterior terminar
    void preview()
    {
        KisNodeSP n = node();
        if (!n) return;
        if (!image()->isIdle()) {
            m_live.start(40);
            return;
        }
        apply(n);
    }

    KisImageWSP m_image;
    QUuid m_id;
    QTimer m_live, m_done;
    bool m_changing = false, m_closing = false;
};

// chamado pelos comandos ao desfazer e refazer, de qualquer linha
void layerRestored(const QUuid &id)
{
    QMetaObject::invokeMethod(qApp, [id]() {
        const QVector<NanquimFloat*> all = s_floats;
        for (NanquimFloat *f : all) {
            NanquimLayerFloat *w = dynamic_cast<NanquimLayerFloat*>(f);
            if (w && w->id() == id) w->restored();
        }
    }, Qt::QueuedConnection);
}

// ajuste guardado na configuração de um filtro ou gerador
class NanquimFilterCommand : public KisChangeFilterCmd
{
public:
    NanquimFilterCommand(KisNodeSP node, KisFilterConfigurationSP before, KisFilterConfigurationSP after, const KUndo2MagicString &text)
        : KisChangeFilterCmd(node, before, after), m_id(node->uuid())
    {
        setText(text);
    }
    void redo() override { KisChangeFilterCmd::redo(); layerRestored(m_id); }
    void undo() override { KisChangeFilterCmd::undo(); layerRestored(m_id); }

private:
    QUuid m_id;
};

KisFilterConfigurationSP filterOf(KisNodeSP node)
{
    KisNodeFilterInterface *f = node ? dynamic_cast<KisNodeFilterInterface*>(node.data()) : nullptr;
    return f ? f->filter() : KisFilterConfigurationSP();
}

// ---- uma janelinha de cada tipo; T::find diz qual nó da camada escolhida é dela
template <class T> QPointer<T> &liveWindow()
{
    static QPointer<T> window;
    return window;
}

template <class T> void openLive(KisMainWindow *mw, KisNodeSP node)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    if (!view || !view->image() || !node) return;
    QPointer<T> &w = liveWindow<T>();
    if (!w || w->closing()) w = new T(mw);
    w->open(view->image(), node);
    syncLiveLayers(mw);
}

template <class T> LiveLayerKind liveKind(const QString &label, const QString &tip)
{
    return LiveLayerKind{label, tip,
        [](KisMainWindow *, KisNodeSP node) {
            KisNodeSP found = T::find(node);
            const QPointer<T> &w = liveWindow<T>();
            return found && !(w && !w->closing() && w->isVisible() && w->id() == found->uuid());
        },
        [](KisMainWindow *mw, KisNodeSP node) { openLive<T>(mw, T::find(node)); },
        [](KisMainWindow *mw) {
            T *w = liveWindow<T>();
            if (!w || w->closing()) return;
            const bool here = drawingOnScreen(mw) && w->shows(mw->activeView()->image()) && w->node();
            w->setVisible(here);
            if (here) {
                w->keepInside();
                w->raise();
            }
            w->shown(here);
        }};
}

// onde uma camada nova entra: logo acima da que está escolhida
struct LayerPlace {
    KisNodeSP parent, above;
    LayerPlace(KisViewManager *vm, KisImageSP image)
    {
        KisNodeSP active = vm->activeNode();
        while (active && !active->inherits("KisLayer")) active = active->parent();
        parent = active && active->parent() ? active->parent() : KisNodeSP(image->root());
        above = active && active->parent() ? active : parent->lastChild();
    }
};

// nada aparece embaixo desta camada? Então é ela que traz o papel
bool lowestOnPage(KisNodeSP layer)
{
    for (KisNodeSP n = layer; n; n = n->parent()) {
        for (KisNodeSP below = n->prevSibling(); below; below = below->prevSibling()) {
            if (below->inherits("KisLayer") && below->visible()) return false;
        }
    }
    return true;
}

// tinta (0 a 255) por cima de papel branco com a opacidade dada
inline QRgb inkOnPaper(QRgb color, int ink, int paper)
{
    const int below = paper * (255 - ink) / 255;
    const int all = ink + below;
    if (!all) return 0;
    const auto mix = [&](int c) { return (c * ink + 255 * below) / all; };
    return qRgba(mix(qRed(color)), mix(qGreen(color)), mix(qBlue(color)), all);
}

KisSelectionSP selectionOnPage(KisViewManager *vm, KisImageSP image)
{
    KisSelectionSP sel = vm->selection();
    if (!sel) sel = image->globalSelection();
    return sel && !sel->selectedExactRect().intersected(image->bounds()).isEmpty() ? sel : KisSelectionSP();
}
