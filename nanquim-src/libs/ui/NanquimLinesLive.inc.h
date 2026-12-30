/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Linhas de foco e de velocidade vivas: uma camada de preenchimento do Krita que desenha as linhas
// a partir dos ajustes guardados nela. Mudar um ajuste refaz as linhas sem perder o que foi
// apagado, porque a borracha mexe só na seleção da camada.
// O gerador usa o nome do "screentone" do Krita: assim o Krita comum não descarta a camada ao abrir
// (mostra linhas paralelas parecidas) e os ajustes voltam inteiros no Nanquim.
// ---------------------------------------------------------------------------
struct SpeedLines {
    enum Kind { Focus = 0, Speed };
    int kind = Focus;
    int count = 110;
    int thick = 4;   // na escala de uma página de 1200 px
    int radius = 42; // área livre no centro, % da metade do lado menor
    int angle = 0;
    int jitter = 60;
    int bundle = 25; // linhas juntas em feixes, como as feitas à régua
    int seed = 1;
    QColor ink = QColor(Qt::black);
    QPointF center = QPointF(0.5, 0.5); // dentro da área
    QRectF area;     // em pixels, na página do tamanho abaixo
    QSize page;
};

QString linesKey(const char *name) { return QStringLiteral("nanquim_linhas_") + QLatin1String(name); }
bool isLines(const KisPropertiesConfiguration *c) { return c && c->getBool(linesKey("viva"), false); }

void applyLines(KisFilterConfigurationSP c, const SpeedLines &l, qreal dpi)
{
    const QVector<QPair<const char *, QVariant>> ours = {
        {"viva", true}, {"tipo", l.kind}, {"quantidade", l.count}, {"espessura", l.thick}, {"raio", l.radius},
        {"angulo", l.angle}, {"variacao", l.jitter}, {"feixes", l.bundle}, {"sorteio", l.seed},
        {"centro_x", l.center.x()}, {"centro_y", l.center.y()},
        {"x", l.area.x()}, {"y", l.area.y()}, {"w", l.area.width()}, {"h", l.area.height()},
        {"pagina_w", l.page.width()}, {"pagina_h", l.page.height()},
    };
    for (const auto &v : ours) c->setProperty(linesKey(v.first), v.second);
    // o que o Krita comum vai mostrar
    const qreal span = qMax(1.0, std::hypot(l.area.width(), l.area.height()));
    const QVector<QPair<const char *, QVariant>> plain = {
        {"pattern", 1}, {"shape", 0}, {"interpolation", 0}, {"equalization_mode", 2}, {"invert", false},
        {"brightness", 80.0}, {"contrast", 90.0}, {"size_mode", 0}, {"units", 0}, {"resolution", dpi},
        {"frequency_x", l.count / span * dpi}, {"frequency_y", l.count / span * dpi}, {"constrain_frequency", true},
        {"rotation", double(l.angle)}, {"foreground_opacity", 100}, {"background_opacity", 0},
    };
    for (const auto &v : plain) c->setProperty(QLatin1String(v.first), v.second);
    c->setProperty(QStringLiteral("foreground_color"), QVariant::fromValue(KoColor(l.ink, KoColorSpaceRegistry::instance()->rgb8())));
}

SpeedLines readLines(const KisPropertiesConfiguration *c)
{
    SpeedLines l;
    if (!c) return l;
    const auto num = [c](const char *name, int low, int fallback, int high) {
        return qBound(low, c->getInt(linesKey(name), fallback), high);
    };
    l.kind = num("tipo", 0, l.kind, 1);
    l.count = num("quantidade", 12, l.count, 360);
    l.thick = num("espessura", 1, l.thick, 40);
    l.radius = num("raio", 0, l.radius, 100);
    l.angle = num("angulo", 0, l.angle, 180);
    l.jitter = num("variacao", 0, l.jitter, 100);
    l.bundle = num("feixes", 0, l.bundle, 100);
    l.seed = c->getInt(linesKey("sorteio"), 1);
    l.center = QPointF(c->getDouble(linesKey("centro_x"), 0.5), c->getDouble(linesKey("centro_y"), 0.5));
    l.area = QRectF(c->getDouble(linesKey("x")), c->getDouble(linesKey("y")), c->getDouble(linesKey("w")), c->getDouble(linesKey("h")));
    l.page = QSize(c->getInt(linesKey("pagina_w")), c->getInt(linesKey("pagina_h")));
    l.ink = c->getColor(QStringLiteral("foreground_color"), KoColor(QColor(Qt::black), KoColorSpaceRegistry::instance()->rgb8())).toQColor();
    return l;
}

