/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Ferramentas à esquerda (design "Desenho"): 8 ferramentas, tamanho, opacidade
// ---------------------------------------------------------------------------
const char *NAV_STYLE =
    "QToolBar#nanquimTools { background: #24231f; border: none; border-right: 1px solid #4a4842;"
    "  spacing: 4px; padding: 8px 8px; }"
    "QToolBar#nanquimTools::separator { background: #4a4842; height: 1px; margin: 6px 10px; }"
    "QToolBar#nanquimTools QToolButton { border: none; border-radius: 10px; padding: 7px; }"
    "QToolBar#nanquimTools QFrame#nanquimRailLine { background: #4a4842; max-height: 1px; min-height: 1px; border: none; }"
    "QToolBar#nanquimTools QToolButton:hover { background: rgba(255,255,255,0.06); }"
    "QToolBar#nanquimTools QToolButton:pressed { background: #4a4842; }"
    "QToolBar#nanquimTools QToolButton:checked:pressed { background: #253430; }"
    "QToolBar#nanquimTools QToolButton:checked { background: #2f4a43; border: none; }"
    "QToolBar#nanquimTools QToolButton[nanquimHover=\"true\"]:!checked { background: rgba(255,255,255,0.08); }"
    "QToolBar#nanquimTools QLabel { color: #eeeae0; font-size: 11px; font-weight: 600; }"
    "QToolBar#nanquimTools QLabel#nqSliderCap { color: #a8a398; font-size: 11px; font-weight: 400; }"
    "QToolBar#nanquimTools QSlider:vertical { min-width: 26px; max-width: 26px; background: transparent; }"
    "QToolBar#nanquimTools QSlider::groove:vertical { width: 4px; border-radius: 2px; background: #4a4842; }"
    "QToolBar#nanquimTools QSlider::add-page:vertical { width: 4px; border-radius: 2px; background: #6fbfad; }"
    "QToolBar#nanquimTools QSlider::sub-page:vertical { width: 4px; border-radius: 2px; background: #4a4842; }"
    "QToolBar#nanquimTools QSlider::handle:vertical { background: #eeeae0; border: none; height: 20px; width: 20px;"
    "  margin: 0 -8px; border-radius: 10px; }";

QString navStyle()
{
    QString style = NanquimTheme::recolorStyle(QLatin1String(NAV_STYLE));
    if (NanquimTheme::isFloatingLayout()) {
        style += QStringLiteral(
            "QToolBar#nanquimTools { background: transparent; border: none; padding: 10px 8px 12px 8px; }");
    } else if (railOnRight()) {
        style.replace(QLatin1String("border-right: 1px solid"), QLatin1String("border-left: 1px solid"));
    }
    style += NanquimTheme::panelTextureRule(QStringLiteral("QToolBar#nanquimTools"));
    return style;
}

QString expandTabStyle()
{
    const QString base = railOnRight()
        ? QStringLiteral("QToolButton { background: rgba(46,45,41,0.96); border: 1px solid #4a4842;"
                         " border-right: none; border-top-left-radius: 14px; border-bottom-left-radius: 14px;"
                         " padding: 14px 6px; }")
        : QStringLiteral("QToolButton { background: rgba(46,45,41,0.96); border: 1px solid #4a4842;"
                         " border-left: none; border-top-right-radius: 14px; border-bottom-right-radius: 14px;"
                         " padding: 14px 6px; }");
    return NanquimTheme::recolorStyle(base);
}


// ---------------------------------------------------------------------------
// Painel "Todas as ferramentas": grade por categoria, flutuando ao lado da
// barra da esquerda (substitui a caixa de ferramentas do Krita, que deixava
// os ícones encostados num canto e muito espaço vazio)
// ---------------------------------------------------------------------------
const QString FLYOUT_ID = QStringLiteral("nanquimToolsFlyout");

struct FlyoutTool { const char *id; const char *label; };
struct FlyoutGroup { const char *title; QList<FlyoutTool> tools; };

QList<FlyoutGroup> flyoutGroups()
{
    return {
        {"Desenho", {
            {"KritaShape/KisToolBrush", "Pincel"},
            {"KritaShape/KisToolMultiBrush", "Pincel múltiplo"},
            {"KisToolPencil", "Traço livre"},
            {"KarbonCalligraphyTool", "Caligrafia"},
            {NanquimBalloon::TOOL_ID, "Balão"},
            {NanquimFrame::TOOL_ID, "Requadro"},
            {NanquimLine::TOOL_ID, "Corrigir linha"},
            {"KritaShape/KisToolSmartPatch", "Remendo"},
            {"KritaSelected/KisToolColorSampler", "Conta-gotas"},
        }},
        {"Cor e preenchimento", {
            {"KritaFill/KisToolFill", "Balde"},
            {"KisToolEncloseAndFill", "Envolver"},
            {"KritaFill/KisToolGradient", "Gradiente"},
            {"KritaShape/KisToolLazyBrush", "Colorir"},
        }},
        {"Formas", {
            {"KritaShape/KisToolLine", "Linha"},
            {"KritaShape/KisToolRectangle", "Retângulo"},
            {"KritaShape/KisToolEllipse", "Elipse"},
            {"KisToolPolygon", "Polígono"},
            {"KisToolPolyline", "Polilinha"},
            {"KisToolPath", "Curva"},
            {"KritaShape/KisToolKnife", "Faca"},
        }},
        {"Vetor e texto", {
            {"InteractionTool", "Selecionar"},
            {"PathTool", "Editar nós"},
            {"SvgTextTool", "Texto"},
        }},
        {"Seleção", {
            {"KisToolSelectRectangular", "Retângulo"},
            {"KisToolSelectElliptical", "Elipse"},
            {"KisToolSelectPolygonal", "Polígono"},
            {"KisToolSelectOutline", "Laço"},
            {"KisToolSelectContiguous", "Varinha"},
            {"KisToolSelectSimilar", "Por cor"},
            {"KisToolSelectPath", "Curva"},
            {"KisToolSelectMagnetic", "Magnética"},
        }},
        {"Transformar e ver", {
            {"KisToolTransform", "Transformar"},
            {"KritaTransform/KisToolMove", "Mover"},
            {"KisToolCrop", "Recortar"},
            {"ToolReferenceImages", "Referência"},
            {"KisAssistantTool", "Assistentes"},
            {"KritaShape/KisToolMeasure", "Medir"},
            {"PanTool", "Mão"},
            {"ZoomTool", "Zoom"},
        }},
    };
}

