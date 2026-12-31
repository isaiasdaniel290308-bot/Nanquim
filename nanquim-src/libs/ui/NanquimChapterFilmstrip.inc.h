/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Gaveta Filmstrip de Capitulo: abre sob o titulo na barra do topo
// ---------------------------------------------------------------------------
const QString FILMSTRIP_ID = QStringLiteral("nanquimFilmstripDrawer");

void toggleFilmstripDrawer(KisMainWindow *mw)
{
    if (!mw) return;
    QFrame *drawer = mw->findChild<QFrame*>(FILMSTRIP_ID);
    if (drawer && drawer->isVisible()) {
        drawer->hide();
        return;
    }
    if (!drawer) {
        drawer = new QFrame(mw);
        drawer->setObjectName(FILMSTRIP_ID);
        drawer->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
            "QFrame#nanquimFilmstripDrawer { background: rgba(46, 45, 41, 0.97);"
            "  border-top: 1px solid #5a574f; border-left: 1px solid #3d3c37;"
            "  border-right: 1px solid #3d3c37; border-bottom: 1px solid #292824;"
            "  border-radius: 14px; }"
            "QPushButton.nanquimStripPage { background: #34332e; border: 1px solid #4a4842;"
            "  border-radius: 10px; color: #eeeae0; font-size: 11px; font-weight: 600; padding: 6px 10px; }"
            "QPushButton.nanquimStripPage:checked { background: #2a3d38;"
            "  border: 1px solid #3e8e7e; color: #eeeae0; }")));
        QVBoxLayout *v = new QVBoxLayout(drawer);
        v->setContentsMargins(14, 10, 14, 12);
        v->setSpacing(8);

        QHBoxLayout *hdr = new QHBoxLayout();
        QLabel *capLabel = new QLabel(drawer);
        capLabel->setObjectName(QStringLiteral("nanquimStripTitle"));
        capLabel->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("color: #eeeae0; font-size: 12px; font-weight: 700;")));
        QToolButton *closeBtn = new QToolButton(drawer);
        closeBtn->setIcon(designIcon(SVG_CLOSE, 16));
        closeBtn->setAutoRaise(true);
        QObject::connect(closeBtn, &QToolButton::clicked, drawer, &QWidget::hide);
        hdr->addWidget(capLabel);
        hdr->addStretch();
        hdr->addWidget(closeBtn);
        v->addLayout(hdr);

        QScrollArea *scroll = new QScrollArea(drawer);
        scroll->setObjectName(QStringLiteral("nanquimStripScroll"));
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scroll->setStyleSheet(QStringLiteral("background: transparent;"));
        v->addWidget(scroll);
    }

    KisView *view = mw->activeView();
    const QString curPath = (view && view->document()) ? view->document()->localFilePath() : QString();
    QStringList pages;
    QString activeChapterId;
    QString stripHeading = i18n("Páginas recentes");

    if (!curPath.isEmpty()) {
        KConfigGroup cfg = KSharedConfig::openConfig()->group("NanquimChapters");
        Q_FOREACH (const QString &id, cfg.readEntry("list", QStringList())) {
            KConfigGroup c = KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id);
            const QStringList chPages = c.readEntry("pages", QStringList());
            if (chPages.contains(curPath)) {
                pages = chPages;
                activeChapterId = id;
                stripHeading = c.readEntry("name", i18n("Capítulo"));
                break;
            }
        }
    }
    if (pages.isEmpty()) {
        Q_FOREACH (const QUrl &u, KisRecentFilesManager::instance()->recentUrlsLatestFirst()) {
            const QString p = u.toLocalFile();
            if (!p.isEmpty() && !pages.contains(p)) pages << p;
            if (pages.size() >= 10) break;
        }
    }

    if (QLabel *capLabel = drawer->findChild<QLabel*>(QStringLiteral("nanquimStripTitle"))) {
        capLabel->setText(stripHeading);
    }
    if (QScrollArea *scroll = drawer->findChild<QScrollArea*>(QStringLiteral("nanquimStripScroll"))) {
        QWidget *stripHost = new QWidget(scroll);
        QHBoxLayout *hl = new QHBoxLayout(stripHost);
        hl->setContentsMargins(0, 0, 0, 0);
        hl->setSpacing(8);
        QStringList statusEntries;
        if (!activeChapterId.isEmpty()) {
            statusEntries = KSharedConfig::openConfig()
                                ->group(QStringLiteral("NanquimChapter-") + activeChapterId)
                                .readEntry("status", QStringList());
        }
        for (int i = 0; i < pages.size(); ++i) {
            const QString pagePath = pages[i];
            int st = 0;
            Q_FOREACH (const QString &entry, statusEntries) {
                const int sep = entry.indexOf(QLatin1Char('|'));
                if (sep > 0 && entry.mid(sep + 1) == pagePath) {
                    st = qBound(0, entry.left(sep).toInt(), 2);
                    break;
                }
            }
            QString baseName = QFileInfo(pagePath).completeBaseName();
            QPushButton *btn = new QPushButton(QStringLiteral("%1. %2").arg(i + 1).arg(baseName), stripHost);
            // Estado da página como bolinha desenhada (cheia = pronta, meia = em andamento,
            // vazia = a fazer): os símbolos ● ◐ ○ não existem na fonte do app no Android
            {
                const qreal dpr = btn->devicePixelRatioF();
                QPixmap dotPm(QSize(12, 12) * dpr);
                dotPm.setDevicePixelRatio(dpr);
                dotPm.fill(Qt::transparent);
                QPainter dp(&dotPm);
                dp.setRenderHint(QPainter::Antialiasing);
                const QColor dc(0xee, 0xea, 0xe0); // Texto (CORES.md); vira palette().text depois do PR #11
                const QRectF r(1.5, 1.5, 9.0, 9.0);
                dp.setPen(QPen(dc, 1.4));
                dp.setBrush(st == 2 ? QBrush(dc) : QBrush(Qt::NoBrush));
                dp.drawEllipse(r);
                if (st == 1) {
                    dp.setPen(Qt::NoPen);
                    dp.setBrush(dc);
                    dp.drawPie(r, 90 * 16, 180 * 16);
                }
                dp.end();
                btn->setIcon(QIcon(dotPm));
                btn->setIconSize(QSize(12, 12));
            }
            btn->setProperty("class", QStringLiteral("nanquimStripPage"));
            btn->setCheckable(true);
            btn->setChecked(pagePath == curPath);
            btn->setFixedSize(144, 46);
            if (pagePath == curPath) {
                const NanquimTheme::Palette &tp = NanquimTheme::palette();
                btn->setStyleSheet(QStringLiteral(
                    "QPushButton { background: %1; border: 1.5px solid %2; border-radius: 10px;"
                    " color: %3; font-size: 11px; font-weight: 700; padding: 6px 10px; }")
                    .arg(tp.accentTint.name(), tp.accent.name(), tp.text.name()));
            } else if (st == 2) {
                btn->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
                    "QPushButton { background: #34332e; border: 1px solid rgba(94,201,140,0.45); border-radius: 10px;"
                    " color: #5ec98c; font-size: 11px; font-weight: 600; padding: 6px 10px; }")));
            } else if (st == 1) {
                btn->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
                    "QPushButton { background: #34332e; border: 1px solid rgba(111,191,173,0.42); border-radius: 10px;"
                    " color: #cde9e1; font-size: 11px; font-weight: 600; padding: 6px 10px; }")));
            }
            QObject::connect(btn, &QPushButton::clicked, mw, [mw, drawer, pagePath, curPath]() {
                drawer->hide();
                if (!pagePath.isEmpty() && pagePath != curPath) {
                    openPageWithFeedback(mw, pagePath);
                }
            });
            hl->addWidget(btn);
        }
        hl->addStretch();
        scroll->setWidget(stripHost);
    }

    const int w = qMin(mw->width() - 40, 680);
    int drawerTop = 54;
    if (QWidget *pill = mw->findChild<QWidget*>(QStringLiteral("nanquimStudioTitle"))) {
        if (pill->isVisible()) drawerTop = pill->geometry().bottom() + 10;
    }
    const QPoint targetPos((mw->width() - w) / 2, drawerTop);
    drawer->resize(w, 116);
    if (reducedMotionEnabled()) {
        drawer->move(targetPos);
        drawer->raise();
        drawer->show();
        return;
    }
    drawer->move(targetPos - QPoint(0, 12));
    drawer->raise();
    drawer->show();
    QPropertyAnimation *slide = new QPropertyAnimation(drawer, "pos", drawer);
    nqTrackAnimation(slide, QStringLiteral("Filmstrip de capítulos entrando"));
    slide->setDuration(NanquimTheme::Ui::MotionMedium);
    slide->setStartValue(targetPos - QPoint(0, 12));
    slide->setEndValue(targetPos);
    slide->setEasingCurve(uiEaseOut());
    slide->start(QAbstractAnimation::DeleteWhenStopped);
}

