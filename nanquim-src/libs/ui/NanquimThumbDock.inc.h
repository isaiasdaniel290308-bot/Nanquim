/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Dock do polegar (pendência 4, ergonomia): Navegar, Refazer e Desfazer
// flutuando junto da barra, na altura do polegar da mão que não desenha, e a
// cor atual logo abaixo. Desfazer fica embaixo de tudo: é o mais usado.
// ---------------------------------------------------------------------------
const QString THUMB_DOCK_ID = QStringLiteral("nanquimThumbDock");
const QString SWATCH_ID = QStringLiteral("nanquimSwatch");
const char *SVG_HAND = "<path d='M8 13V5.5a1.5 1.5 0 0 1 3 0V12M11 11.5v-7a1.5 1.5 0 0 1 3 0V12M14 11.5V6a1.5 1.5 0 0 1 3 0v7.5M8 13.5l-1.6-2.2a1.6 1.6 0 0 0-2.5 2L8.5 19a5 5 0 0 0 4 2H14a5 5 0 0 0 5-5v-3.5'/>";

const char *THUMB_STYLE =
    "QFrame#nanquimThumbDock { background: " NQ_RELEVO2_BG "; border: 1px solid " NQ_RELEVO2_BORDA "; border-radius: 14px; }"
    "QFrame#nanquimThumbDock QToolButton { border: none; border-radius: 10px; padding: 0;"
    "  min-width: 52px; max-width: 52px; min-height: 52px; max-height: 52px; }"
    "QFrame#nanquimThumbDock QToolButton:hover { background: rgba(255,255,255,0.06); }"
    "QFrame#nanquimThumbDock QToolButton:pressed { background: #4a4842; }"
    "QFrame#nanquimThumbDock QToolButton:checked { background: #2f4a43; border: 1px solid #3e8e7e; }"
    "QFrame#nanquimThumbDock QToolButton:checked:pressed { background: #253430; }"
    "QFrame#nanquimThumbDock QToolButton#nanquimSpringEraser:checked { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #e5484d, stop:1 #ff6b8b); border: 1px solid #ff9eb5; }"
    "QFrame#nanquimThumbDock QToolButton[nanquimHover=\"true\"]:!checked { background: rgba(255,255,255,0.08); }"
    "QToolButton#nanquimSwatch { border: none; background: transparent; padding: 0; }";

