/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Contorno que segue o desenho: o estilo "Traço" da camada, que o Krita refaz a cada pincelada.
// Vale para pintura, texto, balão, onomatopeia e grupo. Abre igual no Krita comum, e no Photoshop
// continua editável como efeito da camada.
// ---------------------------------------------------------------------------
struct Outline {
    enum Side { Outside = 0, Middle, Inside };
    int size = 8;
    int side = Outside;
    QColor ink = QColor(Qt::white);
};

KisPSDLayerStyleSP styleOf(KisNodeSP node)
{
    KisLayer *layer = node ? qobject_cast<KisLayer*>(node.data()) : nullptr;
    return layer ? layer->layerStyle() : KisPSDLayerStyleSP();
}

bool hasOutline(KisNodeSP node)
{
    KisPSDLayerStyleSP style = styleOf(node);
    return style && style->isEnabled() && style->stroke()->effectEnabled();
}

KisPSDLayerStyleSP frozenStyle(KisPSDLayerStyleSP style, KisViewManager *vm)
{
    return style->cloneWithResourcesSnapshot(KisGlobalResourcesInterface::instance(),
                                             vm->canvasBase()->resourceManager()->canvasResourcesInterface());
}

KisPSDLayerStyleSP styleWith(KisNodeSP node, const Outline &o, KisViewManager *vm)
{
    KisPSDLayerStyleSP old = styleOf(node);
    KisPSDLayerStyleSP style = old ? old->clone().dynamicCast<KisPSDLayerStyle>()
                                   : KisPSDLayerStyleSP(new KisPSDLayerStyle(QString(), KisGlobalResourcesInterface::instance()));
    style->setUuid(QUuid::createUuid()); // com o mesmo número, o arquivo guardaria só um dos estilos
    style->setEnabled(true);
    psd_layer_effects_stroke *s = style->stroke();
    s->setEffectEnabled(true);
    s->setFillType(psd_fill_solid_color);
    s->setSize(o.size);
    s->setPosition(o.side == Outline::Outside ? psd_stroke_outside : o.side == Outline::Inside ? psd_stroke_inside : psd_stroke_center);
    s->setColor(KoColor(o.ink, KoColorSpaceRegistry::instance()->rgb8()));
    s->setOpacity(100);
    s->setBlendMode(COMPOSITE_OVER);
    return frozenStyle(style, vm);
}

class NanquimStyleCommand : public KisSetLayerStyleCommand
{
public:
    NanquimStyleCommand(KisLayerSP layer, KisPSDLayerStyleSP before, KisPSDLayerStyleSP after, const KUndo2MagicString &text)
        : KisSetLayerStyleCommand(layer, before, after), m_layer(layer)
    {
        setText(text);
    }
    void redo() override { KisSetLayerStyleCommand::redo(); tell(); }
    void undo() override { KisSetLayerStyleCommand::undo(); tell(); }

private:
    void tell()
    {
        if (KisImageSP image = m_layer->image()) image->signalRouter()->emitNodeChanged(m_layer); // o "fx" na lista de camadas
        layerRestored(m_layer->uuid());
    }
    KisLayerSP m_layer;
};

void changeStyle(KisImageSP image, KisNodeSP node, KisPSDLayerStyleSP after, const KUndo2MagicString &text)
{
    KUndo2CommandSP cmd(new NanquimStyleCommand(qobject_cast<KisLayer*>(node.data()), styleOf(node), after, text));
    cmd->redo();
    image->postExecutionUndoAdapter()->addCommand(cmd);
}

class NanquimOutlineLive : public NanquimLayerFloat
{
public:
    explicit NanquimOutlineLive(KisMainWindow *mw)
        : NanquimLayerFloat(mw, QStringLiteral("nqOutlineLive"), i18n("Contorno"), i18n("Fechar; o contorno continua na camada"))
    {
        m_sides = chips({i18n("Por fora"), i18n("No meio"), i18n("Por dentro")});
        bind(m_sides, &m_outline, &Outline::side);
        m_size = row(i18n("Espessura"), 1, 60, i18n(" px"), &m_outline, &Outline::size);
        m_inks = inks(&m_outline.ink);
        QPushButton *off = nqButton(i18n("Tirar contorno"), m_body);
        m_lay->addWidget(off);
        QObject::connect(off, &QPushButton::clicked, this, [this]() { remove(); });
    }

