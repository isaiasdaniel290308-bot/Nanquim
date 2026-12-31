/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Menu "Nanquim" (na barra de menus; no modo Tablet ele aparece dentro de "Mais")
// e troca entre os modos de interface Tablet e Clássico
// ---------------------------------------------------------------------------
void switchUiMode(KisMainWindow *mw)
{
    const bool toClassic = !isClassicMode();
    KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
    cfg.writeEntry("uiMode", toClassic ? QStringLiteral("classic") : QStringLiteral("tablet"));
    cfg.writeEntry("classicArrangedV4", false);
    cfg.sync();
    QMessageBox::information(mw, QStringLiteral("Nanquim"),
        (toClassic ? i18n("Modo Clássico escolhido: menus no topo, barras do Krita e painéis fixos.")
                   : i18n("Modo Tablet escolhido: barra do Nanquim, ferramentas à esquerda e painéis em um toque."))
        + QStringLiteral("\n\n")
        + i18n("Salve o seu desenho, feche o Nanquim (tire-o da lista de apps recentes) e abra de novo para trocar."));
}

void arrangeClassic(KisMainWindow *mw);

void fillNanquimMenu(KisMainWindow *mw, QMenu *menu)
{
    menu->clear();
    QAction *mode = menu->addAction(isClassicMode() ? i18n("Interface: mudar para o modo Tablet")
                                                    : i18n("Interface: mudar para o modo Clássico"));
    QObject::connect(mode, &QAction::triggered, mw, [mw]() { switchUiMode(mw); });
    if (s_classic) {
        QAction *arrange = menu->addAction(i18n("Arrumar os painéis do modo Clássico"));
        arrange->setEnabled(mw->activeView() != nullptr);
        QObject::connect(arrange, &QAction::triggered, mw, [mw]() { arrangeClassic(mw); });
    }
    menu->addSeparator();
    QAction *insert = menu->addAction(i18n("Inserir imagem como camada…"));
    insert->setEnabled(mw->activeView() != nullptr);
    QObject::connect(insert, &QAction::triggered, mw, [mw]() { insertImageAsLayer(mw); });
    QMenu *chapterMenu = menu->addMenu(i18n("Adicionar este desenho a um capítulo"));
    KisView *activeView = mw->activeView();
    const QString docPath = activeView && activeView->document() ? activeView->document()->path() : QString();
    chapterMenu->setEnabled(activeView != nullptr);
    if (docPath.isEmpty()) {
        QAction *needSave = chapterMenu->addAction(i18n("Salve o desenho primeiro"));
        needSave->setEnabled(false);
    } else {
        Q_FOREACH (const ChapterStore::Chapter &c, ChapterStore::instance()->chapters()) {
            QAction *a = chapterMenu->addAction(c.name);
            a->setCheckable(true);
            a->setChecked(c.pages.contains(docPath));
            const QString id = c.id;
            QObject::connect(a, &QAction::triggered, mw, [id, docPath](bool on) {
                if (on) ChapterStore::instance()->addPage(id, docPath);
                else ChapterStore::instance()->removePage(id, docPath);
            });
        }
        chapterMenu->addSeparator();
        QAction *newChapter = chapterMenu->addAction(i18n("Novo capítulo…"));
        QObject::connect(newChapter, &QAction::triggered, mw, [mw, docPath]() {
            showChapterSheet(mw, QString(), [docPath](const QString &id) { ChapterStore::instance()->addPage(id, docPath); });
        });
    }
    QAction *hubAction = menu->addAction(i18n("Quadrinhos: mangá, requadros e webtoon…"));
    hubAction->setEnabled(mw->activeView() != nullptr);
    QObject::connect(hubAction, &QAction::triggered, mw, [mw]() { showComicHubSheet(mw); });
    QAction *panelsAction = menu->addAction(i18n("Requadros e balões…"));
    panelsAction->setEnabled(mw->activeView() != nullptr);
    QObject::connect(panelsAction, &QAction::triggered, mw, [mw]() { showComicsSheet(mw, 0); });
    QAction *exportAction = menu->addAction(i18n("Exportar…"));
    exportAction->setEnabled(mw->activeView() != nullptr);
    QObject::connect(exportAction, &QAction::triggered, mw, [mw]() { showExport(mw); });
    QAction *brushSettings = menu->addAction(i18n("Ajustes do pincel…"));
    brushSettings->setEnabled(mw->activeView() != nullptr);
    QObject::connect(brushSettings, &QAction::triggered, mw, [mw]() { showBrushSettings(mw); });
    QAction *timelapse = menu->addAction(i18n("Time-lapse…"));
    timelapse->setEnabled(mw->activeView() != nullptr);
    QObject::connect(timelapse, &QAction::triggered, mw, [mw]() { showTimelapse(mw); });
    menu->addSeparator();
    QAction *guide = menu->addAction(i18n("Boas-vindas e guia rápido"));
    QObject::connect(guide, &QAction::triggered, mw, [mw]() { showWelcome(mw, false); });
    QAction *customize = menu->addAction(i18n("Personalizar aparência…"));
    QObject::connect(customize, &QAction::triggered, mw, [mw]() { showCustomize(mw); });
    QAction *settings = menu->addAction(i18n("Configurações do Nanquim…"));
    QObject::connect(settings, &QAction::triggered, mw, [mw]() { showSettings(mw); });
    QAction *about = menu->addAction(i18n("Sobre e créditos"));
    QObject::connect(about, &QAction::triggered, mw, [mw]() { showAbout(mw); });
}

