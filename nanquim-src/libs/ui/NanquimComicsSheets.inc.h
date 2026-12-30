/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

void showOnomatopoeiaSheet(KisMainWindow *mw);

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
        b->setFixedSize(116, 128);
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
        icon->setPixmap(balloonKindIcon(i));
        icon->setAlignment(Qt::AlignCenter);
        icon->setAttribute(Qt::WA_TransparentForMouseEvents);
        QLabel *name = nqLabel(kindNames[i], "nqSmall", b);
        name->setAlignment(Qt::AlignCenter);
        name->setAttribute(Qt::WA_TransparentForMouseEvents);
        kl->addWidget(icon, 1);
        kl->addWidget(name);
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

    const QString secStyle = QStringLiteral("color: %1; font-size: 13px; font-weight: 700; background: transparent;")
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
            cl->addWidget(ic, 0, Qt::AlignTop);
            QVBoxLayout *tx = new QVBoxLayout();
            tx->setSpacing(2);
            QLabel *t = nqLabel(c.title, "nqItem", card, true);
            t->setAttribute(Qt::WA_TransparentForMouseEvents);
            t->setStyleSheet(QStringLiteral("background: transparent; color: %1; font-size: 14px; font-weight: 700;").arg(tp.text.name()));
            QLabel *inf = nqLabel(card->isEnabled() ? c.info : i18n("Abra uma página para usar."), "nqSmall", card, true);
            inf->setAttribute(Qt::WA_TransparentForMouseEvents);
            inf->setStyleSheet(QStringLiteral("background: transparent; color: %1; font-size: 12px;").arg(tp.textMuted.name()));
            tx->addWidget(t);
            tx->addWidget(inf);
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
            {Svg::TONE, i18n("Retícula"), i18n("Pontos, linhas ou grade, recortados pela seleção."), true,
             [mwGuard]() { if (mwGuard) showScreentoneSheet(mwGuard); }},
            {Svg::SPEED, i18n("Linhas de velocidade e foco"), i18n("Gera as linhas de ação e de concentração."), true,
             [mwGuard]() { if (mwGuard) showSpeedlinesSheet(mwGuard); }},
            {Svg::EXTRACT, i18n("Extrair linha"), i18n("Tira a arte-final de uma foto ou rascunho, numa camada nova."), true,
             [mwGuard]() { if (mwGuard) showExtractLineSheet(mwGuard); }},
            {Svg::OUTLINE, i18n("Contorno na camada"), i18n("Cria um contorno ao redor do que está na camada."), true,
             [mwGuard]() { if (mwGuard) showLayerOutlineSheet(mwGuard); }},
            {Svg::DRAFT, i18n("Rascunho azul"), i18n("Passa a camada para azul claro em 1 toque."), true,
             [mwGuard]() { if (mwGuard) applyBlueDraftLayer(mwGuard); }},
            {Svg::BUCKET, bucketTitle(), i18n("A lata de tinta cobre lacunas e passa um pouco da linha."), true,
             [mwGuard]() { if (mwGuard) toggleComicBucketPreset(mwGuard); }, bucketTitle, bucketOn},
        });
        addSection(hl, i18n("Quadrinhos, Cenários e Referência"), {
            {Svg::CUBE_3D, i18n("Cenário 3D (Perspectiva)"),
             i18n("Monte quarto, rua ou escada em 3D com linha do horizonte e aplique como rascunho azul."), true,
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
            {Svg::TYPE, i18n("Onomatopeias (SFX)"), i18n("Letras afiadas com contorno duplo, halo e perspectiva."), true,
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
    QAction *speedAct = menu->addAction(designIcon(Svg::SPEED, 18), i18n("Linhas de velocidade e foco…"));
    QObject::connect(speedAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) showSpeedlinesSheet(mwGuard);
    });
    QAction *outlineAct = menu->addAction(designIcon(Svg::OUTLINE, 18), i18n("Contorno na camada…"));
    QObject::connect(outlineAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) showLayerOutlineSheet(mwGuard);
    });
    QAction *blueDraftAct = menu->addAction(designIcon(Svg::DRAFT, 18), i18n("Rascunho azul (1 toque)"));
    QObject::connect(blueDraftAct, &QAction::triggered, mw, [mwGuard]() {
        if (mwGuard) applyBlueDraftLayer(mwGuard);
    });
    QAction *extractAct = menu->addAction(designIcon(Svg::EXTRACT, 18), i18n("Extrair linha da camada…"));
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

// Gera retícula anti-aliased alinhada às coordenadas da página (sem moiré)
// pattern: 0 = Pontos, 1 = Linhas (hachura), 2 = Grade (hachura cruzada), 3 = Ruído (areia)
// Se graySource não for nulo (mesmo tamanho de size), converte os tons de cinza pintados
// na camada em retícula proporcional à escuridão de cada pixel (igual ao Tone do Clip Studio).
QImage renderScreentoneImage(const QSize &size, const QPoint &origin, int pattern,
                             qreal density, qreal stepPx, qreal angleDeg, const QColor &ink,
                             const QImage &graySource = QImage())
{
    QImage img(size, QImage::Format_ARGB32);
    if (img.isNull()) return img;
    const bool useGray = !graySource.isNull() && graySource.size() == size;
    const QImage grayIn = useGray
            ? ((graySource.format() == QImage::Format_ARGB32) ? graySource : graySource.convertToFormat(QImage::Format_ARGB32))
            : QImage();
    const qreal clampedDensity = qBound(0.03, density, 0.90);
    const qreal step = qMax(2.5, stepPx);
    const qreal invStep = 1.0 / step;
    const qreal rad = angleDeg * (M_PI / 180.0);
    const qreal cosA = std::cos(rad) * invStep;
    const qreal sinA = std::sin(rad) * invStep;
    const qreal aa = qMax(0.08, invStep * 0.65);

    const qreal baseDotR = std::sqrt(clampedDensity / M_PI);
    const qreal baseLineHalf = clampedDensity * 0.5;
    const qreal baseGridHalf = (1.0 - std::sqrt(qMax(0.0, 1.0 - clampedDensity))) * 0.5;

    const int rC = ink.red();
    const int gC = ink.green();
    const int bC = ink.blue();
    const int w = size.width();
    const int h = size.height();
    const qreal ox = origin.x();
    const qreal oy = origin.y();
    const int noiseCell = qMax(1, qRound(step * 0.25));

    for (int y = 0; y < h; ++y) {
        QRgb *row = reinterpret_cast<QRgb*>(img.scanLine(y));
        const QRgb *srcRow = useGray ? reinterpret_cast<const QRgb*>(grayIn.constScanLine(y)) : nullptr;
        const qreal py = oy + y;
        const int ny = (origin.y() + y) / noiseCell;
        qreal fu = ox * cosA + py * sinA;
        qreal fv = -ox * sinA + py * cosA;
        for (int x = 0; x < w; ++x) {
            qreal d = clampedDensity;
            if (srcRow) {
                const QRgb sp = srcRow[x];
                const int sa = qAlpha(sp);
                if (sa < 8) {
                    row[x] = 0;
                    fu += cosA;
                    fv -= sinA;
                    continue;
                }
                const qreal lum = (0.299 * qRed(sp) + 0.587 * qGreen(sp) + 0.114 * qBlue(sp)) / 255.0;
                const qreal darkness = (1.0 - lum) * (sa / 255.0);
                // Escala pela intensidade de escuridão (permite usar o slider como multiplicador suave)
                d = qBound(0.0, darkness * (0.55 + clampedDensity * 1.15), 0.94);
                if (d < 0.025) {
                    row[x] = 0;
                    fu += cosA;
                    fv -= sinA;
                    continue;
                }
            }
            int alpha = 0;
            if (pattern == 3) {
                // Retícula Ruído / Areia determinística alinhada à página
                const int nx = (origin.x() + x) / noiseCell;
                quint32 hash = quint32(nx) * 374761393u + quint32(ny) * 668265263u;
                hash = (hash ^ (hash >> 13)) * 1274126177u;
                hash ^= (hash >> 16);
                const qreal rv = (hash & 0xFFFFu) / 65535.0;
                if (rv < d) alpha = 255;
            } else {
                const qreal du = fu - std::floor(fu) - 0.5;
                const qreal dv = fv - std::floor(fv) - 0.5;
                qreal dist = 0.0;
                qreal thresh = 0.0;
                if (pattern == 0) {
                    dist = std::sqrt(du * du + dv * dv);
                    thresh = srcRow ? std::sqrt(d / M_PI) : baseDotR;
                } else if (pattern == 1) {
                    dist = std::fabs(dv);
                    thresh = srcRow ? (d * 0.5) : baseLineHalf;
                } else {
                    dist = qMin(std::fabs(du), std::fabs(dv));
                    thresh = srcRow ? ((1.0 - std::sqrt(qMax(0.0, 1.0 - d))) * 0.5) : baseGridHalf;
                }
                const qreal cov = qBound(0.0, (thresh - dist) / aa + 0.5, 1.0);
                alpha = qRound(cov * 255.0);
            }
            row[x] = alpha > 0 ? qRgba(rC, gC, bC, alpha) : 0;
            fu += cosA;
            fv -= sinA;
        }
    }
    return img;
}