    static KisNodeSP find(KisNodeSP node)
    {
        while (node && !node->inherits("KisLayer")) node = node->parent(); // máscara escolhida: vale a camada dela
        return hasOutline(node) ? node : KisNodeSP();
    }

protected:
    bool alive(KisNodeSP n) const override { return hasOutline(n); }
    void reload() override
    {
        const psd_layer_effects_stroke *s = styleOf(node())->stroke();
        m_outline.size = s->size();
        m_outline.side = s->position() == psd_stroke_outside ? Outline::Outside : s->position() == psd_stroke_inside ? Outline::Inside : Outline::Middle;
        m_outline.ink = s->color().toQColor();
        m_size.put(m_outline.size);
        check(m_sides, m_outline.side);
        check(m_inks, inkId(m_outline.ink));
    }
    void begin() override { m_before = styleOf(node()); }
    void apply(KisNodeSP n) override
    {
        m_after = styleWith(n, m_outline, m_mw->viewManager());
        KisSetLayerStyleCommand::updateLayerStyle(qobject_cast<KisLayer*>(n.data()), m_after);
    }
    KUndo2Command *finish(KisNodeSP n) override
    {
        return new NanquimStyleCommand(qobject_cast<KisLayer*>(n.data()), m_before, m_after, kundo2_i18n("Mexer no contorno"));
    }
    void keep() const override
    {
        rememberSetting(QStringLiteral("contorno.espessura"), m_outline.size);
        rememberSetting(QStringLiteral("contorno.lado"), m_outline.side);
        rememberSetting(QStringLiteral("contorno.preto"), m_outline.ink == QColor(Qt::black));
    }

private:
    void remove()
    {
        commit();
        KisNodeSP n = node();
        if (!n) return;
        KisPSDLayerStyleSP after = styleOf(n)->clone().dynamicCast<KisPSDLayerStyle>();
        after->setUuid(QUuid::createUuid());
        after->stroke()->setEffectEnabled(false);
        after = after->isEmpty() ? KisPSDLayerStyleSP() : frozenStyle(after, m_mw->viewManager()); // só tinha o contorno
        changeStyle(image(), n, after, kundo2_i18n("Tirar contorno"));
    }

    Outline m_outline;
    KisPSDLayerStyleSP m_before, m_after;
    QButtonGroup *m_sides = nullptr, *m_inks = nullptr;
    Row m_size;
};

// Um toque: a camada ganha o contorno com os últimos ajustes, e a janelinha abre para mudar
void showLayerOutlineSheet(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    KisViewManager *vm = mw ? mw->viewManager() : nullptr;
    if (!view || !view->image() || !vm) return;
    KisImageSP image = view->image();
    KisNodeSP node = vm->activeNode();
    while (node && !node->inherits("KisLayer")) node = node->parent();
    if (!node || !node->parent() || !node->projection() || node->projection()->extent().isEmpty()) {
        showToast(mw, i18n("Esta camada está vazia. Escolha a camada que vai ganhar o contorno."));
        return;
    }
    if (!hasOutline(node)) {
        if (coversModel3d(node, image->bounds())) {
            showToast(mw, i18n("Esta camada cobre a página inteira, então não há borda para contornar. Escolha a do desenho."));
            return;
        }
        const KConfigGroup keep = rememberedSettings();
        Outline o;
        o.size = qBound(1, keep.readEntry("contorno.espessura", o.size), 60);
        o.side = qBound(0, keep.readEntry("contorno.lado", o.side), 2);
        o.ink = keep.readEntry("contorno.preto", false) ? QColor(Qt::black) : QColor(Qt::white);
        changeStyle(image, node, styleWith(node, o, vm), kundo2_i18n("Contorno"));
    }
    openLive<NanquimOutlineLive>(mw, node);
}