const char *FLYOUT_STYLE =
    "QFrame#nanquimToolsFlyout { background: " NQ_RELEVO3_BG "; border: 1px solid " NQ_RELEVO3_BORDA "; border-radius: 14px; }"
    "QFrame#nanquimToolsFlyout QScrollArea, QFrame#nanquimToolsFlyout QScrollArea > QWidget > QWidget"
    "  { background: transparent; border: none; }"
    "QLabel#nanquimFlyoutTitle { color: #eeeae0; font-size: 16px; font-weight: 600; }"
    "QLabel#nanquimFlyoutSection { color: #a8a398; font-size: 12px; font-weight: 600;"
    "  padding-top: 6px; }"
    "QFrame#nanquimToolsFlyout QToolButton { border: none; border-radius: 10px; color: #eeeae0;"
    "  font-size: 11px; padding: 6px 2px; }"
    "QFrame#nanquimToolsFlyout QToolButton:hover { background: rgba(255,255,255,0.06); }"
    "QFrame#nanquimToolsFlyout QToolButton:pressed { background: #4a4842; }"
    "QFrame#nanquimToolsFlyout QToolButton:checked { background: #2a3d38; color: #6fbfad; }";

QPointer<NanquimOverlay> s_flyoutOverlay;

void placeFlyout(KisMainWindow *mw, QFrame *flyout)
{
    QWidget *central = mw->centralWidget();
    if (!central) return;
    const QPoint origin = central->mapTo(mw, QPoint(0, 0));
    const int margin = 10;
    QScrollArea *scroll = flyout->findChild<QScrollArea*>();
    const int want = (scroll && scroll->widget()) ? scroll->widget()->sizeHint().height() + 70
                                                  : flyout->sizeHint().height();
    const int h = qMin(want, central->height() - 2 * margin);
    const int w = flyout->sizeHint().width();
    int x = railOnRight() ? origin.x() + central->width() - margin - w : origin.x() + margin;
    // a coluna do polegar (dock, 3 cores e bolinha) fica na mesma borda: o painel
    // abre ao lado dela, e não por baixo (antes as cores cobriam as ferramentas)
    for (const char *id : {"nanquimThumbDock", "nanquimQuickColors", "nanquimSwatch"}) {
        QWidget *wdg = mw->findChild<QWidget*>(QLatin1String(id));
        if (!wdg || !wdg->isVisible() || wdg == flyout) continue;
        if (railOnRight()) x = qMin(x, wdg->x() - margin - w);
        else x = qMax(x, wdg->x() + wdg->width() + margin);
    }
    int y = origin.y() + margin;
    // o botão "Todas as ferramentas" mora na barra do topo: o painel abre
    // embaixo dele, alinhado pela direita
    QToolButton *toggle = mw->findChild<QToolButton*>(QStringLiteral("nanquimAllToolsButton"));
    if (toggle && toggle->isVisible() && toggle->parentWidget()
            && toggle->parentWidget()->objectName() == QLatin1String("nanquimTop")) {
        const QPoint t = toggle->mapTo(mw, QPoint(0, 0));
        x = qBound(margin, t.x() + toggle->width() - w, mw->width() - margin - w);
        y = qMax(y, t.y() + toggle->height() + 8);
    }
    const int hh = qMin(h, origin.y() + central->height() - margin - y);
    flyout->setGeometry(NanquimWindowFit::fitRect(QRect(x, y, w, hh), NanquimWindowFit::usableInside(mw, 8)));
}

void setFlyoutVisible(KisMainWindow *mw, bool visible)
{
    QFrame *flyout = mw->findChild<QFrame*>(FLYOUT_ID);
    if (!flyout || flyout->isVisible() == visible) return;
    if (visible) {
        placeFlyout(mw, flyout);
        flyout->show();
        flyout->raise();
        // desce um pouco, saindo de baixo do botão na barra do topo
        const QRect geom = flyout->geometry();
        const QPixmap shot = flyout->grab();
        flyout->hide();
        QPointer<QFrame> guard(flyout);
        NanquimOverlay *o = new NanquimOverlay(mw, geom, [shot](QPainter &g, const QRect &, qreal p) {
            g.setOpacity(p);
            g.drawPixmap(QPointF(0, -(1.0 - p) * 8.0), shot);
        });
        runOverlay(s_flyoutOverlay, o, NanquimTheme::Ui::MotionFast, uiEaseOut(), [guard]() {
            if (guard) {
                guard->show();
                guard->raise();
            }
        }, QStringLiteral("Menu de ferramentas abrindo"));
    } else {
        const QRect geom = flyout->geometry();
        const QPixmap shot = flyout->grab();
        flyout->hide();
        NanquimOverlay *o = new NanquimOverlay(mw, geom, [shot](QPainter &g, const QRect &, qreal p) {
            g.setOpacity(1.0 - p);
            g.drawPixmap(QPointF(0, -p * 6.0), shot);
        });
        runOverlay(s_flyoutOverlay, o, reducedMotionEnabled() ? 100 : 120, uiEaseExit(), {}, QStringLiteral("Menu de ferramentas fechando"));
    }
    if (QToolButton *toggle = mw->findChild<QToolButton*>(QStringLiteral("nanquimAllToolsButton"))) {
        toggle->setChecked(visible);
    }
}

