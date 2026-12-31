/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Modo foco: barra vertical única à esquerda (ou à direita para canhotos),
// reunindo voltar/título, ferramentas essenciais, cor, pincéis, tamanho e
// opacidade, camadas, páginas do capítulo, Mais e Sair — na paleta grafite e
// verdete do redesenho. Entra e sai deslizando pela borda da tela.
// ---------------------------------------------------------------------------
QPointer<NanquimOverlay> s_focusBarOverlay;

QFrame *focusDivider(QWidget *parent)
{
    QFrame *d = new QFrame(parent);
    d->setObjectName(QStringLiteral("nanquimFocusDivider"));
    d->setFixedSize(40, 1);
    return d;
}

void closeFocusSizeBox(KisMainWindow *mw)
{
    if (!mw) return;
    if (QFrame *sizeBox = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusSize"))) {
        if (QVariantAnimation *a = sizeBox->findChild<QVariantAnimation*>(QStringLiteral("nanquimSizeAnim"))) a->stop();
        sizeBox->setProperty("nanquimOpen", false);
        sizeBox->setProperty("nanquimSlide", 0.0);
        sizeBox->hide();
    }
    if (QToolButton *b = mw->findChild<QToolButton*>(QStringLiteral("nanquimFocusSizeButton"))) b->setChecked(false);
}

QString focusCapsuleStyle(const QString &objectName)
{
    const QString base = QStringLiteral(
        "QFrame#%1 { background: " NQ_RELEVO2_BG "; border: 1px solid " NQ_RELEVO2_BORDA "; border-radius: 14px; }"
        "QFrame#nanquimFocusDivider { background: #4a4842; border: none; }"
        "QFrame#%1 QToolButton { border: 1px solid transparent; border-radius: 10px; padding: 0;"
        "  min-width: 44px; max-width: 44px; min-height: 44px; max-height: 44px; color: #eeeae0; background: transparent; }"
        "QFrame#%1 QToolButton:hover { background: rgba(255,255,255,0.06); }"
        "QFrame#%1 QToolButton:pressed { background: #3a3934; }"
        "QFrame#%1 QToolButton:checked { background: #2f7568; border: 1px solid #6fbfad; color: #ffffff; }"
        "QFrame#%1 QToolButton#nanquimFocusEraser:checked { background: #4a2933; border: 1px solid #ff6b8b; color: #ffffff; }"
        "QFrame#%1 QToolButton::menu-indicator { image: none; width: 0px; }"
        "QLabel#nanquimFocusVal { color: #eeeae0; font-size: 12px; font-weight: 600; background: transparent; min-width: 40px; }"
        "QFrame#%1 QSlider:horizontal { min-width: 96px; max-width: 112px; min-height: 36px; background: transparent; }"
        "QFrame#%1 QSlider::groove:horizontal { height: 6px; background: #4a4842; border-radius: 3px; }"
        "QFrame#%1 QSlider::sub-page:horizontal { height: 6px; background: #3e8e7e; border-radius: 3px; }"
        "QFrame#%1 QSlider::handle:horizontal { width: 20px; height: 20px; margin: -7px 0;"
        "  background: #eeeae0; border: 2px solid #2f7568; border-radius: 10px; }").arg(objectName);
    return NanquimTheme::recolorStyle(base) + NanquimTheme::panelTextureRule(QStringLiteral("QFrame#") + objectName);
}

QFrame *focusVDivider(QWidget *parent)
{
    QFrame *d = new QFrame(parent);
    d->setObjectName(QStringLiteral("nanquimFocusDivider"));
    d->setFixedSize(1, 26);
    return d;
}

void syncFocusPanelButtons(KisMainWindow *mw)
{
    if (!mw) return;
    QDockWidget *colorDock = findDock(mw, {QStringLiteral("NanquimColorDock"), QStringLiteral("ColorSelectorNg"),
                                           QStringLiteral("WideGamutColorSelector")});
    QDockWidget *layersDock = findDock(mw, {QStringLiteral("KisLayerBox")});
    QDockWidget *toolOptsDock = findDock(mw, {QStringLiteral("sharedtooldocker")});
    QFrame *brushes = mw->findChild<QFrame*>(BRUSH_PANEL_ID);
    if (QToolButton *b = mw->findChild<QToolButton*>(QStringLiteral("nanquimFocusColorToggle"))) {
        QSignalBlocker block(b);
        b->setChecked(colorDock && panelOpen(mw, colorDock));
    }
    if (QToolButton *b = mw->findChild<QToolButton*>(QStringLiteral("nanquimFocusLayersToggle"))) {
        QSignalBlocker block(b);
        b->setChecked(layersDock && panelOpen(mw, layersDock));
    }
    if (QToolButton *b = mw->findChild<QToolButton*>(QStringLiteral("nanquimFocusToolOpts"))) {
        QSignalBlocker block(b);
        b->setChecked(toolOptsDock && panelOpen(mw, toolOptsDock));
    }
    if (QToolButton *b = mw->findChild<QToolButton*>(QStringLiteral("nanquimFocusBrushesToggle"))) {
        QSignalBlocker block(b);
        b->setChecked(brushes && brushes->isVisible());
    }
    if (QToolButton *b = mw->findChild<QToolButton*>(QStringLiteral("nanquimFocusToolsToggle"))) {
        QFrame *bar = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusBar"));
        QSignalBlocker block(b);
        b->setChecked(bar && bar->isVisible());
    }
    if (QToolButton *b = mw->findChild<QToolButton*>(QStringLiteral("nanquimFocusSubViewBtn"))) {
        auto *sv = mw->findChild<NanquimSubView::FloatingSubView*>(QStringLiteral("nanquimSubView"));
        QSignalBlocker block(b);
        b->setChecked(sv && sv->isVisible());
    }
    if (QToolButton *b = mw->findChild<QToolButton*>(QStringLiteral("nanquimFocusActionRulerBtn"))) {
        auto *ar = mw->findChild<NanquimActionRuler::ActionRulerBar*>(QStringLiteral("nanquimActionRuler"));
        QSignalBlocker block(b);
        b->setChecked(ar && ar->isVisible());
    }
}

