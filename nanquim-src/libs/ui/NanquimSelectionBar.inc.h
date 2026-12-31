/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Barras contextuais: cápsula horizontal compacta no rodapé que só aparece
// com a ferramenta dela ativa, e some ao voltar para o pincel ou sair do
// desenho. São três: Seleção (aqui), Balão (NanquimBalloonBar.inc.h) e Requadro
// (NanquimFrameBar.inc.h).
// ---------------------------------------------------------------------------
const QString SELECTION_BAR_ID = QStringLiteral("nanquimSelectionBar");
QPointer<NanquimOverlay> s_selBarOverlay;

void placeContextBar(KisMainWindow *mw, const QString &barId)
{
    if (!mw) return;
    QFrame *bar = mw->findChild<QFrame*>(barId);
    QWidget *central = mw->centralWidget();
    if (!bar || !central) return;
    const QRect area(central->mapTo(mw, QPoint(0, 0)), central->size());
    int bottomInset = 0;
    if (QScreen *screen = mw->screen()) {
        const QRect avail = screen->availableGeometry();
        const int winBottom = mw->mapToGlobal(QPoint(0, mw->height())).y();
        bottomInset = qBound(0, winBottom - (avail.bottom() + 1), 160);
    }
    // janela estreita: saem os botões que também existem em outro lugar
    const QList<QToolButton*> buttons = bar->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    auto showExtras = [&](bool on) {
        for (QToolButton *b : buttons) {
            if (b->property("nanquimExtra").toBool()) b->setVisible(on);
        }
        bar->adjustSize();
    };
    showExtras(true);
    if (bar->width() > area.width() - 24) showExtras(false);
    const int x = qBound(area.left() + 12, area.center().x() - bar->width() / 2,
                         qMax(area.left() + 12, area.right() - 12 - bar->width() + 1));
    // a segunda barra da mesma ferramenta fica em cima da primeira
    const int above = bar->property("nanquimAbove").toBool() ? bar->height() + 8 : 0;
    const int y = qMax(area.top() + 12, area.bottom() - bottomInset - 14 - bar->height() + 1 - above);
    bar->move(x, y);
    if (bar->isVisible()) bar->raise();
}

