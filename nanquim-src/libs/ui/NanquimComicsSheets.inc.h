/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

void showOnomatopoeiaSheet(KisMainWindow *mw, KisNodeSP editing = KisNodeSP());

void showComicsSheet(KisMainWindow *mw, int tab)
{
    KisView *view = mw->activeView();
    if (!view || !view->image()) return;
    QDialog *d = makeSheet(mw, 720);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(26, 20, 26, 20);
    root->setSpacing(14);
    root->addLayout(sheetHeader(d, i18n("Requadros e balões"), QString()));
    QButtonGroup *tabs = new QButtonGroup(d);
    root->addLayout(chipRow(d, tabs, {i18n("Requadros"), i18n("Balões")}, tab));
    QStackedWidget *stack = new QStackedWidget(d);
    root->addWidget(stack);

    // --- requadros -----------------------------------------------------------------
    QWidget *panelsPage = new QWidget(stack);
    QVBoxLayout *pl = new QVBoxLayout(panelsPage);
    pl->setContentsMargins(0, 0, 0, 0);
    pl->setSpacing(12);
    pl->addWidget(nqLabel(i18n("Os quadros entram na camada vetorial “Requadros”: dá para mover e redimensionar cada um depois."),
                          "nqSmall", panelsPage, true));
    const QList<PanelLayout> layouts = panelLayouts();
    QGridLayout *grid = new QGridLayout();
    grid->setSpacing(8);
    QButtonGroup *layoutGroup = new QButtonGroup(panelsPage);
    for (int i = 0; i < layouts.size(); i++) {
        QPushButton *b = nqButton(QString(), panelsPage);
        b->setProperty("class", QStringLiteral("nqCard"));
        b->setCheckable(true);
        b->setProperty("nqTall", true); // a altura vem do estilo; fixa aqui, ele cortava o desenho
        b->setFixedWidth(116);
        QVBoxLayout *bl = new QVBoxLayout(b);
        bl->setContentsMargins(6, 8, 6, 6);
        bl->setSpacing(4);
        QLabel *icon = new QLabel(b);
        icon->setPixmap(layoutIcon(layouts[i]).pixmap(QSize(56, 78)));
        icon->setAlignment(Qt::AlignCenter);
        icon->setAttribute(Qt::WA_TransparentForMouseEvents);
        QLabel *name = nqLabel(i18n(layouts[i].name), "nqSmall", b);
        name->setAlignment(Qt::AlignCenter);
        name->setAttribute(Qt::WA_TransparentForMouseEvents);
        bl->addWidget(icon, 1);
        bl->addWidget(name);
        cardLabels(b);
        layoutGroup->addButton(b, i);
        grid->addWidget(b, i / 5, i % 5);
    }
    if (QAbstractButton *def = layoutGroup->button(qMin(5, layouts.size() - 1))) def->setChecked(true);
    pl->addLayout(grid);
    QHBoxLayout *numbers = new QHBoxLayout();
    numbers->setSpacing(10);
    auto spin = [panelsPage, numbers](const QString &title, double min, double max, double value, const QString &suffix) {
        QDoubleSpinBox *s = new QDoubleSpinBox(panelsPage);
        s->setRange(min, max);
        s->setValue(value);
        s->setSuffix(suffix);
        s->setButtonSymbols(QAbstractSpinBox::NoButtons);
        QVBoxLayout *col = new QVBoxLayout();
        col->setSpacing(4);
        col->addWidget(nqLabel(title, "nqSmall", panelsPage));
        col->addWidget(s);
        numbers->addLayout(col);
        return s;
    };
    QDoubleSpinBox *margin = spin(i18n("Margem"), 0, 25, 7, QStringLiteral(" %"));
    QDoubleSpinBox *gutterX = spin(i18n("Entre colunas"), 0, 10, 1.5, QStringLiteral(" %"));
    QDoubleSpinBox *gutterY = spin(i18n("Entre faixas"), 0, 10, 2.5, QStringLiteral(" %"));
    QDoubleSpinBox *border = spin(i18n("Borda"), 0.5, 40, qMax(2.0, view->image()->width() * 0.0012), QStringLiteral(" px"));
    pl->addLayout(numbers);
    pl->addStretch(1);
    stack->addWidget(panelsPage);

    // --- balões --------------------------------------------------------------------
    QWidget *balloonsPage = new QWidget(stack);
    QVBoxLayout *bpl = new QVBoxLayout(balloonsPage);
    bpl->setContentsMargins(0, 0, 0, 0);
    bpl->setSpacing(12);
    bpl->addWidget(nqLabel(i18n("Tipo de balão"), "nqSmall", balloonsPage));
    QGridLayout *kinds = new QGridLayout();
    kinds->setSpacing(8);
    QButtonGroup *kindGroup = new QButtonGroup(balloonsPage);
    const QStringList kindNames = {i18n("Fala"), i18n("Pensamento"), i18n("Grito"), i18n("Narração"), i18n("Sussurro"), i18n("Rádio / TV")};
    for (int i = 0; i < kindNames.size(); i++) {
        QPushButton *b = nqButton(QString(), balloonsPage);
        b->setProperty("class", QStringLiteral("nqCard"));
        b->setCheckable(true);
        b->setMinimumHeight(84);
        QVBoxLayout *kl = new QVBoxLayout(b);
        kl->setContentsMargins(6, 8, 6, 6);
        kl->setSpacing(4);
        QLabel *icon = new QLabel(b);
        icon->setPixmap(balloonKindIcon(i, false));
        QObject::connect(b, &QPushButton::toggled, icon, [icon, i](bool on) { icon->setPixmap(balloonKindIcon(i, on)); });
        icon->setAlignment(Qt::AlignCenter);
        icon->setAttribute(Qt::WA_TransparentForMouseEvents);
        QLabel *name = nqLabel(kindNames[i], "nqSmall", b);
        name->setAlignment(Qt::AlignCenter);
        name->setAttribute(Qt::WA_TransparentForMouseEvents);
        kl->addWidget(icon, 1);
        kl->addWidget(name);
        cardLabels(b);
        kindGroup->addButton(b, i);
        kinds->addWidget(b, i / 3, i % 3);
    }
    kindGroup->button(0)->setChecked(true);
    bpl->addLayout(kinds);
    bpl->addWidget(nqLabel(i18n("Texto (cada linha vira uma linha no balão)"), "nqSmall", balloonsPage));
    QPlainTextEdit *text = new QPlainTextEdit(balloonsPage);
    text->setFixedHeight(84);
    text->setPlaceholderText(i18n("Escreva a fala aqui, ou deixe vazio e escreva depois com a ferramenta Texto"));
    bpl->addWidget(text);
    bpl->addWidget(nqLabel(i18n("Tamanho da letra"), "nqSmall", balloonsPage));
    QButtonGroup *sizeGroup = new QButtonGroup(balloonsPage);
    bpl->addLayout(chipRow(balloonsPage, sizeGroup, {i18n("Pequena"), i18n("Média"), i18n("Grande")}, 1));
    bpl->addWidget(nqLabel(i18n("Fonte de HQ"), "nqSmall", balloonsPage));
    QButtonGroup *fontGroup = new QButtonGroup(balloonsPage);
    bpl->addLayout(chipRow(balloonsPage, fontGroup, {i18n("Limpa"), i18n("Quadrinho"), i18n("Impacto"), i18n("Marcador")}, 0));
    QCheckBox *outlineCheck = new QCheckBox(i18n("Contorno branco no texto (destaca sobre fundo escuro)"), balloonsPage);
    outlineCheck->setFocusPolicy(Qt::NoFocus);
    bpl->addWidget(outlineCheck);
    bpl->addStretch(1);
    stack->addWidget(balloonsPage);

    QHBoxLayout *actions = new QHBoxLayout();
    actions->setSpacing(10);
    QPushButton *textTool = nqButton(i18n("Ferramenta Texto"), d, "nqGhost");
    QPushButton *go = nqButton(QString(), d, "nqPrimary");
    actions->addWidget(textTool);
    actions->addStretch(1);
    actions->addWidget(go);
    root->addLayout(actions);

    auto sync = [stack, tabs, go, textTool]() {
        const int t = qMax(0, tabs->checkedId());
        stack->setCurrentIndex(t);
        go->setText(t == 0 ? i18n("Criar requadros") : i18n("Inserir balão"));
        textTool->setVisible(t == 1);
    };
    QObject::connect(tabs, &QButtonGroup::idClicked, d, [sync](int) { sync(); });
    sync();
    QObject::connect(textTool, &QPushButton::clicked, d, [mw, d]() {
        d->accept();
        if (QAction *t = act(mw, "SvgTextTool")) t->trigger();
    });
    QObject::connect(go, &QPushButton::clicked, d, [=]() {
        if (tabs->checkedId() == 1) {
            const int kind = qMax(0, kindGroup->checkedId());
            const QString t = text->toPlainText();
            const int sizeIndex = qMax(0, sizeGroup->checkedId());
            const int fontIndex = qMax(0, fontGroup->checkedId());
            const bool textOutline = outlineCheck->isChecked();
            d->accept();
            insertBalloonWithText(mw, kind, t, sizeIndex, fontIndex, textOutline);
            return;
        }
        const int chosen = qMax(0, layoutGroup->checkedId());
        const double m = margin->value(), gx = gutterX->value(), gy = gutterY->value(), bw = border->value();
        d->accept();
        KisView *v = mw->activeView();
        if (!v || !v->image()) return;
        KisImageSP image = v->image();
        const qreal xRes = image->xRes();
        const qreal W = image->width() / xRes;
        const qreal H = image->height() / image->yRes();
        const qreal mm = W * m / 100.0;
        const qreal vm = mm * (H / W > 1.2 ? 1.0 : 0.7);
        const QRectF area(mm, vm, W - 2 * mm, H - 2 * vm);
        const QList<QRectF> rects = layoutRects(layouts[chosen], area, W * gx / 100.0, W * gy / 100.0);
        const qreal stroke = bw / xRes;
        QString body;
        for (const QRectF &r : rects) {
            body += QStringLiteral("<rect x=\"%1\" y=\"%2\" width=\"%3\" height=\"%4\" fill=\"none\" stroke=\"#000000\" "
                                   "stroke-width=\"%5\" stroke-linejoin=\"miter\"/>")
                    .arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()).arg(stroke);
        }
        if (!addVectorShapes(mw, i18n("Requadros"), body, false)) {
            QMessageBox::warning(mw, QStringLiteral("Nanquim"), i18n("Não consegui criar os requadros."));
        }
    });
    d->open();
}

