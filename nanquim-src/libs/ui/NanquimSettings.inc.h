/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Personalização de tema, texturas e imagem de fundo dos painéis
// (inspirado no redesign de u/JuhoSprite no r/krita)
// ---------------------------------------------------------------------------
void applyNanquimTheme(KisMainWindow *mw)
{
    if (!mw) return;
    const NanquimTheme::Palette &tp = NanquimTheme::palette();

    // Paleta global do app e dicas (acompanha o tema sem vazar texto escuro ou verde)
    if (qApp) {
        QPalette appPal = qApp->palette();
        appPal.setColor(QPalette::Window, tp.bg);
        appPal.setColor(QPalette::Base, tp.surface);
        appPal.setColor(QPalette::AlternateBase, tp.elevated);
        appPal.setColor(QPalette::Button, tp.elevated);
        appPal.setColor(QPalette::WindowText, tp.text);
        appPal.setColor(QPalette::Text, tp.text);
        appPal.setColor(QPalette::ButtonText, tp.text);
        appPal.setColor(QPalette::Highlight, NanquimTheme::layerSliderColor());
        appPal.setColor(QPalette::HighlightedText, tp.text);
        appPal.setColor(QPalette::Link, tp.accentLight);
        qApp->setPalette(appPal);

        QPalette tip = QToolTip::palette();
        tip.setColor(QPalette::ToolTipBase, tp.surface);
        tip.setColor(QPalette::ToolTipText, tp.text);
        tip.setColor(QPalette::Window, tp.surface);
        tip.setColor(QPalette::WindowText, tp.text);
        QToolTip::setPalette(tip);
    }
    {
        QPalette winPal = mw->palette();
        winPal.setColor(QPalette::Window, tp.bg);
        winPal.setColor(QPalette::Base, tp.surface);
        winPal.setColor(QPalette::AlternateBase, tp.elevated);
        winPal.setColor(QPalette::Button, tp.elevated);
        winPal.setColor(QPalette::WindowText, tp.text);
        winPal.setColor(QPalette::Text, tp.text);
        winPal.setColor(QPalette::ButtonText, tp.text);
        winPal.setColor(QPalette::Highlight, NanquimTheme::layerSliderColor());
        winPal.setColor(QPalette::HighlightedText, tp.text);
        mw->setPalette(winPal);
    }
    if (qApp) {
        const QString bar = NanquimTheme::scrollBarStyle();
        Q_FOREACH (QWidget *w, qApp->allWidgets()) {
            if (w->property("nanquimScrollBar").toBool() && w->styleSheet() != bar) w->setStyleSheet(bar);
        }
    }
    NanquimTheme::applyAppFont();

    // Barra do topo (preserva safe top inset e alterna Barra fixa / Mesa flutuante)
    if (QToolBar *top = mw->findChild<QToolBar*>(TOP_ID)) {
        const int inset = top->property("nanquimInset").toInt();
        top->setStyleSheet(topBarStyle(inset));
        top->update();
    }
    if (QToolBar *nav = mw->findChild<QToolBar*>(NAV_ID)) {
        nav->setStyleSheet(navStyle());
        nav->update();
    }
    if (QToolButton *tab = mw->findChild<QToolButton*>(QStringLiteral("nanquimExpandTab"))) {
        tab->setStyleSheet(expandTabStyle());
    }
    if (QFrame *host = mw->findChild<QFrame*>(PANEL_HOST_ID)) {
        host->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(PANEL_HOST_STYLE))
                            + NanquimTheme::panelTextureRule(QStringLiteral("QFrame#nanquimPanelHost")));
        Q_FOREACH (QWidget *hdr, host->findChildren<QWidget*>(QStringLiteral("nanquimPanelHeader"))) {
            hdr->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(PANEL_HOST_STYLE)));
        }
    }
    if (QFrame *brushPanel = mw->findChild<QFrame*>(BRUSH_PANEL_ID)) {
        brushPanel->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(BRUSH_PANEL_STYLE))
                                  + NanquimTheme::panelTextureRule(QStringLiteral("QFrame#nanquimBrushPanel")));
    }
    if (QFrame *flyout = mw->findChild<QFrame*>(FLYOUT_ID)) {
        flyout->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(FLYOUT_STYLE))
                              + NanquimTheme::panelTextureRule(QStringLiteral("QFrame#nanquimToolsFlyout")));
    }
    for (const QString &barId : {SELECTION_BAR_ID, BALLOON_BAR_ID, FRAME_BAR_ID}) {
        if (QFrame *bar = mw->findChild<QFrame*>(barId)) bar->setStyleSheet(contextBarStyle(barId));
    }
    for (const char *fid : {"nanquimFocusFile", "nanquimFocusBrush", "nanquimFocusBar", "nanquimFocusPanels"}) {
        if (QFrame *f = mw->findChild<QFrame*>(QLatin1String(fid))) {
            f->setStyleSheet(focusCapsuleStyle(QLatin1String(fid)));
        }
    }
    if (auto *sv = mw->findChild<NanquimSubView::FloatingSubView*>(QStringLiteral("nanquimSubView"))) {
        sv->refreshTheme();
    }
    if (auto *ar = mw->findChild<NanquimActionRuler::ActionRulerBar*>(QStringLiteral("nanquimActionRuler"))) {
        ar->refreshTheme();
    }
    if (QWidget *colorBody = mw->findChild<QWidget*>(QStringLiteral("nanquimColorBody"))) {
        colorBody->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(SHEET_STYLE) + QStringLiteral(
            "QWidget#nanquimColorBody { background: #2e2d29; }"
            "QWidget#nanquimColorBody QLabel { color: #eeeae0; background: transparent; }"))
            + NanquimTheme::panelTextureRule(QStringLiteral("QWidget#nanquimColorBody")));
    }
    if (QWidget *bsBody = mw->findChild<QWidget*>(QStringLiteral("nanquimBrushSettingsBody"))) {
        bsBody->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(SHEET_STYLE) + QStringLiteral(
            "QWidget#nanquimBrushSettingsBody { background: #2e2d29; }"
            "QWidget#nanquimBrushSettingsBody QLabel { background: transparent; }"
            "QPushButton#nqRow { border: none; border-top: 1px solid #4a4842; border-radius: 0; background: transparent;"
            "  text-align: left; padding: 0; font-size: 16px; min-height: 52px; }"))
            + NanquimTheme::panelTextureRule(QStringLiteral("QWidget#nanquimBrushSettingsBody")));
    }
    if (QWidget *gallery = mw->findChild<QWidget*>(GALLERY_ID)) {
        gallery->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(GALLERY_STYLE)));
    }
    if (QWidget *wheel = mw->findChild<QWidget*>(QStringLiteral("nanquimWheel"))) {
        wheel->update();
    }
    refreshTextTheme();
    styleClassicDocks(mw, true);
}