// mostra ou esconde a barra; name entra no medidor de animações ("<name> entrando")
void setContextBar(KisMainWindow *mw, const QString &barId, bool want, const QString &name,
                   QPointer<NanquimOverlay> &overlay, bool animate)
{
    QFrame *bar = mw ? mw->findChild<QFrame*>(barId) : nullptr;
    if (!bar) return;
    const bool cur = bar->property("nanquimSelOpen").toBool();
    if (want == cur) {
        if (want) placeContextBar(mw, barId);
        return;
    }
    bar->setProperty("nanquimSelOpen", want);
    if (overlay) {
        overlay->deleteLater();
        overlay.clear();
    }

    if (!want) {
        if (!bar->isVisible()) return;
        if (!animate || !mw->centralWidget() || !mw->centralWidget()->isVisible()) {
            bar->hide();
            return;
        }
        const QRect geom(bar->mapTo(mw, QPoint(0, 0)), bar->size());
        const QPixmap shot = lightShot(bar->grab());
        bar->hide();
        if (shot.isNull() || geom.isEmpty()) return;
        const int dist = geom.height() + 18;
        QRect reach = geom.adjusted(0, 0, 0, dist).intersected(mw->rect());
        if (reach.isEmpty()) return;
        const QPointF base(geom.topLeft() - reach.topLeft());
        const bool reduced = reducedMotionEnabled();
        const QEasingCurve curve = uiEaseOut();
        NanquimOverlay *o = new NanquimOverlay(mw, reach, [shot, base, dist, curve, reduced](QPainter &g, const QRect &, qreal p) {
            const qreal e = curve.valueForProgress(p);
            g.setOpacity(qBound(0.0, 1.0 - e, 1.0));
            g.drawPixmap(reduced ? base : (base + QPointF(0, e * dist)), shot);
        });
        runOverlay(overlay, o, NanquimTheme::Ui::MotionFast, QEasingCurve::Linear, {}, name + QStringLiteral(" saindo"));
        return;
    }

    placeContextBar(mw, barId);
    if (!animate || !mw->centralWidget() || !mw->centralWidget()->isVisible()) {
        bar->show();
        bar->raise();
        return;
    }
    bar->ensurePolished();
    bar->adjustSize();
    placeContextBar(mw, barId);
    const QRect geom(bar->mapTo(mw, QPoint(0, 0)), bar->size());
    const QPixmap shot = lightShot(bar->grab());
    bar->hide();
    if (shot.isNull() || geom.isEmpty()) {
        bar->show();
        bar->raise();
        return;
    }
    const int dist = geom.height() + 18;
    QRect reach = geom.adjusted(0, 0, 0, dist).intersected(mw->rect());
    if (reach.isEmpty()) {
        bar->show();
        bar->raise();
        return;
    }
    const QPointF base(geom.topLeft() - reach.topLeft());
    const bool reduced = reducedMotionEnabled();
    const QEasingCurve curve = uiEaseOut();
    NanquimOverlay *o = new NanquimOverlay(mw, reach, [shot, base, dist, curve, reduced](QPainter &g, const QRect &, qreal p) {
        const qreal e = curve.valueForProgress(p);
        g.setOpacity(qBound(0.0, p * 1.8, 1.0));
        g.drawPixmap(reduced ? base : (base + QPointF(0, (1.0 - e) * dist)), shot);
    });
    QPointer<KisMainWindow> mwGuard(mw);
    QPointer<QFrame> barGuard(bar);
    runOverlay(overlay, o, NanquimTheme::Ui::MotionFast, QEasingCurve::Linear, [mwGuard, barGuard, barId]() {
        if (!mwGuard || !barGuard) return;
        if (barGuard->property("nanquimSelOpen").toBool()) {
            placeContextBar(mwGuard, barId);
            barGuard->show();
            barGuard->raise();
        }
    }, name + QStringLiteral(" entrando"));
}

// a barra de uma ferramenta: aparece quando a ativa começa com toolPrefix
void updateContextBar(KisMainWindow *mw, const QString &barId, const char *toolPrefix, const QString &name,
                      QPointer<NanquimOverlay> &overlay, bool animate)
{
    if (!mw || s_classic) return;
    KoToolManager *tm = KoToolManager::instance();
    const QString active = tm ? tm->activeToolId() : QString();
    setContextBar(mw, barId, mw->property("nanquimOnCanvas").toBool() && active.startsWith(QLatin1String(toolPrefix)),
                  name, overlay, animate);
}

void updateSelectionBar(KisMainWindow *mw, bool animate)
{
    updateContextBar(mw, SELECTION_BAR_ID, "KisToolSelect", QStringLiteral("Barra de seleção"), s_selBarOverlay, animate);
}

const char *SELECTION_BAR_STYLE =
    "QFrame#nanquimSelectionBar { background: " NQ_RELEVO2_BG "; border: 1px solid " NQ_RELEVO2_BORDA "; border-radius: 14px; }"
    "QFrame#nanquimSelDivider { background: #4a4842; border: none; }"
    "QFrame#nanquimSelectionBar QToolButton { border: 1px solid transparent; border-radius: 10px; padding: 0 11px;"
    "  min-height: 44px; max-height: 44px; color: #eeeae0; font-size: 14px; font-weight: 600; background: transparent; }"
    "QFrame#nanquimSelectionBar QToolButton::menu-indicator { image: none; width: 0px; }"
    "QFrame#nanquimSelectionBar QToolButton:pressed { background: #3a3934; }"
    "QFrame#nanquimSelectionBar QToolButton:checked { background: #2f7568; border: 1px solid #6fbfad; color: #ffffff; }"
    "QFrame#nanquimSelectionBar QToolButton#nanquimSelTone { background: #253d37; border: 1px solid #3e8e7e; color: #d8f2eb; }"
    "QFrame#nanquimSelectionBar QToolButton#nanquimSelTone:pressed { background: #2f7568; color: #ffffff; }"
    "QFrame#nanquimSelectionBar QToolButton#nanquimSelClear:pressed { background: #4a2933; border: 1px solid #ff6b8b; }";