// a página foi redimensionada depois: as linhas crescem junto. Cortar a página não muda a escala.
SpeedLines linesOnPage(SpeedLines l, const QSize &page)
{
    if (l.page.isEmpty() || page.isEmpty() || l.page == page) return l;
    const qreal fx = page.width() / qreal(l.page.width()), fy = page.height() / qreal(l.page.height());
    if (qAbs(fx / fy - 1.0) > 0.01) return l;
    l.area = QRectF(l.area.x() * fx, l.area.y() * fy, l.area.width() * fx, l.area.height() * fy);
    l.page = page;
    return l;
}

QVector<QPolygonF> linePolygons(const SpeedLines &l)
{
    QVector<QPolygonF> out;
    const qreal w = l.area.width(), h = l.area.height();
    if (w < 2 || h < 2) return out;
    QRandomGenerator rng(quint32(l.seed));
    const qreal diag = std::hypot(w, h);
    const qreal jitter = l.jitter / 100.0;
    const qreal thick = l.thick * qMax(1.0, qMin(w, h) / 1200.0);
    const int n = l.count;
    out.reserve(n);
    // cada linha puxa para o meio do seu feixe
    int left = 0;
    qreal middle = 0.0;
    const auto slot = [&](int i) {
        const qreal wobble = (rng.generateDouble() - 0.5) * 0.85 * jitter;
        if (left == 0) {
            left = 3 + int(rng.bounded(6));
            middle = i + (left - 1) * 0.5;
        }
        --left;
        return i + wobble + (middle - i) * 0.82 * l.bundle / 100.0;
    };
    if (l.kind == SpeedLines::Focus) {
        const QPointF c(l.area.x() + l.center.x() * w, l.area.y() + l.center.y() * h);
        const qreal inner = qMin(w, h) * 0.5 * l.radius / 100.0;
        const qreal stretch = std::pow(w / h, 0.35); // a área livre acompanha o formato do quadro
        const qreal outer = diag * 1.15 + QLineF(c, l.area.center()).length();
        const qreal step = 2.0 * M_PI / n;
        for (int i = 0; i < n; ++i) {
            const qreal a = slot(i) * step;
            const qreal r = qMax(4.0, inner * (1.0 + (rng.generateDouble() - 0.35) * 0.55 * jitter));
            const qreal half = qMax(0.6, thick * (0.55 + rng.generateDouble() * 0.95 * jitter + (1.0 - jitter) * 0.45) * 0.5);
            const QPointF dir(std::cos(a), std::sin(a));
            const QPointF side(-dir.y() * half, dir.x() * half);
            const QPointF tip(c.x() + dir.x() * r * stretch, c.y() + dir.y() * r / stretch);
            const QPointF end = c + dir * outer;
            out << (QPolygonF() << tip << end + side << end - side);
        }
    } else {
        QTransform turn;
        turn.translate(l.area.center().x(), l.area.center().y());
        turn.rotate(l.angle);
        const qreal span = diag * 0.65;
        const qreal step = 2.0 * span / n;
        for (int i = 0; i < n; ++i) {
            const qreal y = -span + (slot(i) + 0.5) * step;
            const qreal length = 0.45 + rng.generateDouble() * 0.55;
            const qreal halfLength = span * (jitter > 0.05 ? length : 1.0);
            const qreal shift = (rng.generateDouble() - 0.5) * span * 0.7 * jitter;
            const qreal half = qMax(0.5, thick * (0.45 + rng.generateDouble() * 0.85 * jitter) * 0.5);
            out << turn.map(QPolygonF() << QPointF(shift - halfLength, y) << QPointF(shift, y - half)
                                        << QPointF(shift + halfLength, y) << QPointF(shift, y + half));
        }
    }
    return out;
}

