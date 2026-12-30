/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Retícula viva: a camada guarda o cinza, e uma máscara com o filtro Halftone do Krita mostra esse
// cinza em pontos. Pintou, apagou ou mexeu no controle, os pontos se refazem. O .kra abre igual no
// Krita comum (menos o padrão Ruído, que é nosso).
// Dois jeitos de criar: um tom só, numa camada nova de cinza médio em que a densidade vem do
// filtro; ou o cinza que já está pintado na camada.
// ---------------------------------------------------------------------------
const char TONE_FILTER[] = "halftone";
const char TONE_GRAIN[] = "nanquimgrain";
const QColor TONE_FLAT_GRAY(128, 128, 128);

// Padrão Ruído (areia): grãos sorteados sempre iguais no mesmo lugar da página
class NanquimGrainGenerator : public KisGenerator
{
public:
    NanquimGrainGenerator()
        : KisGenerator(KoID(QLatin1String(TONE_GRAIN), i18n("Ruído de retícula")), KoID(QStringLiteral("basic")), i18n("Ruído de retícula"))
    {
        setColorSpaceIndependence(FULLY_INDEPENDENT);
        setSupportsPainting(false);
    }

    using KisGenerator::generate;
    void generate(KisProcessingInformation dst, const QSize &size, const KisFilterConfigurationSP config, KoUpdater *) const override
    {
        KisPaintDeviceSP dev = dst.paintDevice();
        const int cell = qMax(1, config ? config->getInt(QStringLiteral("cell"), 2) : 2);
        const int shift = qRound(((config ? config->getDouble(QStringLiteral("brightness"), 50.0) : 50.0) / 50.0 - 1.0) * 255.0);
        const KoColorSpace *cs = dev->colorSpace();
        const bool gray8 = cs->colorModelId() == GrayAColorModelID && cs->colorDepthId() == Integer8BitsColorDepthID;
        const auto cellOf = [cell](int v) { return quint32(v >= 0 ? v / cell : -((cell - 1 - v) / cell)); };
        KisSequentialIterator it(dev, QRect(dst.topLeft(), size));
        while (it.nextPixel()) {
            quint32 h = cellOf(it.x()) * 374761393u + cellOf(it.y()) * 668265263u;
            h = (h ^ (h >> 13)) * 1274126177u;
            const int v = qBound(0, int((h ^ (h >> 16)) & 0xFFu) + shift, 255);
            if (gray8) {
                it.rawData()[0] = quint8(v);
                it.rawData()[1] = 255;
            } else {
                cs->fromQColor(QColor(v, v, v), it.rawData());
            }
        }
    }

    KisFilterConfigurationSP defaultConfiguration(KisResourcesInterfaceSP resources) const override
    {
        KisFilterConfigurationSP c = factoryConfiguration(resources);
        c->setProperty(QStringLiteral("cell"), 2);
        c->setProperty(QStringLiteral("brightness"), 50.0);
        return c;
    }
};

struct Tone {
    enum Pattern { Dots = 0, Lines, Grid, Grain };
    int pattern = Dots;
    bool flat = true;   // um tom só: vale a densidade. Falso: o cinza pintado, e vale o reforço
    int density = 25;   // % de preto
    int shade = 0;      // -40 mais claro, +40 mais escuro
    int lpi = 60;       // fileiras de pontos por polegada
    int angle = 45;
    QColor ink = QColor(Qt::black);
    bool paper = false; // a camada cobre a página: o branco dela continua branco
};

QString toneKey(const char *name) { return QStringLiteral("nanquim_reticula_") + QLatin1String(name); }

