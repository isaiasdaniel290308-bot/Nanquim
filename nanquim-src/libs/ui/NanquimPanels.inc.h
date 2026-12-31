/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Painéis (pendência 3): sobrepostos à página, um de cada vez, com alfinete.
// - solto: flutua do lado oposto ao da barra, sem empurrar a página; fecha com
//   um toque do dedo fora dele ou 300 ms depois que a caneta levanta da página;
// - fixado: vira coluna e a página cede espaço (o painel do Krita de sempre);
// - largura: 320 px em telas largas, 280 px nas médias; só fixa se sobrarem
//   pelo menos 360 px para a página;
// - Cor abre como popover de 280 px ao lado da cor atual.
// ---------------------------------------------------------------------------
const QString PANEL_HOST_ID = QStringLiteral("nanquimPanelHost");
const QString COLOR_DOCK_NAME = QStringLiteral("NanquimColorDock");
const char *SVG_PIN = "<path d='M15 4.5l-4 4-4 1.5-1.5 1.5 7 7 1.5-1.5 1.5-4 4-4M9 15l-4.5 4.5M14.5 4l5.5 5.5'/>";
const char *SVG_CLOSE = "<path d='M6 6l12 12M18 6L6 18'/>";

const char *PANEL_HOST_STYLE =
    "QFrame#nanquimPanelHost { background: " NQ_RELEVO3_BG "; border: 1px solid " NQ_RELEVO3_BORDA "; border-radius: 14px; }"
    "QWidget#nanquimPanelHeader { background: #2e2d29; }"
    "QWidget#nanquimPanelHeader QLabel { color: #eeeae0; font-size: 16px; font-weight: 700; background: transparent; }"
    "QWidget#nanquimPanelHeader QToolButton { border: none; border-radius: 10px; padding: 0;"
    "  min-width: 44px; max-width: 44px; min-height: 44px; max-height: 44px; }"
    "QWidget#nanquimPanelHeader QToolButton:hover { background: rgba(255,255,255,0.06); }"
    "QWidget#nanquimPanelHeader QToolButton:pressed { background: #4a4842; }"
    "QWidget#nanquimPanelHeader QToolButton:checked { background: #2a3d38; }"
    "QWidget#nanquimPanelHeader QToolButton:disabled { background: transparent; }"
    "QWidget#nanquimLayerQuickBar { background: transparent; border-top: 1px solid #4a4842; }"
    "QWidget#nanquimPanelHeader QToolButton#nanquimLayerChip {"
    "  background: #34332e; color: #eeeae0; border: 1px solid #4a4842; border-radius: 10px;"
    "  font-size: 12px; font-weight: 600; padding: 0 8px;"
    "  min-width: 0px; max-width: 16777215px; min-height: 34px; max-height: 34px; }"
    "QWidget#nanquimPanelHeader QToolButton#nanquimLayerChip:hover { background: #3a3934; border-color: #524f48; }"
    "QWidget#nanquimPanelHeader QToolButton#nanquimLayerChip:pressed { background: #4a4842; }"
    "QWidget#nanquimPanelHeader QToolButton#nanquimLayerChip::menu-indicator { image: none; width: 0px; }"
    "QWidget#nanquimPanelHeader QToolButton#nanquimLayerChipAccent {"
    "  background: #34332e; color: #eeeae0; border: 1px solid #5a574f; border-radius: 10px;"
    "  font-size: 12px; font-weight: 700; padding: 0 8px;"
    "  min-width: 0px; max-width: 16777215px; min-height: 34px; max-height: 34px; }"
    "QWidget#nanquimPanelHeader QToolButton#nanquimLayerChipAccent:hover { background: #3a3934; border-color: #5a574f; }"
    "QWidget#nanquimPanelHeader QToolButton#nanquimLayerChipAccent:pressed { background: #4a4842; }"
    "QWidget#nanquimPanelHeader QToolButton#nanquimLayerChipAccent::menu-indicator { image: none; width: 0px; }";

QPointer<NanquimOverlay> s_hostOverlay;

bool isPopoverDock(QDockWidget *dw)
{
    return dw && dw->objectName() == COLOR_DOCK_NAME;
}

// build 60: todos os painéis abrem como pop-up preso ao botão (sem dividir a tela)
bool isPinned(QDockWidget *dw)
{
    Q_UNUSED(dw);
    return false;
}

// botão que abriu o pop-up atual (o pop-up abre preso a ele)
QPointer<QWidget> s_popupAnchor;

void setBrushPanelVisible(KisMainWindow *mw, bool visible);
bool canvasOnlyActive(KisMainWindow *mw);

// caneta de verdade (S Pen): o toque dela não é dedo. Fechar um pop-up não
// pode roubar o traço que a caneta estava começando.
static bool nanquimPenDevice(QTabletEvent *te)
{
    switch (te->device()) {
    case QTabletEvent::Stylus:
    case QTabletEvent::Airbrush:
    case QTabletEvent::RotationStylus:
        return true;
    default:
        return false;
    }
}

// tamanho que o conteúdo do painel pede, para abrir inteiro (sem cortar à direita)
QSize popupContentSize(QDockWidget *dw)
{
    QWidget *content = dw->widget();
    QSize want = content ? content->sizeHint() : QSize(280, 360);
    if (content) {
        want = want.expandedTo(content->minimumSizeHint());
        QList<QScrollArea*> areas = content->findChildren<QScrollArea*>();
        if (QScrollArea *self = qobject_cast<QScrollArea*>(content)) areas.prepend(self);
        Q_FOREACH (QScrollArea *sa, areas) {
            if (!sa->widget() || !sa->isVisibleTo(dw)) continue;
            QWidget *inner = sa->widget();
            QSize hint = inner->sizeHint().expandedTo(inner->minimumSizeHint());
            hint += QSize(2 * sa->frameWidth() + sa->verticalScrollBar()->sizeHint().width() + 4, 2 * sa->frameWidth() + 4);
            // a área de rolagem fica dentro de outras margens do painel
            const QSize extra = content->sizeHint() - sa->sizeHint();
            want = want.expandedTo(hint + QSize(qMax(0, extra.width()), qMax(0, extra.height())));
        }
    }
    int header = 0;
    if (QWidget *title = dw->titleBarWidget()) header = title->sizeHint().height();
    return QSize(want.width() + 2, want.height() + header + 2);
}

void storePinned(QDockWidget *dw, bool on)
{
    KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
    cfg.writeEntry(QStringLiteral("pinned_%1").arg(dw->objectName()).toUtf8().constData(), on);
}

// faixas de largura da pendência 5
int panelWidthFor(KisMainWindow *mw)
{
    return mw->width() >= 1000 ? 320 : 280;
}

bool canPin(KisMainWindow *mw)
{
    int railWidth = 0;
    if (QToolBar *nav = mw->findChild<QToolBar*>(QStringLiteral("nanquimTools"))) {
        if (nav->isVisible()) railWidth = nav->width();
    }
    return mw->width() - railWidth - panelWidthFor(mw) >= 360;
}

QFrame *panelHost(KisMainWindow *mw)
{
    QFrame *host = mw->findChild<QFrame*>(PANEL_HOST_ID);
    if (host) return host;
    host = new QFrame(mw);
    host->setObjectName(PANEL_HOST_ID);
    host->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(PANEL_HOST_STYLE))
                        + NanquimTheme::panelTextureRule(QStringLiteral("QFrame#nanquimPanelHost")));
    QVBoxLayout *l = new QVBoxLayout(host);
    l->setContentsMargins(1, 1, 1, 1);
    l->setSpacing(0);
    host->hide();
    return host;
}