QIcon swatchIcon(const QColor &c, int size)
{
    const qreal dpr = qApp->devicePixelRatio();
    QPixmap pm(QSize(size, size) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter g(&pm);
    g.setRenderHint(QPainter::Antialiasing);
    // halo da própria cor em volta da bolinha
    {
        const QPointF mid(size / 2.0, size / 2.0);
        QRadialGradient halo(mid, size / 2.0);
        QColor strong(c);
        strong.setAlpha(150);
        QColor none(c);
        none.setAlpha(0);
        halo.setColorAt(0.0, strong);
        halo.setColorAt(0.78, strong);
        halo.setColorAt(1.0, none);
        g.setPen(Qt::NoPen);
        g.setBrush(halo);
        g.drawEllipse(QRectF(0, 0, size, size));
    }
    // anel escuro + anel claro: a cor aparece sobre papel branco e sobre a interface
    g.setPen(QPen(NanquimTheme::palette().bg, 3));
    g.setBrush(Qt::NoBrush);
    g.drawEllipse(QRectF(4.5, 4.5, size - 9, size - 9));
    g.setPen(QPen(NanquimTheme::palette().text, 2));
    g.setBrush(c);
    g.drawEllipse(QRectF(6, 6, size - 12, size - 12));
    g.end();
    return QIcon(pm);
}

// ---------------------------------------------------------------------------
// Cores rápidas: três círculos acima do dock do polegar com as cores mais
// usadas. Uso = cor ativa quando a caneta sai da página depois de um traço com
// ferramenta que pinta. Sem histórico: preto, cinza 50% e branco.
// ---------------------------------------------------------------------------
void setForeground(KisMainWindow *mw, const QColor &c);

const QString QUICK_COLORS_ID = QStringLiteral("nanquimQuickColors");
const QString COLOR_USE_GROUP = QStringLiteral("NanquimColorUse");
const int QUICK_COLORS = 3;

// build 60.5: um espaço pode ser fixado com toque longo; os outros seguem as mais usadas
const QString QUICK_PIN_GROUP = QStringLiteral("NanquimQuickPins");

QColor pinnedQuickColor(int slot)
{
    const QString v = KSharedConfig::openConfig()->group(QUICK_PIN_GROUP).readEntry(QStringLiteral("slot%1").arg(slot), QString());
    return QColor::isValidColor(v) ? QColor(v) : QColor();
}

void setPinnedQuickColor(int slot, const QColor &c)
{
    KConfigGroup g = KSharedConfig::openConfig()->group(QUICK_PIN_GROUP);
    const QString key = QStringLiteral("slot%1").arg(slot);
    if (c.isValid()) g.writeEntry(key, c.name());
    else g.deleteEntry(key);
    g.sync();
}

QList<QColor> rankedUsedColors()
{
    KConfigGroup g = KSharedConfig::openConfig()->group(COLOR_USE_GROUP);
    QList<QPair<int, QString>> ranked;
    Q_FOREACH (const QString &key, g.keyList()) {
        const int n = g.readEntry(key, 0);
        if (n > 0 && QColor::isValidColor(key)) ranked << qMakePair(n, key);
    }
    std::stable_sort(ranked.begin(), ranked.end(),
                     [](const QPair<int, QString> &a, const QPair<int, QString> &b) { return a.first > b.first; });
    QList<QColor> out;
    for (const auto &r : ranked) out << QColor(r.second);
    for (const QColor &d : {QColor(0, 0, 0), QColor(0x80, 0x80, 0x80), QColor(0xff, 0xff, 0xff)}) out << d;
    return out;
}

QList<QColor> mostUsedColors()
{
    QList<QColor> out;
    for (int i = 0; i < QUICK_COLORS; ++i) out << pinnedQuickColor(i);
    const QList<QColor> ranked = rankedUsedColors();
    int next = 0;
    for (int i = 0; i < QUICK_COLORS; ++i) {
        if (out[i].isValid()) continue;
        while (next < ranked.size()) {
            const QColor cand = ranked[next++];
            bool has = false;
            for (const QColor &c : out) has = has || (c.isValid() && c.rgb() == cand.rgb());
            if (!has) { out[i] = cand; break; }
        }
    }
    return out;
}

QIcon quickColorIcon(const QColor &c, bool active, int size, bool pinned = false)
{
    const qreal dpr = qApp->devicePixelRatio();
    QPixmap pm(QSize(size, size) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter g(&pm);
    g.setRenderHint(QPainter::Antialiasing);
    if (active) {
        const QRectF ringRect(1.5, 1.5, size - 3, size - 3);
        QLinearGradient rg(ringRect.topLeft(), ringRect.bottomRight());
        rg.setColorAt(0.0, NanquimTheme::palette().accentLight);
        rg.setColorAt(1.0, NanquimTheme::palette().accent);
        g.setPen(QPen(QBrush(rg), 3.0));
        g.setBrush(Qt::NoBrush);
        g.drawEllipse(ringRect);
    }
    g.setPen(QPen(NanquimTheme::palette().border3, 1));
    g.setBrush(c);
    g.drawEllipse(QRectF(6, 6, size - 12, size - 12));
    if (pinned) {   // marquinha de "fixada"
        g.setPen(QPen(NanquimTheme::palette().bg, 2));
        g.setBrush(NanquimTheme::palette().accentLight);
        g.drawEllipse(QRectF(size - 15, size - 15, 11, 11));
    }
    g.end();
    return QIcon(pm);
}

void refreshQuickColors(KisMainWindow *mw)
{
    QFrame *bar = mw->findChild<QFrame*>(QUICK_COLORS_ID);
    KisViewManager *vm = mw->viewManager();
    if (!bar || !vm || !vm->canvasResourceProvider()) return;
    const QRgb fg = vm->canvasResourceProvider()->fgColor().toQColor().rgb();
    const QList<QColor> colors = mostUsedColors();
    const QList<QToolButton*> buttons = bar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    for (int i = 0; i < buttons.size() && i < colors.size(); ++i) {
        QToolButton *b = buttons[i];
        b->setProperty("nanquimColor", colors[i]);
        b->setIcon(quickColorIcon(colors[i], colors[i].rgb() == fg, 40, pinnedQuickColor(i).isValid()));
        b->setToolTip(colors[i].name());
    }
}

bool isPaintingTool(const QString &id)
{
    for (const char *k : {"Brush", "Fill", "Line", "Rectangle", "Ellipse", "Poly", "Path", "Dyna", "Gradient", "Balloon"}) {
        if (id.contains(QLatin1String(k))) return true;
    }
    return false;
}

// conta um uso da cor ativa a cada traço na página
class ColorUseCounter : public QObject
{
public:
    explicit ColorUseCounter(KisMainWindow *mw) : QObject(mw), m_mw(mw) {}
protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (!m_mw) return false;
        if (e->type() == QEvent::TabletPress) {
            m_onCanvas = onCanvas(static_cast<QTabletEvent*>(e)->globalPos());
        } else if (e->type() == QEvent::TabletRelease && m_onCanvas) {
            m_onCanvas = false;
            KisViewManager *vm = m_mw->viewManager();
            if (!vm || !vm->canvasResourceProvider()) return false;
            if (!isPaintingTool(KoToolManager::instance()->activeToolId())) return false;
            if (vm->canvasResourceProvider()->eraserMode()) {
                return false;
            }
            const QString key = vm->canvasResourceProvider()->fgColor().toQColor().name();
            KConfigGroup g = KSharedConfig::openConfig()->group(COLOR_USE_GROUP);
            g.writeEntry(key, g.readEntry(key, 0) + 1);
            QPointer<KisMainWindow> guard(m_mw);
            QTimer::singleShot(0, m_mw, [guard]() { if (guard) refreshQuickColors(guard); });
        }
        return false;
    }
private:
    bool onCanvas(const QPoint &global) const
    {
        if (!m_mw) return false;
        QWidget *central = m_mw->centralWidget();
        if (!central || !central->isVisible() || !m_mw->activeView()) return false;
        const QRect canvasRect(central->mapToGlobal(QPoint(0, 0)), central->size());
        if (!canvasRect.contains(global)) return false;
        if (canvasRect.adjusted(110, 60, -110, -110).contains(global)) return true;
        QWidget *w = qApp->widgetAt(global);
        return w && central->isAncestorOf(w)
               && QString::fromLatin1(w->metaObject()->className()).contains(QLatin1String("Canvas"));
    }
    QPointer<KisMainWindow> m_mw;
    bool m_onCanvas = false;
};

void buildQuickColors(KisMainWindow *mw)
{
    QFrame *bar = new QFrame(mw);
    bar->setObjectName(QUICK_COLORS_ID);
    bar->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
        "QFrame#nanquimQuickColors { background: " NQ_RELEVO2_BG "; border: 1px solid " NQ_RELEVO2_BORDA "; border-radius: 14px; }"
        "QFrame#nanquimQuickColors QToolButton { border: none; border-radius: 10px; padding: 0; background: transparent; }"
        "QFrame#nanquimQuickColors QToolButton:pressed { background: #4a4842; }")));
    QVBoxLayout *l = new QVBoxLayout(bar);
    l->setContentsMargins(6, 6, 6, 6);
    l->setSpacing(2);
    for (int i = 0; i < QUICK_COLORS; ++i) {
        QToolButton *b = new QToolButton(bar);
        b->setFocusPolicy(Qt::NoFocus);
        b->setFixedSize(52, 48);
        b->setIconSize(QSize(40, 40));
        b->setAutoRaise(true);
        QObject::connect(b, &QToolButton::clicked, mw, [mw, b]() {
            if (b->property("nanquimLongPressed").toBool()) {   // o toque longo já agiu
                b->setProperty("nanquimLongPressed", false);
                return;
            }
            const QColor c = b->property("nanquimColor").value<QColor>();
            if (c.isValid()) setForeground(mw, c);
        });
        // toque longo: fixa a cor atual neste espaço; na cor já fixada, solta
        QTimer *hold = new QTimer(b);
        hold->setSingleShot(true);
        hold->setInterval(500);
        QObject::connect(b, &QToolButton::pressed, hold, [hold, b]() { b->setProperty("nanquimLongPressed", false); hold->start(); });
        QObject::connect(b, &QToolButton::released, hold, [hold]() { hold->stop(); });
        QObject::connect(hold, &QTimer::timeout, mw, [mw, b, i]() {
            KisViewManager *vm = mw->viewManager();
            if (!b->isDown() || !vm || !vm->canvasResourceProvider()) return;
            b->setProperty("nanquimLongPressed", true);
            const QColor fg = vm->canvasResourceProvider()->fgColor().toQColor();
            const QColor pinned = pinnedQuickColor(i);
            if (pinned.isValid() && pinned.rgb() == fg.rgb()) {
                setPinnedQuickColor(i, QColor());
                showToast(mw, i18n("Cor solta: volta a seguir as mais usadas"));
            } else {
                setPinnedQuickColor(i, fg);
                showToast(mw, i18n("Cor fixada neste espaço"));
            }
            refreshQuickColors(mw);
        });
        l->addWidget(b);
    }
    bar->adjustSize();
    bar->hide();
    refreshQuickColors(mw);
    if (KisViewManager *vm = mw->viewManager()) {
        if (vm->canvasResourceProvider()) {
            QPointer<KisMainWindow> guard(mw);
            QObject::connect(vm->canvasResourceProvider(), &KisCanvasResourceProvider::sigFGColorChanged, bar,
                             [guard](const KoColor &) { if (guard) refreshQuickColors(guard); });
        }
    }
    qApp->installEventFilter(new ColorUseCounter(mw));
}