void buildNanquimMenu(KisMainWindow *mw)
{
    QMenu *menu = new QMenu(QStringLiteral("Nanquim"), mw->menuBar());
    menu->setObjectName(QStringLiteral("nanquimMenu"));
    mw->menuBar()->addMenu(menu);
    fillNanquimMenu(mw, menu);
    QObject::connect(menu, &QMenu::aboutToShow, mw, [mw, menu]() { fillNanquimMenu(mw, menu); });
}


// Painéis do modo Clássico no estilo do protótipo: fundo #34332e, títulos discretos,
// campos e botões arredondados e o destaque do Nanquim na seleção. Só nos painéis, para
// não pesar o resto da janela (folha de estilo em tudo deixaria a tela mais lenta).
const char *CLASSIC_DOCK_STYLE =
    "QDockWidget { color: #cfcabf; font-size: 12px; }"
    "QDockWidget > QWidget { background: #34332e; }"
    "KoDockWidgetTitleBar { background: #34332e; border-top: 1px solid #4a4842; min-height: 26px; }"
    "KoDockWidgetTitleBar QLabel { color: #cfcabf; font-weight: 600; font-size: 12px; padding-left: 4px; }"
    "QMenu { background: #2e2d29; border: 1px solid #4a4842; color: #eeeae0; padding: 4px; }"
    "QMenu::item { padding: 6px 18px; border-radius: 6px; }"
    "QMenu::item:selected { background: #2a3d38; }"
    "QAbstractScrollArea, QAbstractScrollArea > QWidget { background: #2e2d29; border: none; }"
    "QAbstractItemView { background: #2e2d29; alternate-background-color: #34332e; border: none; outline: 0; color: #eeeae0; }"
    "QAbstractItemView::item { padding: 4px 6px; border-radius: 6px; color: #eeeae0; }"
    "QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox { background: #2e2d29; border: 1px solid #524f48;"
    "  border-radius: 6px; color: #eeeae0; padding: 3px 8px; min-height: 22px; }"
    "QComboBox::drop-down { border: none; width: 20px; }"
    "QComboBox::down-arrow { image: nq-desce; width: 10px; height: 10px; }"
    "QComboBox QAbstractItemView { background: #2e2d29; border: 1px solid #4a4842; color: #eeeae0; }"
    "QPushButton, QToolButton { background: #34332e; border: 1px solid #524f48; border-radius: 6px;"
    "  color: #eeeae0; padding: 3px 8px; min-height: 22px; }"
    "QToolButton { padding: 3px; }"
    "QPushButton:pressed, QToolButton:pressed { background: #3a3934; border-color: #3e8e7e; }"
    "QPushButton:checked, QToolButton:checked { background: #2a3d38; border-color: #3e8e7e; }"
    "KoDockWidgetTitleBar QAbstractButton, KoDockWidgetTitleBarButton { background: transparent; border: none; min-height: 0; padding: 0; }"
    "QTabBar::tab { background: transparent; color: #a8a398; padding: 6px 12px; border: none; }"
    "QTabBar::tab:selected { color: #eeeae0; border-bottom: 2px solid #3e8e7e; }"
    // controles do Krita dentro das opções da ferramenta: mesmas formas do Nanquim
    "QLabel { color: #cfcabf; }"
    "QCheckBox, QRadioButton { color: #eeeae0; spacing: 8px; }"
    "QCheckBox::indicator { width: 18px; height: 18px; border-radius: 5px; border: 1.5px solid #7a766d; background: #2e2d29; }"
    "QCheckBox::indicator:checked { background: #2f7568; border-color: #6fbfad; image: nq-visto; }"
    "QRadioButton::indicator { width: 18px; height: 18px; border-radius: 9px; border: 1.5px solid #7a766d; background: #2e2d29; }"
    "QRadioButton::indicator:checked { background: #2f7568; border-color: #6fbfad; image: nq-ponto; }"
    "QGroupBox { border: 1px solid #4a4842; border-radius: 10px; margin-top: 18px; padding: 8px 6px 6px; }"
    "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: #a8a398; }"
    "QSlider::groove:horizontal { height: 4px; border-radius: 2px; background: #4a4842; }"
    "QSlider::sub-page:horizontal { height: 4px; border-radius: 2px; background: #6fbfad; }"
    "QSlider::handle:horizontal { background: #eeeae0; width: 18px; height: 18px; margin: -7px 0; border-radius: 9px; }";