QDockWidget *hostedDock(KisMainWindow *mw)
{
    QFrame *host = mw->findChild<QFrame*>(PANEL_HOST_ID);
    if (!host) return nullptr;
    Q_FOREACH (QDockWidget *dw, host->findChildren<QDockWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
        return dw;
    }
    return nullptr;
}

bool isRightEdgeDock(QDockWidget *dw)
{
    return dw && dw->objectName() == QLatin1String("KisLayerBox");
}

void placePanelHost(KisMainWindow *mw)
{
    QFrame *host = mw->findChild<QFrame*>(PANEL_HOST_ID);
    QWidget *central = mw->centralWidget();
    QDockWidget *dw = hostedDock(mw);
    if (!host || !central || !dw) return;
    const QRect area(central->mapTo(mw, QPoint(0, 0)), central->size());
    const int margin = 12;
    if (isRightEdgeDock(dw)) {
        // Camadas: sempre exclusivamente na lateral direita da tela (altura cheia),
        // nunca como pop-up abaixo do botão.
        int topInset = 0;
        int bottomInset = 0;
        if (QScreen *screen = mw->screen()) {
            const QRect avail = screen->availableGeometry();
            const int winTop = mw->mapToGlobal(QPoint(0, 0)).y();
            const int winBottom = mw->mapToGlobal(QPoint(0, mw->height())).y();
            topInset = qMax(0, avail.top() - winTop);
            bottomInset = qBound(0, winBottom - (avail.bottom() + 1), 160);
        }
        int topY = area.top() + ((canvasOnlyActive(mw) || s_focusMode) ? (topInset + 10) : 8);
        if (QWidget *fp = mw->findChild<QWidget*>(QStringLiteral("nanquimFocusPanels"))) {
            if (fp->isVisible()) topY = qMax(topY, fp->geometry().bottom() + 10);
        }
        const int bottomY = area.bottom() - bottomInset - 10;
        const int w = qMin(qMax(300, panelWidthFor(mw)), area.width() - 2 * margin);
        const int h = qMax(300, bottomY - topY + 1);
        const int x = area.right() - 8 - w + 1;
        host->setGeometry(NanquimWindowFit::fitRect(QRect(x, topY, w, h), NanquimWindowFit::usableInside(mw, 8)));
        host->raise();
        return;
    }
    QWidget *anchor = s_popupAnchor;
    const bool anchored = anchor && anchor->isVisible() && anchor->window() == mw
            && anchor->objectName() != QLatin1String("nanquimSwatch");
    if (anchored) {
        // pop-up preso ao botão, do tamanho do conteúdo (até caber na tela)
        const QSize want = popupContentSize(dw);
        const int w = qMin(qMax(qMax(280, panelWidthFor(mw)), want.width()), area.width() - 2 * margin);
        const int h = qMin(qMax(360, want.height()), area.height() - 2 * margin);
        const QRect a(anchor->mapTo(mw, QPoint(0, 0)), anchor->size());
        int x, y;
        const QString pop = anchor->property("nanquimPopup").toString();
        if (pop == QLatin1String("below")) {
            // cápsula do topo: abre logo abaixo, alinhado à direita do botão
            x = a.right() - w + 1;
            y = a.bottom() + 10;
        } else if (!pop.isEmpty()) {
            // coluna ("rail") abre para dentro da página; a faixa de camadas ("strip") também
            const bool toLeft = pop == QLatin1String("rail") ? railOnRight() : !railOnRight();
            QWidget *piece = anchor->parentWidget() ? anchor->parentWidget() : anchor;
            const QRect p(piece->mapTo(mw, QPoint(0, 0)), piece->size());
            x = toLeft ? p.left() - 12 - w : p.right() + 13;
            y = p.top();
        } else if (a.bottom() <= area.top() + 4) {
            // botão na barra do topo: abre logo abaixo, centrado no botão
            x = a.center().x() - w / 2;
            y = area.top() + 8;
        } else if (a.right() <= area.left() + 4) {
            x = area.left() + 8;
            y = a.top();
        } else if (a.left() >= area.right() - 4) {
            x = area.right() - 8 - w + 1;
            y = a.top();
        } else {
            // botão sobre a página (dock do polegar): abre ao lado
            x = railOnRight() ? a.left() - 12 - w : a.right() + 13;
            y = a.bottom() - h + 1;
        }
        x = qBound(area.left() + margin, x, area.right() - margin - w + 1);
        y = qBound(area.top() + 8, y, area.bottom() - margin - h + 1);
        host->setGeometry(NanquimWindowFit::fitRect(QRect(x, y, w, h), NanquimWindowFit::usableInside(mw, 8)));
    } else if (isPopoverDock(dw)) {
        // popover de cor ao lado da cor atual, do lado de dentro da página
        const int w = 280;
        const int h = qMin(440, area.height() - 2 * margin);
        int x = railOnRight() ? area.right() - margin - 80 - w : area.left() + margin + 80;
        int bottom = area.bottom() - 16;
        if (QWidget *swatch = mw->findChild<QWidget*>(QStringLiteral("nanquimSwatch"))) {
            if (swatch->isVisible()) {
                const QRect s(swatch->mapTo(mw, QPoint(0, 0)), swatch->size());
                x = railOnRight() ? s.left() - 12 - w : s.right() + 13;
                bottom = s.bottom();
            }
        }
        host->setGeometry(NanquimWindowFit::fitRect(QRect(x, qMax(area.top() + margin, bottom - h + 1), w, h), NanquimWindowFit::usableInside(mw, 8)));
    } else {
        const QSize want = popupContentSize(dw);
        const int w = qMin(qMax(panelWidthFor(mw), want.width()), area.width() - 2 * margin);
        const int h = qMin(qMax(360, want.height()), area.height() - 2 * margin);
        const int x = railOnRight() ? area.left() + margin : area.right() - margin - w + 1;
        host->setGeometry(NanquimWindowFit::fitRect(QRect(x, area.top() + margin, w, h), NanquimWindowFit::usableInside(mw, 8)));
    }
    host->raise();
}

// devolve o painel solto para a janela (o Krita guarda e restaura os painéis dela)
void returnToMainWindow(KisMainWindow *mw, QDockWidget *dw)
{
    if (!dw) return;
    QFrame *host = mw->findChild<QFrame*>(PANEL_HOST_ID);
    if (host && dw->parentWidget() == host) {
        host->layout()->removeWidget(dw);
        dw->hide();
        host->hide();
        mw->addDockWidget(panelArea(), dw);
        dw->hide();
    }
}

void dockPinned(KisMainWindow *mw, QDockWidget *dw)
{
    const Qt::DockWidgetArea area = panelArea();
    if (!mw->tabifiedDockWidgets(dw).isEmpty()) {
        mw->removeDockWidget(dw);
        mw->addDockWidget(area, dw);
    }
    if (dw->isFloating() || mw->dockWidgetArea(dw) != area) {
        dw->setFloating(false);
        mw->addDockWidget(area, dw);
    }
    const int width = panelWidthFor(mw);
    dw->setMinimumWidth(width);
    dw->setMaximumWidth(width);
    dw->show();
    dw->raise();
    flushLayouts();
    mw->resizeDocks({dw}, {width}, Qt::Horizontal);
}

