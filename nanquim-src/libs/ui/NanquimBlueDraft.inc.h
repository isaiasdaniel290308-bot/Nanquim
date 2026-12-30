/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Rascunho azul: a camada aparece em azul claro enquanto se passa a tinta por cima. É uma máscara
// de filtro na própria camada: o desenho não muda, o que se rabiscar depois também sai azul, e tirar
// a máscara traz as cores de volta. A exportação pula a camada (renderPage).
// ---------------------------------------------------------------------------
const char *const BLUE_FILTER = "nanquimazul";

class NanquimBlueFilter : public KisFilter
{
public:
    NanquimBlueFilter()
        : KisFilter(KoID(QLatin1String(BLUE_FILTER), i18n("Rascunho azul")), FiltersCategoryColorId, i18n("Rascunho azul (Nanquim)"))
    {
        setColorSpaceIndependence(FULLY_INDEPENDENT);
        setSupportsPainting(false);
        setSupportsAdjustmentLayers(true);
        setSupportsThreading(true);
        setSupportsLevelOfDetail(true);
        setShowConfigurationWidget(false);
    }

    void processImpl(KisPaintDeviceSP device, const QRect &rect, const KisFilterConfigurationSP config, KoUpdater *) const override
    {
        // desenho em papel branco (foto, escaneado): o papel some e fica só o traço
        const bool paper = config && config->getBool(QStringLiteral("papel"), false);
        const bool keep = config && config->getBool(QStringLiteral("fundo"), false); // nada embaixo: o papel fica, branco
        QImage page = device->convertToQImage(nullptr, rect).convertToFormat(QImage::Format_ARGB32);
        if (page.isNull()) return;
        for (int y = 0; y < page.height(); ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(page.scanLine(y));
            for (int x = 0; x < page.width(); ++x) {
                const int a = qAlpha(row[x]);
                if (!a) continue;
                const int light = (qRed(row[x]) * 77 + qGreen(row[x]) * 150 + qBlue(row[x]) * 29) >> 8;
                if (paper) {
                    const int ink = qMin(255, (255 - light) * 294 / 256) * a / 255;
                    row[x] = inkOnPaper(qRgb(0x3a, 0x84, 0xd8), ink > 3 ? ink : 0, keep ? a : 0);
                } else { // o traço claro vira um azul mais claro, sem sumir
                    row[x] = qRgba(0x3a + 95 * light / 255, 0x84 + 72 * light / 255, 0xd8 + 26 * light / 255, a);
                }
            }
        }
        device->convertFromQImage(page, nullptr, rect.x(), rect.y());
    }
};

KisNodeSP blueMaskOf(KisNodeSP node)
{
    const auto is = [](KisNodeSP n) { return n && n->inherits("KisFilterMask") && filterOf(n) && filterOf(n)->name() == QLatin1String(BLUE_FILTER); };
    if (is(node)) return node;
    for (KisNodeSP n = node && node->inherits("KisLayer") ? node->firstChild() : KisNodeSP(); n; n = n->nextSibling()) {
        if (is(n)) return n;
    }
    return KisNodeSP();
}

bool isBlueDraft(KisNodeSP layer)
{
    const KisNodeSP mask = blueMaskOf(layer);
    return mask && mask->visible();
}

// a camada é quase toda clara e opaca?
bool onWhitePaper(KisPaintDeviceSP device, const QRect &bounds)
{
    const QImage look = device->createThumbnailUncached(64, 64, bounds).convertToFormat(QImage::Format_ARGB32);
    int opaque = 0, bright = 0;
    for (int y = 0; y < look.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(look.constScanLine(y));
        for (int x = 0; x < look.width(); ++x) {
            if (qAlpha(row[x]) < 236) continue;
            ++opaque;
            if (qGray(row[x]) > 225) ++bright;
        }
    }
    const int all = look.width() * look.height();
    return all > 0 && opaque * 100 / all > 85 && bright * 100 / all > 55;
}

// Um toque liga, outro desliga
void toggleBlueDraft(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    KisViewManager *vm = mw ? mw->viewManager() : nullptr;
    if (!view || !view->image() || !vm) return;
    KisImageSP image = view->image();
    KisNodeSP active = vm->activeNode();
    KisNodeCommandsAdapter adapter(vm);
    if (KisNodeSP mask = blueMaskOf(active)) {
        adapter.beginMacro(kundo2_i18n("Tirar o rascunho azul"));
        // ao desfazer, o Krita escolheria a máscara, e o próximo traço cairia nela
        KisNodeSP layer = mask->parent();
        adapter.addExtraCommand(new KisLayerUtils::KeepNodesSelectedCommand({layer}, {layer}, layer, layer, image, false));
        adapter.removeNode(mask);
        adapter.endMacro();
        showToast(mw, i18n("Cores de volta"));
        return;
    }
    while (active && !active->inherits("KisLayer")) active = active->parent();
    const QRect bounds = active && active->projection() ? active->projection()->extent() & image->bounds() : QRect();
    if (bounds.isEmpty() || !active->parent()) {
        showToast(mw, i18n("Esta camada está vazia. Escolha a camada do rascunho."));
        return;
    }
    KisFilterSP filter = KisFilterRegistry::instance()->value(QLatin1String(BLUE_FILTER));
    if (!filter) return;
    KisFilterConfigurationSP c = filter->defaultConfiguration(KisGlobalResourcesInterface::instance());
    c->setProperty(QStringLiteral("papel"), onWhitePaper(active->projection(), bounds));
    c->setProperty(QStringLiteral("fundo"), lowestOnPage(active));
    KisFilterMaskSP mask = new KisFilterMask(image, i18n("Rascunho azul"));
    mask->initSelection(qobject_cast<KisLayer*>(active.data()));
    mask->setFilter(c->cloneWithResourcesSnapshot(KisGlobalResourcesInterface::instance()));
    adapter.beginMacro(kundo2_i18n("Rascunho azul"));
    adapter.addNode(mask, active, active->lastChild(), QUIET_ADD);
    adapter.endMacro();
    showToast(mw, i18n("Camada em azul. Ela fica de fora da imagem exportada."));
}

LiveLayerKind blueDraftKind()
{
    return LiveLayerKind{i18n("Tirar o azul"), i18n("Voltar às cores do desenho e deixar a camada sair na exportação"),
        [](KisMainWindow *, KisNodeSP node) { return bool(blueMaskOf(node)); },
        [](KisMainWindow *mw, KisNodeSP) { toggleBlueDraft(mw); },
        [](KisMainWindow *) {}};
}