// fecha o painel ao tocar fora dele
class FlyoutCloser : public QObject
{
public:
    explicit FlyoutCloser(KisMainWindow *mw) : QObject(mw), m_mw(mw) {}
protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() != QEvent::MouseButtonPress && e->type() != QEvent::TabletPress
                && e->type() != QEvent::TouchBegin) {
            return false;
        }
        if (!m_mw) return false;
        // caminho do toque: ponteiros guardados, sem procurar na árvore toda
        if (!m_flyout) m_flyout = m_mw->findChild<QFrame*>(FLYOUT_ID);
        QFrame *flyout = m_flyout;
        if (!flyout || !flyout->isVisible()) return false;
        QPoint global;
        if (e->type() == QEvent::MouseButtonPress) {
            global = static_cast<QMouseEvent*>(e)->globalPos();
        } else if (e->type() == QEvent::TabletPress) {
            global = static_cast<QTabletEvent*>(e)->globalPos();
        } else {
            const auto points = static_cast<QTouchEvent*>(e)->touchPoints();
            if (points.isEmpty()) return false;
            global = points.first().screenPos().toPoint();
        }
        const QRect flyRect(flyout->mapToGlobal(QPoint(0, 0)), flyout->size());
        if (!m_toggle) m_toggle = m_mw->findChild<QToolButton*>(QStringLiteral("nanquimAllToolsButton"));
        QToolButton *toggle = m_toggle;
        const QRect toggleRect = toggle ? QRect(toggle->mapToGlobal(QPoint(0, 0)), toggle->size()) : QRect();
        if (!flyRect.contains(global) && !toggleRect.contains(global)) {
            setFlyoutVisible(m_mw, false);
        }
        return false;
    }
private:
    QPointer<KisMainWindow> m_mw;
    QPointer<QFrame> m_flyout;
    QPointer<QToolButton> m_toggle;
};

void buildToolsFlyout(KisMainWindow *mw)
{
    KoToolManager *toolManager = KoToolManager::instance();
    QFrame *flyout = new QFrame(mw);
    flyout->setObjectName(FLYOUT_ID);
    flyout->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(FLYOUT_STYLE))
                          + NanquimTheme::panelTextureRule(QStringLiteral("QFrame#nanquimToolsFlyout")));
    flyout->hide();

    QVBoxLayout *root = new QVBoxLayout(flyout);
    root->setContentsMargins(14, 12, 10, 12);
    root->setSpacing(6);

    QHBoxLayout *head = new QHBoxLayout();
    QLabel *title = new QLabel(i18n("Ferramentas"), flyout);
    title->setObjectName(QStringLiteral("nanquimFlyoutTitle"));
    head->addWidget(title, 1);
    QToolButton *close = iconButton(flyout, i18n("Fechar"),
                                    designIcon("<path d='M6 6l12 12M18 6L6 18'/>", 18));
    close->setIconSize(QSize(18, 18));
    QObject::connect(close, &QToolButton::clicked, mw, [mw]() { setFlyoutVisible(mw, false); });
    head->addWidget(close);
    root->addLayout(head);

    QScrollArea *scroll = new QScrollArea(flyout);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    scroll->viewport()->setAutoFillBackground(false);
    KisKineticScroller::createPreconfiguredScroller(scroll);
    QWidget *content = new QWidget(scroll);
    content->setAutoFillBackground(false);
    QVBoxLayout *cl = new QVBoxLayout(content);
    cl->setContentsMargins(0, 0, 4, 0);
    cl->setSpacing(2);

    QList<QPair<QToolButton*, QString>> buttons;
    const int columns = 4;
    Q_FOREACH (const FlyoutGroup &group, flyoutGroups()) {
        QList<QPair<QAction*, FlyoutTool>> present;
        Q_FOREACH (const FlyoutTool &t, group.tools) {
            if (QAction *a = act(mw, t.id)) {
                present << qMakePair(a, t);
            }
        }
        if (present.isEmpty()) continue;
        QLabel *section = new QLabel(i18n(group.title), content);
        section->setObjectName(QStringLiteral("nanquimFlyoutSection"));
        cl->addWidget(section);
        QGridLayout *grid = new QGridLayout();
        grid->setSpacing(4);
        for (int i = 0; i < present.size(); i++) {
            QAction *a = present[i].first;
            QToolButton *b = new QToolButton(content);
            // o mesmo desenho da coluna da esquerda e do modo foco, quando há
            const char *svg = nqToolSvg(QLatin1String(present[i].second.id));
            b->setIcon(svg ? designIcon(svg, 24) : a->icon());
            b->setIconSize(QSize(24, 24));
            b->setText(i18n(present[i].second.label));
            b->setToolTip(a->toolTip());
            b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            b->setCheckable(true);
            b->setFocusPolicy(Qt::NoFocus);
            b->setFixedSize(76, 66);
            QObject::connect(b, &QToolButton::clicked, mw, [mw, a]() {
                a->trigger();
                QTimer::singleShot(120, mw, [mw]() { setFlyoutVisible(mw, false); });
            });
            grid->addWidget(b, i / columns, i % columns);
            buttons << qMakePair(b, QString::fromLatin1(present[i].second.id));
        }
        cl->addLayout(grid);
    }
    cl->addStretch(1);
    scroll->setWidget(content);
    root->addWidget(scroll, 1);
    flyout->setFixedWidth(columns * 80 + 30);

    auto sync = [buttons, toolManager]() {
        const QString active = toolManager->activeToolId();
        for (const auto &pair : buttons) {
            pair.first->setChecked(pair.second == active);
        }
    };
    QObject::connect(toolManager, &KoToolManager::changedTool, flyout, [sync](KoCanvasController *) { sync(); });
    QTimer::singleShot(0, flyout, sync);

    qApp->installEventFilter(new FlyoutCloser(mw));
}