// só o pedaço da linha que passa por este retângulo: riscar a linha inteira em cada bloco da página
// custava segundos numa A4 em 600 DPI
QPolygonF clipLine(const QPolygonF &line, const QRectF &box)
{
    QPolygonF in = line, out;
    const qreal limits[4] = {box.left(), box.right(), box.top(), box.bottom()};
    for (int side = 0; side < 4 && !in.isEmpty(); ++side, in.swap(out), out.clear()) {
        const auto depth = [&](const QPointF &p) { // positivo = dentro
            return side == 0 ? p.x() - limits[0] : side == 1 ? limits[1] - p.x() : side == 2 ? p.y() - limits[2] : limits[3] - p.y();
        };
        QPointF a = in.last();
        qreal da = depth(a);
        for (const QPointF &b : qAsConst(in)) {
            const qreal db = depth(b);
            if ((da >= 0) != (db >= 0)) out << a + (b - a) * (da / (da - db));
            if (db >= 0) out << b;
            a = b;
            da = db;
        }
    }
    return in;
}

// O "screentone" do Krita, com as nossas linhas dentro. Sem a nossa marca, é o do Krita mesmo.
class NanquimLinesGenerator : public KisGenerator
{
public:
    explicit NanquimLinesGenerator(KisGeneratorSP native)
        : KisGenerator(KoID(native->id(), native->name()), native->menuCategory(), native->menuEntry())
        , m_native(native)
    {
        setColorSpaceIndependence(native->colorSpaceIndependence());
        setSupportsPainting(native->supportsPainting());
    }

    using KisGenerator::generate;
    void generate(KisProcessingInformation dst, const QSize &size, const KisFilterConfigurationSP config, KoUpdater *progress) const override
    {
        if (!isLines(config.data())) {
            m_native->generate(dst, size, config, progress);
            return;
        }
        KisPaintDeviceSP dev = dst.paintDevice();
        const SpeedLines l = linesOnPage(readLines(config.data()), dev->defaultBounds()->bounds().size());
        const QRect part = QRect(dst.topLeft(), size) & l.area.toAlignedRect();
        if (part.isEmpty()) return;
        QVector<QPolygonF> here;
        for (const QPolygonF &line : linePolygons(l)) {
            const QPolygonF piece = clipLine(line, QRectF(part).adjusted(-2, -2, 2, 2));
            if (!piece.isEmpty()) here << piece;
        }
        if (here.isEmpty()) return; // bloco sem linha não ocupa memória
        QImage img(part.size(), QImage::Format_ARGB32_Premultiplied);
        img.fill(0);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.translate(-part.topLeft());
        p.setPen(Qt::NoPen);
        p.setBrush(l.ink);
        for (const QPolygonF &piece : qAsConst(here)) p.drawPolygon(piece);
        p.end();
        dev->convertFromQImage(img.convertToFormat(QImage::Format_ARGB32), nullptr, part.x(), part.y());
    }

    KisFilterConfigurationSP factoryConfiguration(KisResourcesInterfaceSP r) const override { return m_native->factoryConfiguration(r); }
    KisFilterConfigurationSP defaultConfiguration(KisResourcesInterfaceSP r) const override { return m_native->defaultConfiguration(r); }
    KisConfigWidget *createConfigurationWidget(QWidget *parent, const KisPaintDeviceSP dev, bool masks) const override
    {
        return m_native->createConfigurationWidget(parent, dev, masks);
    }

private:
    KisGeneratorSP m_native;
};

// antes de abrir qualquer desenho
void installLinesGenerator()
{
    KisGeneratorSP native = KisGeneratorRegistry::instance()->value(QStringLiteral("screentone"));
    if (native) KisGeneratorRegistry::instance()->add(KisGeneratorSP(new NanquimLinesGenerator(native)));
}

