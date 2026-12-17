/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

NanquimSubView::FloatingSubView *ensureSubView(KisMainWindow *mw)
{
    if (!mw) return nullptr;
    auto *sv = mw->findChild<NanquimSubView::FloatingSubView*>(QStringLiteral("nanquimSubView"));
    if (sv) return sv;

    sv = new NanquimSubView::FloatingSubView(mw);
    QPointer<KisMainWindow> mwGuard(mw);
    QPointer<NanquimSubView::FloatingSubView> svGuard(sv);

    sv->setPickCallback([mwGuard](const QColor &c) {
        if (mwGuard && c.isValid()) {
            setForeground(mwGuard, c);
        }
    });
    sv->onRequestOpenFiles = [mwGuard, svGuard]() {
        if (!mwGuard || !svGuard) return;
        KoFileDialog dialog(mwGuard, KoFileDialog::OpenFiles, QStringLiteral("NanquimSubViewFiles"));
        dialog.setCaption(i18n("Escolher imagens de referência"));
#ifndef Q_OS_ANDROID
        dialog.setNameFilter(i18n("Imagens (*.png *.jpg *.jpeg *.webp *.bmp)"));
#endif
        const QStringList chosen = dialog.filenames();
        if (chosen.isEmpty()) return;
        QStringList locals;
        for (const QString &u : chosen) {
            const QString loc = localCopyOf(u);
            if (!loc.isEmpty()) locals << loc;
        }
        if (!locals.isEmpty()) {
            svGuard->addImages(locals);
            showToast(mwGuard, locals.size() == 1
                ? i18n("Referência adicionada")
                : i18n("%1 referências adicionadas", locals.size()));
        }
    };
    sv->onClosed = [mwGuard]() {
        if (mwGuard) syncFocusPanelButtons(mwGuard);
    };
    sv->hide();
    return sv;
}

void toggleSubView(KisMainWindow *mw)
{
    if (!mw) return;
    NanquimSubView::FloatingSubView *sv = ensureSubView(mw);
    if (!sv) return;
    if (sv->isVisible()) {
        sv->setUserOpen(false);
        sv->hide();
    } else {
        sv->setUserOpen(true);
        sv->clampInsideParent();
        sv->show();
        sv->raise();
    }
    syncFocusPanelButtons(mw);
}

void syncSubViewVisibility(KisMainWindow *mw)
{
    if (!mw) return;
    const bool onCanvas = mw->property("nanquimOnCanvas").toBool();
    const bool wantOpen = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim")).readEntry("subViewOpen", false);
    auto *sv = mw->findChild<NanquimSubView::FloatingSubView*>(QStringLiteral("nanquimSubView"));
    if (!onCanvas) {
        if (sv) sv->hide();
        syncFocusPanelButtons(mw);
        return;
    }
    if (wantOpen) {
        sv = ensureSubView(mw);
        if (sv) {
            sv->clampInsideParent();
            sv->show();
            sv->raise();
        }
    } else if (sv) {
        sv->hide();
    }
    syncFocusPanelButtons(mw);
}

NanquimActionRuler::ActionRulerBar *ensureActionRuler(KisMainWindow *mw)
{
    if (!mw) return nullptr;
    auto *ar = mw->findChild<NanquimActionRuler::ActionRulerBar*>(QStringLiteral("nanquimActionRuler"));
    if (ar) return ar;

    ar = new NanquimActionRuler::ActionRulerBar(mw);
    QPointer<KisMainWindow> mwGuard(mw);

    ar->onEnsureBrushAndSnap = [mwGuard]() {
        if (!mwGuard) return;
        // Garante magnetismo 100% (1000) para obrigar o traço a correr perfeitamente na régua
        KConfigGroup brushCfg = KSharedConfig::openConfig()->group(QStringLiteral("KritaShape/KisToolBrush"));
        brushCfg.writeEntry("magnetism", 1000);
        if (QAction *brushAct = act(mwGuard, "KritaShape/KisToolBrush")) {
            brushAct->trigger();
        }
        if (QAction *snapAct = act(mwGuard, "toggle_assistant")) {
            if (!snapAct->isChecked()) snapAct->trigger();
        }
        if (QDockWidget *opts = findDock(mwGuard, {QStringLiteral("sharedtooldocker")})) {
            Q_FOREACH (QWidget *w, opts->findChildren<QWidget*>()) {
                if (w->toolTip().contains(QLatin1String("Magnetism"), Qt::CaseInsensitive)
                        || w->toolTip().contains(QLatin1String("Magnetismo"), Qt::CaseInsensitive)) {
                    w->setProperty("value", 1000);
                }
            }
        }
        showToast(mwGuard, i18n("Régua travada em 100% — risque com seu pincel mantendo a pressão"));
    };
    ar->onToggleEditTool = [mwGuard](bool editOn) {
        if (!mwGuard) return;
        if (editOn) {
            if (QAction *a = act(mwGuard, "KisAssistantTool")) a->trigger();
            showToast(mwGuard, i18n("Arraste a régua na página e toque em Mover de novo para voltar ao pincel"));
        } else {
            if (QAction *b = act(mwGuard, "KritaShape/KisToolBrush")) b->trigger();
            showToast(mwGuard, i18n("De volta ao pincel com régua travada"));
        }
    };
    ar->onCleared = [mwGuard]() {
        if (!mwGuard) return;
        if (QAction *snapAct = act(mwGuard, "toggle_assistant")) {
            if (snapAct->isChecked()) snapAct->trigger();
        }
        if (QAction *b = act(mwGuard, "KritaShape/KisToolBrush")) b->trigger();
        showToast(mwGuard, i18n("Régua removida — traço livre"));
    };
    ar->onVisibilityChanged = [mwGuard]() {
        if (mwGuard) syncFocusPanelButtons(mwGuard);
    };
    ar->hide();
    return ar;
}