// ---------------------------------------------------------------------------
// Menus e janelinhas (Mais, Arquivo, Réguas, pincéis...) entram deslizando
// ---------------------------------------------------------------------------
class PopupAnimator : public QObject
{
public:
    using QObject::QObject;
protected:
    bool eventFilter(QObject *obj, QEvent *e) override
    {
        if (e->type() != QEvent::Show) return false;
        QWidget *w = qobject_cast<QWidget*>(obj);
        if (!w || !w->isWindow() || w->windowType() != Qt::Popup) return false;
        // só menus: as janelas de pincéis do Krita se posicionam depois de aparecer,
        // e animar a posição delas as jogava para o canto da tela
        if (w->property("nanquimAnimating").toBool()) return false;
        if (w->objectName() == QLatin1String("KisPopupButtonFrame")) {
            // janelas de pincéis/editor: o Krita acerta a posição ao mostrar, então a
            // animação parte da posição final, lida logo depois (antes do primeiro desenho)
            QPointer<QWidget> guard(w);
            QPointer<QObject> main(parent());
            QTimer::singleShot(0, w, [guard, main]() {
                if (!guard || !guard->isVisible()) return;
                QPoint end = guard->pos();
                // aberto por "Ajustes do pincel": fica embaixo da barra, encostado à direita
                const QVariant anchor = qApp->property("nanquimEditorAnchor");
                if (anchor.isValid()) {
                    qApp->setProperty("nanquimEditorAnchor", QVariant());
                    const QPoint a = anchor.toPoint();
                    end = QPoint(qMax(8, a.x() - guard->width()), a.y());
                    guard->move(end);
                }
                // nunca abre com parte fora da tela (perto da borda, o Krita deixava passar)
                const QRect area = NanquimWindowFit::usableArea(guard, qobject_cast<QWidget*>(main.data()));
                const QRect fit = NanquimWindowFit::fitRect(QRect(end, guard->size()), area);
                if (fit.size() != guard->size()) guard->resize(fit.size());
                if (fit.topLeft() != end) {
                    end = fit.topLeft();
                    guard->move(end);
                }
                if (reducedMotionEnabled()) {
                    guard->move(end);
                    return;
                }
                QPropertyAnimation *anim = new QPropertyAnimation(guard, "pos", guard);
                nqTrackAnimation(anim, QStringLiteral("Ajustes do pincel entrando"));
                anim->setDuration(NanquimTheme::Ui::MotionFast);
                anim->setStartValue(end + QPoint(0, -10));
                anim->setEndValue(end);
                anim->setEasingCurve(uiEaseOut());
                guard->setProperty("nanquimAnimating", true);
                QObject::connect(anim, &QPropertyAnimation::finished, guard, [guard, end]() {
                    if (guard) {
                        guard->move(end);
                        guard->setProperty("nanquimAnimating", false);
                    }
                });
                anim->start(QAbstractAnimation::DeleteWhenStopped);
            });
            return false;
        }
        if (!w->inherits("QMenu")) return false;
        if (QMenu *menu = qobject_cast<QMenu*>(w)) {
            const int gen = NanquimTheme::state().generation;
            if (menu->property("nanquimMenuGen").toInt() != gen || menu->styleSheet().isEmpty()) {
                menu->setProperty("nanquimMenuGen", gen);
                menu->setStyleSheet(NanquimTheme::unifiedMenuStyle());
                menu->setFont(NanquimTheme::uiFont());
            }
#if NANQUIM_HAS_KACCEL
            KAcceleratorManager::setNoAccel(menu);
#endif
            for (QAction *a : menu->actions()) {
                if (!a) continue;
                QString txt = a->text();
                if (txt.contains(QLatin1Char('&'))) {
                    txt.replace(QStringLiteral("&&"), QStringLiteral("\x01"));
                    txt.remove(QLatin1Char('&'));
                    txt.replace(QStringLiteral("\x01"), QStringLiteral("&&"));
                    a->setText(txt);
                }
            }
        }
        if (reducedMotionEnabled()) return false;
        const QPoint end = w->pos();
        QPropertyAnimation *anim = new QPropertyAnimation(w, "pos", w);
        nqTrackAnimation(anim, QStringLiteral("Menu entrando"));
        anim->setDuration(NanquimTheme::Ui::MotionFast);
        anim->setStartValue(end + QPoint(0, -8));
        anim->setEndValue(end);
        anim->setEasingCurve(uiEaseOut());
        w->setProperty("nanquimAnimating", true);
        QObject::connect(anim, &QPropertyAnimation::finished, w, [w]() { w->setProperty("nanquimAnimating", false); });
        anim->start(QAbstractAnimation::DeleteWhenStopped);
        return false;
    }
};