// ---------------------------------------------------------------------------
// Central de Quadrinhos: todas as ferramentas de mangá, quadrinhos, webtoon e
// pincéis num só lugar, em cartões com explicação. Abre pelo botão "Quadrinhos"
// da barra do topo e da barra do modo foco, e por Mais → Quadrinhos.
// ---------------------------------------------------------------------------
void showComicHubSheet(KisMainWindow *mw)
{
    if (!mw) return;
    QPointer<KisMainWindow> mwGuard(mw);
    const bool hasCanvas = mw->activeView() != nullptr;
    const NanquimTheme::Palette &tp = NanquimTheme::palette();

    QDialog *d = makeSheet(mw, 780, qMin(mw->height() - 40, 680));
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addLayout(sheetHeader(d, i18n("Central do Nanquim"), i18n("Quadrinhos, réguas e funções")));

    // Abas no topo no estilo de pílulas do app
    QButtonGroup *tabs = new QButtonGroup(d);
    QHBoxLayout *tabBar = chipRow(d, tabs, {
        i18n("Quadrinhos e Mangá"),
        i18n("Réguas e Grade"),
        i18n("Utilidades")
    }, 0);
    root->addLayout(tabBar);

    QStackedWidget *stack = new QStackedWidget(d);
    root->addWidget(stack, 1);

    const QString secStyle = QStringLiteral("color: %1; font-size: 14px; font-weight: 700; background: transparent;")
                             .arg(tp.accentLight.name());
    const QString cardStyle = QStringLiteral(
        "QPushButton#nqHubCard { background: %1; border: 1px solid %2; border-radius: 10px; text-align: left; }"
        "QPushButton#nqHubCard:pressed { background: %3; border-color: %4; }"
        "QPushButton#nqHubCard:checked { background: %3; border: 2px solid %4; }"
        "QPushButton#nqHubCard:disabled { background: %5; border-color: %6; }")
        .arg(tp.elevated.name(), tp.line.name(), tp.accentTint.name(),
             tp.accent.name(), tp.bg.name(), tp.surface2.name());

    struct HubCard {
        const char *icon;
        QString title;
        QString info;
        bool needsCanvas;
        std::function<void()> run;
        std::function<QString()> liveTitle = nullptr;   // interruptor: não fecha a central e atualiza o título
        std::function<bool()> liveChecked = nullptr;    // destaque visual quando ligado
    };

    auto makeTabPage = [&]() -> QVBoxLayout* {
        QScrollArea *scroll = new QScrollArea(stack);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
        scroll->viewport()->setAutoFillBackground(false);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setProperty("nanquimSmooth", true);
        tuneSmoothScroller(KisKineticScroller::createPreconfiguredScroller(scroll));
        QWidget *host = new QWidget(scroll);
        host->setAutoFillBackground(false);
        QVBoxLayout *hl = new QVBoxLayout(host);
        hl->setContentsMargins(0, 4, 8, 8);
        hl->setSpacing(8);
        scroll->setWidget(host);
        stack->addWidget(scroll);
        return hl;
    };

    auto addSection = [&](QVBoxLayout *hl, const QString &name, const QVector<HubCard> &cards) {
        QWidget *host = hl->parentWidget();
        hl->addSpacing(6);
        QLabel *secLabel = nqLabel(name, "nqSection", host);
        secLabel->setStyleSheet(secStyle);
        hl->addWidget(secLabel);
        hl->addWidget(nqDivider(host));
        QGridLayout *grid = new QGridLayout();
        grid->setSpacing(10);
        int i = 0;
        for (const HubCard &c : cards) {
            QPushButton *card = new QPushButton(host);
            card->setObjectName(QStringLiteral("nqHubCard"));
            card->setFocusPolicy(Qt::NoFocus);
            card->setMinimumHeight(74);
            card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            card->setEnabled(hasCanvas || !c.needsCanvas);
            if (c.liveChecked) {
                card->setCheckable(true);
                card->setChecked(c.liveChecked());
            }
            card->setStyleSheet(cardStyle);
            QHBoxLayout *cl = new QHBoxLayout(card);
            cl->setContentsMargins(14, 10, 14, 10);
            cl->setSpacing(12);
            QLabel *ic = new QLabel(card);
            ic->setFixedSize(30, 30);
            ic->setAttribute(Qt::WA_TransparentForMouseEvents);
            ic->setStyleSheet(QStringLiteral("background: transparent;"));
            ic->setPixmap(svgPixmap(QString::fromUtf8(c.icon), tp.accentLight, 28));
            cl->addWidget(ic, 0, Qt::AlignVCenter);
            QVBoxLayout *tx = new QVBoxLayout();
            tx->setSpacing(2);
            QLabel *t = nqLabel(c.title, "nqItem", card, true);
            t->setAttribute(Qt::WA_TransparentForMouseEvents);
            t->setStyleSheet(QStringLiteral("background: transparent; color: %1; font-size: 14px; font-weight: 700;").arg(tp.text.name()));
            QLabel *inf = nqLabel(card->isEnabled() ? c.info : i18n("Abra uma página para usar."), "nqSmall", card, true);
            inf->setAttribute(Qt::WA_TransparentForMouseEvents);
            inf->setStyleSheet(QStringLiteral("background: transparent; color: %1; font-size: 12px;").arg(tp.textMuted.name()));
            tx->addStretch(1); // título e descrição juntos, no meio do cartão
            tx->addWidget(t);
            tx->addWidget(inf);
            tx->addStretch(1);
            cl->addLayout(tx, 1);
            const std::function<void()> run = c.run;
            const std::function<QString()> live = c.liveTitle;
            const std::function<bool()> liveChk = c.liveChecked;
            QPointer<QLabel> titleGuard(t);
            QPointer<QPushButton> cardGuard(card);
            QObject::connect(card, &QPushButton::clicked, d, [d, mwGuard, run, live, liveChk, titleGuard, cardGuard]() {
                if (live || liveChk) {
                    run();
                    if (live && titleGuard) titleGuard->setText(live());
                    if (liveChk && cardGuard) {
                        QSignalBlocker b(cardGuard.data());
                        cardGuard->setChecked(liveChk());
                    }
                    return;
                }
                d->accept();
                QTimer::singleShot(180, mwGuard.data(), [run]() { run(); });
            });
            // cartão sozinho na última linha ocupa a largura toda
            const bool lastAlone = (i == cards.size() - 1) && (cards.size() % 2 == 1);
            grid->addWidget(card, i / 2, lastAlone ? 0 : i % 2, 1, lastAlone ? 2 : 1);
            ++i;
        }
        grid->setColumnStretch(0, 1);
        grid->setColumnStretch(1, 1);
        hl->addLayout(grid);
    };

    // ==================== ABA 1: QUADRINHOS E MANGÁ ====================
    {
        QVBoxLayout *hl = makeTabPage();
        const std::function<bool()> bucketOn = []() {
            return KSharedConfig::openConfig()->group("Nanquim").readEntry("comicBucketMode", false);
        };
        const std::function<QString()> bucketTitle = [bucketOn]() {
            return bucketOn() ? i18n("Lata: modo quadrinho · LIGADO")
                              : i18n("Lata: modo quadrinho · desligado");
        };
        addSection(hl, i18n("Mangá"), {
            {Svg::FIX_LINE, i18n("Camada de traço"), i18n("Guarda cada linha. Dá para apagar até o cruzamento, puxar, engrossar e ligar depois."), true,
             [mwGuard]() { if (mwGuard) newLineLayer(mwGuard); }},
            {Svg::TONE, i18n("Retícula"), i18n("Pontos, linhas, grade ou ruído que acompanham o cinza."), true,
             [mwGuard]() { if (mwGuard) showScreentoneSheet(mwGuard); }},
            {Svg::SPEED, i18n("Linhas de velocidade e foco"), i18n("Entram na página num toque e continuam ajustáveis."), true,
             [mwGuard]() { if (mwGuard) showSpeedlinesSheet(mwGuard); }},
            {Svg::EXTRACT, i18n("Extrair linha"), i18n("Mostra a foto ou o rascunho da camada como traço de nanquim."), true,
             [mwGuard]() { if (mwGuard) showExtractLineSheet(mwGuard); }},
            {Svg::OUTLINE, i18n("Contorno na camada"), i18n("Acompanha o que você desenhar na camada."), true,
             [mwGuard]() { if (mwGuard) showLayerOutlineSheet(mwGuard); }},
            {Svg::DRAFT, i18n("Rascunho azul"), i18n("A camada aparece em azul claro. Outro toque traz as cores de volta."), true,
             [mwGuard]() { if (mwGuard) toggleBlueDraft(mwGuard); }},
            {Svg::BUCKET, bucketTitle(), i18n("A lata de tinta cobre lacunas e passa um pouco da linha."), true,
             [mwGuard]() { if (mwGuard) toggleComicBucketPreset(mwGuard); }, bucketTitle, bucketOn},
        });
        addSection(hl, i18n("Quadrinhos, Cenários e Referência"), {
            {Svg::CUBE_3D, i18n("Cenário 3D (Perspectiva)"),
             i18n("Rua, sala ou escada em 3D. Entra na página em cinza e muda enquanto você desenha."), true,
             [mwGuard]() { if (mwGuard) showScene3dSheet(mwGuard); }},
            {Svg::HUB, i18n("Estúdio 3D (Corpo e Rosto)"),
             i18n("Corpo e rosto para posar, com câmera, lente e luz. O modelo entra na página e muda enquanto você desenha."), true,
             [mwGuard]() { if (mwGuard) showModel3dStudioSheet(mwGuard); }},
            {Svg::REFERENCE, i18n("Janela de Referência (Sub View)"),
             i18n("Janela flutuante com álbum de imagens, conta-gotas direto, espelho e modo P&B."), true,
             [mwGuard]() { if (mwGuard) toggleSubView(mwGuard); }},
            {Svg::RULER, i18n("Régua de Ação e Formas (trava reta)"),
             i18n("Trava o seu pincel em linhas paralelas, foco radial, círculo ou elipse mantendo a pressão da S Pen."), true,
             [mwGuard]() { if (mwGuard) toggleActionRuler(mwGuard); }},
            {Svg::PANELS, i18n("Requadros"), i18n("Organiza a página em 9 arranjos de quadros."), true,
             [mwGuard]() { if (mwGuard) showComicsSheet(mwGuard, 0); }},
            {Svg::BALLOON, i18n("Balões com texto"), i18n("Balão pronto, já com a fala. Para desenhar à mão, use o botão Balão do topo."), true,
             [mwGuard]() { if (mwGuard) showComicsSheet(mwGuard, 1); }},
            {Svg::TYPE, i18n("Onomatopeias (SFX)"), i18n("Letras afiadas que você pode girar, aumentar e corrigir depois."), true,
             [mwGuard]() { if (mwGuard) showOnomatopoeiaSheet(mwGuard); }},
        });
        addSection(hl, i18n("Webtoon"), {
            {Svg::PHONE, i18n("Prévia de celular"), i18n("Veja a tira como no celular (9:19,5), com marcas de corte."), true,
             [mwGuard]() { if (mwGuard) showWebtoonToolsSheet(mwGuard, 0); }},
            {Svg::SLICE, i18n("Fatiar e nova tira"), i18n("Corta a página em fatias de 800 × 1280 px ou cria uma tira vertical."), true,
             [mwGuard]() { if (mwGuard) showWebtoonToolsSheet(mwGuard, 1); }},
        });
        hl->addStretch(1);
    }

    // ==================== ABA 2: RÉGUAS E GRADE ====================
    {
        QVBoxLayout *hl = makeTabPage();
        auto makeToggleCard = [&](const char *icon, const QString &label, const QString &info, const char *actName) -> HubCard {
            const QString id = QLatin1String(actName);
            auto isOn = [mwGuard, id]() -> bool {
                QAction *a = mwGuard ? act(mwGuard, id.toUtf8().constData()) : nullptr;
                return a && a->isChecked();
            };
            auto liveLbl = [label, isOn]() -> QString {
                return isOn() ? i18n("%1 — ligado", label) : i18n("%1 — desligado", label);
            };
            return HubCard{
                icon, liveLbl(), info, true,
                [mwGuard, id]() {
                    if (!mwGuard) return;
                    if (QAction *a = act(mwGuard, id.toUtf8().constData())) a->trigger();
                },
                liveLbl, isOn
            };
        };

        QVector<HubCard> rulerCards;
        rulerCards << HubCard{
            Svg::CUBE_3D, i18n("Cenário 3D e horizonte"),
            i18n("Gire blocos 3D com lente de mangá e veja pontos de fuga ao vivo."), true,
            [mwGuard]() { if (mwGuard) showScene3dSheet(mwGuard); }
        };
        if (act(mw, "KisAssistantTool")) {
            rulerCards << HubCard{
                Svg::RULER, i18n("Editar réguas (Perspectiva / Paralela)"),
                i18n("Ativa a ferramenta de assistentes e abre as opções para escolher o tipo de régua."), true,
                [mwGuard]() {
                    if (!mwGuard) return;
                    if (QAction *a = act(mwGuard, "KisAssistantTool")) a->trigger();
                    if (QDockWidget *opts = findDock(mwGuard, {QStringLiteral("sharedtooldocker")})) {
                        if (!panelOpen(mwGuard, opts)) togglePanelFrom(mwGuard, opts, nullptr);
                    }
                    showToast(mwGuard, i18n("Escolha a régua nas opções da ferramenta"));
                }
            };
        }
        rulerCards << makeToggleCard(Svg::MAGNET, i18n("Ímã nas réguas"), i18n("O traço gruda automaticamente nas réguas ativas."), "toggle_assistant");
        rulerCards << makeToggleCard(Svg::RULER, i18n("Mostrar réguas"), i18n("Exibe ou oculta as réguas desenhadas na página."), "view_toggle_painting_assistants");
        rulerCards << makeToggleCard(Svg::OPTIONS, i18n("Prévia das réguas"), i18n("Mostra a linha guia seguindo a ponta da caneta."), "view_toggle_assistant_previews");
        addSection(hl, i18n("Réguas e perspectiva"), rulerCards);

        QVector<HubCard> gridCards;
        gridCards << makeToggleCard(Svg::PANELS, i18n("Grade da página"), i18n("Mostra ou esconde a grade auxiliar."), "view_grid");
        gridCards << makeToggleCard(Svg::MAGNET, i18n("Ímã na grade"), i18n("Alinha os traços e formas na grade."), "view_snap_to_grid");
        if (act(mw, "KritaShape/KisToolMeasure")) {
            gridCards << HubCard{
                Svg::RULER, i18n("Medir distância"), i18n("Mede distâncias e ângulos diretamente na página."), true,
                [mwGuard]() {
                    if (mwGuard) {
                        if (QAction *a = act(mwGuard, "KritaShape/KisToolMeasure")) a->trigger();
                    }
                }
            };
        }
        addSection(hl, i18n("Grade e medida"), gridCards);
        hl->addStretch(1);
    }

    // ==================== ABA 3: UTILIDADES E PINCÉIS ====================
    {
        QVBoxLayout *hl = makeTabPage();
        addSection(hl, i18n("Página e imagem"), {
            {Svg::INSERT_IMAGE, i18n("Inserir imagem como camada"), i18n("Importa uma foto ou referência direto como camada nova."), true,
             [mwGuard]() { if (mwGuard) insertImageAsLayer(mwGuard); }},
            {Svg::REFERENCE, i18n("Imagem de referência"), i18n("Coloca referências soltas ao lado ou sobre a página."), true,
             [mwGuard]() {
                 if (!mwGuard) return;
                 if (QAction *ref = act(mwGuard, "ToolReferenceImages")) ref->trigger();
                 if (QDockWidget *opts = findDock(mwGuard, {QStringLiteral("sharedtooldocker")})) {
                     if (!panelOpen(mwGuard, opts)) togglePanelFrom(mwGuard, opts, nullptr);
                 }
             }},
            {Svg::EXPORT, i18n("Exportar página e time-lapse"), i18n("Salva PNG, JPG, PDF do capítulo ou vídeo do processo."), true,
             [mwGuard]() { if (mwGuard) showExport(mwGuard); }},
        });
        addSection(hl, i18n("Pincéis e configurações"), {
            {Svg::NIB, i18n("Ajustes do pincel e estabilizador"), i18n("Calibra estabilizador, pressão e suavização ao vivo."), true,
             [mwGuard]() { if (mwGuard) showBrushSettings(mwGuard); }},
            {Svg::IMPORT, i18n("Importar pincéis"), i18n("Abre arquivos .sut do Clip Studio, .kpp, .bundle ou .zip."), false,
             [mwGuard]() { if (mwGuard) importBrushFiles(mwGuard); }},
            {Svg::BOOK, i18n("Catálogo da comunidade"), i18n("Baixe pincéis e pacotes prontos, ou cole um link."), false,
             [mwGuard]() { if (mwGuard) showCommunityCatalogSheet(mwGuard); }},
            {Svg::SETTINGS, i18n("Configurações e Personalização"), i18n("Caneta, interface, cores do tema, retícula e desempenho."), false,
             [mwGuard]() { if (mwGuard) showSettings(mwGuard); }},
        });
        hl->addStretch(1);
    }

    QObject::connect(tabs, &QButtonGroup::idClicked, d, [stack](int id) {
        stack->setCurrentIndex(id);
    });

    d->open();
}