class HostContentWatcher : public QObject
{
public:
    HostContentWatcher(KisMainWindow *mw, QObject *parent) : QObject(parent), m_mw(mw) {}
protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::LayoutRequest && m_mw && !m_pending) {
            m_pending = true;
            QPointer<HostContentWatcher> self(this);
            QTimer::singleShot(0, this, [self]() {
                if (!self) return;
                self->m_pending = false;
                if (!self->m_mw) return;
                QFrame *host = self->m_mw->findChild<QFrame*>(PANEL_HOST_ID);
                if (host && host->isVisible()) placePanelHost(self->m_mw);
            });
        }
        return false;
    }
private:
    QPointer<KisMainWindow> m_mw;
    bool m_pending = false;
};

// O painel do Krita é quadrado e cobria os cantos redondos da moldura; aqui ele é
// recortado enquanto está nela e volta a ser inteiro quando sai.
class HostCornerCutter : public QObject
{
public:
    explicit HostCornerCutter(QDockWidget *dw) : QObject(dw) { dw->installEventFilter(this); }
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Resize || e->type() == QEvent::ParentChange || e->type() == QEvent::Show) {
            QWidget *w = static_cast<QWidget*>(o);
            if (w->parentWidget() && w->parentWidget()->objectName() == PANEL_HOST_ID) {
                const qreal r = NanquimTheme::Ui::RadiusCard - 1;
                QPainterPath shape;
                shape.addRoundedRect(QRectF(w->rect()), r, r);
                w->setMask(QRegion(shape.toFillPolygon().toPolygon()));
            } else {
                w->clearMask();
            }
        }
        return false;
    }
};

void showHosted(KisMainWindow *mw, QDockWidget *dw, bool animate)
{
    QFrame *host = panelHost(mw);
    if (!dw->property("nanquimCorners").toBool()) {
        dw->setProperty("nanquimCorners", true);
        new HostCornerCutter(dw);
    }
    if (!dw->property("nanquimContentWatch").toBool() && dw->widget()) {
        dw->setProperty("nanquimContentWatch", true);
        HostContentWatcher *watch = new HostContentWatcher(mw, dw);
        dw->widget()->installEventFilter(watch);
        Q_FOREACH (QScrollArea *sa, dw->widget()->findChildren<QScrollArea*>()) {
            if (sa->widget()) sa->widget()->installEventFilter(watch);
        }
    }
    if (dw->parentWidget() != host) {
        mw->removeDockWidget(dw);
        dw->setParent(host);
        dw->setMinimumWidth(0);
        dw->setMaximumWidth(QWIDGETSIZE_MAX);
        host->layout()->addWidget(dw);
    }
    dw->show();
    host->setProperty("nanquimDrawerClosing", false);
    placePanelHost(mw);
    const bool rightDrawer = isRightEdgeDock(dw);
    const bool reduced = reducedMotionEnabled();
    if (!animate) {
        host->show();
        host->raise();
        return;
    }
    if (rightDrawer) {
        // Gaveta de Camadas na direita: foto leve (NanquimOverlay) para não redesenhar
        // a lista de camadas na CPU a cada quadro por cima do OpenGL (AUDITORIA-interface.md).
        host->ensurePolished();
        if (host->layout()) host->layout()->activate();
        const QRect geom = host->geometry();
        const QPixmap shot = lightShot(host->grab());
        if (!shot.isNull() && !geom.isEmpty()) {
            const qreal slideDist = qMin<qreal>(geom.width(), 240.0);
            QPointer<QFrame> guard(host);
            NanquimOverlay *o = new NanquimOverlay(mw, geom, [shot, slideDist, reduced](QPainter &g, const QRect &, qreal p) {
                g.setOpacity(qBound(0.0, p * 1.4, 1.0));
                g.drawPixmap(reduced ? QPointF(0, 0) : QPointF((1.0 - p) * slideDist, 0), shot);
            });
            runOverlay(s_hostOverlay, o, reduced ? NanquimTheme::Ui::MotionFast : NanquimTheme::Ui::MotionMedium,
                       drawerEase(), [guard]() {
                if (guard) {
                    guard->show();
                    guard->raise();
                }
            }, QStringLiteral("Gaveta abrindo"));
            return;
        }
        host->show();
        host->raise();
        return;
    }
    // a "foto" do painel desliza para dentro; o painel de verdade aparece no fim
    host->ensurePolished();
    if (host->layout()) host->layout()->activate();
    const QRect geom = host->geometry();
    const QPixmap shot = lightShot(host->grab());
    const int direction = rightDrawer ? +1 : ((isPopoverDock(dw) || s_popupAnchor) ? 0 : (railOnRight() ? -1 : +1));
    const qreal slideDist = rightDrawer ? qMin<qreal>(geom.width(), 240.0) : qreal(SLIDE);
    // Origem real do popover: nasce do botão-âncora (topo direito no Modo Foco), não da base esquerda
    QPointF popOrigin(geom.width(), 0.0);
    if (s_popupAnchor && s_popupAnchor->isVisible()) {
        const QPoint a = s_popupAnchor->mapTo(mw, s_popupAnchor->rect().center()) - geom.topLeft();
        popOrigin = QPointF(qBound<qreal>(0.0, a.x(), geom.width()),
                            qBound<qreal>(0.0, a.y(), geom.height()));
    } else if (!railOnRight()) {
        popOrigin = QPointF(0.0, 0.0);
    }
    QPointer<QFrame> guard(host);
    NanquimOverlay *o = new NanquimOverlay(mw, geom, [shot, direction, slideDist, popOrigin, reduced](QPainter &g, const QRect &, qreal p) {
        g.setOpacity(qBound(0.0, p * 1.4, 1.0));
        if (reduced) {
            g.drawPixmap(QPointF(0, 0), shot);
            return;
        }
        if (direction == 0) {
            const qreal s = 0.95 + 0.05 * p;
            g.translate(popOrigin);
            g.scale(s, s);
            g.translate(-popOrigin);
            g.drawPixmap(QPointF(0, 0), shot);
        } else {
            g.drawPixmap(QPointF(direction * (1.0 - p) * slideDist, 0), shot);
        }
    });
    runOverlay(s_hostOverlay, o, reduced ? 110 : (direction == 0 ? 140 : 165), uiEaseOut(), [guard]() {
        if (guard) {
            guard->show();
            guard->raise();
        }
    }, QStringLiteral("Painel abrindo"));
}

bool panelOpen(KisMainWindow *mw, QDockWidget *dw);