void styleClassicDocks(KisMainWindow *mw, bool force = false)
{
    const NanquimTheme::Palette &tp = NanquimTheme::palette();
    // Camada/item selecionado: fundo elevado escuro + filete lateral nítido
    // (evita bloco branco inteiro que apagava os ícones claros do Krita).
    const QString selItemRule = QStringLiteral(
        " QAbstractItemView { selection-background-color: %1; selection-color: %2; color: %2; }"
        " QAbstractItemView::item { color: %2; }"
        " QAbstractItemView::item:selected { background: %1; color: %2; border-left: 3px solid %3; }")
        .arg(tp.accentTint.name(), tp.text.name(), NanquimTheme::layerSelectBarColor().name());
    const QString baseQss = NanquimTheme::recolorStyle(QLatin1String(CLASSIC_DOCK_STYLE))
                          + selItemRule
                          + NanquimTheme::panelTextureRule(QStringLiteral("QDockWidget > QWidget"));
    const QString layerExtra = NanquimTheme::layerBackgroundRule();

    const QStringList ids = {QStringLiteral("ColorSelectorNg"), QStringLiteral("WideGamutColorSelector"),
                             QStringLiteral("History"), QStringLiteral("sharedtooldocker"),
                             QStringLiteral("KisLayerBox"), QStringLiteral("PresetDocker")};
    Q_FOREACH (const QString &id, ids) {
        QDockWidget *dw = mw->dockWidget(id);
        if (!dw || (!force && dw->property("nanquimStyled").toBool())) continue;
        dw->setProperty("nanquimStyled", true);
        if (id == QLatin1String("KisLayerBox") && !layerExtra.isEmpty()) {
            dw->setStyleSheet(baseQss + layerExtra);
        } else {
            dw->setStyleSheet(baseQss);
        }
        // propaga paleta completa para o painel e todos os filhos (ex.: barra de Opacidade)
        QPalette pal = dw->palette();
        pal.setColor(QPalette::Highlight, id == QLatin1String("KisLayerBox")
                                              ? NanquimTheme::layerSliderColor()
                                              : tp.accentTint2);
        pal.setColor(QPalette::HighlightedText, tp.text);
        pal.setColor(QPalette::Text, tp.text);
        pal.setColor(QPalette::WindowText, tp.text);
        pal.setColor(QPalette::ButtonText, tp.text);
        pal.setColor(QPalette::Base, tp.surface);
        pal.setColor(QPalette::AlternateBase, tp.elevated);
        pal.setColor(QPalette::Window, tp.surface);
        pal.setColor(QPalette::Button, tp.elevated);
        dw->setPalette(pal);
        const QList<QWidget*> kids = dw->findChildren<QWidget*>();
        for (QWidget *ch : kids) {
            if (!ch) continue;
            ch->setPalette(pal);
        }
    }
    // títulos em português como no protótipo
    const QList<QPair<QString, QString>> titles = {
        {QStringLiteral("ColorSelectorNg"), i18n("Cor")},
        {QStringLiteral("WideGamutColorSelector"), i18n("Cor")},
        {QStringLiteral("History"), i18n("Histórico")},
        {QStringLiteral("KisLayerBox"), i18n("Camadas")},
        {QStringLiteral("sharedtooldocker"), i18n("Opções da ferramenta")},
    };
    for (const auto &p : titles) {
        if (QDockWidget *dw = mw->dockWidget(p.first)) dw->setWindowTitle(p.second);
    }
}