void applyTone(KisFilterConfigurationSP c, const Tone &t, qreal dpi)
{
    const QString generator = QLatin1String(t.pattern == Tone::Grain ? TONE_GRAIN : "screentone");
    const QString g = QStringLiteral("intensity_generator_") + generator + QLatin1Char('_');
    c->setProperty(QStringLiteral("mode"), QStringLiteral("intensity"));
    c->setProperty(QStringLiteral("intensity_generator"), generator);
    // o tom sai do limiar do padrão: no cinza médio, cada ponto do controle é 1% de tinta
    const qreal dark = t.flat ? t.density - 50.0 : t.shade;
    const bool grid = t.pattern == Tone::Grid; // quadradinhos ao contrário: sobram as linhas
    c->setProperty(g + QStringLiteral("brightness"), 50.0 + (grid ? 0.5 : -0.5) * dark);
    if (t.pattern == Tone::Grain) {
        c->setProperty(g + QStringLiteral("cell"), qMax(1, qRound(dpi / t.lpi * 0.25)));
    } else {
        const QVector<QPair<const char *, QVariant>> values = {
            {"pattern", t.pattern == Tone::Lines ? 1 : 0}, {"shape", grid ? 3 : 0}, {"interpolation", 0},
            {"equalization_mode", 2}, {"invert", grid}, {"contrast", 50.0}, {"size_mode", 0}, {"units", 0},
            {"resolution", dpi}, {"frequency_x", double(t.lpi)}, {"frequency_y", double(t.lpi)}, {"constrain_frequency", true},
            {"rotation", double(t.angle)}, {"align_to_pixel_grid", true},
        };
        for (const auto &v : values) c->setProperty(g + QLatin1String(v.first), v.second);
    }
    c->setProperty(QStringLiteral("intensity_hardness"), t.pattern == Tone::Grain ? 100.0 : 80.0);
    c->setProperty(QStringLiteral("intensity_foreground_color"), QVariant::fromValue(KoColor(t.ink, KoColorSpaceRegistry::instance()->rgb8())));
    c->setProperty(QStringLiteral("intensity_background_opacity"), t.paper ? 100 : 0);
    c->setProperty(toneKey("padrao"), t.pattern);
    c->setProperty(toneKey("tom_unico"), t.flat);
    c->setProperty(toneKey("densidade"), t.density);
    c->setProperty(toneKey("reforco"), t.shade);
    c->setProperty(toneKey("lpi"), t.lpi);
    c->setProperty(toneKey("angulo"), t.angle);
}

Tone readTone(KisFilterConfigurationSP c)
{
    Tone t;
    if (!c) return t;
    const QString g = QStringLiteral("intensity_generator_screentone_");
    // máscara feita no Krita comum: aproveita o que dá para ler do próprio filtro
    t.pattern = qBound(0, c->getInt(toneKey("padrao"), c->getInt(g + QStringLiteral("pattern"), 0)), 3);
    t.flat = c->getBool(toneKey("tom_unico"), false);
    t.density = qBound(3, c->getInt(toneKey("densidade"), 25), 95);
    t.shade = qBound(-40, c->getInt(toneKey("reforco"), 0), 40);
    t.lpi = qBound(20, c->getInt(toneKey("lpi"), qRound(c->getDouble(g + QStringLiteral("frequency_x"), 60.0))), 120);
    t.angle = qBound(0, c->getInt(toneKey("angulo"), qRound(c->getDouble(g + QStringLiteral("rotation"), 45.0))), 90);
    t.ink = c->getColor(QStringLiteral("intensity_foreground_color"), KoColor(t.ink, KoColorSpaceRegistry::instance()->rgb8())).toQColor();
    t.paper = c->getInt(QStringLiteral("intensity_background_opacity"), 100) > 0;
    return t;
}

qreal toneDpi(KisImageSP image) { return qMax(72.0, image->xRes() * 72.0); }

// a máscara de retícula desta camada (ou a própria máscara, se é ela que está escolhida)
KisNodeSP toneMaskOf(KisNodeSP node)
{
    const auto isTone = [](KisNodeSP n) {
        KisFilterMask *m = n ? dynamic_cast<KisFilterMask*>(n.data()) : nullptr;
        return m && m->filter() && m->filter()->name() == QLatin1String(TONE_FILTER);
    };
    if (isTone(node)) return node;
    for (KisNodeSP n = node && node->inherits("KisLayer") ? node->firstChild() : KisNodeSP(); n; n = n->nextSibling()) {
        if (isTone(n)) return n;
    }
    return KisNodeSP();
}

// ---- a janelinha
class NanquimToneLive;
QPointer<NanquimToneLive> s_toneLive;
void toneRestored(const QUuid &mask);