void closePanel(KisMainWindow *mw, QDockWidget *dw, bool animate)
{
    if (!panelOpen(mw, dw)) return;
    s_popupAnchor.clear();   // a âncora é do pop-up aberto; fechou, não sobra
    QFrame *host = mw->findChild<QFrame*>(PANEL_HOST_ID);
    const bool wasFocusPinned = host && host->property("nanquimFocusPinned").toBool();
    if (host) host->setProperty("nanquimFocusPinned", false);
    if (wasFocusPinned && animate && dw) {
        KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
        const QString nm = dw->objectName();
        if (nm == QLatin1String("KisLayerBox")) cfg.writeEntry("focusShowLayers", false);
        else if (nm == COLOR_DOCK_NAME || nm == QLatin1String("ColorSelectorNg")
                 || nm == QLatin1String("WideGamutColorSelector")) cfg.writeEntry("focusShowColor", false);
        cfg.sync();
    }
    const bool hosted = host && dw->parentWidget() == host;
    const bool rightDrawer = isRightEdgeDock(dw);
    const bool reduced = reducedMotionEnabled();
    if (host) {
        host->setProperty("nanquimDrawerClosing", false);
        if (QPropertyAnimation *anim = host->findChild<QPropertyAnimation*>(QStringLiteral("nanquimDrawerAnim"), Qt::FindDirectChildrenOnly)) {
            anim->stop();
        }
    }
    QWidget *shown = hosted ? static_cast<QWidget*>(host) : static_cast<QWidget*>(dw);
    const QRect geom(shown->mapTo(mw, QPoint(0, 0)), shown->size());
    const QPixmap shot = animate && shown->isVisible() ? lightShot(shown->grab()) : QPixmap();
    if (hosted) {
        returnToMainWindow(mw, dw);
    } else {
        dw->hide();
    }
    syncFocusPanelButtons(mw);
    if (animate) {
        if (rightDrawer && !shot.isNull() && !geom.isEmpty()) {
            const qreal slideDist = qMin<qreal>(geom.width(), 240.0);
            NanquimOverlay *o = new NanquimOverlay(mw, geom, [shot, slideDist, reduced](QPainter &g, const QRect &, qreal p) {
                g.setOpacity(qBound(0.0, 1.0 - p, 1.0));
                g.drawPixmap(reduced ? QPointF(0, 0) : QPointF(p * slideDist, 0), shot);
            });
            runOverlay(s_hostOverlay, o, NanquimTheme::Ui::MotionFast, uiEaseExit(), {}, QStringLiteral("Gaveta fechando"));
            return;
        }
        const int direction = hosted ? 0 : (railOnRight() ? -1 : +1);
        if (direction == 0) {
            NanquimOverlay *o = new NanquimOverlay(mw, geom, [shot](QPainter &g, const QRect &, qreal p) {
                g.setOpacity(1.0 - p);
                g.drawPixmap(QPointF(0, 0), shot);
            });
            runOverlay(s_hostOverlay, o, NanquimTheme::Ui::MotionFast, uiEaseOut(), {}, QStringLiteral("Painel fechando"));
        } else {
            animateOut(hosted ? s_hostOverlay : s_panelOverlay, mw, geom, shot, direction);
        }
    }
}

void setPanelPinned(KisMainWindow *mw, QDockWidget *dw, bool pinned);

// aberto de verdade (considera fechando como fechado para permitir reabrir no meio do deslize)
bool panelOpen(KisMainWindow *mw, QDockWidget *dw)
{
    if (!dw) return false;
    QFrame *host = mw->findChild<QFrame*>(PANEL_HOST_ID);
    if (host && dw->parentWidget() == host) {
        if (host->property("nanquimDrawerClosing").toBool()) return false;
        return !dw->isHidden();
    }
    return dw->isVisible();
}

// cria uma camada de ajuste não destrutiva já configurada com o filtro escolhido
// (ex.: Mapa de degradê, Curvas, HSV, Níveis) e abre direto o painel de edição dela
void addQuickAdjustmentLayer(KisMainWindow *mw, const QString &filterId, const QString &layerTitle)
{
    if (!mw) return;
    KisViewManager *vm = mw->viewManager();
    if (!vm || !vm->image() || !vm->nodeManager()) return;
    KisFilterSP filter = KisFilterRegistry::instance()->value(filterId);
    if (!filter) {
        if (QAction *a = act(mw, "add_new_adjustment_layer")) a->trigger();
        return;
    }
    KisFilterConfigurationSP cfg = filter->defaultConfiguration(KisGlobalResourcesInterface::instance());
    if (!cfg) {
        if (QAction *a = act(mw, "add_new_adjustment_layer")) a->trigger();
        return;
    }
    KisImageWSP image = vm->image();
    KisNodeManager *nm = vm->nodeManager();
    KisNodeSP active = nm->activeNode();
    KisNodeSP aboveThis = active;
    if (active && active->inherits("KisMask") && active->parent()) {
        aboveThis = active->parent();
    }
    KisNodeSP parent = (aboveThis && aboveThis->parent())
            ? aboveThis->parent()
            : KisNodeSP(image->rootLayer());
    KisAdjustmentLayerSP adj(new KisAdjustmentLayer(
        image,
        image->nextLayerName(layerTitle),
        cfg->cloneWithResourcesSnapshot(),
        vm->selection()));
    nm->addNodesDirect({KisNodeSP(adj)}, parent, aboveThis);
    QPointer<KisMainWindow> mwGuard(mw);
    QTimer::singleShot(80, mw, [mwGuard, adj]() {
        if (!mwGuard || !adj || !mwGuard->viewManager() || !mwGuard->viewManager()->nodeManager()) return;
        KisViewManager *v = mwGuard->viewManager();
        if (v->image()) v->image()->waitForDone();
        v->nodeManager()->slotImageRequestNodeReselection(adj, {KisNodeSP(adj)});
        v->nodeManager()->nodeProperties(adj);
    });
}