void showFocusBarAnimated(KisMainWindow *mw, bool visible, bool animate)
{
    Q_UNUSED(animate);
    if (!mw) return;
    QFrame *fileBox = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusFile"));
    QFrame *brushBox = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusBrush"));
    QFrame *panelsBox = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusPanels"));
    QFrame *bar = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusBar"));
    if (!bar) return;

    if (s_focusBarOverlay) {
        s_focusBarOverlay->deleteLater();
        s_focusBarOverlay.clear();
    }

    if (!visible) {
        closeFocusSizeBox(mw);
        if (QFrame *host = mw->findChild<QFrame*>(PANEL_HOST_ID)) {
            if (host->property("nanquimFocusPinned").toBool()) {
                host->setProperty("nanquimFocusPinned", false);
                if (QDockWidget *dw = hostedDock(mw)) closePanel(mw, dw, false);
            }
        }
        if (fileBox) fileBox->hide();
        if (brushBox) brushBox->hide();
        if (panelsBox) panelsBox->hide();
        bar->hide();
        syncFocusPanelButtons(mw);
        return;
    }

    refreshFocusBarInfo(mw);
    flushLayouts();
    const KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
    const bool showTools = cfg.readEntry("focusShowTools", true);

    if (fileBox) { fileBox->show(); fileBox->raise(); }
    if (brushBox) { brushBox->show(); brushBox->raise(); }
    if (panelsBox) { panelsBox->show(); panelsBox->raise(); }
    bar->setVisible(showTools);
    if (showTools) bar->raise();

    placeFocusWidgets(mw);

    // No Modo Foco, Camadas começa sempre fechada (abre e fecha sob demanda pelo botão,
    // deslizando na borda direita). Só Cor é restaurada se o usuário deixou ligada.
    const bool wantColor = cfg.readEntry("focusShowColor", false);
    if (wantColor) {
        if (QDockWidget *dw = findDock(mw, {QStringLiteral("NanquimColorDock"), QStringLiteral("ColorSelectorNg"),
                                            QStringLiteral("WideGamutColorSelector")})) {
            if (QToolButton *anchor = mw->findChild<QToolButton*>(QStringLiteral("nanquimFocusColorToggle"))) {
                s_popupAnchor = anchor;
                ensurePanelHeader(mw, dw);
                showHosted(mw, dw, false);
                if (QFrame *host = mw->findChild<QFrame*>(PANEL_HOST_ID)) {
                    host->setProperty("nanquimFocusPinned", true);
                }
            }
        }
    }
    syncFocusPanelButtons(mw);
}

// Sliders do Modo Foco agora usam NanquimSlider::FocusSlider (NanquimSlider.h):
// trilho clássico + bolinha grande (20/24 px) + toque direto + bolha flutuante.

void showFocusBarEditorSheet(KisMainWindow *mw);

struct FocusBarItemSpec {
    const char *key;
    const char *label;
    const char *svg;
    const char *actionId; // ferramenta/ação Krita ou nullptr para ações especiais Nanquim
    bool checkable;
};