void placeFocusWidgets(KisMainWindow *mw)
{
    if (!mw) return;
    QWidget *central = mw->centralWidget();
    if (!central) return;
    const QRect area(central->mapTo(mw, QPoint(0, 0)), central->size());
    int topInset = 0;
    int bottomInset = 0;
    if (QScreen *screen = mw->screen()) {
        const QRect avail = screen->availableGeometry();
        const int winTop = mw->mapToGlobal(QPoint(0, 0)).y();
        const int winBottom = mw->mapToGlobal(QPoint(0, mw->height())).y();
        topInset = qMax(0, avail.top() - winTop);
        bottomInset = qBound(0, winBottom - (avail.bottom() + 1), 160);
    }
    const int safeTop = area.top() + topInset + 10;
    const int safeBottom = area.bottom() - bottomInset - 10;
    const int margin = 12;

    QFrame *fileBox = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusFile"));
    QFrame *brushBox = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusBrush"));
    QFrame *panelsBox = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusPanels"));
    QFrame *bar = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusBar"));

    int leftEdge = area.left() + margin;
    int rightEdge = area.right() - margin + 1;
    if (fileBox) {
        fileBox->adjustSize();
        fileBox->move(area.left() + margin, safeTop);
        if (fileBox->isVisible()) fileBox->raise();
        leftEdge = fileBox->geometry().right() + 12;
    }
    if (panelsBox) {
        panelsBox->adjustSize();
        panelsBox->move(qMax(area.left() + margin, area.right() - margin - panelsBox->width() + 1), safeTop);
        if (panelsBox->isVisible()) panelsBox->raise();
        rightEdge = panelsBox->geometry().left() - 12;
    }
    if (brushBox) {
        brushBox->adjustSize();
        const int availCenter = rightEdge - leftEdge;
        if (availCenter >= brushBox->width()) {
            const int idealX = area.center().x() - brushBox->width() / 2;
            const int x = qBound(leftEdge, idealX, rightEdge - brushBox->width());
            brushBox->move(x, safeTop);
        } else {
            const int x = qBound(area.left() + margin, area.center().x() - brushBox->width() / 2,
                                 qMax(area.left() + margin, area.right() - margin - brushBox->width() + 1));
            brushBox->move(x, safeTop + 60);
        }
        if (brushBox->isVisible()) brushBox->raise();
    }
    if (bar) {
        bar->adjustSize();
        const int topMin = safeTop + 64;
        const int availH = qMax(220, safeBottom - topMin + 1);
        const int x = railOnRight() ? area.right() - margin - bar->width() + 1 : area.left() + margin;
        const int y = topMin + qMax(0, (availH - bar->height()) / 2);
        bar->move(x, qBound(topMin, y, qMax(topMin, safeBottom - bar->height() + 1)));
        if (bar->isVisible()) bar->raise();
    }
    placeContextBars(mw);
    placeTextPanel(mw);
}