// Modo Clássico: arranjo de desktop. Menus e barras do Krita no topo, caixa de
// ferramentas à esquerda e, à direita, cor (com as opções da ferramenta em aba)
// em cima das camadas. Aplicado uma vez a cada troca de modo; depois vale o que
// o usuário arrumar.
void arrangeClassic(KisMainWindow *mw)
{
    Q_FOREACH (KisToolBar *tb, mw->toolBars()) {
        const QString name = tb->objectName();
        tb->setVisible(name == QLatin1String("mainToolBar") || name == QLatin1String("editToolBar")
                       || name == OLD_TOP_ID);
    }
    Q_FOREACH (QDockWidget *dw, mw->dockWidgets()) {
        dw->hide();
        dw->setMinimumWidth(0);
    }
    auto place = [mw](const QStringList &ids, Qt::DockWidgetArea area) -> QDockWidget* {
        QDockWidget *dw = findDock(mw, ids);
        if (dw) {
            dw->setFloating(false);
            mw->addDockWidget(area, dw);
            dw->show();
        }
        return dw;
    };
    // Arranjo do protótipo "Clássico": ferramentas à esquerda; ao lado da tela,
    // a coluna de pincéis rápidos; à direita, cor em cima, histórico e opções
    // da ferramenta em abas no meio, camadas embaixo.
    QDockWidget *toolbox = place({TOOLBOX_ID}, Qt::LeftDockWidgetArea);
    // coluna de pincéis do Nanquim (a lista do Krita continua em Configuração → Áreas Acopláveis)
    QDockWidget *brushes = mw->findChild<QDockWidget*>(BRUSH_DOCK_ID);
    if (brushes) {
        brushes->setFloating(false);
        mw->addDockWidget(Qt::RightDockWidgetArea, brushes);
        brushes->show();
    } else {
        brushes = place({QStringLiteral("PresetDocker")}, Qt::RightDockWidgetArea);
    }
    QDockWidget *color = place({QStringLiteral("ColorSelectorNg"), QStringLiteral("WideGamutColorSelector")},
                               Qt::RightDockWidgetArea);
    QDockWidget *history = place({QStringLiteral("History")}, Qt::RightDockWidgetArea);
    QDockWidget *options = place({QStringLiteral("sharedtooldocker")}, Qt::RightDockWidgetArea);
    QDockWidget *layers = place({QStringLiteral("KisLayerBox")}, Qt::RightDockWidgetArea);
    if (brushes && color) {
        mw->splitDockWidget(brushes, color, Qt::Horizontal);
    }
    QDockWidget *middle = history ? history : options;
    if (color && middle) {
        mw->splitDockWidget(color, middle, Qt::Vertical);
    }
    if (middle && layers) {
        mw->splitDockWidget(middle, layers, Qt::Vertical);
    } else if (color && layers) {
        mw->splitDockWidget(color, layers, Qt::Vertical);
    }
    if (history && options) {
        mw->tabifyDockWidget(history, options);
        history->raise();
    }
    const int side = qBound(280, mw->width() / 5, 380);
    if (brushes && color) {
        mw->resizeDocks({brushes, color}, {qBound(88, mw->width() / 20, 110), side}, Qt::Horizontal);
    } else if (color) {
        mw->resizeDocks({color}, {side}, Qt::Horizontal);
    }
    if (color && middle && layers) {
        const int h = mw->height();
        mw->resizeDocks({color, middle, layers}, {h * 30 / 100, h * 25 / 100, h * 45 / 100}, Qt::Vertical);
    }
    Q_UNUSED(toolbox);
    styleClassicDocks(mw);
}


