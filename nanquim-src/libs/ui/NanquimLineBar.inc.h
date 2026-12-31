/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Camada de traço na tela: criar, a escolha da borracha e a barra de "Corrigir linha".
// O trabalho mora em NanquimLines.cpp e NanquimLineTool.cpp.
// ---------------------------------------------------------------------------
const QString LINE_BAR_ID = QStringLiteral("nanquimLineBar");
const QString LINE_PICKED_BAR_ID = QStringLiteral("nanquimLinePickedBar");
const QString LINE_ERASER_BAR_ID = QStringLiteral("nanquimLineEraserBar");
QPointer<NanquimOverlay> s_lineBarOverlay, s_linePickedOverlay, s_lineEraserOverlay;

void newLineLayer(KisMainWindow *mw)
{
    if (!mw || !NanquimLine::addLineLayer(mw->viewManager())) return;
    if (QAction *brush = act(mw, "KritaShape/KisToolBrush")) brush->trigger();
    showToast(mw, i18n("Camada de traço criada. Cada linha continua podendo ser corrigida."));
}

/// liga ou desliga a memória das linhas na camada ativa; o desenho não muda
void toggleLineLayer(KisMainWindow *mw)
{
    KisViewManager *vm = mw ? mw->viewManager() : nullptr;
    KisNodeSP node = vm ? vm->activeNode() : KisNodeSP();
    if (!node || !vm->image() || !node->inherits("KisPaintLayer")) return;
    const bool on = NanquimLine::isLineLayer(node);
    vm->image()->undoAdapter()->addCommand(on ? NanquimLine::forgetLinesCommand(node) : NanquimLine::keepLinesCommand(node));
    NanquimLine::attach(vm->image());
    showToast(mw, on ? i18n("Agora é uma camada comum. O desenho ficou igual.")
                     : i18n("A partir de agora, cada linha nova fica guardada."));
    syncLiveLayers(mw);
}

void updateLineBars(KisMainWindow *mw, bool animate)
{
    if (!mw) return;
    // também no Clássico: ali "Opções da ferramenta" costuma estar atrás de outra aba
    KoToolManager *tm = KoToolManager::instance();
    const bool fixing = drawingOnScreen(mw) && tm && tm->activeToolId() == QLatin1String(NanquimLine::TOOL_ID);
    const NanquimLine::Options *now = NanquimLine::Options::instance();
    setContextBar(mw, LINE_BAR_ID, fixing, QStringLiteral("Barra de corrigir linha"), s_lineBarOverlay, animate);
    setContextBar(mw, LINE_PICKED_BAR_ID, fixing && now->mode() == NanquimLine::Pick && mw->viewManager() && NanquimLine::hasChosen(mw->viewManager()->activeNode()),
                  QStringLiteral("Barra das linhas escolhidas"), s_linePickedOverlay, animate);
    KisViewManager *vm = mw->viewManager();
    KisCanvasResourceProvider *brush = vm ? vm->canvasResourceProvider() : nullptr;
    // a pergunta só faz sentido com a borracha na mão e uma camada de traço embaixo dela
    const bool want = drawingOnScreen(mw) && brush && tm && tm->activeToolId() == QLatin1String("KritaShape/KisToolBrush")
        && NanquimLine::isLineLayer(vm->activeNode())
        && (brush->eraserMode() || brush->currentCompositeOp() == COMPOSITE_ERASE);
    setContextBar(mw, LINE_ERASER_BAR_ID, want, QStringLiteral("Barra da borracha"), s_lineEraserOverlay, animate);
    syncLiveLayers(mw); // a barra da borracha já traz "Corrigir linha"
}