// ---------------------------------------------------------------------------
// Mira na página: um ponto que se arrasta em cima do desenho e acompanha o zoom
// ---------------------------------------------------------------------------
class NanquimPageHandle : public QWidget
{
public:
    explicit NanquimPageHandle(KisMainWindow *mw) : QWidget(mw), m_mw(mw)
    {
        resize(44, 44);
        setCursor(Qt::SizeAllCursor);
        setFocusPolicy(Qt::NoFocus);
        hide();
        m_follow.setInterval(33);
        QObject::connect(&m_follow, &QTimer::timeout, this, [this]() { place(); });
    }
    std::function<QPointF()> where;             // em pixels da página
    std::function<void(const QPointF &)> moved;

    void follow(bool on)
    {
        if (on == m_follow.isActive()) return;
        if (on) m_follow.start();
        else m_follow.stop();
        if (on) place();
        else hide();
    }

protected:
    void place()
    {
        KisCanvas2 *canvas = m_mw->activeView() ? m_mw->activeView()->canvasBase() : nullptr;
        QWidget *page = canvas ? canvas->canvasWidget() : nullptr;
        if (!page || !where) return;
        const QPointF p = canvas->coordinatesConverter()->imageToWidget(where());
        setVisible(page->isVisible() && QRectF(page->rect()).contains(p));
        const QPoint at = page->mapTo(m_mw, p.toPoint()) - rect().center();
        if (at != pos()) move(at);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        m_grab = e->pos() - rect().center();
        e->accept();
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        e->accept();
        KisCanvas2 *canvas = m_mw->activeView() ? m_mw->activeView()->canvasBase() : nullptr;
        if (!(e->buttons() & Qt::LeftButton) || !canvas || !canvas->canvasWidget() || !moved) return;
        const QPoint at = canvas->canvasWidget()->mapFrom(m_mw, mapTo(m_mw, e->pos() - m_grab));
        moved(canvas->coordinatesConverter()->widgetToImage(QPointF(at)));
        place();
    }
    void mouseReleaseEvent(QMouseEvent *e) override { e->accept(); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);
        const QPointF c = QRectF(rect()).center();
        for (const QPen &pen : {QPen(QColor(0, 0, 0, 170), 5.0), QPen(Qt::white, 2.0)}) { // legível no branco e no preto
            g.setPen(pen);
            g.setBrush(pen.width() > 3 ? QColor(0, 0, 0, 50) : QColor(Qt::transparent));
            g.drawEllipse(c, 14, 14);
            g.drawLine(c - QPointF(5, 0), c + QPointF(5, 0));
            g.drawLine(c - QPointF(0, 5), c + QPointF(0, 5));
        }
    }

private:
    KisMainWindow *m_mw;
    QTimer m_follow;
    QPoint m_grab;
};

// ---- a janelinha
class NanquimLinesLive : public NanquimLayerFloat
{
public:
    explicit NanquimLinesLive(KisMainWindow *mw)
        : NanquimLayerFloat(mw, QStringLiteral("nqLinesLive"), i18n("Linhas"), i18n("Fechar; as linhas continuam na página"))
    {
        m_kinds = chips({i18n("Foco"), i18n("Velocidade")});
        bind(m_kinds, &m_lines, &SpeedLines::kind);
        QObject::connect(m_kinds, &QButtonGroup::idClicked, this, [this](int) { refit(); });
        m_count = row(i18n("Quantidade"), 20, 300, QString(), &m_lines, &SpeedLines::count);
        m_thick = row(i18n("Espessura"), 1, 24, QString(), &m_lines, &SpeedLines::thick);
        m_radius = row(i18n("Área livre"), 0, 95, QStringLiteral("%"), &m_lines, &SpeedLines::radius);
        m_angle = row(i18n("Ângulo"), 0, 180, QStringLiteral("°"), &m_lines, &SpeedLines::angle);
        m_jitter = row(i18n("Variação"), 0, 100, QStringLiteral("%"), &m_lines, &SpeedLines::jitter);
        m_bundle = row(i18n("Feixes"), 0, 100, QStringLiteral("%"), &m_lines, &SpeedLines::bundle);
        m_bundle.bar->setToolTip(i18n("Junta as linhas em grupos, com respiros entre eles"));
        m_inks = inks(&m_lines.ink);
        QHBoxLayout *foot = new QHBoxLayout();
        foot->setSpacing(6);
        QPushButton *again = nqButton(i18n("Sortear de novo"), m_body);
        QPushButton *scrape = nqButton(i18n("Apagar partes"), m_body);
        scrape->setToolTip(i18n("Liga a borracha nestas linhas. O que você apagar continua apagado quando mudar os ajustes."));
        foot->addWidget(again, 1);
        foot->addWidget(scrape, 1);
        m_lay->addLayout(foot);
        QObject::connect(again, &QPushButton::clicked, this, [this]() {
            m_lines.seed = int(QRandomGenerator::global()->bounded(1, 1 << 30));
            changed();
        });
        QObject::connect(scrape, &QPushButton::clicked, this, [this]() { erase(); });

        m_handle = new NanquimPageHandle(mw);
        m_handle->setToolTip(i18n("Arraste para mudar o centro das linhas"));
        m_handle->where = [this]() { return m_lines.area.topLeft() + QPointF(m_lines.center.x() * m_lines.area.width(), m_lines.center.y() * m_lines.area.height()); };
        m_handle->moved = [this](const QPointF &p) {
            if (m_lines.area.isEmpty()) return;
            m_lines.center = QPointF(qBound(-0.5, (p.x() - m_lines.area.x()) / m_lines.area.width(), 1.5),
                                     qBound(-0.5, (p.y() - m_lines.area.y()) / m_lines.area.height(), 1.5));
            changed();
        };
    }
    ~NanquimLinesLive() override { delete m_handle.data(); }

