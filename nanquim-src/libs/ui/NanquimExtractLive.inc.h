/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Extrair linha, viva: uma máscara de filtro mostra a foto ou o rascunho da camada como traço de
// nanquim, com o fundo transparente. A imagem continua embaixo; desligar o olho da máscara traz de
// volta. No Krita comum a máscara não abre e a camada aparece como era.
// A conta é a diferença de dois borrões (XDoG, Winnemöller 2012): o lado escuro de cada borda vira
// um traço só, com a grossura escolhida, e as sombras podem virar preto chapado.
// ---------------------------------------------------------------------------
const char EXTRACT_FILTER[] = "nanquimextrair";

struct Extract {
    int width = 5;   // grossura, na escala de uma página A4 em 300 DPI
    int detail = 60; // %
    int shadow = 55; // até onde o escuro vira preto, %
    int clear = 1;   // 0 deixa o papel branco embaixo do traço, 1 deixa sem fundo
    QColor ink = QColor(Qt::black);
};

qreal extractSigma(const Extract &e, const QSize &page)
{
    return qMax(0.5, 0.28 * e.width * qMin(page.width(), page.height()) / 2480.0);
}

void applyExtract(KisFilterConfigurationSP c, const Extract &e, const QSize &page)
{
    c->setProperty(QStringLiteral("grossura"), e.width);
    c->setProperty(QStringLiteral("detalhe"), e.detail);
    c->setProperty(QStringLiteral("sombras"), e.shadow);
    c->setProperty(QStringLiteral("semfundo"), e.clear);
    c->setProperty(QStringLiteral("borrao"), extractSigma(e, page));
    c->setProperty(QStringLiteral("cor"), QVariant::fromValue(KoColor(e.ink, KoColorSpaceRegistry::instance()->rgb8())));
}

Extract readExtract(const KisPropertiesConfiguration *c)
{
    Extract e;
    if (!c) return e;
    e.width = qBound(1, c->getInt(QStringLiteral("grossura"), e.width), 20);
    e.detail = qBound(0, c->getInt(QStringLiteral("detalhe"), e.detail), 100);
    e.shadow = qBound(0, c->getInt(QStringLiteral("sombras"), e.shadow), 100);
    e.clear = c->getInt(QStringLiteral("semfundo"), e.clear) ? 1 : 0;
    e.ink = c->getColor(QStringLiteral("cor"), KoColor(e.ink, KoColorSpaceRegistry::instance()->rgb8())).toQColor();
    return e;
}

// borrão gaussiano separável; três médias seguidas quando ele é largo, com custo que não cresce
class GrayBlur
{
public:
    static int reach(qreal sigma) { return qCeil(sigma * 3.0) + 2; }

    static QVector<float> blurred(const QVector<float> &in, int w, int h, qreal sigma)
    {
        QVector<float> mid(in.size()), out(in.size());
        lines(in.constData(), mid.data(), w, h, 1, w, sigma);
        lines(mid.constData(), out.data(), h, w, w, 1, sigma);
        return out;
    }

private:
    static void lines(const float *in, float *out, int length, int count, int step, int stride, qreal sigma)
    {
        QVector<float> a(length), b(length);
        QVector<float> kernel;
        const int radius = qCeil(sigma * 3.0);
        int widths[3] = {0, 0, 0};
        if (sigma < 2.0) {
            kernel.resize(2 * radius + 1);
            float sum = 0.0f;
            for (int i = -radius; i <= radius; ++i) sum += kernel[i + radius] = float(std::exp(-0.5 * i * i / (sigma * sigma)));
            for (float &k : kernel) k /= sum;
        } else { // três janelas ímpares com a mesma variância do borrão
            const int low = int(std::sqrt(4.0 * sigma * sigma + 1.0)) | 1;
            const int base = low * low > 4.0 * sigma * sigma + 1.0 ? low - 2 : low;
            const int narrow = qBound(0, qRound((12.0 * sigma * sigma - 3.0 * base * base - 12.0 * base - 9.0) / (-4.0 * base - 4.0)), 3);
            for (int i = 0; i < 3; ++i) widths[i] = i < narrow ? base : base + 2;
        }
        for (int l = 0; l < count; ++l) {
            const float *src = in + l * stride;
            float *dst = out + l * stride;
            for (int i = 0; i < length; ++i) a[i] = src[i * step];
            if (!kernel.isEmpty()) {
                for (int i = 0; i < length; ++i) {
                    float v = 0.0f;
                    for (int k = -radius; k <= radius; ++k) v += a[qBound(0, i + k, length - 1)] * kernel[k + radius];
                    b[i] = v;
                }
                a.swap(b);
            } else {
                for (int width : widths) {
                    const int r = width / 2;
                    float sum = a[0] * r;
                    for (int i = 0; i <= r; ++i) sum += a[qMin(i, length - 1)];
                    for (int i = 0; i < length; ++i) {
                        b[i] = sum / width;
                        sum += a[qMin(i + r + 1, length - 1)] - a[qMax(i - r, 0)];
                    }
                    a.swap(b);
                }
            }
            for (int i = 0; i < length; ++i) dst[i * step] = a[i];
        }
    }
};