void buildLineEraserBar(KisMainWindow *mw)
{
    using namespace NanquimLine;
    QFrame *bar = newContextBar(mw, LINE_ERASER_BAR_ID);
    QPointer<KisMainWindow> guard(mw);
    struct Item { EraserMode mode; const char *label; const char *tip; };
    const Item items[] = {
        {EraseToCrossing, "Até o cruzamento", "Apaga a sobra da linha até onde ela encontra outra"},
        {EraseWhole, "Traço inteiro", "Apaga a linha toda num toque"},
        {EraseNormal, "Borracha normal", "Apaga só por onde a borracha passa"},
    };
    QList<QPair<QToolButton*, EraserMode>> buttons;
    for (const Item &m : items) {
        QToolButton *b = contextBarButton(bar, i18n(m.label), i18n(m.tip), true);
        const EraserMode mode = m.mode;
        QObject::connect(b, &QToolButton::clicked, bar, [mode]() { Options::instance()->setEraser(mode); });
        buttons << qMakePair(b, mode);
    }
    contextBarDivider(bar);
    QToolButton *fix = contextBarButton(bar, i18n("Corrigir linha"), i18n("Puxar, empurrar, engrossar, suavizar, ligar e escolher as linhas desta camada"));
    QObject::connect(fix, &QToolButton::clicked, bar, [guard]() {
        if (QAction *tool = guard ? act(guard, TOOL_ID) : nullptr) tool->trigger();
    });
    const auto sync = [buttons]() {
        for (const auto &p : buttons) p.first->setChecked(Options::instance()->eraser() == p.second);
    };
    sync();
    QObject::connect(Options::instance(), &Options::changed, bar, sync);
    for (const auto &p : buttons) QObject::connect(p.first, &QToolButton::clicked, bar, sync);

    const auto refresh = [guard]() {
        QTimer::singleShot(0, guard.data(), [guard]() { updateLineBars(guard, true); });
    };
    if (KoToolManager *tm = KoToolManager::instance()) {
        QObject::connect(tm, &KoToolManager::changedTool, bar, [guard, refresh, tm](KoCanvasController *) {
            refresh();
            // Transformar só conhece pontos e borraria as linhas. Numa camada de traço, as mesmas alças
            // aparecem em volta das linhas, e elas são pintadas de novo no tamanho pedido.
            if (guard && tm->activeToolId() == QLatin1String("KisToolTransform")) {
                QTimer::singleShot(0, guard.data(), [guard, tm]() {
                    if (!guard || tm->activeToolId() != QLatin1String("KisToolTransform") || !chooseForTransform(guard->viewManager())) return;
                    if (QAction *tool = act(guard, TOOL_ID)) tool->trigger();
                    showToast(guard, i18n("As linhas são refeitas no tamanho novo, sem borrar. Para moldar, use Empurrar."));
                });
            }
        });
    }
    if (KisViewManager *vm = mw->viewManager()) {
        QObject::connect(vm->canvasResourceProvider(), &KisCanvasResourceProvider::sigEffectiveCompositeOpChanged, bar, refresh);
        QObject::connect(vm->canvasResourceProvider(), &KisCanvasResourceProvider::sigNodeChanged, bar, [refresh](const KisNodeSP) { refresh(); });
    }
    // "Corrigir linha" aparece com a primeira linha da camada e some se o desfazer tirar a última
    auto had = std::make_shared<bool>(false);
    QObject::connect(Options::instance(), &Options::linesChanged, bar, [guard, had]() {
        const bool has = guard && guard->viewManager() && hasLines(guard->viewManager()->activeNode());
        if (has != *had) syncLiveLayers(guard);
        *had = has;
        if (guard && !Options::instance()->chosen().isEmpty()) updateLineBars(guard, true); // o desfazer pode ter levado as escolhidas
    });
    QObject::connect(mw, &KisMainWindow::activeViewChanged, bar, [guard, refresh]() {
        KisView *view = guard ? guard->activeView() : nullptr;
        // é o que faz as linhas irem para o arquivo ao salvar
        if (view && view->image()) attach(KisImageSP(view->image()));
        Options::instance()->choose({});
        refresh();
    });
    bar->adjustSize();

    // no "+" do painel de camadas, junto com os outros tipos (é por onde se cria camada no Clássico)
    QDockWidget *layers = findDock(mw, {QStringLiteral("KisLayerBox")});
    QToolButton *add = layers ? layers->findChild<QToolButton*>(QStringLiteral("bnAdd")) : nullptr;
    if (QMenu *menu = add ? add->menu() : nullptr) {
        QAction *line = new QAction(i18n("Camada de traço"), menu);
        QObject::connect(line, &QAction::triggered, mw, [guard]() { newLineLayer(guard); });
        QObject::connect(menu, &QMenu::aboutToShow, line, [menu, line]() {
            line->setIcon(KisIconUtils::loadIcon("nanquim_line"));
            if (!menu->actions().contains(line)) menu->insertAction(menu->actions().value(1), line);
        });
    }
}