// barra rápida estilo Photoshop / Clip Studio no topo do painel de Camadas
QWidget *buildLayerQuickBar(KisMainWindow *mw, QWidget *parent)
{
    QWidget *bar = new QWidget(parent);
    bar->setObjectName(QStringLiteral("nanquimLayerQuickBar"));
    QGridLayout *g = new QGridLayout(bar);
    g->setContentsMargins(10, 8, 10, 8);
    g->setHorizontalSpacing(6);
    g->setVerticalSpacing(6);

    auto makeChip = [&](const QString &label, const QString &tip, bool accent = false) {
        QToolButton *b = new QToolButton(bar);
        b->setObjectName(accent ? QStringLiteral("nanquimLayerChipAccent")
                                : QStringLiteral("nanquimLayerChip"));
        b->setText(label);
        b->setToolTip(tip);
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setCursor(Qt::PointingHandCursor);
        return b;
    };

    // Linha 1: criação e máscaras do dia a dia (rótulo curto para nunca cortar em 4 colunas)
    QToolButton *addLayer = makeChip(i18n("+ Nova"), i18n("Nova camada de pintura"));
    QObject::connect(addLayer, &QToolButton::clicked, mw, [mw]() {
        if (QAction *a = act(mw, "add_new_paint_layer")) a->trigger();
    });

    QToolButton *addLine = makeChip(i18n("+ Traço"), i18n("Nova camada de traço: cada linha continua podendo ser corrigida depois"));
    QObject::connect(addLine, &QToolButton::clicked, mw, [mw]() { newLineLayer(mw); });

    // máscara de corte (Photoshop) = "Herdar alfa" do Krita: a camada só aparece onde a de baixo tem tinta
    QToolButton *clipBtn = makeChip(i18n("Máscara de corte"),
                                    i18n("Máscara de corte: a camada só aparece onde a de baixo tem tinta (liga e desliga)"));
    QObject::connect(clipBtn, &QToolButton::clicked, mw, [mw]() {
        QAction *tog = act(mw, "toggle_layer_inherit_alpha");
        if (!tog) return;
        KisViewManager *vm = mw->viewManager();
        KisNodeManager *nm = vm ? vm->nodeManager() : nullptr;
        KisNodeSP node = nm ? nm->activeNode() : KisNodeSP();
        KisLayer *layer = node ? qobject_cast<KisLayer*>(node.data()) : nullptr;
        // Como no Photoshop: recorta só na camada logo abaixo. O "Herdar alfa" do Krita sozinho usa
        // tudo o que há abaixo no mesmo grupo (um fundo opaco anula o recorte), então a camada
        // de baixo e esta vão juntas para um grupo e o recorte vale só dentro dele.
        KisNodeSP base = node ? node->prevSibling() : KisNodeSP();
        KisLayer *baseLayer = base ? qobject_cast<KisLayer*>(base.data()) : nullptr;
        const bool alreadyOn = layer && layer->alphaChannelDisabled();
        const bool baseClipped = baseLayer && baseLayer->alphaChannelDisabled();
        QAction *group = act(mw, "create_quick_group");
        if (layer && baseLayer && !alreadyOn && !baseClipped && group) {
            nm->slotImageRequestNodeReselection(node, KisNodeList({node, base}));
            group->trigger();
            if (KisImageSP img = vm->image()) img->waitForDone();
            nm->slotImageRequestNodeReselection(node, KisNodeList({node}));
        }
        tog->trigger();
        if (tog->isCheckable()) {
            showToast(mw, tog->isChecked() ? i18n("Máscara de corte ligada na camada de baixo")
                                           : i18n("Máscara de corte desligada"));
        }
    });

    QToolButton *maskBtn = makeChip(i18n("Máscara"),
                                    i18n("Máscaras: de camada, de degradê, de colorização, de filtro e de seleção"));
    maskBtn->setPopupMode(QToolButton::InstantPopup);
    QMenu *maskMenu = new QMenu(maskBtn);
    // máscara sempre entra na camada, nunca dentro de outra máscara
    auto addMask = [mw](const char *actionId, bool thenGradient) {
        if (KisViewManager *vm = mw->viewManager()) {
            if (KisNodeManager *nm = vm->nodeManager()) {
                KisNodeSP active = nm->activeNode();
                if (active && active->inherits("KisMask") && active->parent()) {
                    nm->slotImageRequestNodeReselection(active->parent(), {active->parent()});
                }
            }
        }
        if (QAction *a = act(mw, actionId)) a->trigger();
        if (thenGradient) {
            QPointer<KisMainWindow> g(mw);
            QTimer::singleShot(120, mw, [g]() {
                if (!g) return;
                if (QAction *t = act(g, "KritaFill/KisToolGradient")) t->trigger();
                showToast(g, i18n("Arraste no quadro: branco revela, preto esconde"));
            });
        }
    };
    QObject::connect(maskMenu, &QMenu::aboutToShow, mw, [mw, maskMenu, addMask]() {
        maskMenu->clear();
        KisNodeSP active = (mw->viewManager() && mw->viewManager()->nodeManager())
                ? mw->viewManager()->nodeManager()->activeNode() : KisNodeSP();
        if (active && active->inherits("KisMask")) {
            maskMenu->addAction(i18n("Inverter máscara"), mw, [mw]() {
                if (QAction *a = act(mw, "invert")) a->trigger();
            });
            maskMenu->addAction(active->visible() ? i18n("Desativar máscara") : i18n("Ativar máscara"), mw, [mw]() {
                if (QAction *a = act(mw, "toggle_layer_visibility")) a->trigger();
            });
            maskMenu->addAction(i18n("Aplicar máscara na camada"), mw, [mw]() {
                if (QAction *a = act(mw, "flatten_layer")) a->trigger();
            });
            maskMenu->addSeparator();
        }
        maskMenu->addAction(designIcon(Svg::MASK_LAYER), i18n("Máscara de camada (pintar para esconder)"), mw, [addMask]() { addMask("add_new_transparency_mask", false); });
        maskMenu->addAction(designIcon(Svg::MASK_GRADIENT), i18n("Máscara de degradê (some suave)"), mw, [addMask]() { addMask("add_new_transparency_mask", true); });
        maskMenu->addAction(designIcon(Svg::MASK_COLORIZE), i18n("Máscara de colorização (cor automática)"), mw, [addMask]() { addMask("add_new_colorize_mask", false); });
        maskMenu->addAction(designIcon(Svg::MASK_FILTER), i18n("Máscara de filtro (efeito só numa parte)"), mw, [addMask]() { addMask("add_new_filter_mask", false); });
        maskMenu->addAction(designIcon(Svg::MASK_SELECTION), i18n("Máscara de seleção"), mw, [addMask]() { addMask("add_new_selection_mask", false); });
    });
    maskBtn->setMenu(maskMenu);

    // Presets prontos de Mapa de degradê (1 toque cria camada de ajuste já configurada)
    auto addGradientMapPreset = [mw](const QString &title, const QVector<QPair<qreal, QColor>> &stops) {
        KisViewManager *vm = mw->viewManager();
        if (!vm || !vm->image() || !vm->nodeManager()) return;
        KisFilterSP filter = KisFilterRegistry::instance()->value(QStringLiteral("gradientmap"));
        if (!filter) {
            addQuickAdjustmentLayer(mw, QStringLiteral("gradientmap"), title);
            return;
        }
        KisFilterConfigurationSP cfg = filter->defaultConfiguration(KisGlobalResourcesInterface::instance());
        if (!cfg) return;
        QString xml = QStringLiteral("<gradient type=\"stop\" name=\"%1\">").arg(title.toHtmlEscaped());
        for (const auto &st : stops) {
            xml += QStringLiteral("<stop offset=\"%1\" bitdepth=\"U8\" alpha=\"1\" stoptype=\"0\">"
                                  "<sRGB r=\"%2\" g=\"%3\" b=\"%4\"/></stop>")
                    .arg(QString::number(st.first, 'f', 3))
                    .arg(QString::number(st.second.redF(), 'f', 4))
                    .arg(QString::number(st.second.greenF(), 'f', 4))
                    .arg(QString::number(st.second.blueF(), 'f', 4));
        }
        xml += QStringLiteral("</gradient>");
        cfg->setProperty(QStringLiteral("gradientXML"), xml);
        cfg->setProperty(QStringLiteral("colorMode"), 0);

        KisImageWSP image = vm->image();
        KisNodeManager *nm = vm->nodeManager();
        KisNodeSP active = nm->activeNode();
        KisNodeSP aboveThis = (active && active->inherits("KisMask") && active->parent()) ? active->parent() : active;
        KisNodeSP parent = (aboveThis && aboveThis->parent()) ? aboveThis->parent() : KisNodeSP(image->rootLayer());
        KisAdjustmentLayerSP adj(new KisAdjustmentLayer(
            image, image->nextLayerName(title), cfg->cloneWithResourcesSnapshot(), vm->selection()));
        nm->addNodesDirect({KisNodeSP(adj)}, parent, aboveThis);
        showToast(mw, i18n("Mapa de degradê aplicado: %1", title));
    };

    // Linha 2: ajustes não destrutivos (Mapa de degradê em destaque), travar alfa e mais ações
    QToolButton *adjBtn = makeChip(i18n("Ajustes"),
                                   i18n("Camadas de ajuste não destrutivas: Mapa de degradê, Curvas, HSV, Níveis…"),
                                   true);
    adjBtn->setPopupMode(QToolButton::InstantPopup);
    QMenu *adjMenu = new QMenu(adjBtn);
    QObject::connect(adjMenu, &QMenu::aboutToShow, mw, [mw, adjMenu, addGradientMapPreset]() {
        adjMenu->clear();
        adjMenu->addAction(i18n("Mapa de degradê (personalizado)…"), mw, [mw]() {
            addQuickAdjustmentLayer(mw, QStringLiteral("gradientmap"), i18n("Mapa de degradê"));
        });
        QMenu *gmSub = adjMenu->addMenu(i18n("Mapa de degradê pronto"));
        gmSub->addAction(i18n("P&B Alto Contraste (Mangá)"), mw, [addGradientMapPreset]() {
            addGradientMapPreset(i18n("Degradê · P&B Mangá"), {
                {0.0, QColor(0x0c, 0x0c, 0x0f)}, {0.42, QColor(0x3a, 0x3c, 0x42)},
                {0.62, QColor(0xd2, 0xd4, 0xd8)}, {1.0, QColor(0xfc, 0xfc, 0xfa)}
            });
        });
        gmSub->addAction(i18n("Sépia Clássico"), mw, [addGradientMapPreset]() {
            addGradientMapPreset(i18n("Degradê · Sépia"), {
                {0.0, QColor(0x1e, 0x12, 0x0b)}, {0.48, QColor(0x7c, 0x52, 0x34)},
                {1.0, QColor(0xf4, 0xe4, 0xc8)}
            });
        });
        gmSub->addAction(i18n("Noite Azul (Anime)"), mw, [addGradientMapPreset]() {
            addGradientMapPreset(i18n("Degradê · Noite Azul"), {
                {0.0, QColor(0x0a, 0x10, 0x26)}, {0.45, QColor(0x26, 0x4b, 0x8a)},
                {0.82, QColor(0x8c, 0xba, 0xe8)}, {1.0, QColor(0xf0, 0xf6, 0xff)}
            });
        });
        gmSub->addAction(i18n("Quente / Frio (Cinema)"), mw, [addGradientMapPreset]() {
            addGradientMapPreset(i18n("Degradê · Quente/Frio"), {
                {0.0, QColor(0x10, 0x1a, 0x30)}, {0.42, QColor(0x3a, 0x56, 0x7a)},
                {0.72, QColor(0xd6, 0x7c, 0x48)}, {1.0, QColor(0xff, 0xec, 0xc8)}
            });
        });
        gmSub->addAction(i18n("Sombra Roxa (HQ)"), mw, [addGradientMapPreset]() {
            addGradientMapPreset(i18n("Degradê · Sombra Roxa"), {
                {0.0, QColor(0x16, 0x0b, 0x28)}, {0.50, QColor(0x6e, 0x34, 0x82)},
                {0.85, QColor(0xe6, 0x9c, 0xa8)}, {1.0, QColor(0xff, 0xf2, 0xe8)}
            });
        });
        adjMenu->addSeparator();
        adjMenu->addAction(i18n("Curvas de tons"), mw, [mw]() {
            addQuickAdjustmentLayer(mw, QStringLiteral("perchannel"), i18n("Curvas de tons"));
        });
        adjMenu->addAction(i18n("Matiz e Saturação (HSV)"), mw, [mw]() {
            addQuickAdjustmentLayer(mw, QStringLiteral("hsvadjustment"), i18n("Matiz e Saturação"));
        });
        adjMenu->addAction(i18n("Níveis"), mw, [mw]() {
            addQuickAdjustmentLayer(mw, QStringLiteral("levels"), i18n("Níveis"));
        });
        adjMenu->addAction(i18n("Balanço de cores"), mw, [mw]() {
            addQuickAdjustmentLayer(mw, QStringLiteral("colorbalance"), i18n("Balanço de cores"));
        });
        adjMenu->addAction(i18n("Preto e branco"), mw, [mw]() {
            addQuickAdjustmentLayer(mw, QStringLiteral("desaturate"), i18n("Preto e branco"));
        });
        adjMenu->addSeparator();
        adjMenu->addAction(i18n("Preenchimento: cor, degradê ou padrão…"), mw, [mw]() {
            if (QAction *a = act(mw, "add_new_fill_layer")) a->trigger();
        });
        adjMenu->addAction(i18n("Todos os filtros e ajustes…"), mw, [mw]() {
            if (QAction *a = act(mw, "add_new_adjustment_layer")) a->trigger();
        });
    });
    adjBtn->setMenu(adjMenu);

    QToolButton *alphaBtn = makeChip(i18n("Travar alfa"),
                                     i18n("Travar transparência (Alpha Lock) — pinta só onde já há tinta"));
    QObject::connect(alphaBtn, &QToolButton::clicked, mw, [mw]() {
        if (QAction *a = act(mw, "toggle_layer_alpha_lock")) a->trigger();
    });

    QToolButton *moreBtn = makeChip(i18n("Mais"), i18n("Duplicar, agrupar, mesclar e editar ajuste"));
    moreBtn->setPopupMode(QToolButton::InstantPopup);
    QMenu *moreMenu = new QMenu(moreBtn);
    QObject::connect(moreMenu, &QMenu::aboutToShow, mw, [mw, moreMenu]() {
        moreMenu->clear();
        moreMenu->addAction(i18n("Como usar camadas e máscaras…"), mw, [mw]() { showLayersGuideSheet(mw); });
        moreMenu->addSeparator();
        moreMenu->addAction(i18n("Editar ajuste / Propriedades…"), mw, [mw]() {
            if (KisViewManager *vm = mw->viewManager()) {
                if (KisNodeManager *nm = vm->nodeManager()) {
                    if (KisNodeSP active = nm->activeNode()) nm->nodeProperties(active);
                }
            }
        });
        moreMenu->addSeparator();
        KisNodeSP now = mw->viewManager() ? mw->viewManager()->activeNode() : KisNodeSP();
        if (now && now->inherits("KisPaintLayer")) {
            moreMenu->addAction(NanquimLine::isLineLayer(now) ? i18n("Virar camada comum") : i18n("Virar camada de traço"), mw,
                                [mw]() { toggleLineLayer(mw); });
        }
        moreMenu->addAction(i18n("Duplicar camada"), mw, [mw]() {
            if (QAction *a = act(mw, "duplicatelayer")) a->trigger();
        });
        moreMenu->addAction(i18n("Recorte em grupo (camada + recorte)"), mw, [mw]() {
            if (QAction *a = act(mw, "create_quick_clipping_group")) a->trigger();
        });
        moreMenu->addAction(i18n("Agrupar em pasta"), mw, [mw]() {
            if (QAction *a = act(mw, "create_quick_group")) a->trigger();
        });
        moreMenu->addAction(i18n("Mesclar com a de baixo"), mw, [mw]() {
            if (QAction *a = act(mw, "merge_layer")) a->trigger();
        });
        moreMenu->addAction(i18n("Nova camada a partir do visível"), mw, [mw]() {
            if (QAction *a = act(mw, "new_from_visible")) a->trigger();
        });
    });
    moreBtn->setMenu(moreMenu);

    // Atualizar colorização: só aparece com uma máscara de colorização selecionada,
    // então não pesa no painel o resto do tempo.
    QToolButton *colorizeBtn = makeChip(i18n("Atualizar colorização"),
                                        i18n("Aplica as cores da máscara de colorização selecionada"),
                                        true);
    colorizeBtn->setIcon(designIcon(Svg::MASK_COLORIZE, 18));
    colorizeBtn->setIconSize(QSize(18, 18));
    colorizeBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    colorizeBtn->setVisible(false);
    QObject::connect(colorizeBtn, &QToolButton::clicked, mw, [mw]() {
        if (QAction *t = act(mw, "KritaShape/KisToolLazyBrush")) t->trigger();
        QPointer<KisMainWindow> g(mw);
        QTimer::singleShot(180, mw, [g]() {
            if (!g) return;
            const QList<QAbstractButton*> buttons = g->findChildren<QAbstractButton*>();
            for (QAbstractButton *b : buttons) {
                const QString t = b->text().remove(QLatin1Char('&')).trimmed();
                if (t == QLatin1String("Atualizar") || t == QLatin1String("Update")) {
                    b->click();
                    showToast(g, i18n("Colorização atualizada"));
                    return;
                }
            }
            showToast(g, i18n("Abra Opções da ferramenta e toque em Atualizar"));
        });
    });
    QPointer<QToolButton> colorizeGuard(colorizeBtn);
    auto watchedNm = std::make_shared<QPointer<KisNodeManager>>();
    auto syncColorizeBtn = [mw, colorizeGuard](KisNodeSP node = KisNodeSP()) {
        if (!colorizeGuard) return;
        if (!node) {
            if (KisViewManager *vm = mw->viewManager()) {
                if (KisNodeManager *nm = vm->nodeManager()) node = nm->activeNode();
            }
        }
        const bool on = node && node->inherits("KisColorizeMask");
        if (colorizeGuard->isVisible() != on) colorizeGuard->setVisible(on);
    };
    auto attachColorizeNodeSignal = [mw, bar, watchedNm, syncColorizeBtn]() {
        if (KisViewManager *vm = mw->viewManager()) {
            if (KisNodeManager *nm = vm->nodeManager()) {
                if (watchedNm->data() != nm) {
                    *watchedNm = nm;
                    QObject::connect(nm, &KisNodeManager::sigNodeActivated, bar,
                                     [syncColorizeBtn](KisNodeSP n) { syncColorizeBtn(n); });
                }
            }
        }
        syncColorizeBtn();
    };
    QObject::connect(mw, &KisMainWindow::activeViewChanged, bar, attachColorizeNodeSignal);
    QTimer::singleShot(0, bar, attachColorizeNodeSignal);

    // cada um com a largura do próprio nome: em partes iguais, "Máscara" saía cortado
    const auto row = [g](int at, const QList<QToolButton*> &chips) {
        QHBoxLayout *line = new QHBoxLayout();
        line->setSpacing(6);
        for (QToolButton *b : chips) line->addWidget(b, 4 + b->text().size());
        g->addLayout(line, at, 0);
    };
    row(0, {addLayer, addLine, maskBtn, moreBtn});
    row(1, {adjBtn, clipBtn, alphaBtn});
    g->addWidget(colorizeBtn, 2, 0);
    return bar;
}