bool canvasOnlyActive(KisMainWindow *mw);

void placeThumbDock(KisMainWindow *mw)
{
    QFrame *dock = mw->findChild<QFrame*>(THUMB_DOCK_ID);
    QToolButton *swatch = mw->findChild<QToolButton*>(SWATCH_ID);
    QWidget *central = mw->centralWidget();
    if (!dock || !swatch || !central) {
        placeFocusWidgets(mw);
        return;
    }
    const QRect area(central->mapTo(mw, QPoint(0, 0)), central->size());
    dock->adjustSize();
    const bool right = railOnRight();
    const int margin = 12;
    const int x = right ? area.right() - margin - dock->width() + 1 : area.left() + margin;
    const int swatchY = area.bottom() - 16 - swatch->height() + 1;
    swatch->move(x + (dock->width() - swatch->width()) / 2, swatchY);
    dock->move(x, qMax(area.top() + margin, swatchY - 16 - dock->height()));
    dock->raise();
    swatch->raise();
    if (QFrame *quick = mw->findChild<QFrame*>(QUICK_COLORS_ID)) {
        quick->adjustSize();
        // o dock fica também na tela cheia: as 3 cores ficam sempre acima dele
        const int qy = dock->y() - 12 - quick->height();
        quick->move(x + (dock->width() - quick->width()) / 2, qMax(area.top() + margin, qy));
        quick->raise();
    }
    placeFocusWidgets(mw);
}

bool canvasOnlyActive(KisMainWindow *mw)
{
    QAction *a = act(mw, "view_show_canvas_only");
    return a && a->isChecked();
}

// transição suave da tela cheia: as barras (topo e lateral) não somem de repente.
// Ao entrar, uma foto de cada uma desliza para fora e some; ao sair, as barras
// reais reaparecem em fade (o Krita já as colocou no lugar).
QPointer<NanquimOverlay> s_chromeOverlay;

void animateChrome(KisMainWindow *mw, bool entering)
{
    if (reducedMotionEnabled()) return;
    QToolBar *top = mw->findChild<QToolBar*>(TOP_ID);
    QToolBar *nav = mw->findChild<QToolBar*>(NAV_ID);
    if (!top) return;
    if (!entering) {
        // Sem QGraphicsOpacityEffect em CPU sobre o OpenGL: barras reaparecem limpas
        return;
    }
    QList<QWidget*> bars;
    bars << top;
    if (nav && !s_navCollapsed) bars << nav;
    // entrando: o Krita já escondeu as barras; a foto sai delas (grab funciona escondido)
    const int dir = railOnRight() ? +1 : -1;
    struct Piece { QPixmap shot; QRect geom; bool isTop; int dist; };
    QVector<Piece> pieces;
    QRect reach;
    for (QWidget *w : bars) {
        const QRect g(w->mapTo(mw, QPoint(0, 0)), w->size());
        const QPixmap shot = lightShot(w->grab());
        if (shot.isNull() || g.isEmpty()) continue;
        Piece pc;
        pc.shot = shot;
        pc.geom = g;
        pc.isTop = (w == top);
        pc.dist = pc.isTop ? g.height() + 8 : g.width() + 24;
        QRect r = g;
        if (pc.isTop) r.setTop(r.top() - pc.dist);
        else if (dir < 0) r.setLeft(r.left() - pc.dist);
        else r.setRight(r.right() + pc.dist);
        reach = reach.united(r);
        pieces << pc;
    }
    reach = reach.intersected(mw->rect());
    if (pieces.isEmpty() || reach.isEmpty()) return;
    const QPoint origin = reach.topLeft();
    const QEasingCurve curve = uiEaseOut();
    NanquimOverlay *o = new NanquimOverlay(mw, reach, [pieces, origin, dir, curve](QPainter &g, const QRect &, qreal p) {
        const qreal e = curve.valueForProgress(p);
        g.setOpacity(qBound(0.0, 1.0 - e, 1.0));
        for (const Piece &pc : pieces) {
            const QPointF base(pc.geom.topLeft() - origin);
            const QPointF off = pc.isTop ? QPointF(0, -e * pc.dist) : QPointF(dir * e * pc.dist, 0);
            g.drawPixmap(base + off, pc.shot);
        }
    });
    runOverlay(s_chromeOverlay, o, 180, QEasingCurve::Linear, {}, QStringLiteral("Barras aparecendo/sumindo"));
}

// troca animada dock do polegar <-> cápsula da tela cheia: um se guarda para o
// lado da barra e o outro surge do mesmo lado. São fotos leves (NanquimOverlay):
// os widgets reais já ficam no estado final, então o ThumbDockWatcher e as
// chamadas repetidas da tela cheia (0/120/400 ms) não brigam com a animação.
QPointer<NanquimOverlay> s_focusSwapOverlay;
QPointer<QWidget> s_focusSwapPending;
bool s_focusSwapToFull = false;