void showScreentoneSheet(KisMainWindow *mw)
{
    if (!mw) return;
    KisView *view = mw->activeView();
    KisViewManager *vm = mw->viewManager();
    if (!view || !view->image() || !vm) return;
    KisImageSP image = view->image();

    KisSelectionSP sel = vm->selection();
    if (!sel) sel = image->globalSelection();
    QRect selRect;
    if (sel) selRect = sel->selectedExactRect().intersected(image->bounds());
    const bool hasSel = !selRect.isEmpty();

    QDialog *d = makeSheet(mw, 580);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addLayout(sheetHeader(d, i18n("Mangá"),
                                hasSel ? i18n("Retícula na seleção") : i18n("Retícula na página")));

    QHBoxLayout *body = new QHBoxLayout();
    body->setSpacing(18);

    // Prévia ao vivo sobre papel creme
    QLabel *preview = new QLabel(d);
    preview->setFixedSize(172, 172);
    preview->setAlignment(Qt::AlignCenter);
    preview->setStyleSheet(QStringLiteral("background: %1; border: 1px solid %2; border-radius: 14px;")
                               .arg(NanquimTheme::palette().paper.name(), NanquimTheme::palette().border2.name()));
    body->addWidget(preview, 0, Qt::AlignTop);

    QVBoxLayout *controls = new QVBoxLayout();
    controls->setSpacing(9);

    controls->addWidget(nqLabel(i18n("Origem"), "nqSmall", d));
    QButtonGroup *srcGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, srcGroup, {i18n("Tom uniforme"), i18n("Cinza da camada")}, 0));

    controls->addWidget(nqLabel(i18n("Padrão"), "nqSmall", d));
    QButtonGroup *patGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, patGroup, {i18n("Pontos"), i18n("Linhas"), i18n("Grade"), i18n("Ruído")}, 0));

    QHBoxLayout *densHead = new QHBoxLayout();
    QLabel *densLbl = nqLabel(i18n("Densidade"), "nqSmall", d);
    densHead->addWidget(densLbl);
    densHead->addStretch(1);
    QLabel *densVal = nqLabel(QStringLiteral("25%"), "nqItem", d);
    densHead->addWidget(densVal);
    controls->addLayout(densHead);

    QSlider *densSlider = new QSlider(Qt::Horizontal, d);
    densSlider->setRange(5, 80);
    densSlider->setValue(25);
    densSlider->setFocusPolicy(Qt::NoFocus);
    controls->addWidget(densSlider);

    controls->addWidget(nqLabel(i18n("Frequência (LPI)"), "nqSmall", d));
    const QList<int> lpiList = {45, 60, 75, 85};
    QButtonGroup *lpiGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, lpiGroup, {QStringLiteral("45"), QStringLiteral("60"),
                                              QStringLiteral("75"), QStringLiteral("85")}, 1));

    controls->addWidget(nqLabel(i18n("Ângulo"), "nqSmall", d));
    const QList<int> angleList = {45, 0, 30, 60, 90};
    QButtonGroup *angleGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, angleGroup, {QStringLiteral("45°"), QStringLiteral("0°"),
                                                QStringLiteral("30°"), QStringLiteral("60°"),
                                                QStringLiteral("90°")}, 0));

    controls->addWidget(nqLabel(i18n("Cor"), "nqSmall", d));
    QButtonGroup *colorGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, colorGroup, {i18n("Nanquim (preto)"), i18n("Cor atual")}, 0));

    body->addLayout(controls, 1);
    root->addLayout(body);
    root->addWidget(nqDivider(d));

    QLabel *hintLbl = nqLabel(hasSel
                              ? i18n("Cria uma nova camada recortada pela seleção.")
                              : i18n("Sem seleção ativa: aplica na página inteira."), "nqSmall", d, true);
    root->addWidget(hintLbl);
    QHBoxLayout *foot = new QHBoxLayout();
    foot->setSpacing(10);
    foot->addStretch(1);
    QPushButton *cancelBtn = nqButton(i18n("Cancelar"), d, "nqGhost");
    QPushButton *applyBtn = nqButton(i18n("Aplicar retícula"), d, "nqPrimary");
    QObject::connect(cancelBtn, &QPushButton::clicked, d, &QDialog::reject);
    foot->addWidget(cancelBtn);
    foot->addWidget(applyBtn);
    root->addLayout(foot);

    const QColor fgColor = vm->canvasResourceProvider()
            ? vm->canvasResourceProvider()->fgColor().toQColor()
            : QColor(0x14, 0x14, 0x14);

    // Miniatura de gradiente para mostrar a conversão de cinza na prévia
    QImage sampleGray(QSize(156, 156), QImage::Format_ARGB32);
    for (int y = 0; y < 156; ++y) {
        QRgb *r = reinterpret_cast<QRgb*>(sampleGray.scanLine(y));
        for (int x = 0; x < 156; ++x) {
            const int g = qBound(20, int(25 + (x / 155.0) * 215.0), 245);
            r[x] = qRgba(g, g, g, 255);
        }
    }

    auto refreshPreview = [preview, srcGroup, patGroup, densSlider, densLbl, densVal, hintLbl, hasSel,
                           lpiGroup, lpiList, angleGroup, angleList, colorGroup, fgColor, sampleGray]() {
        const bool fromGray = srcGroup->checkedId() == 1;
        const int pat = qMax(0, patGroup->checkedId());
        const int pct = densSlider->value();
        densLbl->setText(fromGray ? i18n("Força do tom") : i18n("Densidade"));
        densVal->setText(QStringLiteral("%1%").arg(pct));
        hintLbl->setText(fromGray
                         ? i18n("Converte os tons de cinza pintados na camada atual em retícula (nova camada).")
                         : (hasSel ? i18n("Cria uma nova camada recortada pela seleção.")
                                   : i18n("Sem seleção ativa: aplica na página inteira.")));
        const int lpi = lpiList.value(qMax(0, lpiGroup->checkedId()), 60);
        const int ang = angleList.value(qMax(0, angleGroup->checkedId()), 45);
        const QColor ink = colorGroup->checkedId() == 1 ? fgColor : QColor(0x14, 0x14, 0x14);
        const qreal previewStep = qBound(4.0, 540.0 / qMax(20, lpi), 14.0);
        QImage tone = renderScreentoneImage(QSize(156, 156), QPoint(0, 0), pat, pct / 100.0,
                                            previewStep, ang, ink, fromGray ? sampleGray : QImage());
        QImage composed(QSize(156, 156), QImage::Format_ARGB32);
        composed.fill(QColor(0xf3, 0xee, 0xe3));
        QPainter p(&composed);
        p.drawImage(0, 0, tone);
        p.end();
        preview->setPixmap(QPixmap::fromImage(composed));
    };

    QObject::connect(srcGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(patGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(lpiGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(angleGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(colorGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(densSlider, &QSlider::valueChanged, d, [refreshPreview](int) { refreshPreview(); });
    refreshPreview();

    QPointer<KisMainWindow> mwGuard(mw);
    QObject::connect(applyBtn, &QPushButton::clicked, d, [=]() {
        const bool fromGray = srcGroup->checkedId() == 1;
        const int pat = qMax(0, patGroup->checkedId());
        const int pct = densSlider->value();
        const int lpi = lpiList.value(qMax(0, lpiGroup->checkedId()), 60);
        const int ang = angleList.value(qMax(0, angleGroup->checkedId()), 45);
        const QColor ink = colorGroup->checkedId() == 1 ? fgColor : QColor(0x14, 0x14, 0x14);
        d->accept();

        if (!mwGuard) return;
        KisView *v = mwGuard->activeView();
        KisViewManager *m = mwGuard->viewManager();
        if (!v || !v->image() || !m) return;
        KisImageSP imgSp = v->image();

        KisSelectionSP activeSel = m->selection();
        if (!activeSel) activeSel = imgSp->globalSelection();
        QRect target = imgSp->bounds();
        bool clipped = false;
        if (activeSel) {
            const QRect sr = activeSel->selectedExactRect().intersected(imgSp->bounds());
            if (!sr.isEmpty()) {
                target = sr;
                clipped = true;
            }
        }
        if (target.isEmpty()) return;

        QImage grayImg;
        if (fromGray) {
            KisNodeSP active = m->activeNode();
            KisPaintDeviceSP srcDev = (active && active->paintDevice())
                    ? active->paintDevice()
                    : imgSp->projection();
            if (!clipped && srcDev) {
                const QRect exact = srcDev->exactBounds().intersected(imgSp->bounds());
                if (!exact.isEmpty()) target = exact;
            }
            if (srcDev) {
                grayImg = srcDev->convertToQImage(nullptr, target.x(), target.y(), target.width(), target.height());
            }
        }

        const qreal dpi = qMax(72.0, imgSp->xRes() * 72.0);
        const qreal stepPx = qMax(3.0, dpi / qMax(10, lpi));
        const QImage tone = renderScreentoneImage(target.size(), target.topLeft(), pat,
                                                  pct / 100.0, stepPx, ang, ink, grayImg);
        if (tone.isNull()) return;

        const QString name = fromGray
                ? i18n("Retícula (cinza) · %1 LPI", lpi)
                : i18n("Retícula · %1% · %2 LPI", pct, lpi);
        KisPaintLayerSP layer = new KisPaintLayer(imgSp, name, OPACITY_OPAQUE_U8);
        if (clipped) {
            KisPaintDeviceSP tmp = new KisPaintDevice(imgSp->colorSpace());
            tmp->convertFromQImage(tone, nullptr, target.x(), target.y());
            KisPainter painter(layer->paintDevice(), activeSel);
            painter.bitBlt(target.x(), target.y(), tmp, target.x(), target.y(), target.width(), target.height());
            painter.end();
        } else {
            layer->paintDevice()->convertFromQImage(tone, nullptr, target.x(), target.y());
        }

        KisNodeSP active = m->activeNode();
        KisNodeSP parent = (active && active->parent()) ? active->parent() : KisNodeSP(imgSp->root());
        KisNodeSP above = (active && active->parent()) ? active : parent->lastChild();
        KisNodeCommandsAdapter adapter(m);
        adapter.addNode(layer, parent, above);
        showToast(mwGuard, fromGray
                  ? i18n("Cinza convertido em retícula · %1 LPI", lpi)
                  : i18n("Retícula aplicada · %1% · %2 LPI", pct, lpi));
    });
    d->open();
}

// Extrai contornos limpos (Sobel + preservação opcional de traços escuros) com fundo transparente
QImage extractLineImage(const QImage &src, int sensitivity, int cleanup, bool keepDark)
{
    if (src.isNull() || src.width() < 2 || src.height() < 2) return QImage();
    const QImage in = (src.format() == QImage::Format_ARGB32) ? src : src.convertToFormat(QImage::Format_ARGB32);
    const int w = in.width();
    const int h = in.height();

    QVector<quint8> lum(w * h, 255);
    QVector<quint8> alphaMask(w * h, 0);
    for (int y = 0; y < h; ++y) {
        const QRgb *row = reinterpret_cast<const QRgb*>(in.constScanLine(y));
        const int off = y * w;
        for (int x = 0; x < w; ++x) {
            const QRgb px = row[x];
            const int a = qAlpha(px);
            alphaMask[off + x] = static_cast<quint8>(a);
            if (a == 0) {
                lum[off + x] = 255;
            } else {
                const int g = (qRed(px) * 77 + qGreen(px) * 150 + qBlue(px) * 29) >> 8;
                // compõe sobre papel branco para evitar borda falsa no recorte da transparência
                lum[off + x] = static_cast<quint8>((g * a + 255 * (255 - a)) / 255);
            }
        }
    }

    QImage out(w, h, QImage::Format_ARGB32);
    out.fill(0);
    const qreal gain = 0.25 + (sensitivity / 100.0) * 1.85;
    const int floorCut = qRound(cleanup * 1.45);
    const int darkCut = qBound(20, 145 - cleanup, 145);

    for (int y = 1; y < h - 1; ++y) {
        QRgb *dst = reinterpret_cast<QRgb*>(out.scanLine(y));
        const int r0 = (y - 1) * w;
        const int r1 = y * w;
        const int r2 = (y + 1) * w;
        for (int x = 1; x < w - 1; ++x) {
            const int a = alphaMask[r1 + x];
            if (a < 8) continue;
            const int tl = lum[r0 + x - 1], tc = lum[r0 + x], tr = lum[r0 + x + 1];
            const int ml = lum[r1 + x - 1], mc = lum[r1 + x], mr = lum[r1 + x + 1];
            const int bl = lum[r2 + x - 1], bc = lum[r2 + x], br = lum[r2 + x + 1];

            const int gx = -tl + tr - 2 * ml + 2 * mr - bl + br;
            const int gy = -tl - 2 * tc - tr + bl + 2 * bc + br;
            const int mag = qRound((std::abs(gx) + std::abs(gy)) * 0.25 * gain);

            int ink = 0;
            if (mag > floorCut) {
                ink = qBound(0, qRound((mag - floorCut) * 2.2), 255);
            }
            if (keepDark && mc < darkCut) {
                const int darkInk = qBound(0, qRound((darkCut - mc) * (255.0 / qMax(1, darkCut)) * 1.35), 255);
                if (darkInk > ink) ink = darkInk;
            }
            ink = (ink * a) / 255;
            if (ink > 4) {
                dst[x] = qRgba(0x11, 0x11, 0x11, ink);
            }
        }
    }
    return out;
}

void showExtractLineSheet(KisMainWindow *mw)
{
    if (!mw) return;
    KisView *view = mw->activeView();
    KisViewManager *vm = mw->viewManager();
    if (!view || !view->image() || !vm) return;
    KisImageSP image = view->image();

    KisNodeSP active = vm->activeNode();
    KisPaintDeviceSP srcDev = (active && active->paintDevice()) ? active->paintDevice() : image->projection();
    const QRect bounds = srcDev ? srcDev->exactBounds().intersected(image->bounds()) : QRect();
    if (bounds.isEmpty()) {
        showToast(mw, i18n("A camada ativa está vazia"));
        return;
    }

    const QImage fullSrc = srcDev->convertToQImage(nullptr, bounds).convertToFormat(QImage::Format_ARGB32);
    if (fullSrc.isNull()) {
        showToast(mw, i18n("Não foi possível ler a camada ativa"));
        return;
    }
    const QImage smallSrc = (fullSrc.width() > 360 || fullSrc.height() > 240)
            ? fullSrc.scaled(360, 240, Qt::KeepAspectRatio, Qt::SmoothTransformation)
            : fullSrc;

    QDialog *d = makeSheet(mw, 560);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(14);
    root->addLayout(sheetHeader(d, i18n("Mangá"), i18n("Extrair linha da camada")));

    QLabel *preview = new QLabel(d);
    preview->setFixedHeight(230);
    preview->setAlignment(Qt::AlignCenter);
    preview->setStyleSheet(QStringLiteral("background: %1; border: 1px solid %2; border-radius: 14px;")
                               .arg(NanquimTheme::palette().paper.name(), NanquimTheme::palette().border2.name()));
    root->addWidget(preview);

    QHBoxLayout *sensHead = new QHBoxLayout();
    sensHead->addWidget(nqLabel(i18n("Sensibilidade de borda"), "nqSmall", d));
    sensHead->addStretch(1);
    QLabel *sensVal = nqLabel(QStringLiteral("55%"), "nqItem", d);
    sensHead->addWidget(sensVal);
    root->addLayout(sensHead);

    QSlider *sensSlider = new QSlider(Qt::Horizontal, d);
    sensSlider->setRange(10, 100);
    sensSlider->setValue(55);
    sensSlider->setFocusPolicy(Qt::NoFocus);
    root->addWidget(sensSlider);

    QHBoxLayout *cleanHead = new QHBoxLayout();
    cleanHead->addWidget(nqLabel(i18n("Limpeza / Contraste"), "nqSmall", d));
    cleanHead->addStretch(1);
    QLabel *cleanVal = nqLabel(QStringLiteral("45%"), "nqItem", d);
    cleanHead->addWidget(cleanVal);
    root->addLayout(cleanHead);

    QSlider *cleanSlider = new QSlider(Qt::Horizontal, d);
    cleanSlider->setRange(0, 100);
    cleanSlider->setValue(45);
    cleanSlider->setFocusPolicy(Qt::NoFocus);
    root->addWidget(cleanSlider);

    QCheckBox *keepDark = new QCheckBox(i18n("Preservar traços escuros (ideal para fotos 3D e rascunhos)"), d);
    keepDark->setChecked(true);
    keepDark->setFocusPolicy(Qt::NoFocus);
    root->addWidget(keepDark);

    root->addWidget(nqDivider(d));

    QHBoxLayout *foot = new QHBoxLayout();
    foot->setSpacing(10);
    foot->addWidget(nqLabel(i18n("Gera uma nova camada transparente pronta para arte-final."), "nqSmall", d, true), 1);
    QPushButton *cancelBtn = nqButton(i18n("Cancelar"), d, "nqGhost");
    QPushButton *applyBtn = nqButton(i18n("Extrair linha"), d, "nqPrimary");
    QObject::connect(cancelBtn, &QPushButton::clicked, d, &QDialog::reject);
    foot->addWidget(cancelBtn);
    foot->addWidget(applyBtn);
    root->addLayout(foot);

    auto refreshPreview = [preview, smallSrc, sensSlider, sensVal, cleanSlider, cleanVal, keepDark]() {
        sensVal->setText(QStringLiteral("%1%").arg(sensSlider->value()));
        cleanVal->setText(QStringLiteral("%1%").arg(cleanSlider->value()));
        const QImage linesImg = extractLineImage(smallSrc, sensSlider->value(), cleanSlider->value(), keepDark->isChecked());
        QImage composed(smallSrc.size(), QImage::Format_ARGB32);
        composed.fill(QColor(0xf3, 0xee, 0xe3));
        QPainter p(&composed);
        p.drawImage(0, 0, linesImg);
        p.end();
        preview->setPixmap(QPixmap::fromImage(composed.scaled(preview->size() - QSize(12, 12),
                                                              Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    };
    QObject::connect(sensSlider, &QSlider::valueChanged, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(cleanSlider, &QSlider::valueChanged, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(keepDark, &QCheckBox::toggled, d, [refreshPreview](bool) { refreshPreview(); });
    QTimer::singleShot(0, d, refreshPreview);

    QPointer<KisMainWindow> mwGuard(mw);
    QObject::connect(applyBtn, &QPushButton::clicked, d, [=]() {
        const int sens = sensSlider->value();
        const int clean = cleanSlider->value();
        const bool dark = keepDark->isChecked();
        d->accept();

        if (!mwGuard) return;
        KisView *v = mwGuard->activeView();
        KisViewManager *m = mwGuard->viewManager();
        if (!v || !v->image() || !m) return;
        KisImageSP imgSp = v->image();

        const QImage out = extractLineImage(fullSrc, sens, clean, dark);
        if (out.isNull()) return;

        KisPaintLayerSP layer = new KisPaintLayer(imgSp, i18n("Linha extraída"), OPACITY_OPAQUE_U8);
        layer->paintDevice()->convertFromQImage(out, nullptr, bounds.x(), bounds.y());

        KisNodeSP cur = m->activeNode();
        KisNodeSP parent = (cur && cur->parent()) ? cur->parent() : KisNodeSP(imgSp->root());
        KisNodeSP above = (cur && cur->parent()) ? cur : parent->lastChild();
        KisNodeCommandsAdapter adapter(m);
        adapter.addNode(layer, parent, above);
        showToast(mwGuard, i18n("Linha extraída em nova camada"));
    });
    d->open();
}

// ---------------------------------------------------------------------------
// Kit Quadrinhos e Webtoon (patch 0121):
// 1. Gerador de Linhas de Velocidade e Foco (radial interativo + paralelas)
// 2. Contorno automático na camada (transformada de distância euclidiana 2D)
// 3. Rascunho azul em 1 toque (Non-Photo Blue ignorado ao exportar)
// 4. Lata de tinta "Modo Quadrinho" (expande 2 px, fecha lacunas, todas camadas)
// 5. Kit Webtoon (prévia de celular com marcas de corte, fatiador e nova tira)
// ---------------------------------------------------------------------------

// Renderiza linhas de foco (mode == 0) ou velocidade paralela (mode == 1)
QImage renderSpeedlinesImage(const QSize &size, int mode, const QPointF &centerNorm,
                             qreal innerRadiusPct, int count, qreal thicknessPx,
                             qreal angleDeg, int jitterPct, const QColor &ink, quint32 seed)
{
    QImage img(size, QImage::Format_ARGB32);
    if (img.isNull() || size.width() < 2 || size.height() < 2) return img;
    img.fill(0);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(ink);

    QRandomGenerator rng(seed);
    const qreal w = size.width();
    const qreal h = size.height();
    const qreal diag = std::hypot(w, h);
    const qreal jitter = qBound(0.0, jitterPct / 100.0, 1.0);
    const int n = qBound(12, count, 360);

    if (mode == 0) {
        // Linhas de foco radiais (triângulos afunilados apontando para o centro)
        const QPointF c(qBound(0.05, centerNorm.x(), 0.95) * w,
                        qBound(0.05, centerNorm.y(), 0.95) * h);
        const qreal baseInner = qMin(w, h) * 0.5 * qBound(0.06, innerRadiusPct / 100.0, 0.85);
        const qreal outerR = diag * 1.15;
        const qreal stepAngle = (2.0 * M_PI) / n;

        for (int i = 0; i < n; ++i) {
            const qreal aJitter = (rng.generateDouble() - 0.5) * stepAngle * 0.85 * jitter;
            const qreal ang = i * stepAngle + aJitter;
            const qreal rJitter = 1.0 + (rng.generateDouble() - 0.35) * 0.55 * jitter;
            const qreal rIn = qMax(6.0, baseInner * rJitter);
            const qreal wJitter = 0.55 + rng.generateDouble() * 0.95 * jitter + (1.0 - jitter) * 0.45;
            const qreal halfBase = qMax(0.6, thicknessPx * wJitter * 0.5);

            const qreal ca = std::cos(ang);
            const qreal sa = std::sin(ang);
            const QPointF tip(c.x() + ca * rIn, c.y() + sa * rIn);
            const QPointF outC(c.x() + ca * outerR, c.y() + sa * outerR);
            const QPointF perp(-sa * halfBase, ca * halfBase);

            QPolygonF poly;
            poly << tip << (outC + perp) << (outC - perp);
            p.drawPolygon(poly);
        }
    } else {
        // Linhas de velocidade paralelas com pontas afuniladas
        p.translate(w * 0.5, h * 0.5);
        p.rotate(angleDeg);
        const qreal span = diag * 0.65;
        const qreal band = diag * 0.65;
        const qreal step = (2.0 * band) / n;

        for (int i = 0; i < n; ++i) {
            const qreal yBase = -band + (i + 0.5) * step;
            const qreal y = yBase + (rng.generateDouble() - 0.5) * step * 0.85 * jitter;
            const qreal lenFactor = 0.45 + rng.generateDouble() * 0.55;
            const qreal halfLen = span * (jitter > 0.05 ? lenFactor : 1.0);
            const qreal xShift = (rng.generateDouble() - 0.5) * span * 0.7 * jitter;
            const qreal halfW = qMax(0.5, thicknessPx * (0.45 + rng.generateDouble() * 0.85 * jitter) * 0.5);

            const qreal x1 = xShift - halfLen;
            const qreal x2 = xShift + halfLen;
            const qreal xm = (x1 + x2) * 0.5;
            QPolygonF poly;
            poly << QPointF(x1, y)
                 << QPointF(xm, y - halfW)
                 << QPointF(x2, y)
                 << QPointF(xm, y + halfW);
            p.drawPolygon(poly);
        }
    }
    p.end();
    return img;
}

class SpeedlinesPreview : public QWidget
{
public:
    explicit SpeedlinesPreview(QWidget *parent) : QWidget(parent)
    {
        setFixedSize(196, 232);
        setCursor(Qt::CrossCursor);
    }
    void setImage(const QImage &img, bool showCenter, const QPointF &centerNorm)
    {
        m_img = img;
        m_showCenter = showCenter;
        m_center = centerNorm;
        update();
    }
    std::function<void(const QPointF &)> onCenterChanged;
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);
        const QRectF box = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
        QPainterPath clip;
        clip.addRoundedRect(box, 12.0, 12.0);
        g.save();
        g.setClipPath(clip);
        g.fillRect(box, QColor(0xf3, 0xee, 0xe3));
        if (!m_img.isNull()) {
            g.drawImage(box, m_img, QRectF(m_img.rect()));
        }
        if (m_showCenter) {
            const QPointF c(box.left() + m_center.x() * box.width(),
                            box.top() + m_center.y() * box.height());
            g.setPen(QPen(NanquimTheme::palette().accentDark, 2.0));
            g.setBrush(nqAlpha(NanquimTheme::palette().accentLight, 180));
            g.drawEllipse(c, 6.0, 6.0);
            g.drawLine(c + QPointF(-11, 0), c + QPointF(11, 0));
            g.drawLine(c + QPointF(0, -11), c + QPointF(0, 11));
        }
        g.restore();
        g.setPen(QPen(NanquimTheme::palette().border2, 1.0));
        g.setBrush(Qt::NoBrush);
        g.drawRoundedRect(box, 12.0, 12.0);
    }
    void mousePressEvent(QMouseEvent *e) override { updateCenter(e->pos()); }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (e->buttons() & Qt::LeftButton) updateCenter(e->pos());
    }
private:
    void updateCenter(const QPoint &pt)
    {
        if (!m_showCenter || width() <= 0 || height() <= 0) return;
        m_center = QPointF(qBound(0.08, pt.x() / qreal(width()), 0.92),
                           qBound(0.08, pt.y() / qreal(height()), 0.92));
        if (onCenterChanged) onCenterChanged(m_center);
        update();
    }
    QImage m_img;
    bool m_showCenter = true;
    QPointF m_center = QPointF(0.5, 0.5);
};

void showSpeedlinesSheet(KisMainWindow *mw)
{
    if (!mw) return;
    KisView *view = mw->activeView();
    KisViewManager *vm = mw->viewManager();
    if (!view || !view->image() || !vm) return;
    KisImageSP image = view->image();

    KisSelectionSP sel = vm->selection();
    if (!sel) sel = image->globalSelection();
    const bool hasSel = sel && !sel->selectedExactRect().intersected(image->bounds()).isEmpty();

    QDialog *d = makeSheet(mw, 620);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(14);
    root->addLayout(sheetHeader(d, i18n("Mangá"), i18n("Linhas de velocidade e foco")));

    QHBoxLayout *body = new QHBoxLayout();
    body->setSpacing(18);

    QVBoxLayout *leftCol = new QVBoxLayout();
    leftCol->setSpacing(6);
    SpeedlinesPreview *preview = new SpeedlinesPreview(d);
    leftCol->addWidget(preview, 0, Qt::AlignTop);
    QLabel *hint = nqLabel(i18n("Arraste o ponto verde para mover o centro."), "nqSmall", d, true);
    hint->setFixedWidth(196);
    leftCol->addWidget(hint);
    leftCol->addStretch(1);
    body->addLayout(leftCol);

    QVBoxLayout *controls = new QVBoxLayout();
    controls->setSpacing(9);

    controls->addWidget(nqLabel(i18n("Tipo"), "nqSmall", d));
    QButtonGroup *modeGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, modeGroup, {i18n("Foco (radial)"), i18n("Velocidade (paralelas)")}, 0));

    QHBoxLayout *countHead = new QHBoxLayout();
    countHead->addWidget(nqLabel(i18n("Quantidade de linhas"), "nqSmall", d));
    countHead->addStretch(1);
    QLabel *countVal = nqLabel(QStringLiteral("110"), "nqItem", d);
    countHead->addWidget(countVal);
    controls->addLayout(countHead);
    QSlider *countSlider = new QSlider(Qt::Horizontal, d);
    countSlider->setRange(24, 240);
    countSlider->setValue(110);
    countSlider->setFocusPolicy(Qt::NoFocus);
    controls->addWidget(countSlider);

    QHBoxLayout *thickHead = new QHBoxLayout();
    thickHead->addWidget(nqLabel(i18n("Espessura"), "nqSmall", d));
    thickHead->addStretch(1);
    QLabel *thickVal = nqLabel(QStringLiteral("4 px"), "nqItem", d);
    thickHead->addWidget(thickVal);
    controls->addLayout(thickHead);
    QSlider *thickSlider = new QSlider(Qt::Horizontal, d);
    thickSlider->setRange(1, 16);
    thickSlider->setValue(4);
    thickSlider->setFocusPolicy(Qt::NoFocus);
    controls->addWidget(thickSlider);

    QWidget *radialBox = new QWidget(d);
    QVBoxLayout *rbl = new QVBoxLayout(radialBox);
    rbl->setContentsMargins(0, 0, 0, 0);
    rbl->setSpacing(4);
    QHBoxLayout *radHead = new QHBoxLayout();
    radHead->addWidget(nqLabel(i18n("Área livre no centro"), "nqSmall", radialBox));
    radHead->addStretch(1);
    QLabel *radVal = nqLabel(QStringLiteral("42%"), "nqItem", radialBox);
    radHead->addWidget(radVal);
    rbl->addLayout(radHead);
    QSlider *radSlider = new QSlider(Qt::Horizontal, radialBox);
    radSlider->setRange(10, 82);
    radSlider->setValue(42);
    radSlider->setFocusPolicy(Qt::NoFocus);
    rbl->addWidget(radSlider);
    controls->addWidget(radialBox);

    QWidget *angleBox = new QWidget(d);
    QVBoxLayout *abl = new QVBoxLayout(angleBox);
    abl->setContentsMargins(0, 0, 0, 0);
    abl->setSpacing(4);
    abl->addWidget(nqLabel(i18n("Direção"), "nqSmall", angleBox));
    const QList<int> angles = {0, 30, 45, 90, 135};
    QButtonGroup *angleGroup = new QButtonGroup(angleBox);
    abl->addLayout(chipRow(angleBox, angleGroup, {QStringLiteral("0°"), QStringLiteral("30°"),
                                                  QStringLiteral("45°"), QStringLiteral("90°"),
                                                  QStringLiteral("135°")}, 0));
    angleBox->hide();
    controls->addWidget(angleBox);

    QHBoxLayout *jitHead = new QHBoxLayout();
    jitHead->addWidget(nqLabel(i18n("Variação orgânica"), "nqSmall", d));
    jitHead->addStretch(1);
    QLabel *jitVal = nqLabel(QStringLiteral("60%"), "nqItem", d);
    jitHead->addWidget(jitVal);
    controls->addLayout(jitHead);
    QSlider *jitSlider = new QSlider(Qt::Horizontal, d);
    jitSlider->setRange(0, 100);
    jitSlider->setValue(60);
    jitSlider->setFocusPolicy(Qt::NoFocus);
    controls->addWidget(jitSlider);

    controls->addWidget(nqLabel(i18n("Cor"), "nqSmall", d));
    QButtonGroup *colorGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, colorGroup, {i18n("Nanquim"), i18n("Branco"), i18n("Cor atual")}, 0));

    body->addLayout(controls, 1);
    root->addLayout(body);
    root->addWidget(nqDivider(d));

    QHBoxLayout *foot = new QHBoxLayout();
    foot->setSpacing(10);
    foot->addWidget(nqLabel(hasSel
                            ? i18n("Recortado automaticamente pela seleção ativa.")
                            : i18n("Gera em uma nova camada transparente com desfazer."), "nqSmall", d, true), 1);
    QPushButton *cancelBtn = nqButton(i18n("Cancelar"), d, "nqGhost");
    QPushButton *applyBtn = nqButton(i18n("Gerar linhas"), d, "nqPrimary");
    QObject::connect(cancelBtn, &QPushButton::clicked, d, &QDialog::reject);
    foot->addWidget(cancelBtn);
    foot->addWidget(applyBtn);
    root->addLayout(foot);

    const QColor fgColor = vm->canvasResourceProvider()
            ? vm->canvasResourceProvider()->fgColor().toQColor()
            : QColor(0x11, 0x11, 0x11);
    auto centerState = std::make_shared<QPointF>(0.5, 0.5);
    const quint32 seed = QRandomGenerator::global()->generate();

    auto pickInk = [colorGroup, fgColor]() {
        const int cid = colorGroup->checkedId();
        if (cid == 1) return QColor(0xff, 0xff, 0xff);
        if (cid == 2) return fgColor;
        return QColor(0x11, 0x11, 0x11);
    };

    auto refreshPreview = [=]() {
        const int mode = qMax(0, modeGroup->checkedId());
        const bool isRadial = (mode == 0);
        radialBox->setVisible(isRadial);
        angleBox->setVisible(!isRadial);
        hint->setText(isRadial ? i18n("Arraste o ponto verde para mover o centro.")
                               : i18n("Linhas paralelas afuniladas para ação."));
        countVal->setText(QString::number(countSlider->value()));
        thickVal->setText(QStringLiteral("%1 px").arg(thickSlider->value()));
        radVal->setText(QStringLiteral("%1%").arg(radSlider->value()));
        jitVal->setText(QStringLiteral("%1%").arg(jitSlider->value()));

        const int ang = angles.value(qMax(0, angleGroup->checkedId()), 0);
        const qreal previewThick = qMax(1.0, thickSlider->value() * 0.42);
        const QImage img = renderSpeedlinesImage(QSize(194, 230), mode, *centerState,
                                                 radSlider->value(), countSlider->value(),
                                                 previewThick, ang, jitSlider->value(),
                                                 pickInk(), seed);
        preview->setImage(img, isRadial, *centerState);
    };

    preview->onCenterChanged = [centerState, refreshPreview](const QPointF &c) {
        *centerState = c;
        refreshPreview();
    };
    QObject::connect(modeGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(angleGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(colorGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(countSlider, &QSlider::valueChanged, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(thickSlider, &QSlider::valueChanged, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(radSlider, &QSlider::valueChanged, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(jitSlider, &QSlider::valueChanged, d, [refreshPreview](int) { refreshPreview(); });
    refreshPreview();

    QPointer<KisMainWindow> mwGuard(mw);
    QObject::connect(applyBtn, &QPushButton::clicked, d, [=]() {
        const int mode = qMax(0, modeGroup->checkedId());
        const int cnt = countSlider->value();
        const qreal thick = thickSlider->value();
        const qreal radPct = radSlider->value();
        const int ang = angles.value(qMax(0, angleGroup->checkedId()), 0);
        const int jit = jitSlider->value();
        const QColor ink = pickInk();
        const QPointF center = *centerState;
        d->accept();

        if (!mwGuard) return;
        KisView *v = mwGuard->activeView();
        KisViewManager *m = mwGuard->viewManager();
        if (!v || !v->image() || !m) return;
        KisImageSP imgSp = v->image();

        KisSelectionSP activeSel = m->selection();
        if (!activeSel) activeSel = imgSp->globalSelection();
        QRect target = imgSp->bounds();
        bool clipped = false;
        if (activeSel) {
            const QRect sr = activeSel->selectedExactRect().intersected(imgSp->bounds());
            if (!sr.isEmpty()) {
                target = sr;
                clipped = true;
            }
        }
        if (target.isEmpty()) return;

        // escala proporcional para manter a espessura coerente em páginas de alta resolução
        const qreal scale = qMax(1.0, qMin(target.width(), target.height()) / 1200.0);
        const QImage linesImg = renderSpeedlinesImage(target.size(), mode, center, radPct, cnt,
                                                      thick * scale, ang, jit, ink, seed);
        if (linesImg.isNull()) return;

        const QString name = mode == 0 ? i18n("Linhas de foco") : i18n("Linhas de velocidade");
        KisPaintLayerSP layer = new KisPaintLayer(imgSp, name, OPACITY_OPAQUE_U8);
        if (clipped) {
            KisPaintDeviceSP tmp = new KisPaintDevice(imgSp->colorSpace());
            tmp->convertFromQImage(linesImg, nullptr, target.x(), target.y());
            KisPainter painter(layer->paintDevice(), activeSel);
            painter.bitBlt(target.x(), target.y(), tmp, target.x(), target.y(), target.width(), target.height());
            painter.end();
        } else {
            layer->paintDevice()->convertFromQImage(linesImg, nullptr, target.x(), target.y());
        }

        KisNodeSP active = m->activeNode();
        KisNodeSP parent = (active && active->parent()) ? active->parent() : KisNodeSP(imgSp->root());
        KisNodeSP above = (active && active->parent()) ? active : parent->lastChild();
        KisNodeCommandsAdapter adapter(m);
        adapter.addNode(layer, parent, above);
        showToast(mwGuard, mode == 0 ? i18n("Linhas de foco criadas") : i18n("Linhas de velocidade criadas"));
    });
    d->open();
}

// ---------------------------------------------------------------------------
// Gerador de Onomatopeias (SFX) — letras afiadas com contorno duplo, halo e
// perspectiva, sem linhas internas (estilo mangá/HQ de ação)
// ---------------------------------------------------------------------------
QString sfxFontFamily(int fontIdx)
{
    static bool s_loaded = false;
    static QString s_fams[3];
    if (!s_loaded) {
        s_loaded = true;
        const char *files[3] = {
            "Anton-Regular.ttf",
            "Bangers-Regular.ttf",
            "PermanentMarker-Regular.ttf",
        };
        for (int i = 0; i < 3; ++i) {
            const QString fn = QLatin1String(files[i]);
            const QStringList candidates = {
                QStringLiteral("assets:/fonts/") + fn,
                QCoreApplication::applicationDirPath() + QStringLiteral("/fonts/") + fn,
                QCoreApplication::applicationDirPath() + QStringLiteral("/../share/nanquim/fonts/") + fn,
            };
            for (const QString &p : candidates) {
                if (QFileInfo::exists(p)) {
                    s_fams[i] = NanquimTheme::registerFontFile(p);
                    if (!s_fams[i].isEmpty()) break;
                }
            }
        }
    }
    const int idx = qBound(0, fontIdx, 2);
    if (!s_fams[idx].isEmpty()) return s_fams[idx];
    for (int i = 0; i < 3; ++i) {
        if (!s_fams[i].isEmpty()) return s_fams[i];
    }
    return NanquimTheme::uiFontFamily();
}

QImage renderOnomatopoeiaImage(const QSize &canvasSize, const QString &rawText,
                               int fontIdx, int styleIdx, int skewDeg,
                               int perspPct, int strokePx, bool inverted, bool haloOn)
{
    const QString text = rawText.trimmed().isEmpty() ? QStringLiteral("ZASH!") : rawText.trimmed().toUpper();
    const int W = qMax(64, canvasSize.width());
    const int H = qMax(64, canvasSize.height());
    QImage img(W, H, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    const QColor fillCol   = inverted ? QColor(0x11, 0x11, 0x14) : QColor(0xff, 0xff, 0xff);
    const QColor strokeCol = inverted ? QColor(0xff, 0xff, 0xff) : QColor(0x11, 0x11, 0x14);
    const QColor haloCol   = inverted ? QColor(0x11, 0x11, 0x14) : QColor(0xff, 0xff, 0xff);

    const QString fam = sfxFontFamily(fontIdx);
    const int n = text.size();
    const qreal scaleRef = W / 900.0;
    const qreal basePx = qBound(34.0 * scaleRef, (W * 0.72) / qMax(3.2, n * 0.72), H * 0.44);
    const qreal sw = qMax(1.5, strokePx * scaleRef);
    const qreal persp = perspPct / 100.0;
    const qreal skewTan = std::tan(qDegreesToRadians(qreal(skewDeg)));

    struct Glyph {
        QPainterPath path;
        qreal adv = 0.0;
    };
    QVector<Glyph> glyphs;
    glyphs.reserve(n);
    qreal totalW = 0.0;

    auto hash01 = [&](int i) -> qreal {
        const qreal v = std::sin(i * 12.9898 + text.at(i).unicode() * 78.233) * 43758.5453;
        return (v - std::floor(v)) * 2.0 - 1.0; // -1..+1
    };

    for (int i = 0; i < n; ++i) {
        const qreal t = (n > 1) ? (qreal(i) / (n - 1) - 0.5) : 0.0;
        const qreal sc = qBound(0.55, 1.0 + t * persp * 1.15, 1.85);
        QFont f(fam);
        f.setPixelSize(qMax(12, qRound(basePx * sc)));
        f.setBold(true);
        if (styleIdx == 2) f.setItalic(true);

        QPainterPath p;
        const QString ch = text.mid(i, 1);
        p.addText(0.0, 0.0, f, ch);
        const QRectF br = p.boundingRect();
        const qreal adv = qMax(br.width(), basePx * sc * 0.34) * (styleIdx == 2 ? 0.90 : 0.96);

        // centraliza o glifo na origem antes de girar/inclinar
        p.translate(-br.center());

        const qreal j = hash01(i);
        const qreal stretchY = (styleIdx == 0) ? 1.18 : 1.0;
        const qreal rotDeg = (styleIdx == 3 ? 8.0 : 3.5) * j + (styleIdx == 0 ? -3.0 : 0.0);
        const qreal bounceY = (styleIdx == 1 ? 14.0 : styleIdx == 3 ? 12.0 : 7.0) * scaleRef * j;
        const qreal arcY = (-std::cos(t * 3.14159265) * 16.0 + t * (styleIdx == 0 ? -22.0 : -8.0)) * scaleRef;

        QTransform tr;
        tr.translate(totalW + adv * 0.5, bounceY + arcY);
        tr.rotate(rotDeg);
        tr.shear(skewTan, 0.0);
        tr.scale(1.0, stretchY);

        Glyph g;
        g.path = tr.map(p);
        g.adv = adv;
        glyphs.append(g);
        totalW += adv;
    }

    // calcula caixa total real para centralizar perfeitamente sem cortar bordas
    QRectF allBounds;
    for (const Glyph &g : glyphs) {
        allBounds = allBounds.isNull() ? g.path.boundingRect() : allBounds.united(g.path.boundingRect());
    }
    if (allBounds.isEmpty()) return img;

    const qreal pad = sw * (haloOn ? 2.6 : 1.5) + 12.0 * scaleRef;
    const qreal fitScale = qMin(1.0, qMin((W - 2.0 * pad) / allBounds.width(),
                                          (H - 2.0 * pad) / allBounds.height()));

    QPainter painter(&img);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.translate(W * 0.5, H * 0.5);
    painter.scale(fitScale, fitScale);
    painter.translate(-allBounds.center());

    auto strokePass = [&](const QColor &col, qreal width, const QPointF &offset = QPointF()) {
        QPen pen(col, width, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin);
        pen.setMiterLimit(4.0);
        painter.save();
        painter.translate(offset);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        for (const Glyph &g : glyphs) painter.drawPath(g.path);
        painter.restore();
    };

    if (haloOn) {
        strokePass(haloCol, sw * 2.5 + 3.0 * scaleRef);
    }
    if (styleIdx == 1) {
        // sombra dura deslocada no estilo Explosão
        painter.save();
        painter.translate(7.0 * scaleRef, 8.0 * scaleRef);
        painter.setPen(Qt::NoPen);
        painter.setBrush(strokeCol);
        for (const Glyph &g : glyphs) painter.drawPath(g.path);
        painter.restore();
    }
    strokePass(strokeCol, sw * 1.85);

    painter.setPen(Qt::NoPen);
    painter.setBrush(fillCol);
    for (const Glyph &g : glyphs) painter.drawPath(g.path);
    painter.end();
    return img;
}

void showOnomatopoeiaSheet(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    KisViewManager *vm = mw ? mw->viewManager() : nullptr;
    if (!view || !view->image() || !vm) return;

    QDialog *d = makeSheet(mw, 780);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 18, 24, 18);
    root->setSpacing(12);
    root->addLayout(sheetHeader(d, i18n("Quadrinhos"), i18n("Onomatopeias (SFX)")));

    // Entrada de texto + presets em inglês
    QHBoxLayout *inputRow = new QHBoxLayout();
    inputRow->setSpacing(8);
    QLineEdit *wordEdit = new QLineEdit(QStringLiteral("ZASH!"), d);
    wordEdit->setPlaceholderText(i18n("Ex.: ZASH!, KABOOM, SLASH!"));
    wordEdit->setMaxLength(20);
    inputRow->addWidget(wordEdit, 1);
    root->addLayout(inputRow);

    QHBoxLayout *presetRow = new QHBoxLayout();
    presetRow->setSpacing(6);
    const QStringList presets = {
        QStringLiteral("ZASH!"), QStringLiteral("ZBLAAOOOM"), QStringLiteral("ZWAAASH"),
        QStringLiteral("KABOOM"), QStringLiteral("SLASH!"), QStringLiteral("CRACK!"),
        QStringLiteral("THWAK!"), QStringLiteral("TAP")
    };
    QList<QPushButton*> presetBtns;
    for (const QString &w : presets) {
        QPushButton *b = nqButton(w, d);
        b->setProperty("class", QStringLiteral("nqChip"));
        b->setMinimumHeight(34);
        presetRow->addWidget(b);
        presetBtns << b;
    }
    root->addLayout(presetRow);

    // Corpo: prévia à esquerda + controles à direita
    QHBoxLayout *body = new QHBoxLayout();
    body->setSpacing(16);

    QVBoxLayout *leftCol = new QVBoxLayout();
    leftCol->setSpacing(8);
    QLabel *preview = new QLabel(d);
    preview->setFixedSize(310, 178);
    preview->setAlignment(Qt::AlignCenter);
    preview->setStyleSheet(QStringLiteral("border: 1px solid %1; border-radius: 10px; background: #cfd2d8;")
                           .arg(NanquimTheme::palette().border2.name()));
    leftCol->addWidget(preview);

    QCheckBox *haloCheck = new QCheckBox(i18n("Halo externo (destaca sobre retícula)"), d);
    haloCheck->setChecked(true);
    leftCol->addWidget(haloCheck);

    QCheckBox *transformCheck = new QCheckBox(i18n("Já abrir Transformar para posicionar"), d);
    transformCheck->setChecked(true);
    leftCol->addWidget(transformCheck);
    leftCol->addStretch(1);
    body->addLayout(leftCol);

    QVBoxLayout *controls = new QVBoxLayout();
    controls->setSpacing(8);

    controls->addWidget(nqLabel(i18n("Fonte afiada"), "nqSmall", d));
    QButtonGroup *fontGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, fontGroup, {i18n("Lâmina"), i18n("Explosão"), i18n("Marcador")}, 0));

    controls->addWidget(nqLabel(i18n("Estilo"), "nqSmall", d));
    QButtonGroup *styleGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, styleGroup, {i18n("Corte"), i18n("Impacto"), i18n("Inclinada"), i18n("Quebrada")}, 0));

    controls->addWidget(nqLabel(i18n("Cores"), "nqSmall", d));
    QButtonGroup *colorGroup = new QButtonGroup(d);
    controls->addLayout(chipRow(d, colorGroup, {i18n("Branco / Preto"), i18n("Preto / Branco")}, 0));

    auto addSlider = [&](const QString &title, int minV, int maxV, int defV, const QString &suffix, QLabel **outVal) -> QSlider* {
        QHBoxLayout *hdr = new QHBoxLayout();
        hdr->addWidget(nqLabel(title, "nqSmall", d));
        hdr->addStretch(1);
        QLabel *val = nqLabel(QStringLiteral("%1%2").arg(defV).arg(suffix), "nqSmall", d);
        hdr->addWidget(val);
        controls->addLayout(hdr);
        QSlider *sl = new QSlider(Qt::Horizontal, d);
        sl->setRange(minV, maxV);
        sl->setValue(defV);
        controls->addWidget(sl);
        *outVal = val;
        return sl;
    };

    QLabel *sizeVal = nullptr, *skewVal = nullptr, *perspVal = nullptr, *strokeVal = nullptr;
    QSlider *sizeSl   = addSlider(i18n("Tamanho na página"), 20, 85, 48, QStringLiteral("%"), &sizeVal);
    QSlider *skewSl   = addSlider(i18n("Inclinação"), -35, 15, -18, QStringLiteral("°"), &skewVal);
    QSlider *perspSl  = addSlider(i18n("Perspectiva"), -50, 60, 32, QStringLiteral("%"), &perspVal);
    QSlider *strokeSl = addSlider(i18n("Contorno"), 3, 18, 9, QStringLiteral(" px"), &strokeVal);

    body->addLayout(controls, 1);
    root->addLayout(body);
    root->addWidget(nqDivider(d));

    QHBoxLayout *foot = new QHBoxLayout();
    foot->setSpacing(10);
    foot->addStretch(1);
    QPushButton *cancelBtn = nqButton(i18n("Cancelar"), d, "nqGhost");
    QPushButton *applyBtn  = nqButton(i18n("Inserir onomatopeia"), d, "nqPrimary");
    QObject::connect(cancelBtn, &QPushButton::clicked, d, &QDialog::reject);
    foot->addWidget(cancelBtn);
    foot->addWidget(applyBtn);
    root->addLayout(foot);

    auto refreshPreview = [=]() {
        sizeVal->setText(QStringLiteral("%1%").arg(sizeSl->value()));
        skewVal->setText(QStringLiteral("%1°").arg(skewSl->value()));
        perspVal->setText(QStringLiteral("%1%2%").arg(perspSl->value() >= 0 ? QStringLiteral("+") : QString()).arg(perspSl->value()));
        strokeVal->setText(QStringLiteral("%1 px").arg(strokeSl->value()));

        QImage bg(preview->size(), QImage::Format_ARGB32_Premultiplied);
        bg.fill(QColor(0xd2, 0xd5, 0xdb));
        QPainter gp(&bg);
        gp.setPen(Qt::NoPen);
        gp.setBrush(QColor(0x16, 0x16, 0x1a, 58));
        for (int y = 3; y < bg.height(); y += 7) {
            for (int x = ((y / 7) % 2 ? 6 : 3); x < bg.width(); x += 7) {
                gp.drawEllipse(QPointF(x, y), 1.3, 1.3);
            }
        }
        const QImage sfx = renderOnomatopoeiaImage(
            preview->size(), wordEdit->text(),
            fontGroup->checkedId(), styleGroup->checkedId(),
            skewSl->value(), perspSl->value(), strokeSl->value(),
            colorGroup->checkedId() == 1, haloCheck->isChecked());
        gp.drawImage(0, 0, sfx);
        gp.end();
        preview->setPixmap(QPixmap::fromImage(bg));
    };

    for (QPushButton *b : presetBtns) {
        QObject::connect(b, &QPushButton::clicked, d, [wordEdit, b, fontGroup, styleGroup, refreshPreview]() {
            const QString w = b->text();
            wordEdit->setText(w);
            if (w.contains(QLatin1String("BOOM")) || w.contains(QLatin1String("BLAA"))) {
                if (QAbstractButton *fb = fontGroup->button(1)) fb->setChecked(true);
                if (QAbstractButton *sb = styleGroup->button(1)) sb->setChecked(true);
            } else if (w.contains(QLatin1String("CRACK")) || w.contains(QLatin1String("THWAK"))) {
                if (QAbstractButton *fb = fontGroup->button(2)) fb->setChecked(true);
                if (QAbstractButton *sb = styleGroup->button(3)) sb->setChecked(true);
            } else {
                if (QAbstractButton *fb = fontGroup->button(0)) fb->setChecked(true);
                if (QAbstractButton *sb = styleGroup->button(0)) sb->setChecked(true);
            }
            refreshPreview();
        });
    }
    QObject::connect(wordEdit, &QLineEdit::textChanged, d, [refreshPreview](const QString &) { refreshPreview(); });
    QObject::connect(fontGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(styleGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(colorGroup, &QButtonGroup::idClicked, d, [refreshPreview](int) { refreshPreview(); });
    QObject::connect(haloCheck, &QCheckBox::toggled, d, [refreshPreview](bool) { refreshPreview(); });
    for (QSlider *sl : {sizeSl, skewSl, perspSl, strokeSl}) {
        QObject::connect(sl, &QSlider::valueChanged, d, [refreshPreview](int) { refreshPreview(); });
    }
    refreshPreview();

    QPointer<KisMainWindow> mwGuard(mw);
    QObject::connect(applyBtn, &QPushButton::clicked, d, [=]() {
        const QString word = wordEdit->text().trimmed().isEmpty() ? QStringLiteral("ZASH!") : wordEdit->text().trimmed().toUpper();
        const int fIdx = fontGroup->checkedId();
        const int stIdx = styleGroup->checkedId();
        const int sk = skewSl->value();
        const int ps = perspSl->value();
        const int sw = strokeSl->value();
        const int szPct = sizeSl->value();
        const bool inv = colorGroup->checkedId() == 1;
        const bool halo = haloCheck->isChecked();
        const bool openTransform = transformCheck->isChecked();
        d->accept();

        if (!mwGuard) return;
        KisView *v = mwGuard->activeView();
        KisViewManager *m = mwGuard->viewManager();
        if (!v || !v->image() || !m) return;
        KisImageSP imgSp = v->image();
        const QRect bounds = imgSp->bounds();
        KisSelectionSP sel = m->selection();
        const QRect anchor = (sel && !sel->selectedRect().isEmpty()) ? sel->selectedRect().intersected(bounds) : bounds;

        const int boxW = qBound(240, qRound(anchor.width() * (szPct / 100.0)), qMin(bounds.width(), 2400));
        const int boxH = qBound(140, qRound(boxW * 0.48), qMin(bounds.height(), 1400));
        const QImage sfxImg = renderOnomatopoeiaImage(QSize(boxW, boxH), word, fIdx, stIdx, sk, ps, sw, inv, halo);
        if (sfxImg.isNull()) return;

        const int posX = anchor.center().x() - boxW / 2;
        const int posY = anchor.center().y() - boxH / 2;

        KisPaintLayerSP layer = new KisPaintLayer(imgSp, i18n("SFX · %1", word), OPACITY_OPAQUE_U8);
        layer->paintDevice()->convertFromQImage(sfxImg, nullptr, posX, posY);

        KisNodeSP active = m->activeNode();
        KisNodeSP parent = (active && active->parent()) ? active->parent() : KisNodeSP(imgSp->root());
        KisNodeSP above = (active && active->parent()) ? active : parent->lastChild();
        KisNodeCommandsAdapter adapter(m);
        adapter.addNode(layer, parent, above);

        if (openTransform) {
            if (QAction *trAct = act(mwGuard, "KisToolTransform")) trAct->trigger();
        }
        showToast(mwGuard, i18n("Onomatopeia %1 inserida", word));
    });
    d->open();
}