class NanquimExtractFilter : public KisFilter
{
public:
    NanquimExtractFilter()
        : KisFilter(KoID(QLatin1String(EXTRACT_FILTER), i18n("Extrair linha")), FiltersCategoryEdgeDetectionId, i18n("Extrair linha (Nanquim)"))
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
        const Extract e = readExtract(config.data());
        const qreal sigma = sigmaOf(config, KisLodTransformScalar(device).scale(1.0));
        const int pad = padOf(sigma);
        const QRect wide = rect.adjusted(-pad, -pad, pad, pad);
        const QImage in = device->convertToQImage(nullptr, wide).convertToFormat(QImage::Format_ARGB32);
        if (in.isNull()) return;
        const int w = in.width(), h = in.height();
        // fora da página vale o pixel da beira, senão a margem da foto ganharia um traço
        const QRect page = (device->defaultBounds()->bounds() & wide).translated(-wide.topLeft());
        if (page.isEmpty()) return;
        QVector<float> light(w * h);
        for (int y = 0; y < h; ++y) {
            const QRgb *row = reinterpret_cast<const QRgb *>(in.constScanLine(qBound(page.top(), y, page.bottom())));
            float *to = light.data() + y * w;
            for (int x = 0; x < w; ++x) { // o transparente conta como papel branco
                const QRgb v = row[qBound(page.left(), x, page.right())];
                const float a = qAlpha(v) / 255.0f;
                to[x] = 1.0f - a + a * (qRed(v) * 0.299f + qGreen(v) * 0.587f + qBlue(v) * 0.114f) / 255.0f;
            }
        }
        const QVector<float> sharp = GrayBlur::blurred(light, w, h, sigma);
        const QVector<float> soft = GrayBlur::blurred(light, w, h, sigma * 1.6);
        const float gain = 4.0f + 0.0056f * e.detail * e.detail; // de 4 a 60
        const float limit = 0.02f + 0.0068f * e.shadow;          // de 0,02 a 0,70
        const float slope = 9.0f;
        QImage out(rect.size(), QImage::Format_ARGB32);
        const QRgb ink = e.ink.rgb();
        for (int y = 0; y < out.height(); ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(out.scanLine(y));
            const int from = (y + pad) * w + pad;
            const QRgb *source = reinterpret_cast<const QRgb *>(in.constScanLine(y + pad)) + pad;
            for (int x = 0; x < out.width(); ++x) {
                const float s = sharp[from + x] + gain * (sharp[from + x] - soft[from + x]);
                const float dark = s >= limit ? 0.0f : std::tanh(slope * (limit - s));
                row[x] = inkOnPaper(ink, qRound(qBound(0.0f, dark * 1.05f, 1.0f) * 255.0f), e.clear ? 0 : qAlpha(source[x]));
            }
        }
        device->convertFromQImage(out, nullptr, rect.x(), rect.y());
    }

    QRect neededRect(const QRect &rect, const KisFilterConfigurationSP config, int lod) const override
    {
        const int pad = padOf(sigmaOf(config, KisLodTransformBase::lodToScale(lod)));
        return rect.adjusted(-pad, -pad, pad, pad);
    }
    QRect changedRect(const QRect &rect, const KisFilterConfigurationSP config, int lod) const override { return neededRect(rect, config, lod); }

    KisFilterConfigurationSP defaultConfiguration(KisResourcesInterfaceSP resources) const override
    {
        KisFilterConfigurationSP c = factoryConfiguration(resources);
        applyExtract(c, Extract(), QSize(2480, 3508));
        return c;
    }

private:
    static qreal sigmaOf(const KisFilterConfigurationSP config, qreal scale)
    {
        return qMax(0.4, (config ? config->getDouble(QStringLiteral("borrao"), 1.4) : 1.4) * scale);
    }
    static int padOf(qreal sigma) { return GrayBlur::reach(sigma * 1.6); }
};

KisNodeSP extractMaskOf(KisNodeSP node)
{
    const auto is = [](KisNodeSP n) { return n && n->inherits("KisFilterMask") && filterOf(n) && filterOf(n)->name() == QLatin1String(EXTRACT_FILTER); };
    if (is(node)) return node;
    for (KisNodeSP n = node && node->inherits("KisLayer") ? node->firstChild() : KisNodeSP(); n; n = n->nextSibling()) {
        if (is(n)) return n;
    }
    return KisNodeSP();
}