static QVector<FocusBarItemSpec> focusBarCatalog()
{
    return {
        {"move",        "Mover",                        Svg::MOVE,      "KritaTransform/KisToolMove",          true},
        {"rect",        "Seleção retangular",           Svg::SELECT,    "KisToolSelectRectangular",            true},
        {"lasso",       "Laço (seleção livre)",         Svg::LASSO,     "KisToolSelectOutline",                true},
        {"polylasso",   "Laço poligonal",               Svg::POLY_LASSO, "KisToolSelectPolygonal",             true},
        {"wand",        "Varinha mágica",               Svg::WAND,      "KisToolSelectContiguous",             true},
        {"bucket",      "Lata de tinta",                Svg::BUCKET,    "KritaFill/KisToolFill",               true},
        {"picker",      "Conta-gotas",                  Svg::PICKER,    "KritaSelected/KisToolColorSampler",   true},
        {"transform",   "Transformar / Liquidificar",   Svg::TRANSFORM, "KisToolTransform",                    true},
        {"line",        "Linha reta",                   Svg::LINE,      "KritaShape/KisToolLine",              true},
        {"shape",       "Retângulo",                    Svg::RECT,      "KritaShape/KisToolRectangle",         true},
        {"ellipse",     "Elipse",                       Svg::ELLIPSE,   "KritaShape/KisToolEllipse",           true},
        {"balloon",     "Balão",                        Svg::BALLOON,   NanquimBalloon::TOOL_ID,               true},
        {"frame",       "Requadro",                     Svg::PANELS,    NanquimFrame::TOOL_ID,                 true},
        {"line_fix",    "Corrigir linha",               Svg::FIX_LINE,  NanquimLine::TOOL_ID,                  true},
        {"gradient",    "Degradê",                      Svg::GRADIENT,  "KritaFill/KisToolGradient",           true},
        {"crop",        "Recortar página",              Svg::CROP,      "KisToolCrop",                         true},
        {"hub",         "Central de Quadrinhos",        Svg::HUB,       nullptr,                               false},
        {"snap",        "Ímã nas réguas (Snap)",        Svg::MAGNET,    "toggle_assistant",                    true},
        {"subview",     "Janela de Referência",         Svg::REFERENCE, nullptr,                               true},
        {"actionruler", "Régua de Ação e Formas",       Svg::RULER,     nullptr,                               true},
        {"scene3d",     "Cenário 3D (Perspectiva)",     Svg::CUBE_3D,   nullptr,                               false},
        {"model3d",     "Estúdio 3D (Corpo e Rosto)",   Svg::HUB,       nullptr,                               false},
        {"mirror",      "Espelhar página",              Svg::BACK,      "mirror_canvas",                       true},
        {"undo",        "Desfazer",                     Svg::UNDO,      "edit_undo",                           false},
        {"redo",        "Refazer",                      Svg::REDO,      "edit_redo",                           false},
    };
}

static QStringList defaultFocusBarIds()
{
    return {
        QStringLiteral("move"),
        QStringLiteral("rect"),
        QStringLiteral("lasso"),
        QStringLiteral("polylasso"),
        QStringLiteral("bucket"),
        QStringLiteral("picker"),
        QStringLiteral("transform"),
        QStringLiteral("hub"),
        QStringLiteral("snap"),
        QStringLiteral("subview"),
        QStringLiteral("actionruler"),
    };
}

static QStringList loadFocusBarIds()
{
    const KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
    QStringList saved = cfg.readEntry("focusBarItems", QStringList());
    if (saved.isEmpty()) return defaultFocusBarIds();
    // laço poligonal entrou depois: quem já tinha a barra montada ganha ele
    // logo depois do laço, uma vez só (se tirar depois, não volta)
    if (!cfg.readEntry("focusBarPolyLassoV1", false)) {
        KConfigGroup w = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
        if (!saved.contains(QStringLiteral("polylasso"))) {
            const int at = saved.indexOf(QStringLiteral("lasso"));
            saved.insert(at >= 0 ? at + 1 : qMin(3, saved.size()), QStringLiteral("polylasso"));
            w.writeEntry("focusBarItems", saved);
        }
        w.writeEntry("focusBarPolyLassoV1", true);
    }
    const QVector<FocusBarItemSpec> cat = focusBarCatalog();
    QStringList valid;
    for (const QString &id : saved) {
        for (const FocusBarItemSpec &s : cat) {
            if (id == QLatin1String(s.key) && !valid.contains(id)) {
                valid << id;
                break;
            }
        }
    }
    return valid.isEmpty() ? defaultFocusBarIds() : valid;
}

static void saveFocusBarIds(const QStringList &ids)
{
    KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
    cfg.writeEntry("focusBarItems", ids);
    cfg.sync();
}

