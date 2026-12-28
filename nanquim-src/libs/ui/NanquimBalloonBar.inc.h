/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Barra do Balão no modo Tablet. No Clássico, as mesmas escolhas ficam em
// "Opções da ferramenta" (NanquimBalloon.cpp); as duas leem e gravam em
// NanquimBalloon::Options.
// ---------------------------------------------------------------------------
const QString BALLOON_BAR_ID = QStringLiteral("nanquimBalloonBar");
QPointer<NanquimOverlay> s_balloonBarOverlay;

void updateBalloonBar(KisMainWindow *mw, bool animate)
{
    updateContextBar(mw, BALLOON_BAR_ID, NanquimBalloon::TOOL_ID, QStringLiteral("Barra do balão"),
                     s_balloonBarOverlay, animate);
}

void placeContextBars(KisMainWindow *mw)
{
    placeContextBar(mw, SELECTION_BAR_ID);
    placeContextBar(mw, BALLOON_BAR_ID);
}

void buildBalloonBar(KisMainWindow *mw)
{
    using namespace NanquimBalloon;
    QFrame *bar = newContextBar(mw, BALLOON_BAR_ID);
    QPointer<KisMainWindow> mwGuard(mw);
    Options *o = Options::instance();

    // --- forma: as três mais usadas à mão, as outras num menu -----------------
    struct KindItem { Kind kind; const char *label; const char *tip; };
    const KindItem direct[] = {
        {Pen, "Caneta", "Desenhar o contorno; o fundo se preenche ao soltar"},
        {Ellipse, "Elipse", "Arrastar de um canto ao outro"},
        {Tail, "Rabicho", "Tocar dentro do balão e puxar para fora"},
    };
    const KindItem others[] = {
        {Cloud, "Nuvem", ""},
        {Bubbles, "Bolinhas de pensamento", ""},
        {Burst, "Grito", ""},
        {Box, "Caixa de narração", ""},
    };
    QList<QPair<QToolButton*, Kind>> kindButtons;
    for (const KindItem &k : direct) {
        QToolButton *b = contextBarButton(bar, i18n(k.label), i18n(k.tip), true);
        const Kind kind = k.kind;
        QObject::connect(b, &QToolButton::clicked, bar, [kind]() { Options::instance()->setKind(kind); });
        kindButtons << qMakePair(b, kind);
    }

    auto menuButton = [bar](const QString &tip, QMenu *menu) {
        QToolButton *b = contextBarButton(bar, QString(), tip);
        // a setinha à direita avisa que abre um menu (o texto é a escolha atual)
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
    };
    QMenu *kindMenu = new QMenu(bar);
    QToolButton *moreKinds = menuButton(i18n("Outras formas de balão"), kindMenu);
    moreKinds->setCheckable(true);
    for (const KindItem &k : others) {
        const Kind kind = k.kind;
        QObject::connect(kindMenu->addAction(i18n(k.label)), &QAction::triggered, bar,
                         [kind]() { Options::instance()->setKind(kind); });
    }
    contextBarDivider(bar);

    // --- encontro e fundo: o botão mostra a escolha atual ---------------------
    const QStringList meets = {i18n("Juntar"), i18n("Ficar na frente"), i18n("Ficar atrás")};
    QMenu *meetMenu = new QMenu(bar);
    QToolButton *meet = menuButton(i18n("O que acontece quando a forma nova encosta no desenho"), meetMenu);
    for (int i = 0; i < meets.size(); i++) {
        QObject::connect(meetMenu->addAction(meets[i]), &QAction::triggered, bar,
                         [i]() { Options::instance()->setMeet(Meet(i)); });
    }
    const QStringList fills = {i18n("Fundo branco"), i18n("Cor de fundo"), i18n("Cor do pincel")};
    QMenu *fillMenu = new QMenu(bar);
    QToolButton *fill = menuButton(i18n("Cor que preenche a forma"), fillMenu);
    for (int i = 0; i < fills.size(); i++) {
        QObject::connect(fillMenu->addAction(fills[i]), &QAction::triggered, bar,
                         [i]() { Options::instance()->setFillColor(FillColor(i)); });
    }
    contextBarDivider(bar);

    // --- ações ----------------------------------------------------------------
    QToolButton *fresh = contextBarButton(bar, i18n("Outro balão"),
                                          i18n("A próxima forma começa um balão novo, por cima deste"), true);
    QObject::connect(fresh, &QToolButton::clicked, bar, [](bool on) { Options::instance()->setStartsNew(on); });

    QToolButton *color = contextBarButton(bar, i18n("Colorir"),
                                          i18n("Camada de cor entre a linha e o fundo, presa ao contorno"));
    color->setProperty("nanquimExtra", true);
    QObject::connect(color, &QToolButton::clicked, bar, [mwGuard]() {
        if (!mwGuard) return;
        if (!addColorLayer(mwGuard->viewManager())) {
            showToast(mwGuard, i18n("Desenhe ou selecione um balão primeiro"));
            return;
        }
        // quem pede a camada de cor vai pintar nela
        if (QAction *brush = act(mwGuard, "KritaShape/KisToolBrush")) brush->trigger();
        showToast(mwGuard, i18n("Camada de cor criada: pinte sem sair do contorno"));
    });

    QToolButton *ready = contextBarButton(bar, i18n("Com texto…"), i18n("Balão pronto, já com a fala escrita"));
    ready->setProperty("nanquimExtra", true);   // também está na Central de Quadrinhos
    QObject::connect(ready, &QToolButton::clicked, bar, [mwGuard]() {
        if (mwGuard) showComicsSheet(mwGuard, 1);
    });

    // a barra segue as opções, venham do toque aqui ou do modo Clássico
    QStringList otherNames;
    for (const KindItem &k : others) otherNames << i18n(k.label);
    const QList<Kind> otherKinds = {Cloud, Bubbles, Burst, Box};
    auto sync = [mwGuard, bar, kindButtons, moreKinds, otherKinds, otherNames, meet, meets, fill, fills, fresh]() {
        const Options *now = Options::instance();
        for (const auto &p : kindButtons) p.first->setChecked(now->kind() == p.second);
        const int other = otherKinds.indexOf(now->kind());
        moreKinds->setText(other >= 0 ? otherNames[other] : i18n("Mais formas"));
        moreKinds->setChecked(other >= 0);
        meet->setText(meets[now->meet()]);
        fill->setText(fills[now->fillColor()]);
        fresh->setChecked(now->startsNew());
        if (mwGuard && bar->isVisible()) placeContextBar(mwGuard, BALLOON_BAR_ID);
    };
    sync();
    QObject::connect(o, &Options::changed, bar, sync);
    // o toque troca a marca do botão na hora; ela volta a seguir a forma escolhida
    for (const auto &p : kindButtons) QObject::connect(p.first, &QToolButton::clicked, bar, sync);
    QObject::connect(moreKinds, &QToolButton::clicked, bar, sync);
    if (KoToolManager *tm = KoToolManager::instance()) {
        QObject::connect(tm, &KoToolManager::changedTool, bar, [mwGuard](KoCanvasController *) {
            if (mwGuard) updateBalloonBar(mwGuard, true);
        });
    }
    bar->adjustSize();
}