class NanquimToneCommand : public KisChangeFilterCmd
{
public:
    NanquimToneCommand(KisNodeSP mask, KisFilterConfigurationSP before, KisFilterConfigurationSP after)
        : KisChangeFilterCmd(mask, before, after), m_mask(mask->uuid())
    {
        setText(kundo2_i18n("Mexer na retícula"));
    }
    // na primeira vez a página já está com este ajuste: refazer tudo dobrava a espera na página grande
    void redo() override { if (m_again) { KisChangeFilterCmd::redo(); tell(); } m_again = true; }
    void undo() override { KisChangeFilterCmd::undo(); tell(); }

private:
    void tell() const
    {
        const QUuid mask = m_mask;
        QMetaObject::invokeMethod(qApp, [mask]() { toneRestored(mask); }, Qt::QueuedConnection);
    }
    QUuid m_mask;
    bool m_again = false;
};

class NanquimToneLive : public NanquimFloat
{
public:
    explicit NanquimToneLive(KisMainWindow *mw)
        : NanquimFloat(mw, QStringLiteral("nqToneLive"), i18n("Fechar; a retícula continua na página"))
    {
        m_title->setText(i18n("Retícula"));
        m_patterns = chips({i18n("Pontos"), i18n("Linhas"), i18n("Grade"), i18n("Ruído")});
        m_density = row(i18n("Densidade"), 3, 95, QStringLiteral("%"));
        m_shade = row(i18n("Escurecer"), -40, 40, QString());
        m_lpi = row(i18n("LPI"), 20, 120, QString());
        m_angle = row(i18n("Ângulo"), 0, 90, QStringLiteral("°"));
        m_lpi.bar->setToolTip(i18n("Fileiras de pontos por polegada: quanto maior, mais finos os pontos. Mangá usa de 55 a 65."));
        m_shade.bar->setToolTip(i18n("Deixa todos os cinzas da camada mais claros ou mais escuros"));
        m_inks = chips({i18n("Preto"), i18n("Branco"), i18n("Cor do pincel")});
        m_paint = nqButton(i18n("Pintar mais retícula"), m_body);
        m_paint->setToolTip(i18n("Passa o pincel para o cinza desta camada. A borracha raspa os pontos."));
        m_lay->addWidget(m_paint);

        m_live.setSingleShot(true);
        QObject::connect(&m_live, &QTimer::timeout, this, [this]() { preview(); });
        m_done.setSingleShot(true);
        QObject::connect(&m_done, &QTimer::timeout, this, [this]() { commit(); });
        QObject::connect(m_patterns, &QButtonGroup::idClicked, this, [this](int id) { m_tone.pattern = id; changed(); });
        QObject::connect(m_inks, &QButtonGroup::idClicked, this, [this](int id) {
            KisViewManager *vm = m_mw->viewManager();
            m_tone.ink = id == 1 ? QColor(Qt::white)
                : id == 2 && vm && vm->canvasResourceProvider() ? vm->canvasResourceProvider()->fgColor().toQColor() : Tone().ink;
            changed();
        });
        bind(m_density, &Tone::density);
        bind(m_shade, &Tone::shade);
        bind(m_lpi, &Tone::lpi);
        bind(m_angle, &Tone::angle);
        QObject::connect(m_paint, &QPushButton::clicked, this, [this]() {
            KisNodeSP m = mask();
            if (!m || !m->parent() || !m_mw->viewManager()) return;
            m_mw->viewManager()->nodeManager()->slotNonUiActivatedNode(m->parent());
            setForeground(m_mw, TONE_FLAT_GRAY);
            if (QAction *brush = act(m_mw, "KritaShape/KisToolBrush")) brush->trigger();
        });
    }

    bool shows(KisImageSP img) const { return img && m_image.isValid() && m_image.toStrongRef() == img; }
    KisNodeSP mask() const
    {
        KisImageSP img = m_image.isValid() ? m_image.toStrongRef() : KisImageSP();
        return img ? KisLayerUtils::findNodeByUuid(img->root(), m_mask) : KisNodeSP();
    }
    QUuid id() const { return m_mask; }

    void open(KisImageSP img, KisNodeSP toneMask)
    {
        commit();
        const bool first = m_mask.isNull();
        m_image = img;
        m_mask = toneMask->uuid();
        show(readTone(filter()));
        if (first) placeFirst(QSize(320, sizeHint().height()));
        settle();
    }