void rebuildFocusBarTools(KisMainWindow *mw)
{
    if (!mw) return;
    QFrame *bar = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusBar"));
    if (!bar) return;

    // Limpa layout anterior e filhos antigos da cápsula
    if (QLayout *oldLay = bar->layout()) {
        while (QLayoutItem *it = oldLay->takeAt(0)) {
            if (QWidget *w = it->widget()) w->deleteLater();
            delete it;
        }
        delete oldLay;
    }

    const QVector<FocusBarItemSpec> cat = focusBarCatalog();
    const QStringList activeIds = loadFocusBarIds();
    QPointer<KisMainWindow> mwGuard(mw);
    const QString currentTool = KoToolManager::instance()->activeToolId();

    // Se houver muitos botões para a altura da tela, organiza em 2 colunas compactas
    const int availH = qMax(360, mw->height() - 124);
    const int totalSlots = activeIds.size() + 1; // +1 para o botão Editar barra
    const int maxRows = qMax(6, availH / 48);
    const int cols = (totalSlots > maxRows) ? 2 : 1;

    QGridLayout *gl = new QGridLayout(bar);
    gl->setContentsMargins(6, 6, 6, 6);
    gl->setSpacing(4);

    int slot = 0;
    auto placeBtn = [&](QToolButton *b) {
        const int r = (cols == 1) ? slot : (slot % maxRows);
        const int c = (cols == 1) ? 0 : (slot / maxRows);
        gl->addWidget(b, r, c, Qt::AlignCenter);
        ++slot;
    };

    for (const QString &key : activeIds) {
        const FocusBarItemSpec *spec = nullptr;
        for (const FocusBarItemSpec &s : cat) {
            if (key == QLatin1String(s.key)) { spec = &s; break; }
        }
        if (!spec) continue;

        if (key == QLatin1String("hub")) {
            QToolButton *b = iconButton(bar, i18n("Central de Quadrinhos, réguas e funções"), designIcon(spec->svg, 20), false);
            b->setObjectName(QStringLiteral("nanquimFocusRulersButton"));
            b->setIconSize(QSize(20, 20));
            QObject::connect(b, &QToolButton::clicked, bar, [mwGuard]() { if (mwGuard) showComicHubSheet(mwGuard); });
            placeBtn(b);
            continue;
        }
        if (key == QLatin1String("subview")) {
            QToolButton *b = iconButton(bar, i18n("Janela de referência (Sub View)"), designIcon(spec->svg, 20), true);
            b->setObjectName(QStringLiteral("nanquimFocusSubViewBtn"));
            b->setIconSize(QSize(20, 20));
            QObject::connect(b, &QToolButton::clicked, bar, [mwGuard]() { if (mwGuard) toggleSubView(mwGuard); });
            placeBtn(b);
            continue;
        }
        if (key == QLatin1String("actionruler")) {
            QToolButton *b = iconButton(bar, i18n("Régua de ação e formas (trava reta)"), designIcon(spec->svg, 20), true);
            b->setObjectName(QStringLiteral("nanquimFocusActionRulerBtn"));
            b->setIconSize(QSize(20, 20));
            QObject::connect(b, &QToolButton::clicked, bar, [mwGuard]() { if (mwGuard) toggleActionRuler(mwGuard); });
            placeBtn(b);
            continue;
        }
        if (key == QLatin1String("scene3d")) {
            QToolButton *b = iconButton(bar, i18n("Cenário 3D (Perspectiva)"), designIcon(spec->svg, 20), false);
            b->setIconSize(QSize(20, 20));
            QObject::connect(b, &QToolButton::clicked, bar, [mwGuard]() { if (mwGuard) showScene3dSheet(mwGuard); });
            placeBtn(b);
            continue;
        }
        if (key == QLatin1String("model3d")) {
            QToolButton *b = iconButton(bar, i18n("Estúdio 3D (Corpo e Rosto)"), designIcon(spec->svg, 20), false);
            b->setIconSize(QSize(20, 20));
            QObject::connect(b, &QToolButton::clicked, bar, [mwGuard]() { if (mwGuard) showModel3dStudioSheet(mwGuard); });
            placeBtn(b);
            continue;
        }
        if (key == QLatin1String("snap")) {
            QToolButton *b = iconButton(bar, i18n("Ímã nas réguas (Snap)"), designIcon(spec->svg, 20), true);
            b->setObjectName(QStringLiteral("nanquimFocusSnapButton"));
            b->setIconSize(QSize(20, 20));
            if (QAction *snapAct = act(mw, "toggle_assistant")) {
                b->setChecked(snapAct->isChecked());
                QObject::connect(b, &QToolButton::clicked, bar, [mwGuard, snapAct, b]() {
                    snapAct->trigger();
                    const bool on = snapAct->isChecked();
                    b->setChecked(on);
                    if (mwGuard) showToast(mwGuard, on ? i18n("Ímã nas réguas: ligado") : i18n("Ímã nas réguas: desligado"));
                });
                QObject::connect(snapAct, &QAction::toggled, b, [b](bool on) { b->setChecked(on); });
                QObject::connect(snapAct, &QAction::changed, b, [snapAct, b]() { b->setChecked(snapAct->isChecked()); });
            } else {
                b->setEnabled(false);
            }
            placeBtn(b);
            continue;
        }
        if (key == QLatin1String("mirror") || key == QLatin1String("undo") || key == QLatin1String("redo")) {
            QAction *a = act(mw, spec->actionId);
            if (!a) continue;
            QToolButton *b = iconButton(bar, i18n(spec->label), designIcon(spec->svg, 20), spec->checkable);
            b->setIconSize(QSize(20, 20));
            if (spec->checkable) {
                b->setChecked(a->isChecked());
                QObject::connect(a, &QAction::toggled, b, [b](bool on) { b->setChecked(on); });
            }
            b->setEnabled(a->isEnabled());
            QObject::connect(a, &QAction::changed, b, [a, b]() {
                b->setEnabled(a->isEnabled());
                if (b->isCheckable()) b->setChecked(a->isChecked());
            });
            QObject::connect(b, &QToolButton::clicked, a, &QAction::trigger);
            placeBtn(b);
            continue;
        }
        // Ferramenta padrão do Krita
        if (spec->actionId) {
            QAction *tool = act(mw, spec->actionId);
            if (!tool) continue;
            QToolButton *b = iconButton(bar, i18n(spec->label), designIcon(spec->svg, 20), true);
            b->setIconSize(QSize(20, 20));
            b->setProperty("nanquimFocusToolId", QString::fromLatin1(spec->actionId));
            b->setChecked(currentTool == QLatin1String(spec->actionId));
            QObject::connect(b, &QToolButton::clicked, tool, &QAction::trigger);
            placeBtn(b);
        }
    }

    // Botão discreto no final para editar/reordenar a barra em 1 toque
    QToolButton *editBtn = iconButton(bar, i18n("Editar barra do Modo Foco"), designIcon(Svg::MORE, 18), false);
    editBtn->setObjectName(QStringLiteral("nanquimFocusEditBarBtn"));
    editBtn->setIconSize(QSize(18, 18));
    QObject::connect(editBtn, &QToolButton::clicked, bar, [mwGuard]() {
        if (mwGuard) showFocusBarEditorSheet(mwGuard);
    });
    placeBtn(editBtn);

    bar->adjustSize();
    placeFocusWidgets(mw);
    syncFocusPanelButtons(mw);
}