QString contextBarStyle(const QString &barId)
{
    return NanquimTheme::recolorStyle(QString::fromUtf8(SELECTION_BAR_STYLE).replace(SELECTION_BAR_ID, barId))
           + NanquimTheme::panelTextureRule(QStringLiteral("QFrame#") + barId);
}

// a moldura de uma barra, escondida e vazia; quem chama enche o layout
QFrame *newContextBar(KisMainWindow *mw, const QString &barId)
{
    QFrame *bar = new QFrame(mw);
    bar->setObjectName(barId);
    bar->setStyleSheet(contextBarStyle(barId));
    bar->setProperty("nanquimSelOpen", false);
    QHBoxLayout *l = new QHBoxLayout(bar);
    l->setContentsMargins(6, 5, 6, 5);
    l->setSpacing(4);
    bar->hide();
    return bar;
}

QToolButton *contextBarButton(QFrame *bar, const QString &label, const QString &tip, bool checkable = false)
{
    QToolButton *b = new QToolButton(bar);
    b->setText(label);
    b->setToolTip(tip);
    b->setCheckable(checkable);
    b->setAutoRaise(true);
    b->setFocusPolicy(Qt::NoFocus);
    bar->layout()->addWidget(b);
    return b;
}

// botão que mostra a escolha atual e abre um menu; a setinha à direita avisa
QToolButton *contextBarMenu(QFrame *bar, const QString &tip, QMenu *menu)
{
    QToolButton *b = contextBarButton(bar, QString(), tip);
    b->setIcon(designIcon(Svg::CHEVRON_DOWN));
    b->setIconSize(QSize(16, 16));
    b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    b->setLayoutDirection(Qt::RightToLeft);
    // abre para cima: a barra mora no pé da tela, e o menu do próprio botão
    // caía em cima dela
    QObject::connect(b, &QToolButton::clicked, menu, [b, menu]() {
        menu->setStyleSheet(NanquimTheme::unifiedMenuStyle());
        menu->setFont(NanquimTheme::uiFont());
        menu->popup(b->mapToGlobal(QPoint(0, -menu->sizeHint().height() - 10)));
    });
    return b;
}

void contextBarDivider(QFrame *bar)
{
    QFrame *div = new QFrame(bar);
    div->setObjectName(QStringLiteral("nanquimSelDivider"));
    div->setFixedSize(1, 24);
    static_cast<QHBoxLayout*>(bar->layout())->addWidget(div, 0, Qt::AlignVCenter);
}