// ---------------------------------------------------------------------------
// Indicador (HUD) do pincel ao ajustar tamanho ou opacidade nos controles
// ---------------------------------------------------------------------------
class NanquimBrushHud : public QWidget
{
public:
    explicit NanquimBrushHud(KisMainWindow *mw) : QWidget(mw), m_mw(mw)
    {
        setObjectName(QStringLiteral("nanquimBrushHud"));
        setAttribute(Qt::WA_TranslucentBackground, true);
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setFocusPolicy(Qt::NoFocus);
        m_hideTimer.setSingleShot(true);
        m_hideTimer.setInterval(560);
        QObject::connect(&m_hideTimer, &QTimer::timeout, this, &QWidget::hide);
        m_pulse = new QVariantAnimation(this);
        nqTrackAnimation(m_pulse, QStringLiteral("Indicador do pincel"));
        m_pulse->setDuration(NanquimTheme::Ui::MotionFast);
        m_pulse->setEasingCurve(uiEaseOut());
        QObject::connect(m_pulse, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_scale = v.toReal();
            update();
        });
        hide();
    }

    // brushPx = tamanho real do pincel; screenPx = o mesmo tamanho já com o zoom da página
    void flash(qreal brushPx, qreal screenPx, qreal opacityNorm, bool erasing)
    {
        if (!m_mw) return;
        QWidget *central = m_mw->centralWidget();
        if (!central || !central->isVisible()) return;
        setGeometry(QRect(central->mapTo(m_mw, QPoint(0, 0)), central->size()));

        const bool wasHidden = !isVisible();
        m_rawPx = qBound(1.0, brushPx, 1000.0);
        m_diameter = qBound(6.0, screenPx, qMin(width(), height()) * 0.65);
        m_opacity = qBound(0.01, opacityNorm, 1.0);
        m_erasing = erasing;

        raise();
        show();
        if (wasHidden && !reducedMotionEnabled()) {
            m_pulse->stop();
            m_pulse->setStartValue(0.95);
            m_pulse->setEndValue(1.0);
            m_pulse->start();
        } else {
            m_scale = 1.0;
        }
        update();
        m_hideTimer.start();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QPointF center(width() * 0.5, height() * 0.5);
        const qreal radius = m_diameter * 0.5 * m_scale;
        const NanquimTheme::Palette &pal = NanquimTheme::palette();

        QLinearGradient ringGrad(center - QPointF(radius, radius), center + QPointF(radius, radius));
        if (m_erasing) {
            ringGrad.setColorAt(0.0, QColor(0xff, 0x6b, 0x8b, 240));
            ringGrad.setColorAt(1.0, QColor(0xe5, 0x48, 0x4d, 240));
            p.setBrush(QColor(0xe5, 0x48, 0x4d, qRound(m_opacity * 52)));
        } else {
            QColor c0(pal.accentLight); c0.setAlpha(240);
            QColor c1(pal.accent);      c1.setAlpha(240);
            QColor fill(pal.accent);    fill.setAlpha(qRound(m_opacity * 62));
            ringGrad.setColorAt(0.0, c0);
            ringGrad.setColorAt(1.0, c1);
            p.setBrush(fill);
        }
        p.setPen(QPen(QBrush(ringGrad), 2.0));
        p.drawEllipse(center, radius, radius);

        p.setPen(QPen(nqAlpha(NanquimTheme::palette().text, 150), 1.0));
        p.drawLine(center - QPointF(4, 0), center + QPointF(4, 0));
        p.drawLine(center - QPointF(0, 4), center + QPointF(0, 4));

        const QString label = m_erasing
            ? i18n("Borracha  %1 px", qRound(m_rawPx))
            : QStringLiteral("%1 px   %2%").arg(qRound(m_rawPx)).arg(qRound(m_opacity * 100.0));
        QFont f = font();
        f.setPixelSize(12);
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        const int textW = QFontMetrics(f).horizontalAdvance(label);
        QRectF pill(0, 0, textW + 24, 28);
        pill.moveCenter(QPointF(center.x(), qMax(24.0, center.y() - radius - 22.0)));

        QColor pillBg(pal.surface); pillBg.setAlpha(242);
        QColor pillBd(pal.border2); pillBd.setAlpha(235);
        p.setBrush(pillBg);
        p.setPen(QPen(pillBd, 1.0));
        p.drawRoundedRect(pill, 14, 14);
        p.setPen(NanquimTheme::palette().text);
        p.drawText(pill, Qt::AlignCenter, label);
    }

private:
    QPointer<KisMainWindow> m_mw;
    QTimer m_hideTimer;
    qreal m_rawPx = 10.0;
    qreal m_diameter = 10.0;
    QVariantAnimation *m_pulse = nullptr;
    qreal m_scale = 1.0;
    qreal m_opacity = 1.0;
    bool m_erasing = false;
};

void showBrushHud(KisMainWindow *mw)
{
    if (!mw || !mw->activeView()) return;
    KoCanvasResourceProvider *r = resources(mw);
    if (!r) return;
    NanquimBrushHud *hud = mw->findChild<NanquimBrushHud*>(QStringLiteral("nanquimBrushHud"));
    if (!hud) hud = new NanquimBrushHud(mw);
    bool erasing = false;
    if (KisViewManager *vm = mw->viewManager()) {
        if (vm->canvasResourceProvider()) {
            erasing = vm->canvasResourceProvider()->eraserMode();
        }
    }
    const QVariant s = r->resource(KoCanvasResource::Size);
    const QVariant o = r->resource(KoCanvasResource::Opacity);
    const qreal px = s.isValid() ? s.toReal() : 10.0;
    // o círculo acompanha o zoom: mostra o tamanho que o traço terá na tela
    qreal zoom = 1.0;
    if (KisViewManager *vm = mw->viewManager()) {
        if (KisCanvas2 *canvas = vm->canvasBase()) {
            if (const KisCoordinatesConverter *conv = canvas->coordinatesConverter()) {
                const qreal z = conv->effectiveZoom();
                if (z > 0.0) zoom = z;
            }
        }
    }
    hud->flash(px, px * zoom, o.isValid() ? o.toReal() : 1.0, erasing);
}

struct ToolEntry {
    const char *tip;
    const char *svg;
    const char *toolId;   // ação da ferramenta no Krita
    bool eraser;          // pincel com a borracha ligada
};

QWidget *sliderBlock(QWidget *parent, QSlider *slider, QLabel *label, int height, const QString &caption = QString())
{
    QWidget *box = new QWidget(parent);
    QVBoxLayout *l = new QVBoxLayout(box);
    l->setContentsMargins(0, 4, 0, 4);
    l->setSpacing(4);
    label->setAlignment(Qt::AlignHCenter);
    slider->setFixedHeight(height);
    // o número fica colado no controle: com espaço sobrando na barra, a caixa
    // crescia e "5 px" ia parar longe, no meio da barra
    box->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    l->addWidget(label, 0, Qt::AlignHCenter);
    l->addWidget(slider, 0, Qt::AlignHCenter);
    if (!caption.isEmpty()) {
        QLabel *cap = new QLabel(caption, box);
        cap->setObjectName(QStringLiteral("nqSliderCap"));
        cap->setAlignment(Qt::AlignHCenter);
        l->addWidget(cap, 0, Qt::AlignHCenter);
    }
    return box;
}