// tela cheia: o fundo em volta da página escurece, para o olho ficar no
// desenho. Só a cor de fundo do canvas muda (nada fica por cima da página,
// então a caneta não sente nada). A cor salva nas configurações não muda.
void setCanvasDim(KisMainWindow *mw, bool dim)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    if (!view || !view->canvasBase()) return;
    QWidget *canvasWidget = view->canvasBase()->canvasWidget();
    if (!canvasWidget) return;
    KisConfig cfg(false);
    const QColor normal = cfg.canvasBorderColor();
    if (dim) {
        const QColor deep(0x05, 0x06, 0x08);
        const qreal k = 0.6;
        cfg.setCanvasBorderColor(QColor(qRound(normal.red() * (1 - k) + deep.red() * k),
                                        qRound(normal.green() * (1 - k) + deep.green() * k),
                                        qRound(normal.blue() * (1 - k) + deep.blue() * k)));
    }
    // só este canvas relê a cor (sem reconfigurar o app inteiro)
    QMetaObject::invokeMethod(canvasWidget, "slotConfigChanged");
    if (dim) cfg.setCanvasBorderColor(normal);
    canvasWidget->update();
}

// A cor em volta da página segue o tema (preto ou grafite). Só troca quem
// ainda usa uma cor padrão: uma cor escolhida à mão nas configurações do Krita fica.
// Textura da mesa (pontos ou grade) desenhada só fora da página. É uma
// decoração do próprio canvas do Krita, como a grade e as guias, então não
// precisa mexer no desenho em OpenGL: pinta por cima da cor da mesa e por
// baixo da grade e das guias. Os pontos andam junto com a página ao arrastar.
class NqDeskDecoration : public KisCanvasDecoration
{
public:
    explicit NqDeskDecoration(QPointer<KisView> view)
        : KisCanvasDecoration(QStringLiteral("nanquimDesk"), view)
    {
        setPriority(-10);
    }

    void refresh()
    {
        m_kind = NanquimTheme::settings().desk;
        m_tile = QPixmap();
        setVisible(m_kind != QLatin1String("liso"));
    }

protected:
    void drawDecoration(QPainter &gc, const QRectF &updateArea, const KisCoordinatesConverter *converter,
                        KisCanvas2 *canvas) override
    {
        if (!converter || !canvas || !canvas->image()) return;
        const qreal dpr = gc.device() ? gc.device()->devicePixelRatioF() : 1.0;
        if (m_tile.isNull() || !qFuzzyCompare(m_tile.devicePixelRatioF(), dpr)) {
            m_tile = nqDeskTile(m_kind, dpr);
        }
        // a tela inteira: o canvas em OpenGL limpa tudo a cada quadro, e a área
        // pedida costuma ser só a da página (os pontos ficavam só perto dela)
        Q_UNUSED(updateArea);
        const QRectF area = gc.device()
                ? QRectF(0, 0, gc.device()->width(), gc.device()->height())
                : converter->documentToWidget(updateArea);
        const QPolygonF page = converter->imageToWidgetTransform().map(QPolygonF(QRectF(canvas->image()->bounds())));
        QBrush brush(m_tile);
        const QPointF origin = page.isEmpty() ? QPointF() : page.first();
        gc.save();
        gc.setBrushOrigin(origin);
        gc.setRenderHint(QPainter::Antialiasing, false);
        const QRectF pageBox = page.boundingRect();
        auto same = [](qreal x, qreal y) { return qAbs(x - y) < 0.01; };
        const bool upright = page.size() >= 4
                && (same(page[0].y(), page[1].y()) || same(page[0].x(), page[1].x()));
        if (upright) {
            // página sem girar: quatro retângulos em volta, sem recorte
            const QRegion rest = QRegion(area.toAlignedRect()) - QRegion(pageBox.toAlignedRect());
            for (const QRect &r : rest) gc.fillRect(r, brush);
        } else {
            // página girada: recorta o desenho da página
            QPainterPath path;
            path.setFillRule(Qt::OddEvenFill);
            path.addRect(area);
            path.addPolygon(page);
            path.closeSubpath();
            gc.setClipPath(path, Qt::IntersectClip);
            gc.fillRect(area, brush);
        }
        gc.restore();
    }

private:
    QString m_kind;
    QPixmap m_tile;
};

// Põe (ou atualiza) a textura da mesa na página aberta
void syncDeskDecoration(KisMainWindow *mw)
{
    if (!mw) return;
    KisView *view = mw->activeView();
    if (!view || !view->canvasBase()) return;
    KisCanvas2 *canvas = view->canvasBase();
    KisCanvasDecorationSP existing = canvas->decoration(QStringLiteral("nanquimDesk"));
    NqDeskDecoration *deco = dynamic_cast<NqDeskDecoration*>(existing.data());
    if (!deco) {
        deco = new NqDeskDecoration(QPointer<KisView>(view));
        canvas->addDecoration(KisCanvasDecorationSP(deco));
    }
    deco->refresh();
    canvas->updateCanvas();
}

void applyDeskColor(KisMainWindow *mw)
{
    KisConfig cfg(false);
    const QColor now = cfg.canvasBorderColor();
    // (128, 128, 128) é o cinza padrão do Krita, que ficava gravado no PC
    const QColor known[] = {QColor(128, 128, 128), QColor(43, 43, 49), QColor(36, 35, 31), QColor(0x0e, 0x0e, 0x0e), QColor(0x1b, 0x1a, 0x17),
                            QColor(0x13, 0x12, 0x10), QColor(0x11, 0x13, 0x16)};
    bool isDefault = false;
    for (const QColor &k : known) {
        if (now == k) isDefault = true;
    }
    const QColor desk = NanquimTheme::deskColor();
    if (!isDefault || now == desk) return;
    cfg.setCanvasBorderColor(desk);
    if (!mw) return;
    if (KisView *view = mw->activeView()) {
        if (view->canvasBase() && view->canvasBase()->canvasWidget()) {
            QWidget *canvasWidget = view->canvasBase()->canvasWidget();
            QMetaObject::invokeMethod(canvasWidget, "slotConfigChanged");
            canvasWidget->update();
        }
    }
}