// Modo Foco inspirado no redesign de u/Mandoart-Studios (r/krita):
// 4 cápsulas leves sobre a página — arquivo (topo esquerdo), pincel/borracha/tamanho/
// opacidade/opções da ferramenta (topo centro), ferramentas + Central de Quadrinhos
// (lateral ocultável e editável) e liga/desliga de Cor, Camadas (deslizante na direita) e Pincéis
// (topo direito). Botões com 44 px mínimos para toque com S Pen.
void buildFocusWidgets(KisMainWindow *mw)
{
    QPointer<KisMainWindow> mwGuard(mw);

    // --- 1. Cápsula topo esquerdo: galeria, salvar, desfazer, refazer, ferramentas ---
    QFrame *fileBox = new QFrame(mw);
    fileBox->setObjectName(QStringLiteral("nanquimFocusFile"));
    fileBox->setStyleSheet(focusCapsuleStyle(QStringLiteral("nanquimFocusFile")));
    QHBoxLayout *fl = new QHBoxLayout(fileBox);
    fl->setContentsMargins(6, 6, 6, 6);
    fl->setSpacing(4);

    QToolButton *galleryBtn = iconButton(fileBox, i18n("Voltar à galeria"), designIcon(Svg::GALLERY, 20), false);
    galleryBtn->setObjectName(QStringLiteral("nanquimFocusBack"));
    galleryBtn->setIconSize(QSize(20, 20));
    QObject::connect(galleryBtn, &QToolButton::clicked, mw, [mwGuard]() {
        if (!mwGuard) return;
        if (QAction *a = act(mwGuard, "view_show_canvas_only")) {
            if (a->isChecked()) a->trigger();
        }
        showGalleryAnimated(mwGuard);
    });
    fl->addWidget(galleryBtn);

    if (QAction *saveAct = act(mw, "file_save")) {
        QToolButton *saveBtn = iconButton(fileBox, i18n("Salvar"), designIcon(Svg::SAVE, 20), false);
        saveBtn->setIconSize(QSize(20, 20));
        QObject::connect(saveBtn, &QToolButton::clicked, saveAct, &QAction::trigger);
        fl->addWidget(saveBtn);
    }
    fl->addWidget(focusVDivider(fileBox));

    for (const char *name : {"edit_undo", "edit_redo"}) {
        const bool isUndo = QLatin1String(name) == QLatin1String("edit_undo");
        QToolButton *b = iconButton(fileBox, isUndo ? i18n("Desfazer") : i18n("Refazer"),
                                    designIcon(isUndo ? Svg::UNDO : Svg::REDO, 20), false);
        b->setObjectName(isUndo ? QStringLiteral("nanquimFocusUndo") : QStringLiteral("nanquimFocusRedo"));
        b->setIconSize(QSize(20, 20));
        if (QAction *a = act(mw, name)) {
            b->setEnabled(a->isEnabled());
            QObject::connect(b, &QToolButton::clicked, mw, [mwGuard, a, isUndo]() {
                a->trigger();
                if (mwGuard) showToast(mwGuard, isUndo ? i18n("Desfazer") : i18n("Refazer"));
            });
            QObject::connect(a, &QAction::changed, b, [a, b]() { b->setEnabled(a->isEnabled()); });
        }
        fl->addWidget(b);
    }
    fl->addWidget(focusVDivider(fileBox));

    QToolButton *toolsToggle = iconButton(fileBox, i18n("Mostrar ou esconder ferramentas"), designIcon(Svg::SIDEBAR, 20), true);
    toolsToggle->setObjectName(QStringLiteral("nanquimFocusToolsToggle"));
    toolsToggle->setIconSize(QSize(20, 20));
    toolsToggle->setChecked(KSharedConfig::openConfig()->group(QStringLiteral("Nanquim")).readEntry("focusShowTools", true));
    fl->addWidget(toolsToggle);

    // --- 2. Cápsula topo centro: Pincel, Borracha, Tamanho, Opacidade e Opções da ferramenta ---
    QFrame *brushBox = new QFrame(mw);
    brushBox->setObjectName(QStringLiteral("nanquimFocusBrush"));
    brushBox->setStyleSheet(focusCapsuleStyle(QStringLiteral("nanquimFocusBrush")));
    QHBoxLayout *bl = new QHBoxLayout(brushBox);
    bl->setContentsMargins(6, 6, 6, 6);
    bl->setSpacing(5);

    QAction *erase = act(mw, "erase_action");
    struct Entry { const char *tip; const char *svg; const char *id; bool eraser; const char *objName; };
    QList<QPair<QToolButton*, Entry>> buttons;

    auto addToolBtn = [&](QWidget *parent, QBoxLayout *lay, const Entry &en) {
        QAction *tool = act(mw, en.id);
        if (!tool || (en.eraser && !erase)) return;
        QToolButton *b = iconButton(parent, i18n(en.tip), designIcon(en.svg, 20), true);
        b->setObjectName(QLatin1String(en.objName));
        b->setIconSize(QSize(20, 20));
        const Entry copy = en;
        QObject::connect(b, &QToolButton::clicked, mw, [copy, tool, erase]() {
            tool->trigger();
            if (erase && QLatin1String(copy.id) == QLatin1String("KritaShape/KisToolBrush")
                    && erase->isChecked() != copy.eraser) {
                erase->trigger();
            }
        });
        lay->addWidget(b);
        buttons << qMakePair(b, en);
    };

    addToolBtn(brushBox, bl, {"Pincel", Svg::BRUSH, "KritaShape/KisToolBrush", false, "nanquimFocusBrushBtn"});
    addToolBtn(brushBox, bl, {"Borracha", Svg::ERASER, "KritaShape/KisToolBrush", true, "nanquimFocusEraser"});
    bl->addWidget(focusVDivider(brushBox));

    NanquimSlider::FocusSlider *sizeScrub = new NanquimSlider::FocusSlider(i18n("Tamanho"), 0, 1000, 152, brushBox);
    sizeScrub->setToolTip(i18n("Tamanho do pincel (arraste longe da barra para ajuste fino)"));
    sizeScrub->formatText = [](int v) { return QStringLiteral("%1 px").arg(qRound(sliderToSize(v))); };
    sizeScrub->brushPreviewPx = [](int v) { return sliderToSize(v); };
    sizeScrub->setSilentValue(0, QStringLiteral("—"));

    NanquimSlider::FocusSlider *opScrub = new NanquimSlider::FocusSlider(i18n("Opacidade"), 1, 100, 140, brushBox);
    opScrub->setToolTip(i18n("Opacidade (arraste longe da barra para ajuste fino)"));
    opScrub->formatText = [](int v) { return QStringLiteral("%1%").arg(v); };
    opScrub->setSilentValue(100, QStringLiteral("100%"));

    bl->addWidget(sizeScrub);
    bl->addWidget(opScrub);
    bl->addWidget(focusVDivider(brushBox));

    // Opções da ferramenta atual (inline na barra superior do pincel)
    if (QDockWidget *optsDock = findDock(mw, {QStringLiteral("sharedtooldocker")})) {
        QToolButton *optsBtn = iconButton(brushBox, i18n("Opções da ferramenta"), designIcon(Svg::OPTIONS, 20), true);
        optsBtn->setObjectName(QStringLiteral("nanquimFocusToolOpts"));
        optsBtn->setProperty("nanquimPopup", QStringLiteral("below"));
        optsBtn->setIconSize(QSize(20, 20));
        QObject::connect(optsBtn, &QToolButton::clicked, mw, [mwGuard, optsDock, optsBtn]() {
            if (!mwGuard) return;
            setBrushPanelVisible(mwGuard, false);
            togglePanelFrom(mwGuard, optsDock, optsBtn);
            syncFocusPanelButtons(mwGuard);
        });
        bl->addWidget(optsBtn);
    }

    QToolButton *brushCfgBtn = iconButton(brushBox, i18n("Ajustes do pincel e estabilizador"), designIcon(Svg::NIB, 20), false);
    brushCfgBtn->setObjectName(QStringLiteral("nanquimFocusBrushCfg"));
    brushCfgBtn->setIconSize(QSize(20, 20));
    QObject::connect(brushCfgBtn, &QToolButton::clicked, mw, [mwGuard]() {
        if (mwGuard) showBrushSettings(mwGuard);
    });
    bl->addWidget(brushCfgBtn);

    sizeScrub->onChanged = [mwGuard, sizeScrub](int v) {
        if (!mwGuard) return;
        const qreal px = sliderToSize(v);
        sizeScrub->setSilentValue(v, QStringLiteral("%1 px").arg(qRound(px)));
        setBrushResourceThrottled(mwGuard, KoCanvasResource::Size, px);
        showBrushHud(mwGuard);
    };
    opScrub->onChanged = [mwGuard, opScrub](int v) {
        if (!mwGuard) return;
        opScrub->setSilentValue(v, QStringLiteral("%1%").arg(v));
        setBrushResourceThrottled(mwGuard, KoCanvasResource::Opacity, v / 100.0);
        showBrushHud(mwGuard);
    };
    auto pullSliders = [mwGuard, sizeScrub, opScrub]() {
        if (!mwGuard) return;
        KoCanvasResourceProvider *r = resources(mwGuard);
        if (!r) return;
        const QVariant sv = r->resource(KoCanvasResource::Size);
        if (sv.isValid()) {
            sizeScrub->setSilentValue(sizeToSlider(sv.toReal()), QStringLiteral("%1 px").arg(qRound(sv.toReal())));
        }
        const QVariant ov = r->resource(KoCanvasResource::Opacity);
        if (ov.isValid()) {
            const int pct = qBound(1, qRound(ov.toReal() * 100.0), 100);
            opScrub->setSilentValue(pct, QStringLiteral("%1%").arg(pct));
        }
    };
    if (KoCanvasResourceProvider *r = resources(mw)) {
        QObject::connect(r, &KoCanvasResourceProvider::canvasResourceChanged, brushBox, [pullSliders](int key, const QVariant &) {
            if (key == KoCanvasResource::Size || key == KoCanvasResource::Opacity
                    || key == KoCanvasResource::CurrentPaintOpPreset) {
                pullSliders();
            }
        });
    }
    QTimer::singleShot(0, brushBox, pullSliders);

    // --- 3. Cápsula lateral de ferramentas (ocultável e editável) ---
    QFrame *bar = new QFrame(mw);
    bar->setObjectName(QStringLiteral("nanquimFocusBar"));
    bar->setStyleSheet(focusCapsuleStyle(QStringLiteral("nanquimFocusBar")));
    rebuildFocusBarTools(mw);

    QObject::connect(toolsToggle, &QToolButton::clicked, mw, [mwGuard, bar](bool on) {
        KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
        cfg.writeEntry("focusShowTools", on);
        cfg.sync();
        bar->setVisible(on);
        if (on && mwGuard) placeFocusWidgets(mwGuard);
    });

    // --- 4. Cápsula topo direito: liga/desliga Cor, Camadas (deslizante na direita), Pincéis e Sair ---
    QFrame *panelsBox = new QFrame(mw);
    panelsBox->setObjectName(QStringLiteral("nanquimFocusPanels"));
    panelsBox->setStyleSheet(focusCapsuleStyle(QStringLiteral("nanquimFocusPanels")));
    QHBoxLayout *pl = new QHBoxLayout(panelsBox);
    pl->setContentsMargins(6, 6, 6, 6);
    pl->setSpacing(4);

    auto toggleFocusDock = [mwGuard](QDockWidget *dw, QToolButton *anchor, const char *cfgKey, bool persist) {
        if (!mwGuard || !dw) return;
        const bool wasOpen = panelOpen(mwGuard, dw);
        setBrushPanelVisible(mwGuard, false);
        KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
        if (wasOpen) {
            closePanel(mwGuard, dw, true);
            if (persist && cfgKey) {
                cfg.writeEntry(cfgKey, false);
                cfg.sync();
            }
        } else {
            if (QDockWidget *other = hostedDock(mwGuard)) closePanel(mwGuard, other, false);
            s_popupAnchor = anchor;
            ensurePanelHeader(mwGuard, dw);
            showHosted(mwGuard, dw, true);
            if (QFrame *host = mwGuard->findChild<QFrame*>(PANEL_HOST_ID)) {
                host->setProperty("nanquimFocusPinned", true);
            }
            if (persist && cfgKey) {
                cfg.writeEntry(cfgKey, true);
                cfg.sync();
            }
        }
        syncFocusPanelButtons(mwGuard);
    };

    if (QDockWidget *colorDock = findDock(mw, {QStringLiteral("NanquimColorDock"), QStringLiteral("ColorSelectorNg"),
                                               QStringLiteral("WideGamutColorSelector")})) {
        QToolButton *colorToggle = iconButton(panelsBox, i18n("Cor ativa"), QIcon(), true);
        colorToggle->setObjectName(QStringLiteral("nanquimFocusColorToggle"));
        colorToggle->setProperty("nanquimPopup", QStringLiteral("below"));
        colorToggle->setIconSize(QSize(24, 24));
        KisViewManager *vm = mw->viewManager();
        auto refreshFocusColor = [colorToggle, vm]() {
            if (vm && vm->canvasResourceProvider()) {
                colorToggle->setIcon(colorSwatchIcon(vm->canvasResourceProvider()->fgColor().toQColor()));
            } else {
                colorToggle->setIcon(designIcon(Svg::PALETTE, 20));
            }
        };
        refreshFocusColor();
        if (vm && vm->canvasResourceProvider()) {
            QObject::connect(vm->canvasResourceProvider(), &KisCanvasResourceProvider::sigFGColorChanged, colorToggle,
                             [refreshFocusColor](const KoColor &) { refreshFocusColor(); });
        }
        QObject::connect(colorToggle, &QToolButton::clicked, mw, [toggleFocusDock, colorDock, colorToggle]() {
            toggleFocusDock(colorDock, colorToggle, "focusShowColor", true);
        });
        pl->addWidget(colorToggle);
    }

    if (QDockWidget *layersDock = findDock(mw, {QStringLiteral("KisLayerBox")})) {
        QToolButton *layersToggle = iconButton(panelsBox, i18n("Abrir ou fechar Camadas (na direita)"), designIcon(Svg::LAYERS, 20), true);
        layersToggle->setObjectName(QStringLiteral("nanquimFocusLayersToggle"));
        layersToggle->setIconSize(QSize(20, 20));
        // Camadas não é fixa no Modo Foco: abre e fecha sob demanda deslizando da borda direita
        QObject::connect(layersToggle, &QToolButton::clicked, mw, [toggleFocusDock, layersDock, layersToggle]() {
            toggleFocusDock(layersDock, layersToggle, nullptr, false);
        });
        pl->addWidget(layersToggle);
    }

    QToolButton *brushesToggle = iconButton(panelsBox, i18n("Pincéis"), designIcon(Svg::PEN, 20), true);
    brushesToggle->setObjectName(QStringLiteral("nanquimFocusBrushesToggle"));
    brushesToggle->setIconSize(QSize(20, 20));
    QObject::connect(brushesToggle, &QToolButton::clicked, mw, [mwGuard, brushesToggle]() {
        if (!mwGuard) return;
        QFrame *panel = mwGuard->findChild<QFrame*>(BRUSH_PANEL_ID);
        const bool wasOpen = panel && panel->isVisible();
        setBrushPanelVisible(mwGuard, !wasOpen);
        if (!wasOpen) s_popupAnchor = brushesToggle;
        syncFocusPanelButtons(mwGuard);
    });
    pl->addWidget(brushesToggle);

    pl->addWidget(focusVDivider(panelsBox));

    QToolButton *exitBtn = iconButton(panelsBox, i18n("Sair do modo foco"), designIcon(Svg::EXIT_FOCUS, 20), false);
    exitBtn->setObjectName(QStringLiteral("nanquimFocusExit"));
    exitBtn->setIconSize(QSize(20, 20));
    QObject::connect(exitBtn, &QToolButton::clicked, mw, [mwGuard]() {
        if (!mwGuard) return;
        if (QAction *a = act(mwGuard, "view_show_canvas_only")) {
            if (a->isChecked()) {
                a->trigger();
                return;
            }
        }
        setFocusMode(mwGuard, false);
    });
    pl->addWidget(exitBtn);

    // Sincroniza ferramenta ativa e avisa discretamente ao trocar no modo foco
    KoToolManager *toolManager = KoToolManager::instance();
    QPointer<QFrame> barGuard(bar);
    auto sync = [buttons, barGuard, erase, toolManager, pullSliders]() {
        const QString active = toolManager->activeToolId();
        const bool erasing = erase && erase->isChecked();
        for (const auto &pair : buttons) {
            const QLatin1String id(pair.second.id);
            const bool isBrush = id == QLatin1String("KritaShape/KisToolBrush");
            const bool matched = (active == id && (!isBrush || pair.second.eraser == erasing));
            pair.first->setChecked(matched);
        }
        if (barGuard) {
            Q_FOREACH (QToolButton *b, barGuard->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly)) {
                const QString tid = b->property("nanquimFocusToolId").toString();
                if (!tid.isEmpty()) {
                    b->setChecked(active == tid);
                }
            }
        }
        pullSliders();
    };
    QObject::connect(toolManager, &KoToolManager::changedTool, bar, [sync, mwGuard, toolManager, erase](KoCanvasController *) {
        sync();
        static QString last;
        if (!mwGuard || (!canvasOnlyActive(mwGuard) && !s_focusMode)) {
            last.clear();
            return;
        }
        const QString id = toolManager->activeToolId();
        const bool erasing = erase && erase->isChecked();
        QString name;
        if (id == QLatin1String("KritaShape/KisToolBrush")) name = erasing ? i18n("Borracha") : i18n("Pincel");
        else if (id == QLatin1String("KritaFill/KisToolFill")) name = i18n("Lata de tinta");
        else if (id == QLatin1String("KritaTransform/KisToolMove")) name = i18n("Mover");
        else if (id.startsWith(QLatin1String("KisToolSelect"))) name = i18n("Seleção");
        else if (id == QLatin1String("KisToolTransform")) name = i18n("Transformar");
        else if (id == QLatin1String("KritaSelected/KisToolColorSampler")) name = i18n("Conta-gotas");
        else if (id == QLatin1String(NanquimBalloon::TOOL_ID)) name = i18n("Balão");
        else if (id == QLatin1String(NanquimFrame::TOOL_ID)) name = i18n("Requadro");
        else if (id == QLatin1String(NanquimLine::TOOL_ID)) name = i18n("Corrigir linha");
        if (name.isEmpty()) return;
        const QString key = id + (erasing ? QStringLiteral("-e") : QString());
        if (key == last) return;
        last = key;
        showToast(mwGuard, name);
    });
    if (erase) QObject::connect(erase, &QAction::toggled, bar, [sync](bool) { sync(); });
    QTimer::singleShot(0, bar, sync);

    for (QFrame *f : {fileBox, brushBox, panelsBox, bar}) {
        f->adjustSize();
        f->hide();
    }
}