// ===========================================================================
// Identidade visual do Nanquim em todas as áreas (protótipo "Identidade visual")
// ===========================================================================

// Folha de estilo comum às janelas do Nanquim: fundo #2e2d29, títulos de seção
// em maiúsculas espaçadas, botão principal com o degradê da gota, chips em pílula.
const char *SHEET_STYLE =
    "QDialog#nanquimSheet { background: " NQ_RELEVO3_BG "; border: 1px solid " NQ_RELEVO3_BORDA "; border-radius: 14px; }"
    "QDialog#nanquimSheet QLabel { color: #eeeae0; background: transparent; }"
    "QLabel#nqSection { color: #a8a398; font-size: 14px; font-weight: 600; }"
    "QLabel#nqTitle { font-size: 24px; font-weight: 700; }"
    "QLabel#nqHint { color: #a8a398; font-size: 12px; }"
    "QLabel#nqBody { color: #cfcabf; font-size: 14px; }"
    "QLabel#nqItem { font-size: 14px; font-weight: 600; }"
    "QLabel#nqSmall { color: #a8a398; font-size: 12px; }"
    "QLabel#nqItem:disabled, QLabel#nqSmall:disabled { color: #7a766d; }"
    "QPushButton { min-height: 44px; padding: 0 18px; border-radius: 10px; border: 1px solid #4a4842;"
    "  background: #34332e; color: #eeeae0; font-size: 14px; font-weight: 600; }"
    "QPushButton:pressed { background: #4a4842; border-color: #3e8e7e; }"
    "QPushButton:disabled { color: #7a766d; }"
    "QPushButton#nqPrimary { border: none; color: #ffffff; font-weight: 700;"
    "  background: #2f7568; }"
    "QPushButton#nqGhost { border: none; background: transparent; }"
    "QPushButton#nqDanger { border: none; background: transparent; color: #ff6b8b; }"
    "QPushButton#nqClose { border: none; background: transparent; min-width: 44px; max-width: 44px; padding: 0; font-size: 20px; }"
    "QPushButton.nqChip { min-height: 34px; padding: 0 13px; border-radius: 17px; font-size: 14px; }"
    "QPushButton.nqChip:checked { border: none; color: #ffffff;"
    "  background: #2f7568; }"
    "QPushButton.nqCard { min-height: 64px; border-radius: 14px; padding: 8px; }"
    "QPushButton.nqCard[nqTall=\"true\"] { min-height: 110px; }"
    "QPushButton.nqCard:checked { background: #2a3d38; border: 2px solid #3e8e7e; }"
    "QPushButton.nqSwatch { min-height: 44px; max-height: 44px; min-width: 44px; max-width: 44px; padding: 0; border-radius: 10px; }"
    "QPushButton.nqSwatch:checked { border: 2px solid #3e8e7e; }"
    "QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit { min-height: 40px; padding: 0 10px; border-radius: 10px;"
    "  border: 1px solid #7a766d; background: #2e2d29; color: #eeeae0; font-size: 14px; }"
    "QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QPlainTextEdit:focus { border: 2px solid #3e8e7e; }"
    "QPlainTextEdit { padding: 8px 10px; }"
    "QComboBox::drop-down { border: none; width: 28px; }"
    "QComboBox::down-arrow { image: nq-desce; width: 12px; height: 12px; }"
    "QComboBox QAbstractItemView { background: #2e2d29; color: #eeeae0; border: 1px solid #4a4842; selection-background-color: #2a3d38; }"
    "QCheckBox { color: #eeeae0; font-size: 14px; spacing: 12px; min-height: 36px; }"
    "QCheckBox::indicator { width: 22px; height: 22px; border-radius: 6px; border: 2px solid #7a766d; background: #2e2d29; }"
    "QCheckBox::indicator:checked { border-color: #6fbfad;"
    "  background: #2f7568; image: nq-visto; }"
    "QSlider { min-height: 40px; }"
    "QSlider::groove:horizontal { height: 6px; border-radius: 3px; background: #4a4842; }"
    "QSlider::sub-page:horizontal { height: 6px; border-radius: 3px; background: #6fbfad; }"
    "QSlider::handle:horizontal { width: 24px; height: 24px; margin: -9px 0; border-radius: 12px; background: #eeeae0; border: 2px solid #2f7568; }"
    "QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; border: none; }"
    "QFrame#nqPanel { background: #2e2d29; border: 1px solid #4a4842; border-radius: 14px; }"
    "QFrame#nqDivider { background: #4a4842; max-height: 1px; min-height: 1px; border: none; }";