void setThumbDockVisible(KisMainWindow *mw, bool visible)
{
    QFrame *dock = mw->findChild<QFrame*>(THUMB_DOCK_ID);
    QToolButton *swatch = mw->findChild<QToolButton*>(SWATCH_ID);
    if (!dock || !swatch) {
        return;
    }
    if (!visible) {
        // saiu da tela de desenho: não deixa foto da troca voando sobre a galeria
        if (s_focusSwapOverlay) s_focusSwapOverlay->deleteLater();
        s_focusSwapPending.clear();
    }
    if (visible) {
        flushLayouts();
        placeThumbDock(mw);
    }
    const bool full = visible && canvasOnlyActive(mw);
    const QVariant prevFull = mw->property("nanquimDockFull");
    QFrame *bar = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusBar"));
    // o dock do polegar fica na tela cheia; só a cápsula entra e sai, deslizando
    QWidget *outW = full ? nullptr : static_cast<QWidget*>(bar);
    QWidget *inW = full ? static_cast<QWidget*>(bar) : nullptr;
    bool animate = visible && prevFull.isValid() && prevFull.toBool() != full && bar
            && (full || bar->isVisible())
            && mw->centralWidget() && mw->centralWidget()->isVisible();
    QRect outGeom;
    QPixmap outShot;
    if (animate) {
        // troca no meio da animação anterior: o que ia entrar agora sai.
        // Mostra para tirar a foto; a entrada pendente é cancelada.
        if (s_focusSwapPending) {
            s_focusSwapPending->show();
            s_focusSwapPending.clear();
        }
        if (outW) {
            outGeom = QRect(outW->mapTo(mw, QPoint(0, 0)), outW->size());
            outShot = lightShot(outW->grab());
            animate = !outShot.isNull() && !outGeom.isEmpty();
        }
    }
    dock->setVisible(visible);
    swatch->setVisible(visible);
    // tela cheia do Krita: a cápsula vertical (pincel, borracha, lata, transformar,
    // tamanho) entra no lugar do dock, acima das 3 cores
    if (bar) bar->setVisible(full);
    if (!full) {
        if (QFrame *sizeBox = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusSize"))) {
            // para a animação antes de zerar (senão ela continua escrevendo nanquimSlide)
            if (QVariantAnimation *a = sizeBox->findChild<QVariantAnimation*>(QStringLiteral("nanquimSizeAnim"))) a->stop();
            sizeBox->setProperty("nanquimOpen", false);
            sizeBox->setProperty("nanquimSlide", 0.0);
            sizeBox->hide();
        }
        if (QToolButton *b = mw->findChild<QToolButton*>(QStringLiteral("nanquimFocusSizeButton"))) b->setChecked(false);
    }
    if (QFrame *quick = mw->findChild<QFrame*>(QUICK_COLORS_ID)) {
        quick->setVisible(visible);
    }
    if (full) placeThumbDock(mw);   // a cápsula se alinha às 3 cores já visíveis
    mw->setProperty("nanquimDockFull", full);
    // as chamadas repetidas da tela cheia não podem mostrar quem ainda está
    // entrando pela foto
    if (s_focusSwapPending && visible && full == s_focusSwapToFull) {
        s_focusSwapPending->hide();
    }
    if (!animate) {
        return;
    }
    flushLayouts();
    QRect inGeom;
    QPixmap inShot;
    if (inW) {
        inW->ensurePolished();
        inGeom = QRect(inW->mapTo(mw, QPoint(0, 0)), inW->size());
        inShot = lightShot(inW->grab());
        if (inShot.isNull() || inGeom.isEmpty()) {
            return;   // sem foto: tudo já fica no lugar, como era antes
        }
        inW->hide();
        s_focusSwapPending = inW;
        s_focusSwapToFull = full;
    }
    const int dir = railOnRight() ? +1 : -1;
    const int distOut = outW ? outGeom.width() + 24 : 0;
    const int distIn = inW ? inGeom.width() + 24 : 0;
    QRect reach = outGeom.united(inGeom);
    if (dir < 0) reach.setLeft(reach.left() - distOut - distIn);
    else reach.setRight(reach.right() + distOut + distIn);
    const QPoint origin = reach.topLeft();
    const QPointF outBase(outGeom.topLeft() - origin);
    const QPointF inBase(inGeom.topLeft() - origin);
    const QEasingCurve outCurve = uiEaseOut();
    const QEasingCurve inCurve = uiEaseOut();
    NanquimOverlay *o = new NanquimOverlay(mw, reach,
            [outShot, inShot, outBase, inBase, dir, distOut, distIn, outCurve, inCurve](QPainter &g, const QRect &, qreal p) {
        const qreal eOut = outCurve.valueForProgress(p);
        const qreal eIn = inCurve.valueForProgress(p);
        g.setOpacity(qBound(0.0, 1.0 - eOut, 1.0));
        g.drawPixmap(outBase + QPointF(dir * eOut * distOut, 0), outShot);
        g.setOpacity(qBound(0.0, eIn, 1.0));
        g.drawPixmap(inBase + QPointF(dir * (1.0 - eIn) * distIn, 0), inShot);
    });
    QPointer<QWidget> inGuard(inW);
    QPointer<KisMainWindow> mwGuard(mw);
    runOverlay(s_focusSwapOverlay, o, reducedMotionEnabled() ? 100 : 180, QEasingCurve::Linear, [inGuard, mwGuard]() {
        s_focusSwapPending.clear();
        if (!inGuard || !mwGuard) return;
        QWidget *sw = mwGuard->findChild<QWidget*>(SWATCH_ID);
        if (sw && sw->isVisible()) {   // só mostra se ainda estiver na tela de desenho
            inGuard->show();
            inGuard->raise();
        }
    }, QStringLiteral("Troca do modo foco"));
}