void toggleActionRuler(KisMainWindow *mw)
{
    if (!mw) return;
    if (!mw->activeView() || !mw->activeView()->image()) {
        showToast(mw, i18n("Abra uma página primeiro para usar a Régua de Ação"));
        return;
    }
    NanquimActionRuler::ActionRulerBar *ar = ensureActionRuler(mw);
    if (!ar) return;
    if (ar->isVisible()) {
        ar->hide();
    } else {
        ar->placeDefaultInParent();
        ar->show();
        ar->raise();
        if (ar->activeMode() == NanquimActionRuler::ModeNone) {
            ar->activateMode(NanquimActionRuler::ModeParallel);
        }
    }
    syncFocusPanelButtons(mw);
}

void syncActionRulerVisibility(KisMainWindow *mw)
{
    if (!mw) return;
    const bool onCanvas = mw->property("nanquimOnCanvas").toBool();
    auto *ar = mw->findChild<NanquimActionRuler::ActionRulerBar*>(QStringLiteral("nanquimActionRuler"));
    if (!onCanvas && ar) {
        ar->hide();
    }
    syncFocusPanelButtons(mw);
}

void showFocusBarEditorSheet(KisMainWindow *mw)
{
    if (!mw) return;
    QDialog *d = makeSheet(mw, qMin(mw->width() - 48, 560), qMin(mw->height() - 48, 650));
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(20, 18, 20, 18);
    root->setSpacing(12);
    root->addLayout(sheetHeader(d, i18n("Escolha e ordene as ferramentas da lateral"), i18n("Editar barra do Modo Foco")));

    QScrollArea *scroll = new QScrollArea(d);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setProperty("nanquimSmooth", true);
    tuneSmoothScroller(KisKineticScroller::createPreconfiguredScroller(scroll));

    QWidget *listHost = new QWidget(scroll);
    listHost->setAutoFillBackground(false);
    QVBoxLayout *listLay = new QVBoxLayout(listHost);
    listLay->setContentsMargins(2, 2, 8, 6);
    listLay->setSpacing(6);
    scroll->setWidget(listHost);
    root->addWidget(scroll, 1);

    QPointer<KisMainWindow> mwGuard(mw);
    auto currentIds = std::make_shared<QStringList>(loadFocusBarIds());
    auto rebuildList = std::make_shared<std::function<void()>>();

    auto applyAndRefresh = [mwGuard, currentIds, rebuildList]() {
        saveFocusBarIds(*currentIds);
        if (mwGuard) rebuildFocusBarTools(mwGuard);
        if (*rebuildList) (*rebuildList)();
    };

    *rebuildList = [listHost, listLay, currentIds, applyAndRefresh]() {
        while (QLayoutItem *it = listLay->takeAt(0)) {
            if (QWidget *w = it->widget()) w->deleteLater();
            delete it;
        }
        const QVector<FocusBarItemSpec> cat = focusBarCatalog();
        auto findSpec = [&](const QString &k) -> const FocusBarItemSpec* {
            for (const FocusBarItemSpec &s : cat) {
                if (k == QLatin1String(s.key)) return &s;
            }
            return nullptr;
        };

        // 1. Itens ativos na barra (na ordem atual, com setas ↑ ↓)
        listLay->addWidget(nqLabel(i18n("Na barra (%1)", currentIds->size()), "nqItem", listHost));
        for (int i = 0; i < currentIds->size(); ++i) {
            const QString key = currentIds->at(i);
            const FocusBarItemSpec *spec = findSpec(key);
            if (!spec) continue;

            QFrame *row = new QFrame(listHost);
            row->setObjectName(QStringLiteral("nqPanel"));
            QHBoxLayout *rl = new QHBoxLayout(row);
            rl->setContentsMargins(10, 6, 8, 6);
            rl->setSpacing(8);

            QCheckBox *chk = new QCheckBox(row);
            chk->setChecked(true);
            chk->setEnabled(currentIds->size() > 1);
            QObject::connect(chk, &QCheckBox::toggled, row, [currentIds, key, applyAndRefresh](bool on) {
                if (!on && currentIds->size() > 1) {
                    currentIds->removeAll(key);
                    applyAndRefresh();
                }
            });

            QLabel *ico = new QLabel(row);
            ico->setPixmap(designIcon(spec->svg, 20).pixmap(20, 20));
            ico->setFixedSize(24, 24);
            ico->setAlignment(Qt::AlignCenter);

            QLabel *lbl = nqLabel(i18n(spec->label), "nqItem", row);

            QPushButton *up = nqButton(QStringLiteral("↑"), row);
            up->setFixedSize(38, 36);
            up->setStyleSheet(QStringLiteral("padding: 0; font-size: 15px;"));
            up->setEnabled(i > 0);
            QObject::connect(up, &QPushButton::clicked, row, [currentIds, i, applyAndRefresh]() {
                if (i > 0 && i < currentIds->size()) {
                    currentIds->swapItemsAt(i, i - 1);
                    applyAndRefresh();
                }
            });

            QPushButton *dn = nqButton(QStringLiteral("↓"), row);
            dn->setFixedSize(38, 36);
            dn->setStyleSheet(QStringLiteral("padding: 0; font-size: 15px;"));
            dn->setEnabled(i + 1 < currentIds->size());
            QObject::connect(dn, &QPushButton::clicked, row, [currentIds, i, applyAndRefresh]() {
                if (i >= 0 && i + 1 < currentIds->size()) {
                    currentIds->swapItemsAt(i, i + 1);
                    applyAndRefresh();
                }
            });

            rl->addWidget(chk);
            rl->addWidget(ico);
            rl->addWidget(lbl, 1);
            rl->addWidget(up);
            rl->addWidget(dn);
            listLay->addWidget(row);
        }

        // 2. Ferramentas disponíveis para adicionar
        QStringList inactive;
        for (const FocusBarItemSpec &s : cat) {
            const QString k = QString::fromLatin1(s.key);
            if (!currentIds->contains(k)) inactive << k;
        }
        if (!inactive.isEmpty()) {
            listLay->addSpacing(6);
            listLay->addWidget(nqDivider(listHost));
            listLay->addWidget(nqLabel(i18n("Disponíveis para adicionar"), "nqSmall", listHost));
            for (const QString &key : inactive) {
                const FocusBarItemSpec *spec = findSpec(key);
                if (!spec) continue;
                QFrame *row = new QFrame(listHost);
                row->setObjectName(QStringLiteral("nqPanel"));
                QHBoxLayout *rl = new QHBoxLayout(row);
                rl->setContentsMargins(10, 6, 10, 6);
                rl->setSpacing(8);

                QCheckBox *chk = new QCheckBox(row);
                chk->setChecked(false);
                QObject::connect(chk, &QCheckBox::toggled, row, [currentIds, key, applyAndRefresh](bool on) {
                    if (on && !currentIds->contains(key)) {
                        currentIds->append(key);
                        applyAndRefresh();
                    }
                });

                QLabel *ico = new QLabel(row);
                ico->setPixmap(designIcon(spec->svg, 20).pixmap(20, 20));
                ico->setFixedSize(24, 24);
                ico->setAlignment(Qt::AlignCenter);

                QLabel *lbl = nqLabel(i18n(spec->label), "nqSmall", row);

                rl->addWidget(chk);
                rl->addWidget(ico);
                rl->addWidget(lbl, 1);
                listLay->addWidget(row);
            }
        }
        listLay->addStretch(1);
    };

    (*rebuildList)();

    QHBoxLayout *foot = new QHBoxLayout();
    foot->setSpacing(10);
    QPushButton *resetBtn = nqButton(i18n("Restaurar padrão"), d, "nqGhost");
    QPushButton *doneBtn  = nqButton(i18n("Concluir"), d, "nqPrimary");
    foot->addWidget(resetBtn);
    foot->addStretch(1);
    foot->addWidget(doneBtn);
    root->addLayout(foot);

    QObject::connect(resetBtn, &QPushButton::clicked, d, [currentIds, applyAndRefresh, mwGuard]() {
        *currentIds = defaultFocusBarIds();
        applyAndRefresh();
        if (mwGuard) showToast(mwGuard, i18n("Barra do Modo Foco restaurada"));
    });
    QObject::connect(doneBtn, &QPushButton::clicked, d, &QDialog::accept);
    d->open();
}