// ---------------------------------------------------------------------------
// Recursos de Mangá (patch 0120): menu rápido de Réguas + Ímã, gerador de
// Retícula recortada pela seleção e extração de linha de camada/foto.
// ---------------------------------------------------------------------------
void populateRulersMenu(KisMainWindow *mw, QMenu *menu, QWidget *anchor)
{
    if (!mw || !menu) return;
    menu->clear();
    QPointer<KisMainWindow> mwGuard(mw);
    QPointer<QWidget> anchorGuard(anchor);

    if (!menu->property("nanquimNoHub").toBool()) {
        QAction *hubAct = menu->addAction(designIcon(Svg::HUB, 18), i18n("Central de Quadrinhos…"));
        QObject::connect(hubAct, &QAction::triggered, mw, [mwGuard]() {
            if (mwGuard) showComicHubSheet(mwGuard);
        });
        menu->addSeparator();
    }
    if (QAction *assistant = act(mw, "KisAssistantTool")) {
        QAction *editRulers = menu->addAction(designIcon(Svg::RULER, 18),
                                              i18n("Editar réguas (Perspectiva / Paralela)"));
        QObject::connect(editRulers, &QAction::triggered, mw, [mwGuard, assistant, anchorGuard]() {
            if (!mwGuard) return;
            assistant->trigger();
            if (QDockWidget *opts = findDock(mwGuard, {QStringLiteral("sharedtooldocker")})) {
                if (!panelOpen(mwGuard, opts)) {
                    togglePanelFrom(mwGuard, opts, anchorGuard);
                }
            }
            showToast(mwGuard, i18n("Escolha a régua nas opções ao lado"));
        });
    }
    for (const char *name : {"toggle_assistant", "view_toggle_painting_assistants",
                             "view_toggle_assistant_previews", "KritaShape/KisToolMeasure",
                             "view_grid", "view_snap_to_grid"}) {
        if (QAction *a = act(mw, name)) {
            menu->addAction(a);
        }
    }
    menu->addSeparator();
    QAction *scene3dAct = menu->addAction(designIcon(Svg::CUBE_3D, 18), i18n("Cenário 3D (Perspectiva)…"));
    QObject::connect(scene3dAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) showScene3dSheet(mwGuard);
    });
    QAction *model3dAct = menu->addAction(designIcon(Svg::HUB, 18), i18n("Estúdio 3D (Corpo e Rosto)…"));
    QObject::connect(model3dAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) showModel3dStudioSheet(mwGuard);
    });
    QAction *subViewAct = menu->addAction(designIcon(Svg::REFERENCE, 18), i18n("Janela de Referência (Sub View)"));
    QObject::connect(subViewAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) toggleSubView(mwGuard);
    });
    QAction *actionRulerAct = menu->addAction(designIcon(Svg::RULER, 18), i18n("Régua de Ação e Formas (trava reta)"));
    QObject::connect(actionRulerAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) toggleActionRuler(mwGuard);
    });
    QAction *toneAct = menu->addAction(designIcon(Svg::TONE, 18), i18n("Aplicar retícula…"));
    QObject::connect(toneAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) showScreentoneSheet(mwGuard);
    });
    QAction *lineAct = menu->addAction(designIcon(Svg::FIX_LINE, 18), i18n("Nova camada de traço"));
    QObject::connect(lineAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) newLineLayer(mwGuard);
    });
    QAction *speedAct = menu->addAction(designIcon(Svg::SPEED, 18), i18n("Linhas de velocidade e foco"));
    QObject::connect(speedAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) showSpeedlinesSheet(mwGuard);
    });
    QAction *outlineAct = menu->addAction(designIcon(Svg::OUTLINE, 18), i18n("Contorno na camada"));
    QObject::connect(outlineAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) showLayerOutlineSheet(mwGuard);
    });
    QAction *blueDraftAct = menu->addAction(designIcon(Svg::DRAFT, 18), i18n("Rascunho azul"));
    QObject::connect(blueDraftAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) toggleBlueDraft(mwGuard);
    });
    QAction *extractAct = menu->addAction(designIcon(Svg::EXTRACT, 18), i18n("Extrair linha da camada"));
    QObject::connect(extractAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) showExtractLineSheet(mwGuard);
    });
    QAction *bucketAct = menu->addAction(designIcon(Svg::BUCKET, 18), i18n("Lata de tinta: Modo Quadrinho"));
    bucketAct->setCheckable(true);
    bucketAct->setChecked(KSharedConfig::openConfig()->group("Nanquim").readEntry("comicBucketMode", false));
    QObject::connect(bucketAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) toggleComicBucketPreset(mwGuard);
    });
    QAction *panelsAct = menu->addAction(designIcon(Svg::PANELS, 18), i18n("Criar requadros e balões…"));
    QObject::connect(panelsAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) showComicsSheet(mwGuard, 0);
    });
    menu->addSeparator();
    QAction *webtoonAct = menu->addAction(designIcon(Svg::PHONE, 18), i18n("Kit Webtoon (Prévia e Fatiar)…"));
    QObject::connect(webtoonAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) showWebtoonToolsSheet(mwGuard, 0);
    });
    QAction *catalogAct = menu->addAction(designIcon(Svg::IMPORT, 18), i18n("Catálogo da comunidade…"));
    QObject::connect(catalogAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) showCommunityCatalogSheet(mwGuard);
    });
}