void showSettingsAt(KisMainWindow *mw, int initialTab);

void showCustomize(KisMainWindow *mw)
{
    showSettingsAt(mw, 2);
}

void populateCustomizePage(QWidget *pageWidget, QVBoxLayout *pageLayout, QDialog *d, QWidget *navBar, KisMainWindow *mw)
{
    pageLayout->addWidget(nqLabel(i18n("Cores, retícula e painéis"), "nqTitle", pageWidget));
    pageLayout->addSpacing(4);

    QScrollArea *scroll = new QScrollArea(pageWidget);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    KisKineticScroller::createPreconfiguredScroller(scroll);
    QWidget *body = new QWidget(scroll);
    body->setAutoFillBackground(false);
    QVBoxLayout *l = new QVBoxLayout(body);
    l->setContentsMargins(0, 4, 10, 12);
    l->setSpacing(12);

    auto cur = std::make_shared<NanquimTheme::Settings>(NanquimTheme::settings());
    QPointer<KisMainWindow> mwGuard(mw);
    QPointer<QDialog> dlgGuard(d);
    QPointer<QWidget> navGuard(navBar);

    QTimer *debounce = new QTimer(d);
    debounce->setSingleShot(true);
    debounce->setInterval(45);

    auto baseBtns = std::make_shared<QList<QPushButton*>>();
    auto styleBaseBtn = [](QPushButton *b) {
        b->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
            "QPushButton { text-align: left; padding: 0 12px; border: 1px solid #4a4842; border-radius: 10px;"
            "  background: #34332e; color: #eeeae0; font-weight: 600; }"
            "QPushButton:checked { border: 2px solid #3e8e7e; background: #2a3d38; }")));
    };

    auto commitNow = [cur, mwGuard, dlgGuard, navGuard, baseBtns, styleBaseBtn]() {
        const NanquimTheme::Palette before = NanquimTheme::palette();
        NanquimTheme::saveAndRebuild(*cur);
        nqRecolorLive(before, NanquimTheme::palette());
        if (mwGuard) applyNanquimTheme(mwGuard);
        if (mwGuard) applyDeskColor(mwGuard);
        if (mwGuard) syncDeskDecoration(mwGuard);
        if (dlgGuard) {
            dlgGuard->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(SHEET_STYLE))
                                    + NanquimTheme::panelTextureRule(QStringLiteral("QDialog#nanquimSheet")));
            dlgGuard->setFont(NanquimTheme::uiFont());
        }
        if (navGuard) {
            navGuard->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
                "QWidget { background: #2e2d29; border-top-left-radius: 13px; border-bottom-left-radius: 13px; }"
                "QPushButton { text-align: left; border: none; background: transparent; color: #cfcabf; font-weight: 600; border-radius: 10px; }"
                "QPushButton:checked { background: #2a3d38; color: #cde9e1; }")));
        }
        for (QPushButton *b : *baseBtns) {
            if (b) styleBaseBtn(b);
        }
    };
    QObject::connect(debounce, &QTimer::timeout, d, commitNow);
    auto scheduleCommit = [debounce]() { debounce->start(); };

    // --- 0. Base: nanquim, sumi-ê, preto ou grafite ---
    l->addWidget(nqLabel(i18n("Base"), "nqSmall", body));
    {
        QGridLayout *baseGrid = new QGridLayout();
        baseGrid->setSpacing(8);
        struct BaseOpt { const char *id; const char *name; const char *bar; const char *desk; };
        const BaseOpt bases[] = {
            {"nanquim", "Nanquim", "#181b1f", "#111316"},
            {"sumie",   "Sumi-ê",  "#1a1816", "#131210"},
            {"preto",   "Preto",   "#141414", "#0e0e0e"},
            {"grafite", "Grafite", "#24231f", "#1b1a17"},
        };
        for (int i = 0; i < 4; ++i) {
            const BaseOpt &o = bases[i];
            QPushButton *b = nqButton(i18n(o.name), body);
            b->setCheckable(true);
            b->setChecked(cur->base == QLatin1String(o.id));
            b->setMinimumHeight(52);
            b->setIcon(QIcon(nqBasePreview(QColor(QLatin1String(o.bar)), QColor(QLatin1String(o.desk)), 44, 30)));
            b->setIconSize(QSize(44, 30));
            styleBaseBtn(b);
            const QString id = QLatin1String(o.id);
            QObject::connect(b, &QPushButton::clicked, d, [cur, id, baseBtns, commitNow]() {
                cur->base = id;
                for (QPushButton *x : *baseBtns) {
                    QSignalBlocker blk(x);
                    x->setChecked(x->property("nqBase").toString() == id);
                }
                commitNow();
            });
            b->setProperty("nqBase", id);
            baseGrid->addWidget(b, i / 2, i % 2);
            baseBtns->append(b);
        }
        l->addLayout(baseGrid);
        l->addWidget(nqLabel(i18n("Nanquim usa só grafite e papel. Sumi-ê usa carvão quente, papel marfim e carimbo vermelho só na camada ativa e alertas."), "nqSmall", body, true));
    }
    l->addWidget(nqDivider(body));

    // --- 0.5 Estilo das barras: barra fixa ou mesa flutuante ---
    l->addWidget(nqLabel(i18n("Estilo das barras"), "nqSmall", body));
    QButtonGroup *layoutGroup = new QButtonGroup(body);
    {
        QHBoxLayout *layRow = new QHBoxLayout();
        layRow->setSpacing(8);
        const QStringList layIds = {QStringLiteral("barra"), QStringLiteral("flutuante")};
        const QStringList layNames = {i18n("Barra fixa"), i18n("Mesa flutuante")};
        for (int i = 0; i < layIds.size(); ++i) {
            QPushButton *b = nqChip(layNames[i], body, layoutGroup, i);
            b->setChecked(cur->layoutMode == layIds[i]);
            layRow->addWidget(b, 1);
        }
        l->addLayout(layRow);
        l->addWidget(nqLabel(i18n("Mesa flutuante agrupa os controles em ilhas sobre o fundo pontilhado sem cobrir a página."), "nqSmall", body, true));
        QObject::connect(layoutGroup, &QButtonGroup::idClicked, d, [cur, layIds, commitNow](int id) {
            if (id < 0 || id >= layIds.size()) return;
            cur->layoutMode = layIds[id];
            commitNow();
        });
    }
    l->addWidget(nqDivider(body));

    // --- 0.6 Fonte da interface (embutidas + importar .ttf/.otf do tablet) ---
    l->addWidget(nqLabel(i18n("Fonte da interface"), "nqSmall", body));
    QButtonGroup *fontGroup = new QButtonGroup(body);
    QButtonGroup *fontSizeGroup = new QButtonGroup(body);
    {
        NanquimTheme::registerBundledFonts();
        QGridLayout *fontGrid = new QGridLayout();
        fontGrid->setSpacing(8);
        struct FontOpt { const char *id; const char *name; };
        const FontOpt opts[] = {
            {"atkinson",   "Atkinson"},
            {"plex",       "IBM Plex Sans"},
            {"bricolage",  "Bricolage"},
            {"montserrat", "Montserrat"},
        };
        const QStringList fontIds = {
            QStringLiteral("atkinson"), QStringLiteral("plex"),
            QStringLiteral("bricolage"), QStringLiteral("montserrat"),
            QStringLiteral("custom")
        };
        for (int i = 0; i < 4; ++i) {
            QPushButton *b = nqChip(QString::fromUtf8(opts[i].name), body, fontGroup, i);
            b->setChecked(cur->fontId == QLatin1String(opts[i].id));
            b->setEnabled(NanquimTheme::hasFontOption(QLatin1String(opts[i].id)));
            fontGrid->addWidget(b, i / 2, i % 2);
        }
        l->addLayout(fontGrid);

        QHBoxLayout *customRow = new QHBoxLayout();
        customRow->setSpacing(8);
        QPushButton *customChip = nqChip(i18n("Fonte própria"), body, fontGroup, 4);
        customChip->setChecked(cur->fontId == QLatin1String("custom"));
        customChip->setVisible(NanquimTheme::hasFontOption(QStringLiteral("custom")));
        QPushButton *importFontBtn = nqButton(i18n("Escolher fonte (.ttf / .otf)…"), body);
        importFontBtn->setMinimumHeight(40);
        customRow->addWidget(customChip, 0);
        customRow->addWidget(importFontBtn, 1);
        l->addLayout(customRow);

        QObject::connect(fontGroup, &QButtonGroup::idClicked, d, [cur, fontIds, commitNow](int id) {
            if (id < 0 || id >= fontIds.size()) return;
            cur->fontId = fontIds[id];
            commitNow();
        });
        QObject::connect(importFontBtn, &QPushButton::clicked, d, [cur, mwGuard, customChip, commitNow]() {
            if (!mwGuard) return;
            KoFileDialog dlg(mwGuard, KoFileDialog::OpenFile, QStringLiteral("NanquimCustomFont"));
            dlg.setCaption(i18n("Escolher fonte (.ttf ou .otf)"));
#ifndef Q_OS_ANDROID
            dlg.setNameFilter(i18n("Fontes (*.ttf *.otf)"));
#endif
            const QString chosen = dlg.filename();
            if (chosen.isEmpty()) return;
            const QString saved = NanquimTheme::importCustomFont(chosen);
            if (saved.isEmpty()) {
                showToast(mwGuard, i18n("Não consegui abrir essa fonte. Use um arquivo .ttf ou .otf."));
                return;
            }
            cur->customFontPath = saved;
            cur->fontId = QStringLiteral("custom");
            customChip->setVisible(true);
            customChip->setChecked(true);
            commitNow();
            showToast(mwGuard, i18n("Fonte aplicada em todo o app"));
        });

        l->addWidget(nqLabel(i18n("Tamanho da letra"), "nqSmall", body));
        QHBoxLayout *szRow = new QHBoxLayout();
        szRow->setSpacing(8);
        const QStringList szNames = {i18n("Compacta"), i18n("Padrão"), i18n("Grande")};
        for (int i = 0; i < 3; ++i) {
            QPushButton *b = nqChip(szNames[i], body, fontSizeGroup, i);
            b->setChecked(cur->fontSize == i);
            szRow->addWidget(b, 1);
        }
        l->addLayout(szRow);
        QObject::connect(fontSizeGroup, &QButtonGroup::idClicked, d, [cur, commitNow](int id) {
            cur->fontSize = qBound(0, id, 2);
            commitNow();
        });
    }
    l->addWidget(nqDivider(body));

    // --- 1. Combinações prontas ---
    l->addWidget(nqLabel(i18n("Combinações prontas"), "nqSmall", body));
    struct Combo { const char *name; const char *hex; int intensity; };
    const Combo combos[] = {
        {"Clássico", "#3e8e7e", 0},
        {"Noite azul", "#5560d6", 75},
        {"Floresta", "#2f9e55", 75},
        {"Tinta vermelha", "#cc4b4b", 75},
        {"Sépia", "#c99a2e", 65},
    };
    QGridLayout *comboGrid = new QGridLayout();
    comboGrid->setSpacing(8);
    auto comboBtns = std::make_shared<QList<QPushButton*>>();

    // --- 2. Cor do tema + intensidade ---
    struct AccentOpt { const char *name; const char *hex; };
    const AccentOpt accents[] = {
        {"Verdete", "#3e8e7e"}, {"Azul", "#5560d6"}, {"Verde", "#2f9e55"},
        {"Vermelho", "#cc4b4b"}, {"Amarelo", "#c99a2e"}, {"Roxo", "#8a55d6"}, {"Rosa", "#e0608a"},
    };
    auto accentBtns = std::make_shared<QList<QPushButton*>>();

    QLabel *intenLbl = nqLabel(i18n("Intensidade da cor: %1%", cur->intensity), "nqSmall", body);
    QSlider *intenSlider = new QSlider(Qt::Horizontal, body);
    intenSlider->setRange(0, 100);
    intenSlider->setValue(cur->intensity);

    auto syncColorControls = [cur, comboBtns, accentBtns, intenSlider, intenLbl]() {
        for (int i = 0; i < comboBtns->size(); ++i) {
            QPushButton *cb = comboBtns->at(i);
            QSignalBlocker b(cb);
            const QString hx = cb->property("nqHex").toString();
            const int in = cb->property("nqInten").toInt();
            cb->setChecked(cur->accent.compare(hx, Qt::CaseInsensitive) == 0 && cur->intensity == in);
        }
        for (QPushButton *ab : *accentBtns) {
            QSignalBlocker b(ab);
            const QString hx = ab->property("nqHex").toString();
            ab->setChecked(cur->accent.compare(hx, Qt::CaseInsensitive) == 0);
        }
        QSignalBlocker sb(intenSlider);
        intenSlider->setValue(cur->intensity);
        intenLbl->setText(i18n("Intensidade da cor: %1%", cur->intensity));
    };

    for (int i = 0; i < 5; ++i) {
        QPushButton *b = nqButton(i18n(combos[i].name), body);
        b->setProperty("class", QStringLiteral("nqChip"));
        b->setCheckable(true);
        b->setProperty("nqHex", QLatin1String(combos[i].hex));
        b->setProperty("nqInten", combos[i].intensity);
        const QString hx = QLatin1String(combos[i].hex);
        const int in = combos[i].intensity;
        QObject::connect(b, &QPushButton::clicked, d, [cur, hx, in, syncColorControls, commitNow]() {
            cur->accent = hx;
            cur->intensity = in;
            syncColorControls();
            commitNow();
        });
        comboGrid->addWidget(b, i / 3, i % 3);
        comboBtns->append(b);
    }
    l->addLayout(comboGrid);
    l->addWidget(nqDivider(body));

    l->addWidget(nqLabel(i18n("Cor do tema"), "nqSmall", body));
    QHBoxLayout *accRow = new QHBoxLayout();
    accRow->setSpacing(8);
    for (int i = 0; i < 7; ++i) {
        QPushButton *sw = nqButton(QString(), body);
        sw->setProperty("class", QStringLiteral("nqSwatch"));
        sw->setCheckable(true);
        sw->setToolTip(i18n(accents[i].name));
        sw->setProperty("nqHex", QLatin1String(accents[i].hex));
        sw->setStyleSheet(QStringLiteral(
            "QPushButton { background: %1; border: 2px solid transparent; border-radius: 10px;"
            "  min-width: 44px; max-width: 44px; min-height: 44px; max-height: 44px; padding: 0; }"
            "QPushButton:checked { border: 3px solid %2; }").arg(QLatin1String(accents[i].hex), NanquimTheme::palette().text.name()));
        const QString hx = QLatin1String(accents[i].hex);
        QObject::connect(sw, &QPushButton::clicked, d, [cur, hx, syncColorControls, commitNow]() {
            cur->accent = hx;
            syncColorControls();
            commitNow();
        });
        accRow->addWidget(sw);
        accentBtns->append(sw);
    }
    accRow->addStretch(1);
    l->addLayout(accRow);
    l->addWidget(intenLbl);
    l->addWidget(intenSlider);
    QObject::connect(intenSlider, &QSlider::valueChanged, d, [cur, intenLbl, syncColorControls, scheduleCommit](int v) {
        cur->intensity = v;
        intenLbl->setText(i18n("Intensidade da cor: %1%", v));
        syncColorControls();
        scheduleCommit();
    });
    syncColorControls();
    l->addWidget(nqDivider(body));

    // --- 3. Fundo em volta da página ---
    l->addWidget(nqLabel(i18n("Fundo em volta da página"), "nqSmall", body));
    const QStringList deskIds = {QStringLiteral("pontos"), QStringLiteral("liso"), QStringLiteral("grade")};
    const QStringList deskNames = {i18n("Pontos"), i18n("Liso"), i18n("Grade")};
    QHBoxLayout *deskRow = new QHBoxLayout();
    deskRow->setSpacing(8);
    QButtonGroup *deskGroup = new QButtonGroup(body);
    for (int i = 0; i < deskIds.size(); ++i) {
        QPushButton *b = nqChip(deskNames[i], body, deskGroup, i);
        b->setIcon(QIcon(nqDeskPreview(deskIds[i], 40, 28)));
        b->setIconSize(QSize(40, 28));
        b->setChecked(cur->desk == deskIds[i]);
        deskRow->addWidget(b, 1);
    }
    l->addLayout(deskRow);
    l->addWidget(nqLabel(i18n("Só aparece fora da página, nunca em cima do desenho."), "nqSmall", body));
    QObject::connect(deskGroup, &QButtonGroup::idClicked, d, [cur, deskIds, commitNow](int id) {
        if (id < 0 || id >= deskIds.size()) return;
        cur->desk = deskIds[id];
        commitNow();
    });

    l->addWidget(nqDivider(body));
    QPushButton *resetBtn = nqButton(i18n("Restaurar padrão"), body);
    l->addWidget(resetBtn, 0, Qt::AlignLeft);
    QObject::connect(resetBtn, &QPushButton::clicked, d,
                     [cur, mwGuard, syncColorControls, baseBtns, layoutGroup, fontGroup, fontSizeGroup, deskGroup, commitNow]() {
        *cur = NanquimTheme::Settings();
        syncColorControls();
        for (QPushButton *x : *baseBtns) {
            QSignalBlocker blk(x);
            x->setChecked(x->property("nqBase").toString() == cur->base);
        }
        if (QAbstractButton *b = layoutGroup->button(0)) b->setChecked(true);
        if (QAbstractButton *b = fontGroup->button(0)) b->setChecked(true);
        if (QAbstractButton *b = fontSizeGroup->button(1)) b->setChecked(true);
        if (QAbstractButton *b = deskGroup->button(0)) b->setChecked(true);
        commitNow();
        if (mwGuard) showToast(mwGuard, i18n("Aparência restaurada para o padrão"));
    });

    l->addStretch(1);
    scroll->setWidget(body);
    pageLayout->addWidget(scroll, 1);

    QObject::connect(d, &QDialog::finished, d, [debounce, commitNow](int) {
        if (debounce->isActive()) {
            debounce->stop();
            commitNow();
        }
    });
}

