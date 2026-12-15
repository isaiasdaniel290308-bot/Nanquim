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

    // Paleta global do app e dicas (acompanha a intensidade de cor)
    if (qApp) {
        QPalette appPal = qApp->palette();
        appPal.setColor(QPalette::Window, tp.bg);
        appPal.setColor(QPalette::Base, tp.surface);
        appPal.setColor(QPalette::AlternateBase, tp.elevated);
        appPal.setColor(QPalette::Button, tp.elevated);
        appPal.setColor(QPalette::Highlight, tp.accentTint);
        appPal.setColor(QPalette::HighlightedText, NanquimTheme::palette().text);
        appPal.setColor(QPalette::Link, tp.accentLight);
        qApp->setPalette(appPal);

        QPalette tip = QToolTip::palette();
        tip.setColor(QPalette::ToolTipBase, tp.surface);
        tip.setColor(QPalette::ToolTipText, NanquimTheme::palette().text);
        tip.setColor(QPalette::Window, tp.surface);
        tip.setColor(QPalette::WindowText, NanquimTheme::palette().text);
        QToolTip::setPalette(tip);
    }
    {
        QPalette winPal = mw->palette();
        winPal.setColor(QPalette::Window, tp.bg);
        winPal.setColor(QPalette::Base, tp.surface);
        winPal.setColor(QPalette::AlternateBase, tp.elevated);
        winPal.setColor(QPalette::Button, tp.elevated);
        winPal.setColor(QPalette::Highlight, tp.accentTint);
        mw->setPalette(winPal);
    }

    // Barra do topo (preserva safe top inset)
    if (QToolBar *top = mw->findChild<QToolBar*>(TOP_ID)) {
        const int inset = top->property("nanquimInset").toInt();
        top->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(TOP_STYLE))
                           + QStringLiteral("QToolBar#nanquimTop { padding-top: %1px; }").arg(4 + inset)
                           + NanquimTheme::panelTextureRule(QStringLiteral("QToolBar#nanquimTop")));
    }
    if (QToolBar *nav = mw->findChild<QToolBar*>(NAV_ID)) {
        nav->setStyleSheet(navStyle());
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
    if (QFrame *selBar = mw->findChild<QFrame*>(SELECTION_BAR_ID)) {
        selBar->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(SELECTION_BAR_STYLE))
                              + NanquimTheme::panelTextureRule(QStringLiteral("QFrame#nanquimSelectionBar")));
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
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    KisKineticScroller::createPreconfiguredScroller(scroll);
    QWidget *body = new QWidget(scroll);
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

    auto commitNow = [cur, mwGuard, dlgGuard, navGuard]() {
        NanquimTheme::saveAndRebuild(*cur);
        if (mwGuard) applyNanquimTheme(mwGuard);
        if (mwGuard) applyDeskColor(mwGuard);
        if (dlgGuard) {
            dlgGuard->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(SHEET_STYLE))
                                    + NanquimTheme::panelTextureRule(QStringLiteral("QDialog#nanquimSheet")));
        }
        if (navGuard) {
            navGuard->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
                "QWidget { background: #2e2d29; border-top-left-radius: 18px; border-bottom-left-radius: 18px; }"
                "QPushButton { text-align: left; border: none; background: transparent; color: #cfcabf; font-weight: 500; border-radius: 10px; }"
                "QPushButton:checked { background: #2a3d38; color: #cde9e1; }")));
        }
    };
    QObject::connect(debounce, &QTimer::timeout, d, commitNow);
    auto scheduleCommit = [debounce]() { debounce->start(); };

    // --- 0. Base: preto (Material escuro) ou grafite ---
    l->addWidget(nqLabel(i18n("Base"), "nqSmall", body));
    {
        QHBoxLayout *baseRow = new QHBoxLayout();
        baseRow->setSpacing(8);
        struct BaseOpt { const char *id; const char *name; const char *bar; const char *desk; };
        const BaseOpt bases[] = {{"preto", "Preto", "#141414", "#0e0e0e"}, {"grafite", "Grafite", "#24231f", "#1b1a17"}};
        auto baseBtns = std::make_shared<QList<QPushButton*>>();
        for (const BaseOpt &o : bases) {
            QPushButton *b = nqButton(i18n(o.name), body);
            b->setCheckable(true);
            b->setChecked(cur->base == QLatin1String(o.id));
            b->setMinimumHeight(52);
            // miniatura do tema no próprio botão: barra, mesa e a página
            b->setStyleSheet(QStringLiteral(
                "QPushButton { text-align: left; padding: 0 14px 0 64px; border: 2px solid %3; border-radius: 10px;"
                "  color: %4; font-weight: 600;"
                "  background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %1, stop:0.06 %1, stop:0.0601 %2, stop:0.19 %2,"
                "  stop:0.1901 #f3eee3, stop:0.25 #f3eee3, stop:0.2501 %2, stop:0.32 %2, stop:0.3201 #1c1c1c, stop:1 #1c1c1c); }"
                "QPushButton:checked { border: 2px solid %5; }")
                .arg(QLatin1String(o.bar), QLatin1String(o.desk), NanquimTheme::palette().line.name(),
                     NanquimTheme::palette().text.name(), NanquimTheme::palette().accent.name()));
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
            baseRow->addWidget(b, 1);
            baseBtns->append(b);
        }
        l->addLayout(baseRow);
        l->addWidget(nqLabel(i18n("O preto deixa a área em volta da página quase preta, para o desenho ser o que mais aparece."), "nqSmall", body));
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
            "QPushButton:checked { border: 3px solid #eeeae0; }").arg(QLatin1String(accents[i].hex)));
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

    // --- 3. Textura dos painéis ---
    l->addWidget(nqLabel(i18n("Textura dos painéis"), "nqSmall", body));
    const QStringList texIds = {
        QStringLiteral("perspectiva"), QStringLiteral("nenhuma"), QStringLiteral("pontos"),
        QStringLiteral("favo"), QStringLiteral("reticula"), QStringLiteral("hachura"), QStringLiteral("grao")
    };
    const QStringList texNames = {
        i18n("Retícula em perspectiva"), i18n("Nenhuma"), i18n("Pontos"),
        i18n("Favo"), i18n("Retícula"), i18n("Hachura"), i18n("Grão")
    };
    QGridLayout *texGrid = new QGridLayout();
    texGrid->setSpacing(8);
    QButtonGroup *texGroup = new QButtonGroup(body);
    for (int i = 0; i < texIds.size(); ++i) {
        QPushButton *b = nqChip(texNames[i], body, texGroup, i);
        b->setChecked(cur->texture == texIds[i]);
        texGrid->addWidget(b, i / 3, i % 3);
    }
    l->addLayout(texGrid);
    QObject::connect(texGroup, &QButtonGroup::idClicked, d, [cur, texIds, commitNow](int id) {
        if (id < 0 || id >= texIds.size()) return;
        cur->texture = texIds[id];
        commitNow();
    });

    QLabel *texFLbl = nqLabel(i18n("Força da textura: %1%", cur->textureStrength), "nqSmall", body);
    QSlider *texFSlider = new QSlider(Qt::Horizontal, body);
    texFSlider->setRange(0, 100);
    texFSlider->setValue(cur->textureStrength);
    l->addWidget(texFLbl);
    l->addWidget(texFSlider);
    QObject::connect(texFSlider, &QSlider::valueChanged, d, [cur, texFLbl, scheduleCommit](int v) {
        cur->textureStrength = v;
        texFLbl->setText(i18n("Força da textura: %1%", v));
        scheduleCommit();
    });
    l->addWidget(nqDivider(body));

    // --- 4. Imagem no painel de camadas ---
    l->addWidget(nqLabel(i18n("Imagem no painel de camadas"), "nqSmall", body));
    const QStringList imgIds = {
        QStringLiteral("canto"), QStringLiteral("inteira"), QStringLiteral("xadrez"), QStringLiteral("nenhuma")
    };
    const QStringList imgNames = {
        i18n("Canto suave"), i18n("Imagem inteira"), i18n("Xadrez"), i18n("Nenhuma")
    };
    QGridLayout *imgGrid = new QGridLayout();
    imgGrid->setSpacing(8);
    QButtonGroup *imgGroup = new QButtonGroup(body);
    for (int i = 0; i < imgIds.size(); ++i) {
        QPushButton *b = nqChip(imgNames[i], body, imgGroup, i);
        b->setChecked(cur->panelArtMode == imgIds[i]);
        imgGrid->addWidget(b, i / 2, i % 2);
    }
    l->addLayout(imgGrid);
    QObject::connect(imgGroup, &QButtonGroup::idClicked, d, [cur, imgIds, commitNow](int id) {
        if (id < 0 || id >= imgIds.size()) return;
        cur->panelArtMode = imgIds[id];
        commitNow();
    });

    QHBoxLayout *uploadRow = new QHBoxLayout();
    uploadRow->setSpacing(8);
    QPushButton *pickImg = nqButton(NanquimTheme::hasCustomArt() ? i18n("Trocar imagem (PNG/JPG)")
                                                                 : i18n("Enviar imagem (PNG/JPG)"), body);
    QPushButton *clearImg = nqButton(i18n("Usar padrão"), body, "nqGhost");
    clearImg->setVisible(NanquimTheme::hasCustomArt());
    uploadRow->addWidget(pickImg, 1);
    uploadRow->addWidget(clearImg);
    l->addLayout(uploadRow);

    QObject::connect(pickImg, &QPushButton::clicked, d, [mwGuard, cur, pickImg, clearImg, imgGroup, commitNow]() {
        if (!mwGuard) return;
        KoFileDialog dialog(mwGuard, KoFileDialog::OpenFile, QStringLiteral("NanquimThemeArt"));
        dialog.setCaption(i18n("Escolher imagem para o painel de camadas"));
#ifndef Q_OS_ANDROID
        dialog.setNameFilter(i18n("Imagens (*.png *.jpg *.jpeg *.webp)"));
#endif
        const QString chosen = dialog.filename();
        if (chosen.isEmpty()) return;
        const QString local = localCopyOf(chosen);
        if (NanquimTheme::installCustomArt(local)) {
            if (cur->panelArtMode == QLatin1String("nenhuma") || cur->panelArtMode == QLatin1String("xadrez")) {
                cur->panelArtMode = QStringLiteral("canto");
                if (QAbstractButton *b = imgGroup->button(0)) b->setChecked(true);
            }
            pickImg->setText(i18n("Trocar imagem (PNG/JPG)"));
            clearImg->setVisible(true);
            commitNow();
            showToast(mwGuard, i18n("Imagem aplicada no painel de camadas"));
        } else {
            showToast(mwGuard, i18n("Não foi possível abrir essa imagem"));
        }
    });
    QObject::connect(clearImg, &QPushButton::clicked, d, [pickImg, clearImg, commitNow]() {
        NanquimTheme::removeCustomArt();
        pickImg->setText(i18n("Enviar imagem (PNG/JPG)"));
        clearImg->setVisible(false);
        commitNow();
    });

    QLabel *imgOpLbl = nqLabel(i18n("Opacidade da imagem: %1%", cur->panelArtOpacity), "nqSmall", body);
    QSlider *imgOpSlider = new QSlider(Qt::Horizontal, body);
    imgOpSlider->setRange(0, 100);
    imgOpSlider->setValue(cur->panelArtOpacity);
    l->addWidget(imgOpLbl);
    l->addWidget(imgOpSlider);
    QObject::connect(imgOpSlider, &QSlider::valueChanged, d, [cur, imgOpLbl, scheduleCommit](int v) {
        cur->panelArtOpacity = v;
        imgOpLbl->setText(i18n("Opacidade da imagem: %1%", v));
        scheduleCommit();
    });

    QCheckBox *tintBox = new QCheckBox(i18n("Tingir imagem com a cor do tema"), body);
    tintBox->setChecked(cur->panelArtTint);
    l->addWidget(tintBox);
    QObject::connect(tintBox, &QCheckBox::toggled, d, [cur, commitNow](bool on) {
        cur->panelArtTint = on;
        commitNow();
    });

    l->addWidget(nqDivider(body));
    QPushButton *resetBtn = nqButton(i18n("Restaurar padrão"), body);
    l->addWidget(resetBtn, 0, Qt::AlignLeft);
    QObject::connect(resetBtn, &QPushButton::clicked, d,
                     [cur, mwGuard, syncColorControls, texGroup, texFSlider, texFLbl,
                      imgGroup, imgOpSlider, imgOpLbl, tintBox, pickImg, clearImg, commitNow]() {
        NanquimTheme::removeCustomArt();
        *cur = NanquimTheme::Settings();
        syncColorControls();
        if (QAbstractButton *b = texGroup->button(0)) b->setChecked(true);
        { QSignalBlocker s(texFSlider); texFSlider->setValue(cur->textureStrength); }
        texFLbl->setText(i18n("Força da textura: %1%", cur->textureStrength));
        if (QAbstractButton *b = imgGroup->button(0)) b->setChecked(true);
        { QSignalBlocker s(imgOpSlider); imgOpSlider->setValue(cur->panelArtOpacity); }
        imgOpLbl->setText(i18n("Opacidade da imagem: %1%", cur->panelArtOpacity));
        { QSignalBlocker s(tintBox); tintBox->setChecked(cur->panelArtTint); }
        pickImg->setText(i18n("Enviar imagem (PNG/JPG)"));
        clearImg->setVisible(false);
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
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    QWidget *nav = new QWidget(d);
    nav->setFixedWidth(250);
    nav->setAttribute(Qt::WA_StyledBackground);
    nav->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
        "QWidget { background: #2e2d29; border-top-left-radius: 18px; border-bottom-left-radius: 18px; }"
        "QPushButton { text-align: left; border: none; background: transparent; color: #cfcabf; font-weight: 500; border-radius: 10px; }"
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
        QLabel *memValue = nqLabel(i18n("%1% da memória do tablet", percent), "nqSmall", memBox);
        QSlider *mem = new QSlider(Qt::Horizontal, memBox);
        mem->setRange(30, 60);
        mem->setValue(qBound(30, percent, 60));
        mb->addWidget(memValue);
        mb->addWidget(mem);
        l->addWidget(settingRow(p, i18n("Memória para o desenho"),
                                i18n("Mais memória deixa páginas grandes mais rápidas, mas o Android pode fechar o app. "
                                     "Vale na próxima vez que abrir o Nanquim."), memBox));
        l->addWidget(nqDivider(p));
        // escala da página na tela: 3 = alta qualidade (Krita), 2 = trilinear, 1 = bilinear (mais leve)
        const int filterModes[] = {3, 2, 1};
        const int curFilter = KisConfig(true).openGLFilteringMode();
        QWidget *filterBox = new QWidget(p);
        QHBoxLayout *fb = new QHBoxLayout(filterBox);
        fb->setContentsMargins(0, 0, 0, 0);
        QButtonGroup *filterGroup = new QButtonGroup(filterBox);
        fb->addLayout(chipRow(filterBox, filterGroup, {i18n("Alta qualidade"), i18n("Trilinear"), i18n("Bilinear")},
                              curFilter == 2 ? 1 : (curFilter == 1 || curFilter == 0) ? 2 : 0));
        l->addWidget(settingRow(p, i18n("Qualidade da página na tela"),
                                i18n("Alta qualidade é a do Krita. Bilinear é a mais leve para o tablet. "
                                     "Não muda o arquivo, só como a página aparece."), filterBox));
        l->addWidget(nqDivider(p));
        const int curTexture = KisConfig(true).openGLTextureSize();
        QWidget *texBox = new QWidget(p);
        QHBoxLayout *tb = new QHBoxLayout(texBox);
        tb->setContentsMargins(0, 0, 0, 0);
        QButtonGroup *texGroup = new QButtonGroup(texBox);
        tb->addLayout(chipRow(texBox, texGroup, {i18n("256 px (como o Krita)"), i18n("512 px")}, curTexture >= 512 ? 1 : 0));
        l->addWidget(settingRow(p, i18n("Blocos de textura"),
                                i18n("256 px deixa o traço mais fluido. 512 px pode aliviar zoom e giro em páginas grandes. "
                                     "Vale ao reabrir a página."), texBox));
        l->addWidget(nqDivider(p));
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
        l->addWidget(settingRow(p, i18n("Prévia rápida ao dar zoom"), i18n("Desenha numa versão reduzida enquanto o zoom está longe."), lod));
        l->addWidget(nqDivider(p));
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
            memValue->setText(i18n("%1% da memória do tablet", v));
            KisImageConfig cfg(false);
            cfg.setMemoryHardLimitPercent(v);
        });
        QObject::connect(lod, &QCheckBox::toggled, d, [](bool on) {
            KisConfig cfg(false);
            cfg.setLevelOfDetailEnabled(on);
            KisConfigNotifier::instance()->notifyConfigChanged();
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