void showWelcome(KisMainWindow *mw, bool startAtGuide);
void insertImageAsLayer(KisMainWindow *mw);
void setFlyoutVisible(KisMainWindow *mw, bool visible);

void buildTopBar(KisMainWindow *mw)
{
    QToolBar *top = new NqDeskToolBar(i18n("Barra do Nanquim"), mw);
    top->setObjectName(TOP_ID);
    top->setMovable(false);
    top->setFloatable(false);
    top->setContextMenuPolicy(Qt::PreventContextMenu);
    top->setStyleSheet(topBarStyle(0));
    top->setIconSize(QSize(22, 22));
    mw->addToolBar(Qt::TopToolBarArea, top);

    // galeria (volta para a tela inicial, sem fechar o desenho)
    QToolButton *gallery = iconButton(top, i18n("Galeria"), designIcon(Svg::GALLERY));
    gallery->setProperty(NEEDS_CANVAS, true);
    QObject::connect(gallery, &QToolButton::clicked, mw, [mw]() { showGalleryAnimated(mw); });
    top->addWidget(gallery);

    // "voltar ao desenho" (só na tela inicial, quando há um desenho aberto)
    QToolButton *back = new QToolButton(top);
    back->setObjectName(QStringLiteral("nanquimBack"));
    back->setText(i18n("Voltar ao desenho"));
    back->setIcon(designIcon(Svg::BACK, 18));
    back->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    back->setFocusPolicy(Qt::NoFocus);
    back->setProperty(WELCOME_ONLY, true);
    QObject::connect(back, &QToolButton::clicked, mw, [mw]() { mw->showWelcomeScreen(false); });
    top->addWidget(back);

    // título da página e, embaixo, se ela está salva (protótipo final: o
    // usuário sabe sem abrir nada que pode continuar desenhando enquanto salva)
    // o QToolButton mede só o próprio texto (vazio) e ignorava o título e o
    // status dentro dele: a caixa ficava estreita e mostrava "he'" e "S"
    class NqTitleBox : public QToolButton
    {
    public:
        using QToolButton::QToolButton;
        QSize sizeHint() const override
        {
            const QSize s = layout() ? layout()->sizeHint() : QToolButton::sizeHint();
            return QSize(qBound(120, s.width(), 280), qMax(s.height(), 44));
        }
        QSize minimumSizeHint() const override
        {
            const QSize s = sizeHint();
            return QSize(qMin(s.width(), 120), s.height());
        }
    };
    QToolButton *titleBox = new NqTitleBox(top);
    titleBox->setObjectName(QStringLiteral("nanquimTitleBox"));
    titleBox->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    titleBox->setAutoRaise(true);
    titleBox->setFocusPolicy(Qt::NoFocus);
    titleBox->setToolTip(i18n("Páginas do capítulo"));
    QVBoxLayout *tl = new QVBoxLayout(titleBox);
    tl->setContentsMargins(8, 0, 8, 0);
    tl->setSpacing(1);
    QLabel *title = new QLabel(QStringLiteral("Nanquim"), titleBox);
    title->setObjectName(QStringLiteral("nanquimTitle"));
    title->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    QWidget *statusRow = new QWidget(titleBox);
    statusRow->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    QHBoxLayout *sl = new QHBoxLayout(statusRow);
    sl->setContentsMargins(0, 0, 0, 0);
    sl->setSpacing(6);
    QFrame *saveDot = new QFrame(statusRow);
    saveDot->setObjectName(QStringLiteral("nanquimSaveDot"));
    saveDot->setFixedSize(7, 7);
    QLabel *info = new QLabel(statusRow);
    info->setObjectName(QStringLiteral("nanquimInfo"));
    sl->addWidget(saveDot, 0, Qt::AlignVCenter);
    sl->addWidget(info, 1);
    title->setMinimumWidth(1);
    info->setMinimumWidth(1);
    statusRow->setMinimumWidth(1);
    tl->addWidget(title);
    tl->addWidget(statusRow);
    QObject::connect(titleBox, &QToolButton::clicked, mw, [mw]() { toggleFilmstripDrawer(mw); });
    top->addWidget(titleBox);

    // a hora do último salvamento, guardada por documento
    QPointer<KisDocument> *watchedDoc = new QPointer<KisDocument>();
    QTime *savedAt = new QTime();
    QObject::connect(top, &QObject::destroyed, [watchedDoc, savedAt]() { delete watchedDoc; delete savedAt; });

    auto refreshTitle = [mw, top, title, info, saveDot, watchedDoc, savedAt]() {
        if (!top->isVisible()) return;
        KisView *view = mw->activeView();
        if (!view || !view->document() || !view->image() || mw->centralWidget() == nullptr) {
            return;
        }
        KisDocument *doc = view->document();
        if (watchedDoc->data() != doc) {
            *watchedDoc = doc;
            *savedAt = QTime();
            QObject::connect(doc, &KisDocument::sigSavingFinished, saveDot, [savedAt, info, saveDot](const QString &) {
                *savedAt = QTime::currentTime();
                info->setText(i18n("Salvo às %1", QLocale().toString(*savedAt, QLocale::ShortFormat)));
                saveDot->setProperty("estado", QStringLiteral("salvo"));
                saveDot->style()->unpolish(saveDot);
                saveDot->style()->polish(saveDot);
            });
        }
        // "he's coming.kra (10)" vira "he's coming (10)": a extensão some
        // mesmo quando o Krita põe o número da página depois dela
        QString name = doc->caption().trimmed();
        name.remove(QRegularExpression(QStringLiteral("\\.kra(?=\\s|$)"), QRegularExpression::CaseInsensitiveOption));
        // salvando: âmbar, e o texto diz que dá para continuar; com alterações:
        // cinza; salvo: a cor de destaque
        QString details;
        QString state;
        if (doc->isSaving()) {
            details = i18n("Salvando, pode continuar desenhando");
            state = QStringLiteral("salvando");
        } else if (doc->isModified()) {
            details = i18n("Alterações ainda não salvas");
            state = QStringLiteral("alterado");
        } else {
            details = savedAt->isValid()
                ? i18n("Salvo às %1", QLocale().toString(*savedAt, QLocale::ShortFormat))
                : i18n("Salvo");
            state = QStringLiteral("salvo");
        }
        bool resized = false;
        if (title->text() != name) {
            title->setText(name);
            resized = true;
        }
        if (info->text() != details) {
            info->setText(details);
            resized = true;
        }
        if (resized) {
            // a ajuda fica logo depois do texto, sem buraco quando ele encolhe
            if (QWidget *box = title->parentWidget()) box->updateGeometry();
            top->update();
        }
        if (saveDot->property("estado").toString() != state) {
            saveDot->setProperty("estado", state);
            saveDot->style()->unpolish(saveDot);
            saveDot->style()->polish(saveDot);
        }
    };
    QObject::connect(mw, &KisMainWindow::activeViewChanged, top, refreshTitle);
    QTimer *titleTimer = new QTimer(top);
    titleTimer->setInterval(2000);
    QObject::connect(titleTimer, &QTimer::timeout, top, refreshTitle);
    titleTimer->start();

    // ajuda: o guia rápido (o mesmo da primeira abertura)
    {
        static const char *SVG_HELP = "<circle cx='12' cy='12' r='9'/><path d='M9.5 9.5a2.5 2.5 0 1 1 3.5 2.3c-.6.3-1 .8-1 1.5v.7'/><path d='M12 17h.01'/>";
        QToolButton *help = iconButton(top, i18n("Ajuda e guia rápido"), designIcon(SVG_HELP, 20));
        help->setObjectName(QStringLiteral("nanquimHelpButton"));
        help->setProperty(NEEDS_CANVAS, true);
        QObject::connect(help, &QToolButton::clicked, mw, [mw]() { showWelcome(mw, true); });
        top->addWidget(help);
    }

    // o resto vai para a direita
    QWidget *push = new QWidget(top);
    push->setObjectName(QStringLiteral("nanquimTopPush"));
    push->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    push->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    top->addWidget(push);

    // pincel atual: miniatura e nome. Com outra ferramenta (ou a borracha)
    // ativa, o primeiro toque volta para o pincel; com o pincel já ativo, o
    // toque abre a lista de pincéis (como Procreate e Fresco)
    KoToolManager *toolManager = KoToolManager::instance();
    QAction *brushTool = act(mw, "KritaShape/KisToolBrush");
    QAction *erase = act(mw, "erase_action");
    QToolButton *brushButton = new QToolButton(top);
    brushButton->setObjectName(QStringLiteral("nanquimBrushButton"));
    brushButton->setToolTip(i18n("Pincel atual. Toque de novo para ver todos os pincéis"));
    brushButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    brushButton->setIconSize(QSize(30, 30));
    brushButton->setCheckable(true);
    brushButton->setAutoRaise(true);
    brushButton->setFocusPolicy(Qt::NoFocus);
    brushButton->setProperty(NEEDS_CANVAS, true);
    brushButton->setText(i18n("Pincel"));
    brushButton->setIcon(designIcon(Svg::PEN));
    QObject::connect(brushButton, &QToolButton::clicked, mw, [mw, brushTool, erase, toolManager]() {
        const bool onBrush = toolManager->activeToolId() == QLatin1String("KritaShape/KisToolBrush")
                             && !(erase && erase->isChecked());
        if (!onBrush) {
            if (brushTool) brushTool->trigger();
            if (erase && erase->isChecked()) erase->trigger();
            if (QFrame *panel = mw->findChild<QFrame*>(BRUSH_PANEL_ID)) {
                if (panel->isVisible()) setBrushPanelVisible(mw, false);
            }
            return;
        }
        QFrame *panel = mw->findChild<QFrame*>(BRUSH_PANEL_ID);
        setBrushPanelVisible(mw, !(panel && panel->isVisible()));
    });
    top->addWidget(brushButton);
    auto refreshBrush = [mw, brushButton]() {
        KisViewManager *vm = mw->viewManager();
        KisPaintOpPresetSP cur = vm && vm->canvasResourceProvider() ? vm->canvasResourceProvider()->currentPreset() : KisPaintOpPresetSP();
        if (!cur) return;
        const QString name = cur->name().replace(QLatin1Char('_'), QLatin1Char(' '));
        const QString shown = brushButton->fontMetrics().elidedText(name, Qt::ElideRight, 120);
        if (brushButton->text() != shown) brushButton->setText(shown);
        const QImage thumb = brushThumb(cur);
        if (!thumb.isNull()) {
            // a miniatura do pincel num quadradinho de papel, como na lista
            const int side = 30;
            const qreal dpr = brushButton->devicePixelRatioF();
            QPixmap pm(qRound(side * dpr), qRound(side * dpr));
            pm.setDevicePixelRatio(dpr);
            pm.fill(Qt::transparent);
            QPainter g(&pm);
            g.setRenderHint(QPainter::Antialiasing, true);
            g.setRenderHint(QPainter::SmoothPixmapTransform, true);
            QPainterPath clip;
            clip.addRoundedRect(QRectF(0, 0, side, side), 6, 6);
            g.setClipPath(clip);
            g.fillRect(QRectF(0, 0, side, side), NanquimTheme::palette().paper);
            g.drawImage(QRectF(0, 0, side, side), thumb);
            g.end();
            brushButton->setIcon(QIcon(pm));
        }
    };
    if (KoCanvasResourceProvider *r = resources(mw)) {
        QObject::connect(r, &KoCanvasResourceProvider::canvasResourceChanged, brushButton,
                         [refreshBrush](int key, const QVariant &) {
            if (key == KoCanvasResource::CurrentPaintOpPreset) refreshBrush();
        });
    }
    QTimer::singleShot(0, brushButton, refreshBrush);

    // borracha, seleção e as outras ferramentas ficam na coluna da esquerda
    QToolButton *eraserButton = nullptr;
    QToolButton *selectButton = nullptr;

    // marca o que está ativo, inclusive quando muda por atalho ou pelo Krita
    auto syncTools = [toolManager, erase, brushButton, eraserButton, selectButton]() {
        const QString active = toolManager->activeToolId();
        const bool erasing = erase && erase->isChecked();
        const bool onBrush = active == QLatin1String("KritaShape/KisToolBrush");
        brushButton->setChecked(onBrush && !erasing);
        if (eraserButton) eraserButton->setChecked(onBrush && erasing);
        if (selectButton) selectButton->setChecked(active.startsWith(QLatin1String("KisToolSelect")));
    };
    QObject::connect(toolManager, &KoToolManager::changedTool, top, [syncTools](KoCanvasController *) { syncTools(); });
    if (erase) {
        QObject::connect(erase, &QAction::toggled, top, [syncTools](bool) { syncTools(); });
    }
    QTimer::singleShot(0, top, syncTools);
    // o toque marca o botão na hora (é checkable); logo depois a marca volta a
    // seguir a ferramenta de verdade, para nunca ficarem dois marcados
    Q_FOREACH (QToolButton *b, QList<QToolButton*>({brushButton, eraserButton, selectButton})) {
        if (!b) continue;
        QObject::connect(b, &QToolButton::clicked, top, [top, syncTools]() {
            QTimer::singleShot(0, top, syncTools);
            QTimer::singleShot(150, top, syncTools);
        });
    }

    top->addSeparator();

    // Central de Quadrinhos (retícula, requadros, webtoon, pincéis…) e balões
    QToolButton *hubBtn = iconButton(top, i18n("Quadrinhos e réguas"), designIcon(Svg::HUB));
    hubBtn->setProperty(NEEDS_CANVAS, true);
    QObject::connect(hubBtn, &QToolButton::clicked, mw, [mw]() { showComicHubSheet(mw); });
    top->addWidget(hubBtn);
    addToolButton(mw, top, NanquimFrame::TOOL_ID, i18n("Requadro"), Svg::PANELS);
    addToolButton(mw, top, NanquimBalloon::TOOL_ID, i18n("Balão"), Svg::BALLOON);

    top->addSeparator();

    // camadas e cor, no fim da barra (a cor é a própria cor de frente)
    struct Panel { const char *tip; const char *svg; QStringList ids; };
    const QList<Panel> panels = {
        {"Opções da ferramenta", Svg::OPTIONS, {QStringLiteral("sharedtooldocker")}},
        {"Camadas", Svg::LAYERS, {QStringLiteral("KisLayerBox")}},
        {"Cor", nullptr, {QStringLiteral("NanquimColorDock"), QStringLiteral("ColorSelectorNg"), QStringLiteral("WideGamutColorSelector")}},
    };
    Q_FOREACH (const Panel &p, panels) {
        QDockWidget *dw = findDock(mw, p.ids);
        if (!dw) {
            continue;
        }
        QToolButton *b = iconButton(top, i18n(p.tip), p.svg ? designIcon(p.svg) : QIcon(), true);
        // nome estável para quem procura o botão-âncora depois (a roda de
        // atalhos usa o de Camadas; tooltip muda, nome não)
        b->setObjectName(QStringLiteral("nanquimPanel_%1").arg(p.ids.first()));
        b->setProperty(NEEDS_CANVAS, true);
        if (!p.svg) {
            KisViewManager *vm = mw->viewManager();
            auto refresh = [b, vm]() {
                if (vm && vm->canvasResourceProvider()) {
                    b->setIcon(colorSwatchIcon(vm->canvasResourceProvider()->fgColor().toQColor()));
                }
            };
            refresh();
            if (vm && vm->canvasResourceProvider()) {
                QObject::connect(vm->canvasResourceProvider(), &KisCanvasResourceProvider::sigFGColorChanged, b,
                                 [refresh](const KoColor &) { refresh(); });
            }
            b->setIconSize(QSize(26, 26));
        }
        QObject::connect(b, &QToolButton::clicked, mw, [mw, dw, b]() {
            togglePanelFrom(mw, dw, b);
            b->setChecked(panelOpen(mw, dw));
        });
        QObject::connect(dw->toggleViewAction(), &QAction::toggled, b, [b](bool on) { b->setChecked(on); });
        top->addWidget(b);
    }

    // Mais: opções da ferramenta, imagem, referência, exportar, tela cheia e o
    // menu completo do Krita (o que é usado menos vezes sai da barra)
    QToolButton *more = iconButton(top, i18n("Mais opções"), designIcon(Svg::MORE));
    more->setObjectName(QStringLiteral("nanquimMoreButton"));
    QMenu *moreMenu = new QMenu(more);
    QObject::connect(moreMenu, &QMenu::aboutToShow, mw, [mw, moreMenu, more]() {
        moreMenu->clear();
        QMenu *kritaMenus = moreMenu->addMenu(i18n("Menus do Krita"));
        Q_FOREACH (QAction *a, mw->menuBar()->actions()) {
            kritaMenus->addAction(a);
        }
        const bool canvas = mw->property("nanquimOnCanvas").toBool();
        if (canvas) {
            moreMenu->addSeparator();
            if (QDockWidget *options = findDock(mw, {QStringLiteral("sharedtooldocker")})) {
                moreMenu->addAction(designIcon(Svg::OPTIONS, 18), i18n("Opções da ferramenta"), mw, [mw, options, more]() {
                    togglePanelFrom(mw, options, more);
                });
            }
            if (act(mw, "import_layer_as_paint_layer")) {
                moreMenu->addAction(designIcon(Svg::INSERT_IMAGE, 18), i18n("Inserir imagem como camada"), mw,
                                    [mw]() { insertImageAsLayer(mw); });
            }
            if (QAction *ref = act(mw, "ToolReferenceImages")) {
                moreMenu->addAction(designIcon(Svg::REFERENCE, 18), i18n("Imagem de referência"), mw, [mw, ref, more]() {
                    ref->trigger();
                    if (QDockWidget *options = findDock(mw, {QStringLiteral("sharedtooldocker")})) {
                        if (!panelOpen(mw, options)) togglePanelFrom(mw, options, more);
                    }
                });
            }
            {
                QString ramLabel = i18n("Memória (RAM) e Swap…");
                KisView *v = mw->activeView();
                if (v && v->image()) {
                    const KisMemoryStatisticsServer::Statistics st =
                        KisMemoryStatisticsServer::instance()->fetchMemoryStatistics(v->image());
                    const double ramMb = st.realMemorySize / (1024.0 * 1024.0);
                    const QString fmt = (ramMb >= 1024.0)
                        ? QStringLiteral("%1 GiB").arg(ramMb / 1024.0, 0, 'f', 2)
                        : QStringLiteral("%1 MiB").arg(qRound(ramMb));
                    ramLabel = i18n("Memória (RAM): %1…", fmt);
                }
                moreMenu->addAction(designIcon(Svg::OPTIONS, 18), ramLabel, mw, [mw]() {
                    showMemoryManagerSheet(mw);
                });
            }
            moreMenu->addAction(designIcon(Svg::EXPORT, 18), i18n("Exportar"), mw, [mw]() { showExport(mw); });
            moreMenu->addAction(designIcon(Svg::TIMELAPSE, 18), i18n("Time-lapse"), mw, [mw]() { showTimelapse(mw); });
            static const char *SVG_FOCUS = "<path d='M4 9V5h4M20 9V5h-4M4 15v4h4M20 15v4h-4'/>";
            moreMenu->addAction(designIcon(SVG_FOCUS, 18), i18n("Só a página (como quatro dedos)"), mw, [mw]() {
                if (QAction *a = act(mw, "view_show_canvas_only")) a->trigger();
            });
        }
    });
    more->setMenu(moreMenu);
    more->setPopupMode(QToolButton::InstantPopup);
    top->addWidget(more);
}