    static KisNodeSP find(KisNodeSP node)
    {
        return node && node->inherits("KisGeneratorLayer") && isLines(filterOf(node).data()) ? node : KisNodeSP();
    }

    void shown(bool on) override
    {
        m_handle->follow(on && m_lines.kind == SpeedLines::Focus);
        if (on) m_handle->stackUnder(this);
    }

protected:
    void reload() override
    {
        m_lines = linesOnPage(readLines(filterOf(node()).data()), image()->bounds().size());
        check(m_kinds, m_lines.kind);
        check(m_inks, inkId(m_lines.ink));
        m_count.put(m_lines.count);
        m_thick.put(m_lines.thick);
        m_radius.put(m_lines.radius);
        m_angle.put(m_lines.angle);
        m_jitter.put(m_lines.jitter);
        m_bundle.put(m_lines.bundle);
        refit();
    }
    void begin() override { m_before = filterOf(node()); }
    void apply(KisNodeSP n) override
    {
        KisGeneratorLayer *layer = dynamic_cast<KisGeneratorLayer*>(n.data());
        layer->setFilterWithoutUpdate(wanted(n));
        layer->update();
    }
    KUndo2Command *finish(KisNodeSP n) override
    {
        return new NanquimFilterCommand(n, m_before, wanted(n), kundo2_i18n("Mexer nas linhas"));
    }
    void keep() const override
    {
        rememberSetting(QStringLiteral("linhas.tipo"), m_lines.kind);
        rememberSetting(QStringLiteral("linhas.quantidade"), m_lines.count);
        rememberSetting(QStringLiteral("linhas.espessura"), m_lines.thick);
        rememberSetting(QStringLiteral("linhas.raio"), m_lines.radius);
        rememberSetting(QStringLiteral("linhas.graus"), m_lines.angle);
        rememberSetting(QStringLiteral("linhas.variacao"), m_lines.jitter);
        rememberSetting(QStringLiteral("linhas.feixes"), m_lines.bundle);
        rememberSetting(QStringLiteral("linhas.branco"), m_lines.ink == QColor(Qt::white));
    }
    void closeMe() override
    {
        m_handle->follow(false);
        // volta para a camada em que a pessoa estava, com a borracha como estava
        KisNodeSP n = node();
        KisViewManager *vm = m_mw->viewManager();
        KisNodeSP back = n && !m_back.isNull() ? KisLayerUtils::findNodeByUuid(image()->root(), m_back) : KisNodeSP();
        if (back && vm && vm->activeNode() == n) {
            vm->nodeManager()->slotNonUiActivatedNode(back);
            QAction *eraser = act(m_mw, "erase_action");
            if (m_erasing && eraser && eraser->isChecked()) eraser->trigger();
        }
        NanquimLayerFloat::closeMe();
    }

private:
    // foco tem área livre e mira; velocidade tem ângulo
    void refit()
    {
        const bool focus = m_lines.kind == SpeedLines::Focus;
        m_radius.box->setVisible(focus);
        m_angle.box->setVisible(!focus);
        m_handle->follow(focus && isVisible());
    }