void buildSelectionBar(KisMainWindow *mw)
{
    QFrame *bar = newContextBar(mw, SELECTION_BAR_ID);
    QHBoxLayout *l = static_cast<QHBoxLayout*>(bar->layout());

    QPointer<KisMainWindow> mwGuard(mw);
    struct SelMode { const char *label; const char *id; };
    const SelMode modes[] = {
        {"Laço", "KisToolSelectOutline"},
        {"Retângulo", "KisToolSelectRectangular"},
        {"Varinha", "KisToolSelectContiguous"},
    };
    QList<QPair<QToolButton*, QString>> modeButtons;
    for (const SelMode &m : modes) {
        QAction *a = act(mw, m.id);
        if (!a) continue;
        QToolButton *b = contextBarButton(bar, i18n(m.label), i18n(m.label), true);
        QObject::connect(b, &QToolButton::clicked, a, &QAction::trigger);
        modeButtons << qMakePair(b, QString::fromLatin1(m.id));
    }

    contextBarDivider(bar);

    // Ação de mangá em 1 toque: retícula recortada pela seleção ativa
    {
        QToolButton *toneBtn = new QToolButton(bar);
        toneBtn->setObjectName(QStringLiteral("nanquimSelTone"));
        toneBtn->setText(i18n("Retícula"));
        toneBtn->setToolTip(i18n("Aplicar retícula de mangá na seleção"));
        toneBtn->setAutoRaise(true);
        toneBtn->setFocusPolicy(Qt::NoFocus);
        QObject::connect(toneBtn, &QToolButton::clicked, mw, [mwGuard]() {
            if (mwGuard) addFlatTone(mwGuard); // com a seleção feita, já entra; os ajustes vêm na janelinha
        });
        l->addWidget(toneBtn);
    }

    struct SelAct { const char *label; const char *id; const char *toast; const char *obj; };
    const SelAct primaryActs[] = {
        {"Preencher", "fill_selection_foreground_color", "Preenchido com a cor atual", "nanquimSelFill"},
    };
    const SelAct secondaryActs[] = {
        {"Inverter seleção", "invert_selection", "Seleção invertida", "nanquimSelInvert"},
        {"Copiar", "edit_copy", "Copiado", "nanquimSelCopy"},
        {"Colar", "edit_paste", "Colado", "nanquimSelPaste"},
    };
    const SelAct endActs[] = {
        {"Limpar", "clear", "Área limpa", "nanquimSelClear"},
        {"Soltar", "deselect", "Seleção removida", "nanquimSelDeselect"},
    };
    auto addSelBtn = [&](const SelAct &sa) {
        QAction *a = act(mw, sa.id);
        if (!a) return;
        QToolButton *b = new QToolButton(bar);
        b->setObjectName(QLatin1String(sa.obj));
        b->setText(i18n(sa.label));
        b->setToolTip(i18n(sa.label));
        b->setAutoRaise(true);
        b->setFocusPolicy(Qt::NoFocus);
        const QString msg = i18n(sa.toast);
        QObject::connect(b, &QToolButton::clicked, mw, [mwGuard, a, msg]() {
            a->trigger();
            if (mwGuard) showToast(mwGuard, msg);
        });
        l->addWidget(b);
    };
    for (const SelAct &sa : primaryActs) addSelBtn(sa);

    // Ações secundárias agrupadas em "Mais" para manter a barra enxuta e com alvos de 44 px
    {
        QMenu *moreMenu = new QMenu(bar);
        int added = 0;
        for (const SelAct &sa : secondaryActs) {
            if (QAction *a = act(mw, sa.id)) {
                const QString msg = i18n(sa.toast);
                QAction *mi = moreMenu->addAction(i18n(sa.label));
                QObject::connect(mi, &QAction::triggered, mw, [mwGuard, a, msg]() {
                    a->trigger();
                    if (mwGuard) showToast(mwGuard, msg);
                });
                ++added;
            }
        }
        if (added > 0) {
            QToolButton *moreBtn = new QToolButton(bar);
            moreBtn->setObjectName(QStringLiteral("nanquimSelMore"));
            moreBtn->setText(i18n("Mais…")); // (o ▾ não existe na fonte do app no Android)
            moreBtn->setToolTip(i18n("Inverter, Copiar e Colar"));
            moreBtn->setAutoRaise(true);
            moreBtn->setFocusPolicy(Qt::NoFocus);
            moreBtn->setPopupMode(QToolButton::InstantPopup);
            moreBtn->setMenu(moreMenu);
            l->addWidget(moreBtn);
        }
    }

    contextBarDivider(bar);

    for (const SelAct &sa : endActs) addSelBtn(sa);

    if (KoToolManager *tm = KoToolManager::instance()) {
        auto syncModes = [modeButtons, tm]() {
            const QString active = tm->activeToolId();
            for (const auto &p : modeButtons) {
                p.first->setChecked(active == p.second);
            }
        };
        QObject::connect(tm, &KoToolManager::changedTool, bar, [mwGuard, syncModes](KoCanvasController *) {
            syncModes();
            if (mwGuard) updateSelectionBar(mwGuard, true);
        });
        QTimer::singleShot(0, bar, syncModes);
    }
    bar->adjustSize();
}