// Janela com visor 3D: o OpenGL não combina com fundo transparente, então o canto é recortado
class SheetCornerCutter : public QObject
{
public:
    explicit SheetCornerCutter(QDialog *d) : QObject(d) { d->installEventFilter(this); }
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Resize || e->type() == QEvent::Show) {
            QWidget *w = static_cast<QWidget*>(o);
            QPainterPath shape;
            shape.addRoundedRect(QRectF(w->rect()), NanquimTheme::Ui::RadiusCard, NanquimTheme::Ui::RadiusCard);
            w->setMask(QRegion(shape.toFillPolygon().toPolygon()));
        }
        return false;
    }
};

void cutSheetCorners(QDialog *d)
{
#ifdef Q_OS_ANDROID
    Q_UNUSED(d); // o Android não recorta janela
#else
    new SheetCornerCutter(d);
#endif
}

QDialog *makeSheet(KisMainWindow *mw, int width, int height = 0, bool viewport3d = false)
{
    QDialog *d = new QDialog(mw);
    d->setObjectName(QStringLiteral("nanquimSheet"));
    d->setAttribute(Qt::WA_DeleteOnClose);
#if NANQUIM_HAS_KACCEL
    KAcceleratorManager::setNoAccel(d); // sem letra sublinhada nos nomes
#endif
    d->setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    if (viewport3d) cutSheetCorners(d);
    else RoundWindow::on(d);
    d->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(SHEET_STYLE))
                     + NanquimTheme::panelTextureRule(QStringLiteral("QDialog#nanquimSheet")));
    d->setModal(true);
    d->setFixedWidth(qMin(width, mw->width() - 40));
    if (height > 0) d->setFixedHeight(qMin(height, mw->height() - 40));
    return d;
}

QLabel *nqLabel(const QString &text, const char *name, QWidget *parent, bool wrap = false)
{
    QLabel *l = new QLabel(text, parent);
    l->setObjectName(QLatin1String(name));
    l->setWordWrap(wrap);
    return l;
}