void buildLineBar(KisMainWindow *mw)
{
    using namespace NanquimLine;
    QFrame *bar = newContextBar(mw, LINE_BAR_ID);
    QPointer<KisMainWindow> guard(mw);

    struct ModeItem { EditMode mode; const char *label; const char *tip; };
    const ModeItem items[] = {
        {Pull, "Puxar", "Pegue a linha em qualquer ponto e arraste"},
        {Push, "Empurrar", "Passe por cima para moldar: leva junto todas as linhas embaixo do pincel"},
        {Thicker, "Engrossar", "Passe por cima do trecho que deve ficar mais grosso"},
        {Thinner, "Afinar", "Passe por cima do trecho que deve ficar mais fino"},
        {Smoother, "Suavizar", "Passe por cima do trecho tremido"},
        {Join, "Ligar", "Arraste de uma ponta até a outra, ou toque no vão entre elas"},
        {Pick, "Escolher", "Toque nas linhas ou cerque com um laço para mover, girar, aumentar ou trocar"},
    };
    QList<QPair<QToolButton*, EditMode>> modeButtons;
    for (const ModeItem &m : items) {
        QToolButton *b = contextBarButton(bar, i18n(m.label), i18n(m.tip), true);
        const EditMode mode = m.mode;
        QObject::connect(b, &QToolButton::clicked, bar, [mode]() { Options::instance()->setMode(mode); });
        modeButtons << qMakePair(b, mode);
    }
    contextBarDivider(bar);

    const QStringList reaches = {i18n("Alcance curto"), i18n("Alcance médio"), i18n("Alcance longo")};
    QMenu *reachMenu = new QMenu(bar);
    for (int i = 0; i < reaches.size(); i++) {
        QObject::connect(reachMenu->addAction(reaches[i]), &QAction::triggered, bar, [i]() { Options::instance()->setReach(i); });
    }
    QToolButton *reach = contextBarMenu(bar, i18n("Quanto da linha acompanha a caneta. Com zoom, corrige detalhes"), reachMenu);

    QToolButton *all = contextBarButton(bar, QString(), i18n("Escolhe ou solta todas as linhas da camada"));
    QObject::connect(all, &QToolButton::clicked, bar, [guard]() {
        if (guard) applyToChosen(guard->viewManager(), Options::instance()->chosen().isEmpty() ? ChooseAll : ChooseNone);
    });
    // os dois dividem o mesmo lugar: a barra não muda de largura, e o próximo modo continua embaixo do dedo
    bar->ensurePolished();
    int slot = 0;
    for (const QString &text : reaches + QStringList{i18n("Escolher todas"), i18n("Soltar todas")}) {
        reach->setText(text);
        slot = qMax(slot, reach->sizeHint().width());
    }
    reach->setFixedWidth(slot);
    all->setFixedWidth(slot);

    // o que fazer com as linhas escolhidas, logo acima
    QFrame *picked = newContextBar(mw, LINE_PICKED_BAR_ID);
    struct ActionItem { ChosenAction action; const char *label; const char *tip; };
    const ActionItem actions[] = {
        {UseColor, "Usar a cor atual", "Passa as linhas escolhidas para a cor da frente"},
        {UseBrush, "Usar o pincel atual", "Refaz as linhas escolhidas com o pincel da mão"},
        {Duplicate, "Duplicar", "Cria uma cópia das linhas escolhidas"},
        {Remove, "Apagar", "Apaga as linhas escolhidas"},
    };
    for (const ActionItem &a : actions) {
        QToolButton *b = contextBarButton(picked, i18n(a.label), i18n(a.tip));
        const ChosenAction action = a.action;
        QObject::connect(b, &QToolButton::clicked, picked, [guard, action]() {
            if (guard) applyToChosen(guard->viewManager(), action);
        });
    }
    picked->setProperty("nanquimAbove", true);
    picked->adjustSize();

    const auto sync = [guard, modeButtons, reach, reaches, all]() {
        const Options *now = Options::instance();
        for (const auto &p : modeButtons) p.first->setChecked(now->mode() == p.second);
        reach->setText(reaches[now->reach()]);
        reach->setEnabled(now->mode() != Join);
        reach->setVisible(now->mode() != Pick);
        all->setVisible(now->mode() == Pick);
        all->setText(now->chosen().isEmpty() ? i18n("Escolher todas") : i18n("Soltar todas"));
        if (guard) updateLineBars(guard, true);
    };
    sync();
    QObject::connect(Options::instance(), &Options::changed, bar, sync);
    // o toque troca a marca do botão na hora; ela volta a seguir o modo escolhido
    for (const auto &p : modeButtons) QObject::connect(p.first, &QToolButton::clicked, bar, sync);
    bar->adjustSize();
}

LiveLayerKind lineLayerKind()
{
    return LiveLayerKind{i18n("Corrigir linha"), i18n("Puxar, empurrar, engrossar, suavizar, ligar e escolher as linhas desta camada"),
        [](KisMainWindow *mw, KisNodeSP node) {
            KoToolManager *tm = KoToolManager::instance();
            QFrame *eraser = mw->findChild<QFrame*>(LINE_ERASER_BAR_ID);
            return NanquimLine::hasLines(node) && tm && tm->activeToolId() != QLatin1String(NanquimLine::TOOL_ID)
                && !(eraser && eraser->property("nanquimSelOpen").toBool());
        },
        [](KisMainWindow *mw, KisNodeSP) {
            if (QAction *tool = act(mw, NanquimLine::TOOL_ID)) tool->trigger();
        },
        [](KisMainWindow *) {}};
}