void applyFocusVisibility(KisMainWindow *mw)
{
    const bool on = s_focusMode;
    setKritaChromeHidden(mw, on || NANQUIM_ESTUDIO);
    if (QToolBar *top = mw->findChild<QToolBar*>(TOP_ID)) top->setVisible(!on);
    if (QToolBar *nav = mw->findChild<QToolBar*>(NAV_ID)) nav->setVisible(!on && !s_navCollapsed);
    if (QWidget *tab = mw->findChild<QWidget*>(QStringLiteral("nanquimExpandTab"))) tab->setVisible(!on && s_navCollapsed);
    setThumbDockVisible(mw, true);
    flushLayouts();
    showFocusBarAnimated(mw, on, true);
    if (!on && s_navCollapsed) {
        if (QToolButton *tab = mw->findChild<QToolButton*>(QStringLiteral("nanquimExpandTab"))) positionExpandTab(mw, tab);
    }
}

void setFocusMode(KisMainWindow *mw, bool on)
{
    if (s_focusMode == on) return;
    s_focusMode = on;
    if (on) {
        if (QDockWidget *dw = hostedDock(mw)) closePanel(mw, dw, false);
        setBrushPanelVisible(mw, false);
        if (QFrame *flyout = mw->findChild<QFrame*>(FLYOUT_ID)) flyout->hide();
        if (QWidget *wheel = mw->findChild<QWidget*>(QStringLiteral("nanquimWheel"))) wheel->hide();
    }
    applyFocusVisibility(mw);
    if (on) showToast(mw, i18n("Modo foco · dois dedos desfazem, três refazem"));
}

// troca o lado da barra (Configurações → Interface) sem reabrir o app
void setRailSide(KisMainWindow *mw, bool right)
{
    KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
    cfg.writeEntry("railSide", right ? QStringLiteral("right") : QStringLiteral("left"));
    cfg.sync();
    if (QToolBar *nav = mw->findChild<QToolBar*>(NAV_ID)) {
        const bool visible = nav->isVisible();
        mw->removeToolBar(nav);
        mw->addToolBar(right ? Qt::RightToolBarArea : Qt::LeftToolBarArea, nav);
        nav->setStyleSheet(navStyle());
        nav->setVisible(visible);
        if (QToolButton *collapse = nav->findChild<QToolButton*>(QStringLiteral("nanquimCollapse"))) {
            collapse->setIcon(designIcon(right ? Svg::FORWARD : Svg::BACK, 20));
        }
    }
    if (QToolButton *tab = mw->findChild<QToolButton*>(QStringLiteral("nanquimExpandTab"))) {
        tab->setIcon(designIcon(right ? Svg::BACK : Svg::FORWARD, 20));
        tab->setStyleSheet(expandTabStyle());
        tab->adjustSize();
    }
    // painel aberto vai para o outro lado
    Q_FOREACH (QDockWidget *dw, mw->dockWidgets()) {
        if (dw->isVisible() && !dw->isFloating()) {
            mw->removeDockWidget(dw);
            mw->addDockWidget(panelArea(), dw);
            dw->show();
        }
    }
    if (QFrame *flyout = mw->findChild<QFrame*>(FLYOUT_ID)) flyout->hide();
    flushLayouts();
    if (QToolButton *tab = mw->findChild<QToolButton*>(QStringLiteral("nanquimExpandTab"))) {
        positionExpandTab(mw, tab);
    }
    placeThumbDock(mw);
    placeStudio(mw);
}