    void erase()
    {
        KisNodeSP n = node();
        KisViewManager *vm = m_mw->viewManager();
        if (!n || !vm) return;
        if (vm->activeNode() && vm->activeNode() != n) m_back = vm->activeNode()->uuid();
        vm->nodeManager()->slotNonUiActivatedNode(n);
        if (QAction *brush = act(m_mw, "KritaShape/KisToolBrush")) brush->trigger();
        QAction *eraser = act(m_mw, "erase_action");
        if (eraser && !eraser->isChecked()) {
            eraser->trigger();
            m_erasing = true;
        }
    }

    KisFilterConfigurationSP wanted(KisNodeSP n) const
    {
        KisFilterConfigurationSP c = filterOf(n)->clone();
        applyLines(c, m_lines, toneDpi(image()));
        c->createLocalResourcesSnapshot(KisGlobalResourcesInterface::instance());
        return c;
    }

    SpeedLines m_lines;
    KisFilterConfigurationSP m_before;
    QButtonGroup *m_kinds = nullptr, *m_inks = nullptr;
    Row m_count, m_thick, m_radius, m_angle, m_jitter, m_bundle;
    QPointer<NanquimPageHandle> m_handle;
    QUuid m_back;
    bool m_erasing = false;
};

// Um toque: as linhas já entram na página (ou na seleção) com os últimos ajustes, e a janelinha
// abre para mudar. A camada em uso continua sendo a do desenho.
void showSpeedlinesSheet(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    KisViewManager *vm = mw ? mw->viewManager() : nullptr;
    if (!view || !view->image() || !vm) return;
    if (KisNodeSP here = NanquimLinesLive::find(vm->activeNode())) {
        openLive<NanquimLinesLive>(mw, here);
        return;
    }
    KisGeneratorSP generator = KisGeneratorRegistry::instance()->value(QStringLiteral("screentone"));
    if (!generator) return;
    KisImageSP image = view->image();
    KisSelectionSP sel = selectionOnPage(vm, image);
    const KConfigGroup keep = rememberedSettings();
    SpeedLines l;
    l.kind = qBound(0, keep.readEntry("linhas.tipo", l.kind), 1);
    l.count = qBound(20, keep.readEntry("linhas.quantidade", l.count), 300);
    l.thick = qBound(1, keep.readEntry("linhas.espessura", l.thick), 24);
    l.radius = qBound(0, keep.readEntry("linhas.raio", l.radius), 95);
    l.angle = qBound(0, keep.readEntry("linhas.graus", l.angle), 180);
    l.jitter = qBound(0, keep.readEntry("linhas.variacao", l.jitter), 100);
    l.bundle = qBound(0, keep.readEntry("linhas.feixes", l.bundle), 100);
    l.ink = keep.readEntry("linhas.branco", false) ? QColor(Qt::white) : QColor(Qt::black);
    l.seed = int(QRandomGenerator::global()->bounded(1, 1 << 30));
    l.page = image->bounds().size();
    l.area = sel ? sel->selectedExactRect() & image->bounds() : image->bounds();

    KisFilterConfigurationSP c = generator->defaultConfiguration(KisGlobalResourcesInterface::instance());
    applyLines(c, l, toneDpi(image));
    c->createLocalResourcesSnapshot(KisGlobalResourcesInterface::instance());
    KisGeneratorLayerSP layer = new KisGeneratorLayer(image, i18n("Linhas"), c, sel);
    const LayerPlace place(vm, image);
    KisNodeCommandsAdapter adapter(vm);
    adapter.beginMacro(kundo2_i18n("Linhas"));
    adapter.addNode(layer, place.parent, place.above, QUIET_ADD);
    adapter.endMacro();
    layer->update();
    openLive<NanquimLinesLive>(mw, layer);
}
