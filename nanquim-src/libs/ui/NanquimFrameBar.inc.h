/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Barra do Requadro no modo Tablet, irmã da barra do Balão. No Clássico, as
// mesmas escolhas ficam em "Opções da ferramenta" (NanquimFrameTool.cpp).
// ---------------------------------------------------------------------------
const QString FRAME_BAR_ID = QStringLiteral("nanquimFrameBar");
QPointer<NanquimOverlay> s_frameBarOverlay;

void updateFrameBar(KisMainWindow *mw, bool animate)
{
    updateContextBar(mw, FRAME_BAR_ID, NanquimFrame::TOOL_ID, QStringLiteral("Barra do requadro"),
                     s_frameBarOverlay, animate);
}

void placeContextBars(KisMainWindow *mw)
{
    for (const QString &id : {SELECTION_BAR_ID, BALLOON_BAR_ID, FRAME_BAR_ID, LINE_BAR_ID, LINE_PICKED_BAR_ID, LINE_ERASER_BAR_ID}) placeContextBar(mw, id);
}

void updateContextBars(KisMainWindow *mw, bool animate)
{
    updateSelectionBar(mw, animate);
    updateBalloonBar(mw, animate);
    updateFrameBar(mw, animate);
    updateLineBars(mw, animate);
}

void buildFrameBar(KisMainWindow *mw)
{
    using namespace NanquimFrame;
    QFrame *bar = newContextBar(mw, FRAME_BAR_ID);
    QPointer<KisMainWindow> mwGuard(mw);

    struct ModeItem { Mode mode; const char *label; const char *tip; };
    const ModeItem items[] = {
        {Cut, "Cortar", "Risque de um lado ao outro: o quadro vira dois, no ângulo do risco"},
        {Rect, "Retângulo", "Arrastar de um canto ao outro"},
        {Corners, "Polígono", "Tocar em cada canto; para fechar, tocar no primeiro"},
        {Hand, "À mão", "Desenhar o contorno livre"},
        {Adjust, "Ajustar", "Puxar cantos e bordas, ou mover o quadro inteiro"},
        {Erase, "Apagar", "Tocar no quadro"},
    };
    QList<QPair<QToolButton*, Mode>> modeButtons;
    for (const ModeItem &m : items) {
        QToolButton *b = contextBarButton(bar, i18n(m.label), i18n(m.tip), true);
        const Mode mode = m.mode;
        QObject::connect(b, &QToolButton::clicked, bar, [mode]() { Options::instance()->setMode(mode); });
        modeButtons << qMakePair(b, mode);
        if (mode == Hand) contextBarDivider(bar);
    }
    contextBarDivider(bar);

    const QStringList gutters = {i18n("Sem calha"), i18n("Calha fina"), i18n("Calha média"), i18n("Calha larga")};
    QMenu *gutterMenu = new QMenu(bar);
    for (int i = 0; i < gutters.size(); i++) {
        QObject::connect(gutterMenu->addAction(gutters[i]), &QAction::triggered, bar,
                         [i]() { Options::instance()->setGutter(Size(i)); });
    }
    QToolButton *gutter = contextBarMenu(bar, i18n("Espaço que o corte abre entre os quadros"), gutterMenu);

    const QStringList borders = {i18n("Borda fina"), i18n("Borda média"), i18n("Borda grossa")};
    QMenu *borderMenu = new QMenu(bar);
    for (int i = 0; i < borders.size(); i++) {
        QObject::connect(borderMenu->addAction(borders[i]), &QAction::triggered, bar, [i, mwGuard]() {
            Options::instance()->setBorder(Size(i + 1));
            if (mwGuard) applyBorder(mwGuard->viewManager());
        });
    }
    QToolButton *border = contextBarMenu(bar, i18n("Grossura da borda de todos os quadros da página"), borderMenu);
    contextBarDivider(bar);

    QToolButton *cover = contextBarButton(bar, i18n("Tapar fora"),
                                          i18n("Esconde de branco a arte que passa da borda, sem apagar nada"), true);
    QObject::connect(cover, &QToolButton::clicked, bar, [mwGuard, cover](bool on) {
        if (!mwGuard) return;
        if (setCover(mwGuard->viewManager(), on)) return;
        cover->setChecked(false);
        showToast(mwGuard, i18n("Crie um requadro primeiro"));
    });
    QToolButton *ready = contextBarButton(bar, i18n("Prontos…"), i18n("Arranjos prontos de página"));
    ready->setProperty("nanquimExtra", true);   // também está na Central de Quadrinhos
    QObject::connect(ready, &QToolButton::clicked, bar, [mwGuard]() {
        if (mwGuard) showComicsSheet(mwGuard, 0);
    });

    auto sync = [mwGuard, bar, modeButtons, gutter, gutters, border, borders, cover]() {
        const Options *now = Options::instance();
        for (const auto &p : modeButtons) p.first->setChecked(now->mode() == p.second);
        gutter->setText(gutters[now->gutter()]);
        border->setText(borders[now->border() - 1]);
        cover->setChecked(mwGuard && hasCover(mwGuard->viewManager()));
        if (mwGuard && bar->isVisible()) placeContextBar(mwGuard, FRAME_BAR_ID);
    };
    sync();
    QObject::connect(Options::instance(), &Options::changed, bar, sync);
    // o toque troca a marca do botão na hora; ela volta a seguir o modo escolhido
    for (const auto &p : modeButtons) QObject::connect(p.first, &QToolButton::clicked, bar, sync);
    if (KoToolManager *tm = KoToolManager::instance()) {
        QObject::connect(tm, &KoToolManager::changedTool, bar, [mwGuard](KoCanvasController *) {
            if (mwGuard) updateFrameBar(mwGuard, true);
        });
    }
    bar->adjustSize();
}