// ---------------------------------------------------------------------------
// Configurações do Nanquim
// ---------------------------------------------------------------------------
void switchUiMode(KisMainWindow *mw);

QWidget *settingRow(QWidget *parent, const QString &title, const QString &info, QWidget *control)
{
    QWidget *row = new QWidget(parent);
    row->setMinimumHeight(60);
    QHBoxLayout *l = new QHBoxLayout(row);
    l->setContentsMargins(0, 6, 0, 6);
    l->setSpacing(14);
    QVBoxLayout *t = new QVBoxLayout();
    t->setSpacing(2);
    t->addWidget(nqLabel(title, "nqItem", row));
    if (!info.isEmpty()) t->addWidget(nqLabel(info, "nqSmall", row, true));
    l->addLayout(t, 1);
    if (control) l->addWidget(control);
    return row;
}

#include "NanquimVideo.inc.h"
#include "NanquimCores.inc.h"

// Relatório do medidor de fluidez: copia para colar numa conversa ou num issue
void showAnimMeterSheet(KisMainWindow *mw)
{
    if (!mw) return;
    QDialog *d = makeSheet(mw, qMin(mw->width() - 40, 760), qMin(mw->height() - 40, 620));
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addLayout(sheetHeader(d, i18n("Desempenho"), i18n("Fluidez das animações")));
    root->addWidget(nqLabel(i18n("Cada linha é uma animação. Quadros perdidos são intervalos acima de 25 ms entre um "
                                 "quadro e outro (a tela demorou para desenhar). Use o app normalmente, abra esta tela "
                                 "e toque em Copiar."), "nqSmall", d, true));
    QPlainTextEdit *txt = new QPlainTextEdit(d);
    txt->setReadOnly(true);
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    mono.setPixelSize(NanquimTheme::Ui::FontSmall);
    txt->setFont(mono);
    txt->setPlainText(nqAnimReport());
    root->addWidget(txt, 1);
    QHBoxLayout *acts = new QHBoxLayout();
    acts->setSpacing(NanquimTheme::Ui::Space2);
    QPushButton *clear = nqButton(i18n("Limpar medições"), d);
    QPushButton *copy = nqButton(i18n("Copiar"), d, "nqPrimary");
    acts->addWidget(clear);
    acts->addStretch(1);
    acts->addWidget(copy);
    root->addLayout(acts);
    QPointer<KisMainWindow> mwGuard(mw);
    QObject::connect(copy, &QPushButton::clicked, d, [txt, mwGuard]() {
        QGuiApplication::clipboard()->setText(txt->toPlainText());
        if (mwGuard) showToast(mwGuard, i18n("Relatório copiado"));
    });
    QObject::connect(clear, &QPushButton::clicked, d, [txt]() {
        nqClearMeasurements();
        txt->setPlainText(nqAnimReport());
    });
    d->show();
}