// cabeçalho do painel: título, alfinete e fechar (no lugar do título do Krita)
void ensurePanelHeader(KisMainWindow *mw, QDockWidget *dw)
{
    if (!dw || isPopoverDock(dw) || dw->property("nanquimHeader").toBool()) return;
    dw->setProperty("nanquimHeader", true);
    QWidget *header = new QWidget(dw);
    header->setObjectName(QStringLiteral("nanquimPanelHeader"));
    header->setAttribute(Qt::WA_StyledBackground);
    header->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(PANEL_HOST_STYLE)));
    QVBoxLayout *outer = new QVBoxLayout(header);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    QHBoxLayout *l = new QHBoxLayout();
    l->setContentsMargins(16, 6, 6, 6);
    l->setSpacing(2);
    QLabel *title = new QLabel(dw->windowTitle(), header);
    l->addWidget(title, 1);
    QObject::connect(dw, &QDockWidget::windowTitleChanged, title, &QLabel::setText);
    QToolButton *pin = iconButton(header, i18n("Fixar painel"), designIcon(SVG_PIN, 22), true);
    pin->setObjectName(QStringLiteral("nanquimPin"));
    pin->setChecked(isPinned(dw));
    QToolButton *close = iconButton(header, i18n("Fechar"), designIcon(SVG_CLOSE, 22));
    pin->setVisible(false);   // build 60: pop-ups não se fixam
    l->addWidget(pin);
    l->addWidget(close);
    outer->addLayout(l);
    if (isRightEdgeDock(dw)) {
        outer->addWidget(buildLayerQuickBar(mw, header));
    }
    QPointer<QDockWidget> guard(dw);
    QObject::connect(pin, &QToolButton::clicked, mw, [mw, guard](bool on) {
        if (guard) setPanelPinned(mw, guard, on);
    });
    QObject::connect(close, &QToolButton::clicked, mw, [mw, guard]() {
        if (guard) closePanel(mw, guard, true);
    });
    dw->setTitleBarWidget(header);
}