void positionExpandTab(KisMainWindow *mw, QToolButton *tab)
{
    QWidget *central = mw->centralWidget();
    if (!central || !tab) {
        return;
    }
    const QPoint origin = central->mapTo(mw, QPoint(0, 0));
    const int x = railOnRight() ? origin.x() + central->width() - tab->width() : origin.x();
    tab->move(x, origin.y() + central->height() / 2 - tab->height() / 2);
    tab->raise();
}

class ResizeWatcher : public QObject
{
public:
    ResizeWatcher(KisMainWindow *mw, QToolButton *tab) : QObject(mw), m_mw(mw), m_tab(tab) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_mw && (e->type() == QEvent::Resize || e->type() == QEvent::Move)) {
            positionExpandTab(m_mw, m_tab);
            updateSafeTop(m_mw);
            placeFocusWidgets(m_mw);
            if (auto *sv = m_mw->findChild<NanquimSubView::FloatingSubView*>(QStringLiteral("nanquimSubView"))) {
                sv->clampInsideParent();
            }
            if (auto *ar = m_mw->findChild<NanquimActionRuler::ActionRulerBar*>(QStringLiteral("nanquimActionRuler"))) {
                ar->clampInsideParent();
            }
        } else if (o == m_mw && e->type() == QEvent::LayoutRequest) {
            positionExpandTab(m_mw, m_tab);
            placeFocusWidgets(m_mw);
        }
        return false;
    }
private:
    KisMainWindow *m_mw;
    QPointer<QToolButton> m_tab;
};

void setNavCollapsed(KisMainWindow *mw, bool collapsed, bool animate);

// Botão de ferramenta com outras da mesma família: triângulo no canto, como
// no Photoshop. Segurar abre a lista (o menu é ligado em buildToolNav).
class NqGroupToolButton : public QToolButton
{
public:
    using QToolButton::QToolButton;
protected:
    void paintEvent(QPaintEvent *e) override
    {
        QToolButton::paintEvent(e);
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        g.setPen(Qt::NoPen);
        g.setBrush(isChecked() && NanquimTheme::inkActive() ? QColor(0x15, 0x17, 0x1a) : C_MUTED);
        const QPointF br(width() - 5.0, height() - 5.0);
        g.drawPolygon(QPolygonF({br, br - QPointF(5, 0), br - QPointF(0, 5)}));
    }
};