    // o desfazer trouxe outro ajuste
    void restored()
    {
        m_live.stop();
        m_done.stop();
        m_before = KisFilterConfigurationSP();
        if (mask()) show(readTone(filter()));
    }

protected:
    void closeMe() override
    {
        commit();
        hide();
        deleteLater();
        QPointer<KisMainWindow> guard(m_mw);
        s_toneLive.clear();
        QTimer::singleShot(0, guard.data(), [guard]() { syncLiveLayers(guard); });
    }

private:
    struct Row {
        QWidget *box = nullptr;
        QSlider *bar = nullptr;
        QLabel *value = nullptr;
        QString unit;
    };

    QButtonGroup *chips(const QStringList &names)
    {
        QButtonGroup *g = new QButtonGroup(this);
        QHBoxLayout *l = new QHBoxLayout();
        l->setSpacing(6);
        for (int i = 0; i < names.size(); ++i) l->addWidget(nqChip(names[i], m_body, g, i), 1);
        m_lay->addLayout(l);
        return g;
    }

    Row row(const QString &label, int low, int high, const QString &unit)
    {
        Row r;
        r.unit = unit;
        r.box = new QWidget(m_body);
        QHBoxLayout *l = new QHBoxLayout(r.box);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(8);
        QLabel *name = nqLabel(label, "nqSmall", r.box);
        name->setFixedWidth(68);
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
        return r;
    }

    void bind(const Row &r, int Tone::*field)
    {
        QObject::connect(r.bar, &QSlider::valueChanged, this, [this, r, field](int v) {
            m_tone.*field = v;
            r.value->setText(QString::number(v) + r.unit);
            changed();
        });
    }

    void show(const Tone &t)
    {
        m_tone = t;
        const auto put = [](const Row &r, int v) {
            const QSignalBlocker block(r.bar);
            r.bar->setValue(v);
            r.value->setText(QString::number(v) + r.unit);
        };
        put(m_density, t.density);
        put(m_shade, t.shade);
        put(m_lpi, t.lpi);
        put(m_angle, t.angle);
        m_density.box->setVisible(t.flat);
        m_shade.box->setVisible(!t.flat);
        m_paint->setVisible(t.flat);
        if (QAbstractButton *b = m_patterns->button(t.pattern)) b->setChecked(true);
        if (QAbstractButton *b = m_inks->button(t.ink == Tone().ink ? 0 : t.ink == QColor(Qt::white) ? 1 : 2)) b->setChecked(true);
        m_angle.box->setEnabled(t.pattern != Tone::Grain);
    }

    KisFilterConfigurationSP filter() const
    {
        KisNodeSP m = mask();
        KisFilterMask *f = m ? dynamic_cast<KisFilterMask*>(m.data()) : nullptr;
        return f ? f->filter() : KisFilterConfigurationSP();
    }

    KisFilterConfigurationSP wanted() const
    {
        KisFilterConfigurationSP c = filter();
        if (!c) return c;
        c = c->clone();
        applyTone(c, m_tone, toneDpi(m_image.toStrongRef()));
        c->createLocalResourcesSnapshot(KisGlobalResourcesInterface::instance());
        return c;
    }

    void changed()
    {
        m_angle.box->setEnabled(m_tone.pattern != Tone::Grain);
        if (!m_before) m_before = filter();
        if (!m_live.isActive()) m_live.start(30);
        m_done.start(450);
    }

    // os pontos acompanham o controle; numa página grande, espera a volta anterior terminar
    void preview()
    {
        KisNodeSP m = mask();
        KisImageSP img = m_image.isValid() ? m_image.toStrongRef() : KisImageSP();
        if (!m || !img) return;
        if (!img->isIdle()) {
            m_live.start(40);
            return;
        }
        apply(m);
    }

    void apply(KisNodeSP m)
    {
        dynamic_cast<KisFilterMask*>(m.data())->setFilter(wanted());
        m->setDirty();
    }