// mantém o dock no lugar quando a área de desenho muda (painel aberto, rotação, janela dividida)
class ThumbDockWatcher : public QObject
{
public:
    explicit ThumbDockWatcher(KisMainWindow *mw) : QObject(mw), m_mw(mw) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Resize || e->type() == QEvent::Move || e->type() == QEvent::LayoutRequest) {
            if (m_mw && (o == m_mw || o == m_mw->centralWidget())) {
                QPointer<KisMainWindow> guard(m_mw);
                QTimer::singleShot(0, m_mw, [guard]() { if (guard) placeThumbDock(guard); });
            }
        }
        return false;
    }
private:
    QPointer<KisMainWindow> m_mw;
};

bool openWheel(KisMainWindow *mw, const QPoint &mwPos);

void buildThumbDock(KisMainWindow *mw)
{
    QFrame *dock = new QFrame(mw);
    dock->setObjectName(THUMB_DOCK_ID);
    dock->setStyleSheet(QLatin1String(THUMB_STYLE));
    QVBoxLayout *l = new QVBoxLayout(dock);
    l->setContentsMargins(6, 6, 6, 6);
    l->setSpacing(4);

    auto makeButton = [dock](const QString &tip, const char *svg, bool checkable) {
        QToolButton *b = iconButton(dock, tip, designIcon(svg, 26), checkable);
        b->setIconSize(QSize(26, 26));
        b->setFixedSize(52, 52);
        return b;
    };

    // Navegar: enquanto ligado, a caneta move a página (ferramenta Mão do Krita);
    // desligado, volta para a ferramenta de antes
    KoToolManager *toolManager = KoToolManager::instance();
    QAction *pan = act(mw, "PanTool");
    QToolButton *navigate = makeButton(i18n("Navegar"), SVG_HAND, true);
    navigate->setObjectName(QStringLiteral("nanquimNavigate"));
    QSharedPointer<QString> previousTool(new QString(QStringLiteral("KritaShape/KisToolBrush")));
    QObject::connect(navigate, &QToolButton::clicked, mw, [toolManager, pan, navigate, previousTool](bool on) {
        if (on) {
            const QString current = toolManager->activeToolId();
            if (current != QLatin1String("PanTool") && !current.isEmpty()) {
                *previousTool = current;
            }
            if (pan) {
                pan->trigger();
            } else {
                toolManager->switchToolRequested(QStringLiteral("PanTool"));
            }
        } else {
            toolManager->switchToolRequested(*previousTool);
        }
        Q_UNUSED(navigate);
    });
    QObject::connect(toolManager, &KoToolManager::changedTool, navigate, [toolManager, navigate](KoCanvasController *) {
        navigate->setChecked(toolManager->activeToolId() == QLatin1String("PanTool"));
    });
    l->addWidget(navigate);

    // Espelhar página: vira a folha na horizontal em um toque para checar proporção e simetria
    if (QAction *mirrorAct = act(mw, "mirror_canvas")) {
        static const char *SVG_MIRROR =
            "<path d='M12 3v18' stroke-dasharray='2.5 2.5'/>"
            "<path d='M4 17l5-10v10z'/><path d='M20 17l-5-10v10z'/>";
        QToolButton *mirrorBtn = makeButton(i18n("Espelhar página"), SVG_MIRROR, true);
        mirrorBtn->setObjectName(QStringLiteral("nanquimMirrorCanvas"));
        mirrorBtn->setChecked(mirrorAct->isChecked());
        QObject::connect(mirrorBtn, &QToolButton::clicked, mirrorAct, &QAction::trigger);
        QObject::connect(mirrorAct, &QAction::toggled, mirrorBtn, &QToolButton::setChecked);
        l->addWidget(mirrorBtn);
    }

    // Borracha em Modo Mola: toque curto alterna; segurar (>200 ms) ativa
    // enquanto o polegar pressiona e volta ao pincel ao soltar.
    if (QAction *eraseAct = act(mw, "erase_action")) {
        QToolButton *springEraser = makeButton(i18n("Borracha (segure para Modo Mola)"), Svg::ERASER, true);
        springEraser->setObjectName(QStringLiteral("nanquimSpringEraser"));
        springEraser->setChecked(eraseAct->isChecked());
        QSharedPointer<QElapsedTimer> holdTimer(new QElapsedTimer());
        QSharedPointer<bool> toggledOnPress(new bool(false));

        QObject::connect(eraseAct, &QAction::toggled, springEraser, &QToolButton::setChecked);
        QObject::connect(springEraser, &QToolButton::pressed, mw, [eraseAct, holdTimer, toggledOnPress]() {
            holdTimer->start();
            if (!eraseAct->isChecked()) {
                eraseAct->trigger();
                *toggledOnPress = true;
            } else {
                *toggledOnPress = false;
            }
        });
        QObject::connect(springEraser, &QToolButton::released, mw, [eraseAct, holdTimer, toggledOnPress]() {
            const qint64 heldMs = holdTimer->isValid() ? holdTimer->elapsed() : 0;
            if (heldMs >= 200 && *toggledOnPress && eraseAct->isChecked()) {
                eraseAct->trigger(); // Modo Mola: soltou o polegar, volta ao bico de pena
            } else if (heldMs < 200 && !(*toggledOnPress) && eraseAct->isChecked()) {
                eraseAct->trigger(); // Toque curto quando ja estava ativa: desliga
            }
        });
        l->addWidget(springEraser);
    }

    struct UndoEntry { const char *action; const char *svg; const char *tip; };
    const UndoEntry entries[] = {{"edit_redo", Svg::REDO, "Refazer"}, {"edit_undo", Svg::UNDO, "Desfazer (ou deslize para varrer)"}};
    for (const UndoEntry &entry : entries) {
        QAction *a = act(mw, entry.action);
        QToolButton *b = makeButton(i18n(entry.tip), entry.svg, false);
        if (a) {
            QObject::connect(b, &QToolButton::clicked, a, &QAction::trigger);
            b->setEnabled(a->isEnabled());
            QObject::connect(a, &QAction::changed, b, [a, b]() { b->setEnabled(a->isEnabled()); });
        } else {
            b->setEnabled(false);
        }
        // Scrub horizontal nos botoes de Desfazer/Refazer para varrer o historico
        QSharedPointer<int> scrubAnchorX(new int(0));
        QSharedPointer<bool> scrubbed(new bool(false));
        b->installEventFilter(new EventFn(b, [mw, b, scrubAnchorX, scrubbed](QObject *, QEvent *ev) {
            if (ev->type() == QEvent::MouseButtonPress) {
                *scrubAnchorX = static_cast<QMouseEvent*>(ev)->globalX();
                *scrubbed = false;
            } else if (ev->type() == QEvent::MouseMove && (static_cast<QMouseEvent*>(ev)->buttons() & Qt::LeftButton)) {
                const int dx = static_cast<QMouseEvent*>(ev)->globalX() - *scrubAnchorX;
                if (qAbs(dx) >= 20) {
                    if (QAction *step = act(mw, dx < 0 ? "edit_undo" : "edit_redo")) {
                        if (step->isEnabled()) step->trigger();
                    }
                    *scrubAnchorX = static_cast<QMouseEvent*>(ev)->globalX();
                    *scrubbed = true;
                    return true;
                }
            } else if (ev->type() == QEvent::MouseButtonRelease && *scrubbed) {
                *scrubbed = false;
                b->setDown(false);
                return true;
            }
            return false;
        }));
        l->addWidget(b);
    }
    dock->adjustSize();
    dock->hide();

    // cor atual: abre o painel de cor (vira o popover de 280 px na próxima etapa)
    QToolButton *swatch = new QToolButton(mw);
    swatch->setObjectName(SWATCH_ID);
    swatch->setStyleSheet(QLatin1String(THUMB_STYLE));
    swatch->setToolTip(i18n("Cor"));
    swatch->setFocusPolicy(Qt::NoFocus);
    swatch->setFixedSize(56, 56);
    swatch->setIconSize(QSize(56, 56));
    swatch->setAutoRaise(true);
    KisViewManager *vm = mw->viewManager();
    auto refresh = [swatch, vm]() {
        if (vm && vm->canvasResourceProvider()) {
            swatch->setIcon(swatchIcon(vm->canvasResourceProvider()->fgColor().toQColor(), 56));
        }
    };
    refresh();
    if (vm && vm->canvasResourceProvider()) {
        QObject::connect(vm->canvasResourceProvider(), &KisCanvasResourceProvider::sigFGColorChanged, swatch,
                         [refresh](const KoColor &) { refresh(); });
    }
    // toque: popover de cor; toque longo (400 ms): roda de atalhos centrada na cor
    QTimer *hold = new QTimer(swatch);
    hold->setSingleShot(true);
    hold->setInterval(400);
    QSharedPointer<bool> held(new bool(false));
    QObject::connect(swatch, &QToolButton::pressed, hold, [hold, held]() { *held = false; hold->start(); });
    QObject::connect(swatch, &QToolButton::released, hold, &QTimer::stop);
    QObject::connect(hold, &QTimer::timeout, mw, [mw, swatch, held]() {
        *held = true;
        openWheel(mw, swatch->mapTo(mw, swatch->rect().center()));
    });
    QObject::connect(swatch, &QToolButton::clicked, mw, [mw, held]() {
        if (*held) {
            *held = false;
            return;
        }
        QDockWidget *dw = findDock(mw, {QStringLiteral("NanquimColorDock"), QStringLiteral("ColorSelectorNg"),
                                        QStringLiteral("WideGamutColorSelector")});
        togglePanelFrom(mw, dw, mw->findChild<QWidget*>(SWATCH_ID));
    });
    swatch->hide();

    buildQuickColors(mw);

    ThumbDockWatcher *watcher = new ThumbDockWatcher(mw);
    mw->installEventFilter(watcher);
    QTimer::singleShot(0, mw, [mw, watcher]() {
        if (QWidget *c = mw->centralWidget()) c->installEventFilter(watcher);
    });
}