void buildToolNav(KisMainWindow *mw)
{
    QToolBar *nav = new NqDeskToolBar(i18n("Ferramentas do Nanquim"), mw);
    nav->setObjectName(NAV_ID);
    nav->setOrientation(Qt::Vertical);
    nav->setMovable(false);
    nav->setFloatable(false);
    nav->setContextMenuPolicy(Qt::PreventContextMenu);
    nav->setStyleSheet(navStyle());
    nav->setIconSize(QSize(22, 22));
    mw->addToolBar(railOnRight() ? Qt::RightToolBarArea : Qt::LeftToolBarArea, nav);

    // ferramentas numa coluna só (como no Krita e na maioria dos apps), na
    // ordem que quem vem de outros apps conhece. As seleções dividem um botão,
    // como no Photoshop: toque usa a última, segure para escolher outra.
    const QList<ToolEntry> tools = {
        {"Mover", Svg::MOVE, "KritaTransform/KisToolMove", false},
        {"Seleção", Svg::SELECT, "KisToolSelectRectangular", false},
        {"Transformar", Svg::TRANSFORM, "KisToolTransform", false},
        {"Pincel", Svg::BRUSH, "KritaShape/KisToolBrush", false},
        {"Borracha", Svg::ERASER, "KritaShape/KisToolBrush", true},
        {"Balde", Svg::BUCKET, "KritaFill/KisToolFill", false},
        {"Conta-gotas", Svg::PICKER, "KritaSelected/KisToolColorSampler", false},
        {"Texto", Svg::TYPE, "SvgTextTool", false},
    };
    const QList<ToolEntry> selectGroup = {
        {"Retângulo", Svg::SELECT, "KisToolSelectRectangular", false},
        {"Elipse", Svg::SELECT_ELLIPSE, "KisToolSelectElliptical", false},
        {"Laço", Svg::LASSO, "KisToolSelectOutline", false},
        {"Laço poligonal", Svg::POLY_LASSO, "KisToolSelectPolygonal", false},
        {"Varinha", Svg::WAND, "KisToolSelectContiguous", false},
    };

    QAction *erase = act(mw, "erase_action");
    KoToolManager *toolManager = KoToolManager::instance();
    QList<QPair<QToolButton*, ToolEntry>> buttons;

    QWidget *column = new QWidget(nav);
    QVBoxLayout *cl = new QVBoxLayout(column);
    cl->setContentsMargins(0, 0, 0, 0);
    cl->setSpacing(2);

    // a seleção lembra a última escolhida
    auto selPick = std::make_shared<QString>(
        KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"))
            .readEntry("railSelectTool", QStringLiteral("KisToolSelectRectangular")));
    QToolButton *selButton = nullptr;
    auto selEntry = [selectGroup, selPick]() -> ToolEntry {
        for (const ToolEntry &e : selectGroup) {
            if (*selPick == QLatin1String(e.toolId)) return e;
        }
        return selectGroup.first();
    };

    Q_FOREACH (const ToolEntry &t, tools) {
        const bool isSel = QLatin1String(t.toolId) == QLatin1String("KisToolSelectRectangular");
        if (!isSel) {
            QAction *toolAction = act(mw, t.toolId);
            if (!toolAction || (t.eraser && !erase)) continue;
            QToolButton *b = iconButton(column, i18n(t.tip), designIcon(t.svg), true);
            b->setProperty(NEEDS_CANVAS, true);
            QObject::connect(b, &QToolButton::clicked, mw, [toolAction, erase, t]() {
                toolAction->trigger();
                if (erase && QLatin1String(t.toolId) == QLatin1String("KritaShape/KisToolBrush")
                        && erase->isChecked() != t.eraser) {
                    erase->trigger();
                }
            });
            if (QLatin1String(t.toolId) == QLatin1String("KritaShape/KisToolBrush") && !t.eraser) {
                QFrame *line = new QFrame(column);
                line->setObjectName(QStringLiteral("nanquimRailLine"));
                line->setFixedHeight(1);
                cl->addSpacing(4);
                cl->addWidget(line);
                cl->addSpacing(4);
            }
            cl->addWidget(b, 0, Qt::AlignHCenter);
            buttons << qMakePair(b, t);
            continue;
        }
        // botão do grupo de seleção
        const ToolEntry cur = selEntry();
        selButton = new NqGroupToolButton(column);
        selButton->setToolTip(i18n("Seleção: %1 (segure para trocar)", i18n(cur.tip)));
        selButton->setIcon(designIcon(cur.svg));
        selButton->setIconSize(QSize(22, 22));
        selButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
        selButton->setCheckable(true);
        selButton->setAutoRaise(true);
        selButton->setFocusPolicy(Qt::NoFocus);
        selButton->setProperty(NEEDS_CANVAS, true);
        QMenu *menu = new QMenu(selButton);
        for (const ToolEntry &e : selectGroup) {
            QAction *a = menu->addAction(designIcon(e.svg), i18n(e.tip));
            const QString id = QLatin1String(e.toolId);
            QObject::connect(a, &QAction::triggered, mw, [mw, id, selPick, selButton, selEntry]() {
                *selPick = id;
                KSharedConfig::openConfig()->group(QStringLiteral("Nanquim")).writeEntry("railSelectTool", id);
                const ToolEntry e = selEntry();
                selButton->setIcon(designIcon(e.svg));
                selButton->setToolTip(i18n("Seleção: %1 (segure para trocar)", i18n(e.tip)));
                if (QAction *ta = act(mw, e.toolId)) ta->trigger();
            });
        }
        auto held = std::make_shared<bool>(false);
        QTimer *hold = new QTimer(selButton);
        hold->setSingleShot(true);
        hold->setInterval(420);
        QObject::connect(selButton, &QToolButton::pressed, hold, [hold, held]() { *held = false; hold->start(); });
        QObject::connect(selButton, &QToolButton::released, hold, [hold]() { hold->stop(); });
        QObject::connect(hold, &QTimer::timeout, selButton, [selButton, menu, held]() {
            *held = true;
            selButton->setDown(false);
            const QSize ms = menu->sizeHint();
            const QPoint pt = railOnRight()
                ? selButton->mapToGlobal(QPoint(-ms.width() - 8, 0))
                : selButton->mapToGlobal(QPoint(selButton->width() + 8, 0));
            menu->popup(pt);
        });
        QObject::connect(selButton, &QToolButton::clicked, mw, [mw, held, selEntry]() {
            if (*held) return;   // segurou: o menu é que escolhe
            if (QAction *ta = act(mw, selEntry().toolId)) ta->trigger();
        });
        cl->addWidget(selButton, 0, Qt::AlignHCenter);
    }

    // marca a seleção quando a ferramenta ativa é qualquer uma do grupo
    auto selSync = [selButton, selectGroup, toolManager]() {
        if (!selButton) return;
        const QString active = toolManager->activeToolId();
        bool on = false;
        for (const ToolEntry &e : selectGroup) on = on || active == QLatin1String(e.toolId);
        selButton->setChecked(on);
    };
    QObject::connect(toolManager, &KoToolManager::changedTool, nav, [selSync](KoCanvasController *) { selSync(); });
    QTimer::singleShot(0, nav, selSync);
    if (selButton) {
        QObject::connect(selButton, &QToolButton::clicked, nav, [nav, selSync]() {
            QTimer::singleShot(0, nav, selSync);
            QTimer::singleShot(150, nav, selSync);
        });
    }

    // marca a ferramenta ativa (inclusive quando ela muda por atalho ou pelo Krita)
    auto sync = [buttons, erase, toolManager]() {
        const QString active = toolManager->activeToolId();
        const bool erasing = erase && erase->isChecked();
        for (const auto &pair : buttons) {
            const bool isBrush = QLatin1String(pair.second.toolId) == QLatin1String("KritaShape/KisToolBrush");
            const bool on = active == QLatin1String(pair.second.toolId) && (!isBrush || pair.second.eraser == erasing);
            pair.first->setChecked(on);
        }
    };
    QObject::connect(toolManager, &KoToolManager::changedTool, nav, [sync](KoCanvasController *) { sync(); });
    if (erase) {
        QObject::connect(erase, &QAction::toggled, nav, [sync](bool) { sync(); });
    }
    QTimer::singleShot(0, nav, sync);
    // o toque marca na hora (checkable); logo depois volta a seguir a ferramenta real
    for (const auto &pair : buttons) {
        QObject::connect(pair.first, &QToolButton::clicked, nav, [nav, sync]() {
            QTimer::singleShot(0, nav, sync);
            QTimer::singleShot(150, nav, sync);
        });
    }

    // todas as ferramentas, num painel ao lado da coluna, por categoria
    QToolButton *all = iconButton(column, i18n("Todas as ferramentas"), designIcon(Svg::ALL_TOOLS), true);
    all->setObjectName(QStringLiteral("nanquimAllToolsButton"));
    all->setProperty(NEEDS_CANVAS, true);
    QObject::connect(all, &QToolButton::clicked, mw, [mw, all]() {
        QFrame *flyout = mw->findChild<QFrame*>(FLYOUT_ID);
        setFlyoutVisible(mw, !(flyout && flyout->isVisible()));
        all->setChecked(flyout && flyout->isVisible());
    });
    cl->addWidget(all, 0, Qt::AlignHCenter);
    nav->addWidget(column);

    QWidget *spacer = new QWidget(nav);
    spacer->setObjectName(QStringLiteral("nanquimRailSpacer"));
    spacer->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    nav->addWidget(spacer);

    // tamanho e opacidade do pincel, na vertical, com números curtos em cima
    // e legenda Tam. / Opac. embaixo (sem encostar "20 px" em "100%")
    QSlider *size = new QSlider(Qt::Vertical, nav);
    size->setRange(0, 1000);
    QLabel *sizeLabel = new QLabel(QStringLiteral("—"), nav);
    QSlider *opacity = new QSlider(Qt::Vertical, nav);
    opacity->setRange(0, 100);
    QLabel *opacityLabel = new QLabel(QStringLiteral("100%"), nav);
    size->setProperty(NEEDS_CANVAS, true);
    opacity->setProperty(NEEDS_CANVAS, true);
    // os dois lado a lado, cada um na sua coluna
    QWidget *sliders = new QWidget(nav);
    QHBoxLayout *sl = new QHBoxLayout(sliders);
    sl->setContentsMargins(0, 0, 0, 0);
    sl->setSpacing(6);
    sl->setAlignment(Qt::AlignBottom);
    sliders->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    sl->addWidget(sliderBlock(sliders, size, sizeLabel, 112, i18n("Tam.")), 1);
    sl->addWidget(sliderBlock(sliders, opacity, opacityLabel, 112, i18n("Opac.")), 1);
    nav->addWidget(sliders);

    auto formatRailSize = [](qreal px) -> QString {
        const int r = qRound(px);
        if (r >= 1000) {
            QString s = QString::number(r / 1000.0, 'f', r >= 10000 ? 0 : 1);
            if (s.endsWith(QLatin1String(".0"))) s.chop(2);
            return s + QLatin1Char('k');
        }
        return QString::number(r);
    };

    QObject::connect(size, &QSlider::valueChanged, mw, [mw, sizeLabel, formatRailSize](int v) {
        const qreal px = sliderToSize(v);
        sizeLabel->setText(formatRailSize(px));
        setBrushResourceThrottled(mw, KoCanvasResource::Size, px);
        showBrushHud(mw);
    });
    QObject::connect(opacity, &QSlider::valueChanged, mw, [mw, opacityLabel](int v) {
        opacityLabel->setText(QStringLiteral("%1%").arg(v));
        setBrushResourceThrottled(mw, KoCanvasResource::Opacity, v / 100.0);
        showBrushHud(mw);
    });

    auto pull = [mw, size, sizeLabel, opacity, opacityLabel, formatRailSize]() {
        KoCanvasResourceProvider *r = resources(mw);
        if (!r) {
            return;
        }
        const QVariant s = r->resource(KoCanvasResource::Size);
        if (s.isValid()) {
            QSignalBlocker block(size);
            size->setValue(sizeToSlider(s.toReal()));
            sizeLabel->setText(formatRailSize(s.toReal()));
        }
        const QVariant o = r->resource(KoCanvasResource::Opacity);
        if (o.isValid()) {
            QSignalBlocker block(opacity);
            opacity->setValue(qRound(o.toReal() * 100));
            opacityLabel->setText(QStringLiteral("%1%").arg(qRound(o.toReal() * 100)));
        }
    };
    if (KoCanvasResourceProvider *r = resources(mw)) {
        QObject::connect(r, &KoCanvasResourceProvider::canvasResourceChanged, nav, [pull](int key, const QVariant &) {
            if (key == KoCanvasResource::Size || key == KoCanvasResource::Opacity
                    || key == KoCanvasResource::CurrentPaintOpPreset) {
                pull();
            }
        });
    }
    QObject::connect(toolManager, &KoToolManager::changedTool, nav, [pull](KoCanvasController *) { pull(); });
    QTimer::singleShot(0, nav, pull);

    // recolher
    QToolButton *collapse = iconButton(nav, i18n("Recolher ferramentas"),
                                       designIcon(railOnRight() ? Svg::FORWARD : Svg::BACK, 20));
    collapse->setObjectName(QStringLiteral("nanquimCollapse"));
    collapse->setProperty(NEEDS_CANVAS, true);
    QObject::connect(collapse, &QToolButton::clicked, mw, [mw]() { setNavCollapsed(mw, true, true); });
    nav->addWidget(collapse);

    // aba para abrir de novo, na borda esquerda da tela de desenho
    QToolButton *tab = new QToolButton(mw);
    tab->setObjectName(QStringLiteral("nanquimExpandTab"));
    tab->setIcon(designIcon(railOnRight() ? Svg::BACK : Svg::FORWARD, 20));
    tab->setIconSize(QSize(20, 20));
    tab->setToolTip(i18n("Mostrar ferramentas"));
    tab->setFocusPolicy(Qt::NoFocus);
    tab->setStyleSheet(expandTabStyle());
    tab->adjustSize();
    tab->hide();
    QObject::connect(tab, &QToolButton::clicked, mw, [mw]() { setNavCollapsed(mw, false, true); });
    mw->installEventFilter(new ResizeWatcher(mw, tab));
}

void setNavCollapsed(KisMainWindow *mw, bool collapsed, bool animate)
{
    QToolBar *nav = mw->findChild<QToolBar*>(NAV_ID);
    QToolButton *tab = mw->findChild<QToolButton*>(QStringLiteral("nanquimExpandTab"));
    if (!nav) {
        return;
    }
    s_navCollapsed = collapsed;
    if (collapsed) {
        if (nav->isVisible() && animate) {
            const QRect geom(nav->mapTo(mw, QPoint(0, 0)), nav->size());
            const QPixmap shot = nav->grab();
            nav->hide();
            animateOut(s_navOverlay, mw, geom, shot, railOnRight() ? +1 : -1);
        } else {
            nav->hide();
        }
        if (tab) {
            flushLayouts();
            positionExpandTab(mw, tab);
            tab->show();
            tab->raise();
        }
    } else {
        if (tab) {
            tab->hide();
        }
        if (!nav->isVisible()) {
            nav->show();
            if (animate) {
                animateIn(s_navOverlay, mw, nav, railOnRight() ? +1 : -1, C_NAV);
            }
        }
    }
}