void showSettings(KisMainWindow *mw)
{
    showSettingsAt(mw, 0);
}

void showSettingsAt(KisMainWindow *mw, int initialTab)
{
    QDialog *d = makeSheet(mw, 1000, 660);
    QHBoxLayout *root = new QHBoxLayout(d);
    root->setContentsMargins(1, 1, 1, 1); // a borda da folha aparece em volta da coluna
    root->setSpacing(0);

    QWidget *nav = new QWidget(d);
    nav->setFixedWidth(250);
    nav->setAttribute(Qt::WA_StyledBackground);
    nav->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
        "QWidget { background: #2e2d29; border-top-left-radius: 13px; border-bottom-left-radius: 13px; }"
        "QPushButton { text-align: left; border: none; background: transparent; color: #cfcabf; font-weight: 600; border-radius: 10px; }"
        "QPushButton:checked { background: #2a3d38; color: #cde9e1; }")));
    QVBoxLayout *nl = new QVBoxLayout(nav);
    nl->setContentsMargins(14, 22, 14, 18);
    nl->setSpacing(4);
    QLabel *navTitle = nqLabel(i18n("Configurações"), "nqItem", nav);
    navTitle->setStyleSheet(QStringLiteral("font-size: 16px; font-weight: 700; padding: 0 10px 12px 10px;"));
    nl->addWidget(navTitle);
    QButtonGroup *sections = new QButtonGroup(nav);
    const QStringList names = {
        i18n("Caneta e toque"), i18n("Interface"), i18n("Personalização"),
        i18n("Desempenho"), i18n("Salvamento"), i18n("Mais")
    };
    const int startIdx = qBound(0, initialTab, names.size() - 1);
    for (int i = 0; i < names.size(); i++) {
        QPushButton *b = nqButton(names[i], nav);
        b->setCheckable(true);
        b->setChecked(i == startIdx);
        sections->addButton(b, i);
        nl->addWidget(b);
    }
    nl->addStretch(1);
    root->addWidget(nav);

    QWidget *right = new QWidget(d);
    QVBoxLayout *rl = new QVBoxLayout(right);
    rl->setContentsMargins(30, 22, 24, 22);
    rl->setSpacing(10);
    QLabel *sectionLabel = nqLabel(names[startIdx], "nqSection", right);
    QHBoxLayout *head = new QHBoxLayout();
    head->addWidget(sectionLabel, 1);
    QPushButton *close = nqButton(QStringLiteral("×"), right, "nqClose");
    QObject::connect(close, &QPushButton::clicked, d, &QDialog::reject);
    head->addWidget(close);
    rl->addLayout(head);
    QStackedWidget *stack = new QStackedWidget(right);
    rl->addWidget(stack, 1);
    root->addWidget(right, 1);

    auto page = [stack]() {
        QWidget *p = new QWidget(stack);
        QVBoxLayout *l = new QVBoxLayout(p);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(4);
        stack->addWidget(p);
        return l;
    };

    // --- caneta e toque ----------------------------------------------------------
    {
        QVBoxLayout *l = page();
        QWidget *p = l->parentWidget();
        l->addWidget(nqLabel(i18n("Como o Nanquim entende a sua mão"), "nqTitle", p));
        l->addSpacing(8);
        QCheckBox *penOnly = new QCheckBox(p);
        penOnly->setChecked(KisConfig(true).touchPainting() == KisConfig::TOUCH_PAINTING_DISABLED);
        l->addWidget(settingRow(p, i18n("Desenhar só com a caneta"), i18n("O dedo move, gira e dá zoom, mas não pinta. Evita marcas da palma da mão."), penOnly));
        l->addWidget(nqDivider(p));
        QWidget *curveBox = new QWidget(p);
        QHBoxLayout *cb = new QHBoxLayout(curveBox);
        cb->setContentsMargins(0, 0, 0, 0);
        QButtonGroup *curve = new QButtonGroup(curveBox);
        cb->addLayout(chipRow(curveBox, curve, {i18n("Leve"), i18n("Normal"), i18n("Firme")}, currentPressureCurve()));
        l->addWidget(settingRow(p, i18n("Força da caneta"), i18n("Leve: traço grosso com pouca força. Firme: precisa apertar mais."), curveBox));
        l->addWidget(nqDivider(p));
        l->addSpacing(8);
        l->addWidget(nqLabel(i18n("Gestos com os dedos"), "nqSmall", p));
        struct Gesture { const char *fingers; const char *what; const char *action; };
        const Gesture gestures[] = {
            {"2", "Tocar", "Desfazer"}, {"3", "Tocar", "Refazer"}, {"2", "Arrastar, pinçar e girar", "Mover, zoom e rotação"},
        };
        for (const Gesture &g : gestures) {
            QWidget *row = new QWidget(p);
            QHBoxLayout *rl2 = new QHBoxLayout(row);
            rl2->setContentsMargins(0, 4, 0, 4);
            rl2->setSpacing(14);
            QLabel *f = new QLabel(QString::fromUtf8(g.fingers), row);
            f->setFixedSize(38, 38);
            f->setAlignment(Qt::AlignCenter);
            f->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("background: #34332e; border-radius: 10px; color: #6fbfad; font-weight: 700;")));
            rl2->addWidget(f);
            rl2->addWidget(nqLabel(i18n(g.what), "nqBody", row), 1);
            rl2->addWidget(nqLabel(i18n(g.action), "nqBody", row));
            l->addWidget(row);
        }
        l->addWidget(nqLabel(i18n("Os gestos vêm do Krita e podem ser trocados em Mais › Configurações completas › Atalhos de toque."),
                             "nqSmall", p, true));
        l->addStretch(1);
        QObject::connect(penOnly, &QCheckBox::toggled, d, [](bool on) {
            KisConfig cfg(false);
            cfg.setTouchPainting(on ? KisConfig::TOUCH_PAINTING_DISABLED : KisConfig::TOUCH_PAINTING_AUTO);
            KisConfigNotifier::instance()->notifyConfigChanged();
        });
        QObject::connect(curve, &QButtonGroup::idClicked, d, [](int id) { setPressureCurve(id); });
    }

    // --- interface ---------------------------------------------------------------
    {
        QVBoxLayout *l = page();
        QWidget *p = l->parentWidget();
        l->addWidget(nqLabel(i18n("Jeito da tela"), "nqTitle", p));
        l->addSpacing(8);
        QHBoxLayout *modes = new QHBoxLayout();
        modes->setSpacing(14);
        const bool classic = isClassicMode();
        const QStringList modeNames = {i18n("Tablet"), i18n("Clássico")};
        const QStringList modeInfo = {i18n("Barras do Nanquim e painéis que deslizam"), i18n("Menus e painéis fixos, como no computador")};
        for (int i = 0; i < 2; i++) {
            QPushButton *m = nqButton(QString(), p);
            m->setProperty("class", QStringLiteral("nqCard"));
            m->setCheckable(true);
            m->setChecked((i == 1) == classic);
            m->setMinimumHeight(110);
            QVBoxLayout *ml = new QVBoxLayout(m);
            ml->setContentsMargins(14, 12, 14, 12);
            QLabel *t = nqLabel(modeNames[i], "nqItem", m);
            QLabel *s = nqLabel(modeInfo[i], "nqSmall", m, true);
            t->setAttribute(Qt::WA_TransparentForMouseEvents);
            s->setAttribute(Qt::WA_TransparentForMouseEvents);
            ml->addStretch(1);
            ml->addWidget(t);
            ml->addWidget(s);
            cardLabels(m);
            const bool wantClassic = i == 1;
            QObject::connect(m, &QPushButton::clicked, d, [mw, d, wantClassic, classic]() {
                if (wantClassic != classic) {
                    d->accept();
                    switchUiMode(mw);
                }
            });
            modes->addWidget(m, 1);
        }
        l->addLayout(modes);
        l->addSpacing(10);
        if (!classic) {
            QWidget *sideBox = new QWidget(p);
            QHBoxLayout *sb = new QHBoxLayout(sideBox);
            sb->setContentsMargins(0, 0, 0, 0);
            QButtonGroup *side = new QButtonGroup(sideBox);
            sb->addLayout(chipRow(sideBox, side, {i18n("Esquerda"), i18n("Direita")}, railOnRight() ? 1 : 0));
            l->addWidget(settingRow(p, i18n("Lado da barra de ferramentas"),
                                    i18n("Do lado da mão que não desenha. Desfazer, refazer e navegar ficam junto dela, "
                                         "e os painéis abrem do outro lado."), sideBox));
            QObject::connect(side, &QButtonGroup::idClicked, d, [mw](int id) { setRailSide(mw, id == 1); });
            l->addWidget(nqDivider(p));
        }
        QCheckBox *reduceAnim = new QCheckBox(p);
        reduceAnim->setChecked(reducedMotionEnabled());
        l->addWidget(settingRow(p, i18n("Reduzir animações"),
                                i18n("Troca deslizes e escalas por transições curtas e diretas."), reduceAnim));
        QObject::connect(reduceAnim, &QCheckBox::toggled, d, [](bool on) {
            setReducedMotionEnabled(on);
        });
        l->addWidget(nqDivider(p));
        QPushButton *guide = nqButton(i18n("Rever boas-vindas e guia"), p);
        QObject::connect(guide, &QPushButton::clicked, d, [mw, d]() { d->accept(); showWelcome(mw, false); });
        l->addWidget(settingRow(p, i18n("Primeiros passos"), i18n("A mensagem de boas-vindas e o guia rápido."), guide));
        l->addStretch(1);
    }

    // --- personalização ----------------------------------------------------------
    {
        QVBoxLayout *l = page();
        QWidget *p = l->parentWidget();
        populateCustomizePage(p, l, d, nav, mw);
    }

    // --- desempenho --------------------------------------------------------------
    {
        QVBoxLayout *l = page();
        QWidget *p = l->parentWidget();
        l->addWidget(nqLabel(i18n("Leve e estável"), "nqTitle", p));
        l->addSpacing(8);
        KisImageConfig imageCfg(true);
        const int percent = qRound(imageCfg.memoryHardLimitPercent());
        QWidget *memBox = new QWidget(p);
        memBox->setFixedWidth(300);
        QVBoxLayout *mb = new QVBoxLayout(memBox);
        mb->setContentsMargins(0, 0, 0, 0);
        QLabel *memValue = nqLabel(
#ifdef Q_OS_WIN
            i18n("%1% da memória do PC", percent),
#else
            i18n("%1% da memória do tablet", percent),
#endif
            "nqSmall", memBox);
        QSlider *mem = new QSlider(Qt::Horizontal, memBox);
#ifdef Q_OS_WIN
        mem->setRange(30, 80);
        mem->setValue(qBound(30, percent, 80));
#else
        mem->setRange(30, 60);
        mem->setValue(qBound(30, percent, 60));
#endif
        mb->addWidget(memValue);
        mb->addWidget(mem);
        l->addWidget(settingRow(p, i18n("Memória para o desenho"),
#ifdef Q_OS_WIN
                                i18n("Mais memória deixa páginas grandes em 300–600 DPI mais rápidas. "
                                     "Vale na próxima vez que abrir o Nanquim."),
#else
                                i18n("Mais memória deixa páginas grandes mais rápidas, mas o Android pode fechar o app. "
                                     "Vale na próxima vez que abrir o Nanquim."),
#endif
                                memBox));
        l->addWidget(nqDivider(p));
        if (NQ_PC) {
            l->addWidget(videoEngineRow(mw, p));
            l->addWidget(nqDivider(p));
        }
        if (QWidget *cores = coresRow(mw, p)) {
            l->addWidget(cores);
            l->addWidget(nqDivider(p));
        }
        if (NQ_PC) {
            // Sempre pelo KisConfig: o Krita lê esta opção do kritadisplayrc antes de abrir, e o
            // resto do Nanquim fica no kritarc. Gravada no arquivo errado, ela não faz nada.
            const bool winInk = KisConfig(true).useWin8PointerInput();
            QWidget *penBox = new QWidget(p);
            QHBoxLayout *pb = new QHBoxLayout(penBox);
            pb->setContentsMargins(0, 0, 0, 0);
            QButtonGroup *penGroup = new QButtonGroup(penBox);
            pb->addLayout(chipRow(penBox, penGroup, {i18n("Windows Ink"), i18n("WinTab")}, winInk ? 0 : 1));
            QPushButton *penTest = nqButton(i18n("Testar"), penBox);
            pb->addWidget(penTest);
            l->addWidget(settingRow(p, i18n("Mesa digitalizadora"),
                                    i18n("Sem pressão? Use o mesmo que o Clip Studio mostra em Preferências > Tablet: "
                                         "TabletPC é Windows Ink, Wintab é WinTab. Vale ao reabrir."), penBox));
            // linha azul com P mudando: a pressão chega. Linha vermelha: a caneta está virando mouse
            QObject::connect(penTest, &QPushButton::clicked, d, [d]() {
                TabletTestDialog tester(d);
                tester.exec();
            });
            l->addWidget(nqDivider(p));
            QObject::connect(penGroup, &QButtonGroup::idClicked, d, [mw](int id) {
                KisConfig(false).setUseWin8PointerInput(id == 0);
                showToast(mw, id == 0
                    ? i18n("Windows Ink escolhido · feche e abra o Nanquim para usar")
                    : i18n("WinTab escolhido · feche e abra o Nanquim para usar"));
            });
        }
        // estes três só valem com a página passando pela placa de vídeo
        const bool pageOnCard = KisConfig(true).useOpenGL();
        const auto addCardRow = [l, p, pageOnCard](QWidget *row) {
            QWidget *line = nqDivider(p);
            l->addWidget(row);
            l->addWidget(line);
            row->setVisible(pageOnCard);
            line->setVisible(pageOnCard);
        };
        // escala da página na tela: 3 = alta qualidade (Krita), 2 = trilinear, 1 = bilinear (mais leve)
        const int filterModes[] = {3, 2, 1};
        const int curFilter = KisConfig(true).openGLFilteringMode();
        QWidget *filterBox = new QWidget(p);
        QHBoxLayout *fb = new QHBoxLayout(filterBox);
        fb->setContentsMargins(0, 0, 0, 0);
        QButtonGroup *filterGroup = new QButtonGroup(filterBox);
        fb->addLayout(chipRow(filterBox, filterGroup, {i18n("Alta qualidade"), i18n("Trilinear"), i18n("Bilinear")},
                              curFilter == 2 ? 1 : (curFilter == 1 || curFilter == 0) ? 2 : 0));
        addCardRow(settingRow(p, i18n("Qualidade da página na tela"),
                                i18n("Alta qualidade é a do Krita. Bilinear é a mais leve, mas desliga a pré-visualização instantânea. "
                                     "Não muda o arquivo, só como a página aparece."), filterBox));
        const int curTexture = KisConfig(true).openGLTextureSize();
        QWidget *texBox = new QWidget(p);
        QHBoxLayout *tb = new QHBoxLayout(texBox);
        tb->setContentsMargins(0, 0, 0, 0);
        QButtonGroup *texGroup = new QButtonGroup(texBox);
        tb->addLayout(chipRow(texBox, texGroup, {i18n("256 px (como o Krita)"), i18n("512 px")}, curTexture >= 512 ? 1 : 0));
        addCardRow(settingRow(p, i18n("Blocos de textura"),
                                i18n("256 px deixa o traço mais fluido. 512 px pode aliviar zoom e giro em páginas grandes. "
                                     "Vale ao reabrir a página."), texBox));
        QObject::connect(filterGroup, &QButtonGroup::idClicked, d, [filterModes](int id) {
            KConfigGroup general = KSharedConfig::openConfig()->group("");
            general.writeEntry("OpenGLFilterMode", filterModes[qBound(0, id, 2)]);
            KSharedConfig::openConfig()->sync();
            KisConfigNotifier::instance()->notifyConfigChanged();
        });
        QObject::connect(texGroup, &QButtonGroup::idClicked, d, [mw](int id) {
            KConfigGroup general = KSharedConfig::openConfig()->group("");
            general.writeEntry("textureSize", id == 1 ? 512 : 256);
            KSharedConfig::openConfig()->sync();
            showToast(mw, i18n("Blocos de %1 px · vale ao reabrir a página", id == 1 ? 512 : 256));
        });
        QCheckBox *lod = new QCheckBox(p);
        lod->setChecked(KisConfig(true).levelOfDetailEnabled());
        addCardRow(settingRow(p, i18n("Pré-visualização instantânea"),
                                i18n("Com o zoom em 50% ou menos, pincéis grandes e vários filtros aparecem primeiro numa "
                                     "versão reduzida e terminam logo depois. Deixa páginas grandes mais leves."), lod));
        // o medidor do próprio Krita: quadros da página e velocidade do pincel, em cima do desenho
        QCheckBox *strokeMeter = new QCheckBox(p);
        strokeMeter->setChecked(KisConfig(true).enableBrushSpeedLogging());
        l->addWidget(settingRow(p, i18n("Medidor do traço"),
                                i18n("Mostra em cima da página os quadros por segundo e se o pincel acompanhou a caneta "
                                     "no último traço. Bom para comparar ajustes."), strokeMeter));
        l->addWidget(nqDivider(p));
        QObject::connect(strokeMeter, &QCheckBox::toggled, d, [](bool on) {
            KisConfig cfg(false);
            cfg.setEnableOpenGLFramerateLogging(on);
            cfg.setEnableBrushSpeedLogging(on);
            KisConfigNotifier::instance()->notifyConfigChanged();
        });
        // diagnóstico da fase de otimização: marca os tempos de cada tela no
        // log do Krita (medir antes de mudar). Pode deixar desligado.
        QCheckBox *timing = new QCheckBox(p);
        timing->setChecked(KSharedConfig::openConfig()->group(QStringLiteral("Nanquim")).readEntry("tempos", false));
        l->addWidget(settingRow(p, i18n("Registrar tempos no log (diagnóstico)"),
                                i18n("Marca quanto leva abrir o app, trocar de tela e montar a janela. "
                                     "Manda o arquivo de log junto quando for reportar lentidão."), timing));
        l->addWidget(nqDivider(p));
        // medidor de fluidez: mede o intervalo entre os quadros de cada animação
        QWidget *meterBox = new QWidget(p);
        QHBoxLayout *mtl = new QHBoxLayout(meterBox);
        mtl->setContentsMargins(0, 0, 0, 0);
        mtl->setSpacing(NanquimTheme::Ui::Space2);
        QCheckBox *meter = new QCheckBox(meterBox);
        meter->setChecked(nqAnimMeterOn());
        QPushButton *meterView = nqButton(i18n("Ver medições"), meterBox);
        mtl->addWidget(meter);
        mtl->addWidget(meterView);
        l->addWidget(settingRow(p, i18n("Medir fluidez das animações"),
                                i18n("Conta os quadros de cada animação e mostra onde a tela engasga. "
                                     "Algumas animações só passam a ser medidas depois de reabrir o app."), meterBox));
        QObject::connect(meter, &QCheckBox::toggled, d, [](bool on) { setNqAnimMeterOn(on); });
        QObject::connect(meterView, &QPushButton::clicked, d, [mw, d]() {
            d->accept();
            showAnimMeterSheet(mw);
        });
        l->addStretch(1);
        QObject::connect(mem, &QSlider::valueChanged, d, [memValue](int v) {
#ifdef Q_OS_WIN
            memValue->setText(i18n("%1% da memória do PC", v));
#else
            memValue->setText(i18n("%1% da memória do tablet", v));
#endif
            KisImageConfig cfg(false);
            cfg.setMemoryHardLimitPercent(v);
        });
        QObject::connect(lod, &QCheckBox::toggled, d, [mw](bool on) {
            KisConfig cfg(false);
            cfg.setLevelOfDetailEnabled(on);
            KisConfigNotifier::instance()->notifyConfigChanged();
            // vale na página aberta também (Exibir › Modo de pré-visualização instantânea do Krita)
            if (QAction *a = act(mw, "level_of_detail_mode")) {
                if (a->isCheckable() && a->isChecked() != on) a->trigger();
            }
            showToast(mw, on ? i18n("Pré-visualização instantânea ligada")
                             : i18n("Pré-visualização instantânea desligada"));
        });
        QObject::connect(timing, &QCheckBox::toggled, d, [](bool on) {
            KSharedConfig::openConfig()->group(QStringLiteral("Nanquim")).writeEntry("tempos", on);
            KSharedConfig::openConfig()->sync();
        });
    }

    // --- salvamento ----------------------------------------------------------------
    {
        QVBoxLayout *l = page();
        QWidget *p = l->parentWidget();
        l->addWidget(nqLabel(i18n("Para não perder nada"), "nqTitle", p));
        l->addSpacing(8);
        const int interval = KisConfig(true).autoSaveInterval();
        const QList<int> options = {0, 5 * 60, 10 * 60, 15 * 60};
        int checked = 2;
        for (int i = 0; i < options.size(); i++) if (options[i] == interval) checked = i;
        QWidget *box = new QWidget(p);
        QHBoxLayout *bl = new QHBoxLayout(box);
        bl->setContentsMargins(0, 0, 0, 0);
        QButtonGroup *auto_ = new QButtonGroup(box);
        bl->addLayout(chipRow(box, auto_, {i18n("Desligado"), i18n("5 min"), i18n("10 min"), i18n("15 min")}, checked));
        l->addWidget(settingRow(p, i18n("Cópia automática"), i18n("Guarda uma cópia de segurança enquanto você desenha."), box));
        l->addStretch(1);
        QObject::connect(auto_, &QButtonGroup::idClicked, d, [options](int id) {
            KisConfig cfg(false);
            cfg.setAutoSaveInterval(options.value(id, 10 * 60));
            KisConfigNotifier::instance()->notifyConfigChanged();
        });
    }

    // --- mais ----------------------------------------------------------------------
    {
        QVBoxLayout *l = page();
        QWidget *p = l->parentWidget();
        l->addWidget(nqLabel(i18n("Mais"), "nqTitle", p));
        l->addSpacing(8);
        QPushButton *full = nqButton(i18n("Abrir"), p);
        QObject::connect(full, &QPushButton::clicked, d, [mw, d]() {
            d->accept();
            if (QAction *a = act(mw, "options_configure")) a->trigger();
        });
        l->addWidget(settingRow(p, i18n("Configurações completas do Krita"), i18n("Todas as opções do motor de pintura, atalhos e cores."), full));
        l->addWidget(nqDivider(p));
        QPushButton *about = nqButton(i18n("Ver"), p);
        QObject::connect(about, &QPushButton::clicked, d, [mw, d]() { d->accept(); showAbout(mw); });
        l->addWidget(settingRow(p, i18n("Sobre e créditos"), i18n("Krita, Tyson Tan e as licenças."), about));
        l->addStretch(1);
    }

    QObject::connect(sections, &QButtonGroup::idClicked, d, [stack, sectionLabel, names](int id) {
        stack->setCurrentIndex(id);
        sectionLabel->setText(names.value(id));
    });
    stack->setCurrentIndex(startIdx);
    d->open();
}