class NanquimExtractLive : public NanquimLayerFloat
{
public:
    explicit NanquimExtractLive(KisMainWindow *mw)
        : NanquimLayerFloat(mw, QStringLiteral("nqExtractLive"), i18n("Extrair linha"), i18n("Fechar; as linhas continuam na camada"))
    {
        m_width = row(i18n("Grossura"), 1, 20, QString(), &m_extract, &Extract::width);
        m_detail = row(i18n("Detalhe"), 0, 100, QStringLiteral("%"), &m_extract, &Extract::detail);
        m_shadow = row(i18n("Sombras"), 0, 100, QStringLiteral("%"), &m_extract, &Extract::shadow);
        m_shadow.bar->setToolTip(i18n("Quanto do escuro da imagem vira preto chapado"));
        m_inks = inks(&m_extract.ink);
        m_paper = chips({i18n("Papel branco"), i18n("Sem fundo")});
        bind(m_paper, &m_extract, &Extract::clear);
        QPushButton *compare = nqButton(i18n("Segure para ver a imagem"), m_body);
        m_lay->addWidget(compare);
        QObject::connect(compare, &QPushButton::pressed, this, [this]() { peek(true); });
        QObject::connect(compare, &QPushButton::released, this, [this]() { peek(false); });
    }

    static KisNodeSP find(KisNodeSP node) { return extractMaskOf(node); }

protected:
    void reload() override
    {
        m_extract = readExtract(filterOf(node()).data());
        m_width.put(m_extract.width);
        m_detail.put(m_extract.detail);
        m_shadow.put(m_extract.shadow);
        check(m_inks, inkId(m_extract.ink));
        check(m_paper, m_extract.clear);
    }
    void begin() override { m_before = filterOf(node()); }
    void apply(KisNodeSP n) override
    {
        dynamic_cast<KisFilterMask*>(n.data())->setFilter(wanted(n));
        n->setDirty();
    }
    KUndo2Command *finish(KisNodeSP n) override
    {
        return new NanquimFilterCommand(n, m_before, wanted(n), kundo2_i18n("Mexer na linha extraída"));
    }
    void keep() const override
    {
        rememberSetting(QStringLiteral("extrair.grossura"), m_extract.width);
        rememberSetting(QStringLiteral("extrair.detalhe"), m_extract.detail);
        rememberSetting(QStringLiteral("extrair.sombras"), m_extract.shadow);
    }

private:
    void peek(bool on)
    {
        KisNodeSP n = node();
        if (!n || n->visible() == !on) return;
        n->setVisible(!on);
        n->setDirty();
    }
    KisFilterConfigurationSP wanted(KisNodeSP n) const
    {
        KisFilterConfigurationSP c = filterOf(n)->clone();
        applyExtract(c, m_extract, image()->bounds().size());
        c->createLocalResourcesSnapshot(KisGlobalResourcesInterface::instance());
        return c;
    }

    Extract m_extract;
    KisFilterConfigurationSP m_before;
    QButtonGroup *m_inks = nullptr, *m_paper = nullptr;
    Row m_width, m_detail, m_shadow;
};

// Um toque: a camada escolhida passa a aparecer como traço, e a janelinha abre para ajustar
void showExtractLineSheet(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    KisViewManager *vm = mw ? mw->viewManager() : nullptr;
    if (!view || !view->image() || !vm) return;
    KisImageSP image = view->image();
    KisNodeSP active = vm->activeNode();
    if (KisNodeSP mask = extractMaskOf(active)) {
        openLive<NanquimExtractLive>(mw, mask);
        return;
    }
    while (active && !active->inherits("KisLayer")) active = active->parent();
    if (!active || !active->parent() || !active->projection() || active->projection()->extent().isEmpty()) {
        showToast(mw, i18n("Esta camada está vazia. Escolha a camada da foto ou do rascunho."));
        return;
    }
    KisFilterSP filter = KisFilterRegistry::instance()->value(QLatin1String(EXTRACT_FILTER));
    if (!filter) return;
    const KConfigGroup keep = rememberedSettings();
    Extract e;
    e.width = qBound(1, keep.readEntry("extrair.grossura", e.width), 20);
    e.detail = qBound(0, keep.readEntry("extrair.detalhe", e.detail), 100);
    e.shadow = qBound(0, keep.readEntry("extrair.sombras", e.shadow), 100);
    e.clear = lowestOnPage(active) ? 0 : 1;
    KisFilterConfigurationSP c = filter->defaultConfiguration(KisGlobalResourcesInterface::instance());
    applyExtract(c, e, image->bounds().size());
    KisFilterMaskSP mask = new KisFilterMask(image, i18n("Linha extraída"));
    mask->initSelection(qobject_cast<KisLayer*>(active.data()));
    mask->setFilter(c->cloneWithResourcesSnapshot(KisGlobalResourcesInterface::instance()));
    KisNodeCommandsAdapter adapter(vm);
    adapter.beginMacro(kundo2_i18n("Extrair linha"));
    adapter.addNode(mask, active, active->lastChild(), QUIET_ADD);
    adapter.endMacro();
    openLive<NanquimExtractLive>(mw, mask);
}