void syncPinButton(KisMainWindow *mw, QDockWidget *dw)
{
    if (QToolButton *pin = dw->findChild<QToolButton*>(QStringLiteral("nanquimPin"))) {
        QSignalBlocker block(pin);
        pin->setChecked(isPinned(dw));
        pin->setEnabled(isPinned(dw) || canPin(mw));
        pin->setToolTip(pin->isEnabled() ? i18n("Fixar painel") : i18n("Sem espaço para fixar nesta largura"));
    }
}

void setPanelPinned(KisMainWindow *mw, QDockWidget *dw, bool pinned)
{
    if (pinned && !canPin(mw)) pinned = false;
    storePinned(dw, pinned);
    if (pinned) {
        returnToMainWindow(mw, dw);
        dockPinned(mw, dw);
    } else {
        dw->setMinimumWidth(0);
        dw->setMaximumWidth(QWIDGETSIZE_MAX);
        showHosted(mw, dw, false);
    }
    syncPinButton(mw, dw);
}

// Toca num painel: abre do lado oposto ao da barra (um de cada vez) ou fecha.
void togglePanel(KisMainWindow *mw, QDockWidget *dw)
{
    if (!dw) {
        return;
    }
    if (panelOpen(mw, dw)) {
        closePanel(mw, dw, true);
        return;
    }
    setBrushPanelVisible(mw, false);
    Q_FOREACH (QDockWidget *other, mw->dockWidgets()) {
        // no modo Clássico os painéis moram na janela: só sai o que estava solto sobre a página
        if (isClassicMode() && other != hostedDock(mw)) continue;
        if (other != dw && panelOpen(mw, other)) {
            closePanel(mw, other, false);
        }
    }
    ensurePanelHeader(mw, dw);
    syncPinButton(mw, dw);
    if (isPinned(dw) && canPin(mw)) {
        dockPinned(mw, dw);
        animateIn(s_panelOverlay, mw, dw, railOnRight() ? -1 : +1, dw->palette().color(QPalette::Window));
    } else {
        showHosted(mw, dw, true);
    }
}

// abre (ou fecha) o painel preso ao botão que foi tocado
void togglePanelFrom(KisMainWindow *mw, QDockWidget *dw, QWidget *anchor)
{
    if (dw && !panelOpen(mw, dw)) s_popupAnchor = anchor;
    togglePanel(mw, dw);
}

// Pop-up fecha com um toque fora dele. Na página, o toque só fecha: não vira
// traço nem move a tela. No botão que abriu, o próprio botão fecha.
const QString BRUSH_PANEL_ID_EARLY = QStringLiteral("nanquimBrushPanel");