    // parou de mexer: vira um passo só do desfazer, e estes ajustes passam a ser os próximos
    void commit()
    {
        const bool late = m_live.isActive(); // o último valor ainda não chegou à página
        m_live.stop();
        m_done.stop();
        KisNodeSP m = mask();
        KisImageSP img = m_image.isValid() ? m_image.toStrongRef() : KisImageSP();
        KisFilterConfigurationSP before = m_before;
        m_before = KisFilterConfigurationSP();
        if (!m || !img || !before) return;
        if (late) apply(m);
        img->undoAdapter()->addCommand(new NanquimToneCommand(m, before, wanted()));
        rememberSetting(QStringLiteral("reticula.padrao"), m_tone.pattern);
        if (m_tone.flat) rememberSetting(QStringLiteral("reticula.densidade"), m_tone.density);
        rememberSetting(QStringLiteral("reticula.lpi"), m_tone.lpi);
        rememberSetting(QStringLiteral("reticula.angulo"), m_tone.angle);
    }

    KisImageWSP m_image;
    QUuid m_mask;
    Tone m_tone;
    KisFilterConfigurationSP m_before; // antes desta mexida; vazio quando nada está mudando
    QTimer m_live, m_done;
    QButtonGroup *m_patterns = nullptr, *m_inks = nullptr;
    Row m_density, m_shade, m_lpi, m_angle;
    QPushButton *m_paint = nullptr;
};

void toneRestored(const QUuid &mask)
{
    if (s_toneLive && s_toneLive->id() == mask) s_toneLive->restored();
}

void openToneLive(KisMainWindow *mw, KisNodeSP toneMask)
{
    KisView *view = mw->activeView();
    if (!view || !view->image() || !toneMask) return;
    if (!s_toneLive) s_toneLive = new NanquimToneLive(mw);
    s_toneLive->open(view->image(), toneMask);
    syncLiveLayers(mw);
}

LiveLayerKind toneKind()
{
    return LiveLayerKind{
        i18n("Mexer na retícula"), i18n("Mudar o padrão, a densidade, a LPI, o ângulo e a cor destes pontos"),
        [](KisMainWindow *, KisNodeSP node) {
            KisNodeSP mask = toneMaskOf(node);
            return mask && !(s_toneLive && s_toneLive->isVisible() && s_toneLive->id() == mask->uuid());
        },
        [](KisMainWindow *mw, KisNodeSP node) { openToneLive(mw, toneMaskOf(node)); },
        [](KisMainWindow *mw) {
            if (!s_toneLive) return;
            const bool here = drawingOnScreen(mw) && s_toneLive->shows(mw->activeView()->image()) && s_toneLive->mask();
            s_toneLive->setVisible(here);
            if (!here) return;
            s_toneLive->keepInside();
            s_toneLive->raise();
        }};
}

// ---- criar
Tone rememberedTone()
{
    const KConfigGroup keep = rememberedSettings();
    Tone t;
    t.pattern = qBound(0, keep.readEntry("reticula.padrao", t.pattern), 3);
    t.density = qBound(3, keep.readEntry("reticula.densidade", t.density), 95);
    t.lpi = qBound(20, keep.readEntry("reticula.lpi", t.lpi), 120);
    t.angle = qBound(0, keep.readEntry("reticula.angulo", t.angle), 90);
    return t;
}

KisFilterMaskSP newToneMask(KisImageSP image, KisLayerSP layer, const Tone &tone, KisSelectionSP selection)
{
    KisFilterSP filter = KisFilterRegistry::instance()->value(QLatin1String(TONE_FILTER));
    if (!filter) return KisFilterMaskSP();
    KisFilterConfigurationSP c = filter->defaultConfiguration(KisGlobalResourcesInterface::instance());
    applyTone(c, tone, toneDpi(image));
    KisFilterMaskSP mask = new KisFilterMask(image, i18n("Pontos da retícula"));
    if (selection) mask->initSelection(selection, layer);
    else mask->initSelection(layer);
    mask->setFilter(c->cloneWithResourcesSnapshot(KisGlobalResourcesInterface::instance()));
    return mask;
}

KisSelectionSP selectionOnPage(KisViewManager *vm, KisImageSP image)
{
    KisSelectionSP sel = vm->selection();
    if (!sel) sel = image->globalSelection();
    return sel && !sel->selectedExactRect().intersected(image->bounds()).isEmpty() ? sel : KisSelectionSP();
}