QPushButton *nqButton(const QString &text, QWidget *parent, const char *name = nullptr)
{
    QPushButton *b = new QPushButton(text, parent);
    if (name) b->setObjectName(QLatin1String(name));
    b->setFocusPolicy(Qt::NoFocus);
    return b;
}

QPushButton *nqChip(const QString &text, QWidget *parent, QButtonGroup *group, int id)
{
    QPushButton *b = nqButton(text, parent);
    b->setProperty("class", QStringLiteral("nqChip"));
    b->setCheckable(true);
    if (group) group->addButton(b, id);
    return b;
}

// nomes e desenhos dentro de um cartão acompanham o marcado (chame depois de pôr todos)
void cardLabels(QPushButton *card)
{
    const auto dress = [card](bool on) {
        for (QLabel *l : card->findChildren<QLabel*>()) {
            l->setProperty("nqOn", on);
            l->style()->unpolish(l);
            l->style()->polish(l);
        }
    };
    dress(card->isChecked());
    QObject::connect(card, &QAbstractButton::toggled, card, dress);
}

QFrame *nqDivider(QWidget *parent)
{
    QFrame *f = new QFrame(parent);
    f->setObjectName(QStringLiteral("nqDivider"));
    return f;
}

// cabeçalho: seção em maiúsculas, título e o X de fechar
QHBoxLayout *sheetHeader(QDialog *d, const QString &section, const QString &title)
{
    QHBoxLayout *h = new QHBoxLayout();
    QVBoxLayout *t = new QVBoxLayout();
    t->setSpacing(2);
    if (!section.isEmpty()) t->addWidget(nqLabel(section, "nqSection", d));
    if (!title.isEmpty()) t->addWidget(nqLabel(title, "nqTitle", d));
    h->addLayout(t, 1);
    QPushButton *close = nqButton(QStringLiteral("×"), d, "nqClose");
    close->setToolTip(i18n("Fechar"));
    QObject::connect(close, &QPushButton::clicked, d, &QDialog::reject);
    h->addWidget(close, 0, Qt::AlignTop);
    return h;
}

// confirmação no visual das folhas do Nanquim (devolve true se o usuário confirmou)
bool nqConfirm(KisMainWindow *mw, const QString &section, const QString &title, const QString &text, const QString &confirm)
{
    QDialog *d = makeSheet(mw, 460);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(14);
    root->addLayout(sheetHeader(d, section, title));
    root->addWidget(nqLabel(text, "nqSmall", d, true));
    QHBoxLayout *row = new QHBoxLayout();
    row->setSpacing(10);
    QPushButton *cancel = nqButton(i18n("Cancelar"), d, "nqGhost");
    QPushButton *ok = nqButton(confirm, d, "nqPrimary");
    ok->setStyleSheet(QStringLiteral("background: #a83d57; color: #ffffff;"));
    QObject::connect(cancel, &QPushButton::clicked, d, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, d, &QDialog::accept);
    row->addStretch(1);
    row->addWidget(cancel);
    row->addWidget(ok);
    root->addLayout(row);
    return d->exec() == QDialog::Accepted;
}

QHBoxLayout *chipRow(QWidget *parent, QButtonGroup *group, const QStringList &labels, int checked)
{
    QHBoxLayout *row = new QHBoxLayout();
    row->setSpacing(8);
    for (int i = 0; i < labels.size(); i++) {
        QPushButton *c = nqChip(labels[i], parent, group, i);
        c->setChecked(i == checked);
        row->addWidget(c);
    }
    row->addStretch(1);
    return row;
}

QPushButton *swatchButton(QWidget *parent, const QColor &c, const QString &tip)
{
    QPushButton *b = nqButton(QString(), parent);
    b->setProperty("class", QStringLiteral("nqSwatch"));
    b->setToolTip(tip);
    b->setStyleSheet(QStringLiteral("background: %1;").arg(c.name()));
    return b;
}