class PanelCloser : public QObject
{
public:
    explicit PanelCloser(KisMainWindow *mw) : QObject(mw), m_mw(mw) {}
protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        const QEvent::Type t = e->type();
        // o app dormiu no meio do gesto: não engolir o desenho ao voltar
        if (t == QEvent::ApplicationStateChange) m_eating = false;
        const bool isMouse = t == QEvent::MouseButtonPress || t == QEvent::MouseMove
                || t == QEvent::MouseButtonRelease || t == QEvent::MouseButtonDblClick;
        if (m_eating) {
            // segurança: se a solta se perder (caneta saiu de proximidade, driver
            // engoliu o evento), o "comer" tem que acabar sozinho
            if (t == QEvent::TabletLeaveProximity
                    || (m_eatStart.isValid() && m_eatStart.elapsed() > 2500)) {
                m_eating = false;
            } else if (t == QEvent::TabletMove || t == QEvent::TouchUpdate || t == QEvent::TabletPress
                    || t == QEvent::TabletRelease || t == QEvent::TouchEnd || t == QEvent::TouchCancel
                    || isMouse) {
                e->accept();
                if (t == QEvent::TabletRelease || t == QEvent::TouchEnd || t == QEvent::TouchCancel
                        || t == QEvent::MouseButtonRelease) {
                    m_eating = false;
                    m_grace.start();   // o Qt pode gerar um clique do mouse depois da caneta
                }
                return true;
            }
        } else if (isMouse && m_grace.isValid() && m_grace.elapsed() < 300) {
            e->accept();
            return true;
        }
        if (t != QEvent::TabletPress && t != QEvent::TouchBegin && t != QEvent::MouseButtonPress) {
            return false;
        }
        if (!m_mw || QApplication::activePopupWidget() || QApplication::activeModalWidget()) return false;
        QFrame *host = this->host();
        QFrame *brushes = this->brushes();
        QFrame *sizeBox = this->sizeBox();
        QToolButton *sizeBtn = this->sizeButton();
        const bool sizeOpen = sizeBox && sizeBtn && sizeBox->isVisible()
                && sizeBox->property("nanquimOpen").toBool();
        // só conta pop-up ABERTO: os painéis existem sempre, escondidos; sem este
        // teste todo toque na página era engolido (build 69: nada abria)
        const bool focusPinned = host && host->property("nanquimFocusPinned").toBool()
                && (canvasOnlyActive(m_mw) || s_focusMode);
        const bool hostOpen = host && host->isVisible() && !focusPinned;
        const bool brushesOpen = brushes && brushes->isVisible();
        if (!hostOpen && !brushesOpen && !sizeOpen) return false;

        QPoint global;
        if (t == QEvent::TabletPress) {
            global = static_cast<QTabletEvent*>(e)->globalPos();
        } else if (t == QEvent::MouseButtonPress) {
            global = static_cast<QMouseEvent*>(e)->globalPos();
        } else {
            const auto points = static_cast<QTouchEvent*>(e)->touchPoints();
            if (points.isEmpty()) return false;
            global = points.first().screenPos().toPoint();
        }
        const auto containsW = [](const QWidget *w, const QPoint &g) {
            return w && QRect(w->mapToGlobal(QPoint(0, 0)), w->size()).contains(g);
        };
        // toque dentro de um dos pop-ups abertos: nenhum fecha por aqui
        if ((hostOpen && containsW(host, global)) || (brushesOpen && containsW(brushes, global))
                || (sizeOpen && containsW(sizeBox, global))) {
            return false;
        }
        if (s_popupAnchor && s_popupAnchor->isVisible() && containsW(s_popupAnchor.data(), global)) {
            return false;   // o botão que abriu fecha sozinho
        }
        QWidget *under = qApp->widgetAt(global);
        if (under && under->window() != m_mw) return false;   // menus e janelas do próprio painel
        // fecha todos os de uma vez (um toque, tudo some): coluna de tamanho,
        // janela de pincéis e pop-up hospedeiro
        if (sizeOpen) sizeBtn->click();
        if (brushesOpen) setBrushPanelVisible(m_mw, false);
        if (hostOpen) {
            if (QDockWidget *dw = hostedDock(m_mw)) closePanel(m_mw, dw, true);
        }
        if (!onPage(global)) return false;   // outro botão: fecha e deixa o toque seguir
        if (t == QEvent::TabletPress && nanquimPenDevice(static_cast<QTabletEvent*>(e))) {
            return false;   // caneta desenha: fechar não rouba o traço
        }
        m_eating = true;
        m_eatStart.start();
        m_grace.invalidate();
        e->accept();
        return true;
    }
private:
    bool onPage(const QPoint &global) const
    {
        QWidget *central = m_mw->centralWidget();
        if (!central) return false;
        const QRect page(central->mapToGlobal(QPoint(0, 0)), central->size());
        if (!page.contains(global)) return false;
        for (const char *id : {"nanquimStudioTitle", "nanquimStudioTools", "nanquimStudioRail",
                               "nanquimStudioLayers", "nanquimStudioPages",
                               "nanquimThumbDock", "nanquimSwatch", "nanquimExpandTab", "nanquimToolsFlyout",
                               "nanquimQuickColors", "nanquimFocusBar", "nanquimFocusFile", "nanquimFocusBrush",
                               "nanquimFocusPanels", "nanquimFocusExit",
                               "nanquimFocusSize", "nanquimFocusSizeButton", "nanquimSelectionBar", "nanquimBalloonBar", "nanquimFrameBar",
                               "nanquimSubView", "nanquimActionRuler"}) {
            if (QWidget *w = m_mw->findChild<QWidget*>(QLatin1String(id), Qt::FindDirectChildrenOnly)) {
                if (w->isVisible() && QRect(w->mapToGlobal(QPoint(0, 0)), w->size()).contains(global)) return false;
            }
        }
        return true;
    }
    // os pop-ups vivem enquanto a janela: procurados uma vez (o QPointer
    // se esvazia sozinho se um deles morrer), não a cada toque na tela
    QFrame *host()
    {
        if (m_mw && !m_host) m_host = m_mw->findChild<QFrame*>(PANEL_HOST_ID);
        return m_host;
    }
    QFrame *brushes()
    {
        if (m_mw && !m_brushes) m_brushes = m_mw->findChild<QFrame*>(BRUSH_PANEL_ID_EARLY);
        return m_brushes;
    }
    QFrame *sizeBox()
    {
        if (m_mw && !m_sizeBox) m_sizeBox = m_mw->findChild<QFrame*>(QStringLiteral("nanquimFocusSize"));
        return m_sizeBox;
    }
    QToolButton *sizeButton()
    {
        if (m_mw && !m_sizeBtn) m_sizeBtn = m_mw->findChild<QToolButton*>(QStringLiteral("nanquimFocusSizeButton"));
        return m_sizeBtn;
    }
    QPointer<KisMainWindow> m_mw;
    QPointer<QFrame> m_host;
    QPointer<QFrame> m_brushes;
    QPointer<QFrame> m_sizeBox;
    QPointer<QToolButton> m_sizeBtn;
    bool m_eating = false;
    QElapsedTimer m_grace;
    QElapsedTimer m_eatStart;
};

// segue a área de desenho (rotação, janela dividida, barra recolhida)
// coalescendo múltiplos LayoutRequests no mesmo quadro em 1 único reposicionamento
class PanelHostWatcher : public QObject
{
public:
    explicit PanelHostWatcher(KisMainWindow *mw) : QObject(mw), m_mw(mw)
    {
        m_relayout.setSingleShot(true);
        m_relayout.setInterval(0);
        QPointer<KisMainWindow> guard(mw);
        QObject::connect(&m_relayout, &QTimer::timeout, mw, [guard]() {
            if (!guard) return;
            QFrame *host = guard->findChild<QFrame*>(PANEL_HOST_ID, Qt::FindDirectChildrenOnly);
            if (host && host->isVisible()) placePanelHost(guard);
            // fixado sem espaço (janela estreitou): volta a ser solto
            Q_FOREACH (QDockWidget *dw, guard->dockWidgets()) {
                if (dw->isVisible() && isPinned(dw) && dw->parentWidget() == guard && !canPin(guard)
                        && dw->property("nanquimHeader").toBool()) {
                    dw->setMinimumWidth(0);
                    dw->setMaximumWidth(QWIDGETSIZE_MAX);
                    showHosted(guard, dw, false);
                }
            }
        });
    }
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (m_mw && o == m_mw && (e->type() == QEvent::Resize || e->type() == QEvent::LayoutRequest)) {
            if (!m_relayout.isActive()) m_relayout.start();
        }
        return false;
    }
private:
    QPointer<KisMainWindow> m_mw;
    QTimer m_relayout;
};