// um tom só, na seleção ou na página toda
void addFlatTone(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    KisViewManager *vm = mw ? mw->viewManager() : nullptr;
    if (!view || !view->image() || !vm) return;
    KisImageSP image = view->image();
    KisSelectionSP sel = selectionOnPage(vm, image);
    KisPaintLayerSP layer = new KisPaintLayer(image, i18n("Retícula"), OPACITY_OPAQUE_U8);
    const KoColor gray(TONE_FLAT_GRAY, image->colorSpace());
    if (sel) {
        KisFillPainter fill(layer->paintDevice());
        fill.setSelection(sel);
        fill.fillRect(sel->selectedExactRect().intersected(image->bounds()), gray);
        fill.end();
    } else {
        layer->paintDevice()->fill(image->bounds(), gray);
    }
    KisFilterMaskSP mask = newToneMask(image, layer, rememberedTone(), KisSelectionSP());
    if (!mask) return;
    KisNodeSP active = vm->activeNode();
    while (active && !active->inherits("KisLayer")) active = active->parent();
    KisNodeSP parent = active && active->parent() ? active->parent() : KisNodeSP(image->root());
    KisNodeCommandsAdapter adapter(vm);
    adapter.beginMacro(kundo2_i18n("Retícula"));
    adapter.addNode(layer, parent, active && active->parent() ? active : parent->lastChild()); // e fica escolhida
    adapter.addNode(mask, layer, KisNodeSP(), QUIET_ADD);
    adapter.endMacro();
    openToneLive(mw, mask);
}

// o cinza que já está pintado na camada escolhida
void toneActiveLayer(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    KisViewManager *vm = mw ? mw->viewManager() : nullptr;
    if (!view || !view->image() || !vm) return;
    KisImageSP image = view->image();
    KisNodeSP active = vm->activeNode();
    while (active && !active->inherits("KisLayer")) active = active->parent();
    if (!active || !active->parent()) return;
    Tone tone = rememberedTone();
    tone.flat = false;
    tone.paper = coversModel3d(active, image->bounds());
    KisFilterMaskSP mask = newToneMask(image, qobject_cast<KisLayer*>(active.data()), tone, selectionOnPage(vm, image));
    if (!mask) return;
    KisNodeCommandsAdapter adapter(vm);
    adapter.beginMacro(kundo2_i18n("Retícula"));
    adapter.addNode(mask, active, active->lastChild(), QUIET_ADD);
    adapter.endMacro();
    openToneLive(mw, mask);
}

// A camada já tem retícula: abre a dela. Senão, pergunta de onde vem o tom.
void showScreentoneSheet(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    KisViewManager *vm = mw ? mw->viewManager() : nullptr;
    if (!view || !view->image() || !vm) return;
    KisNodeSP active = vm->activeNode();
    if (KisNodeSP mask = toneMaskOf(active)) {
        openToneLive(mw, mask);
        return;
    }
    while (active && !active->inherits("KisLayer")) active = active->parent();
    const bool hasSel = selectionOnPage(vm, view->image());
    const bool painted = active && active->parent() && active->projection() && !active->projection()->extent().isEmpty();

    QDialog *d = makeSheet(mw, 460);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 20, 24, 22);
    root->setSpacing(10);
    root->addLayout(sheetHeader(d, i18n("Mangá"), i18n("Retícula")));
    QPointer<KisMainWindow> guard(mw);
    const auto choice = [&](const QString &title, const QString &info, bool on, void (*go)(KisMainWindow *)) {
        QPushButton *b = nqButton(title, d);
        b->setStyleSheet(QStringLiteral("min-height: 48px; font-size: 14px;"));
        b->setEnabled(on);
        root->addWidget(b);
        root->addWidget(nqLabel(info, "nqSmall", d, true));
        QObject::connect(b, &QPushButton::clicked, d, [d, guard, go]() {
            d->accept();
            if (guard) go(guard);
        });
    };
    choice(hasSel ? i18n("Um tom só na seleção") : i18n("Um tom só na página toda"),
           i18n("Cria uma camada de retícula. Raspe com a borracha e pinte mais com o pincel."), true, &addFlatTone);
    root->addSpacing(6);
    choice(i18n("O cinza que eu pintei"),
           painted ? i18n("Os cinzas de “%1” viram pontos, e o cinza continua embaixo para você mudar. O preto puro fica preto.", active->name())
                   : i18n("A camada escolhida está vazia. Pinte com cinza nela primeiro."),
           painted, &toneActiveLayer);
    d->open();
}
