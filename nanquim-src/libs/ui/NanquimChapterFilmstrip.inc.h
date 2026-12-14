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
        drawer->setStyleSheet(QStringLiteral(
            "QFrame#nanquimFilmstripDrawer { background: rgba(46, 45, 41, 0.97);"
            "  border-top: 1px solid #5a574f; border-left: 1px solid #3d3c37;"
            "  border-right: 1px solid #3d3c37; border-bottom: 1px solid #292824;"
            "  border-radius: 16px; }"
            "QPushButton.nanquimStripPage { background: #34332e; border: 1px solid #4a4842;"
            "  border-radius: 10px; color: #eeeae0; font-size: 11px; font-weight: 600; padding: 6px 10px; }"
            "QPushButton.nanquimStripPage:checked { background: rgba(62, 142, 126, 0.22);"
            "  border: 1px solid #3e8e7e; color: #ffffff; }"));
        QVBoxLayout *v = new QVBoxLayout(drawer);
        v->setContentsMargins(14, 10, 14, 12);
        v->setSpacing(8);

        QHBoxLayout *hdr = new QHBoxLayout();
        QLabel *capLabel = new QLabel(drawer);
        capLabel->setObjectName(QStringLiteral("nanquimStripTitle"));
        capLabel->setStyleSheet(QStringLiteral("color: #eeeae0; font-size: 12px; font-weight: 700;"));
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
                btn->setStyleSheet(QStringLiteral(
                    "QPushButton { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 rgba(62,142,126,0.32), stop:1 rgba(111,191,173,0.22));"
                    " border: 1px solid #6fbfad; border-radius: 10px; color: #ffffff; font-size: 11px; font-weight: 700; padding: 6px 10px; }"));
            } else if (st == 2) {
                btn->setStyleSheet(QStringLiteral(
                    "QPushButton { background: #34332e; border: 1px solid rgba(94,201,140,0.45); border-radius: 10px;"
                    " color: #b8f2d0; font-size: 11px; font-weight: 600; padding: 6px 10px; }"));
            } else if (st == 1) {
                btn->setStyleSheet(QStringLiteral(
                    "QPushButton { background: #34332e; border: 1px solid rgba(111,191,173,0.42); border-radius: 10px;"
                    " color: #cde9e1; font-size: 11px; font-weight: 600; padding: 6px 10px; }"));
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
    slide->setDuration(175);
    slide->setStartValue(targetPos - QPoint(0, 12));
    slide->setEndValue(targetPos);
    slide->setEasingCurve(uiEaseOut());
    slide->start(QAbstractAnimation::DeleteWhenStopped);
}

void buildTopBar(KisMainWindow *mw)
{
    QToolBar *top = new QToolBar(i18n("Barra do Nanquim"), mw);
    top->setObjectName(TOP_ID);
    top->setMovable(false);
    top->setFloatable(false);
    top->setContextMenuPolicy(Qt::PreventContextMenu);
    top->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(TOP_STYLE))
                       + NanquimTheme::panelTextureRule(QStringLiteral("QToolBar#nanquimTop")));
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

    // título e informações do desenho
    QToolButton *titleBox = new QToolButton(top);
    titleBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    titleBox->setAutoRaise(true);
    titleBox->setFocusPolicy(Qt::NoFocus);
    QVBoxLayout *tl = new QVBoxLayout(titleBox);
    tl->setContentsMargins(8, 0, 8, 0);
    tl->setSpacing(0);
    QLabel *title = new QLabel(QStringLiteral("NANQUIM"), titleBox);
    title->setObjectName(QStringLiteral("nanquimTitle"));
    title->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    QLabel *info = new QLabel(titleBox);
    info->setObjectName(QStringLiteral("nanquimInfo"));
    info->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    tl->addWidget(title);
    tl->addWidget(info);
    QObject::connect(titleBox, &QToolButton::clicked, mw, [mw]() { toggleFilmstripDrawer(mw); });
    top->addWidget(titleBox);

    QTimer *titleTimer = new QTimer(top);
    titleTimer->setInterval(800);
    QObject::connect(titleTimer, &QTimer::timeout, top, [mw, title, info]() {
        KisView *view = mw->activeView();
        if (!view || !view->document() || !view->image() || mw->centralWidget() == nullptr) {
            return;
        }
        QString name = view->document()->caption().trimmed();
        if (name.endsWith(QLatin1String(".kra"), Qt::CaseInsensitive)) {
            name.chop(4);
        }
        const QString details = QStringLiteral("%1 × %2").arg(view->image()->width()).arg(view->image()->height());
        if (title->text() != name) {
            title->setText(name);
        }
        if (info->text() != details) {
            info->setText(details);
        }
    });
    titleTimer->start();

    // desfazer e refazer ficam no dock do polegar, junto da barra de ferramentas
    top->addSeparator();

    // pincéis: janela no estilo do protótipo (o editor do Krita abre por "Ajustes do pincel")
    QToolButton *brushButton = iconButton(top, i18n("Pincéis"), designIcon(Svg::PEN), true);
    brushButton->setObjectName(QStringLiteral("nanquimBrushButton"));
    brushButton->setProperty(NEEDS_CANVAS, true);
    QObject::connect(brushButton, &QToolButton::clicked, mw, [mw]() {
        QFrame *panel = mw->findChild<QFrame*>(BRUSH_PANEL_ID);
        setBrushPanelVisible(mw, !(panel && panel->isVisible()));
    });
    top->addWidget(brushButton);

    // painéis
    struct Panel { const char *tip; const char *svg; QStringList ids; };
    const QList<Panel> panels = {
        {"Cor", nullptr, {QStringLiteral("NanquimColorDock"), QStringLiteral("ColorSelectorNg"), QStringLiteral("WideGamutColorSelector")}},
        {"Camadas", Svg::LAYERS, {QStringLiteral("KisLayerBox")}},
        {"Opções da ferramenta", Svg::OPTIONS, {QStringLiteral("sharedtooldocker")}},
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
            // Cor: o botão é a própria cor de frente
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

    // Central de Quadrinhos (retícula, requadros, webtoon, pincéis…) e o menu de réguas
    QToolButton *hubBtn = iconButton(top, i18n("Quadrinhos e réguas"), designIcon(Svg::HUB));
    hubBtn->setProperty(NEEDS_CANVAS, true);
    QObject::connect(hubBtn, &QToolButton::clicked, mw, [mw]() { showComicHubSheet(mw); });
    top->addWidget(hubBtn);
    addBalloonButton(mw, top);

    if (act(mw, "import_layer_as_paint_layer")) {
        QToolButton *b = iconButton(top, i18n("Inserir imagem como camada"), designIcon(Svg::INSERT_IMAGE));
        b->setProperty(NEEDS_CANVAS, true);
        QObject::connect(b, &QToolButton::clicked, mw, [mw]() { insertImageAsLayer(mw); });
        top->addWidget(b);
    }

    // Referência
    if (QAction *ref = act(mw, "ToolReferenceImages")) {
        QToolButton *b = iconButton(top, i18n("Referência"), designIcon(Svg::REFERENCE), true);
        b->setProperty(NEEDS_CANVAS, true);
        QDockWidget *options = findDock(mw, {QStringLiteral("sharedtooldocker")});
        QObject::connect(b, &QToolButton::clicked, mw, [mw, ref, options, b]() {
            const bool closing = options && panelOpen(mw, options) && s_popupAnchor == b;
            if (!closing) ref->trigger();
            togglePanelFrom(mw, options, b);
            b->setChecked(options && panelOpen(mw, options));
        });
        if (options) {
            QObject::connect(options->toggleViewAction(), &QAction::toggled, b, [b](bool on) { if (!on) b->setChecked(false); });
        }
        top->addWidget(b);
    }

    {
        // exportar: página, capítulo e time-lapse num lugar só
        QToolButton *exportButton = iconButton(top, i18n("Exportar"), designIcon(Svg::EXPORT));
        exportButton->setProperty(NEEDS_CANVAS, true);
        QObject::connect(exportButton, &QToolButton::clicked, mw, [mw]() { showExport(mw); });
        top->addWidget(exportButton);
    }

    // modo foco: esconde as barras (sai pelo botão no canto da página)
    {
        static const char *SVG_FOCUS = "<path d='M4 9V5h4M20 9V5h-4M4 15v4h4M20 15v4h-4'/>";
        QToolButton *focus = iconButton(top, i18n("Tela cheia (como o gesto de quatro dedos)"), designIcon(SVG_FOCUS));
        focus->setObjectName(QStringLiteral("nanquimFocusButton"));
        focus->setProperty(NEEDS_CANVAS, true);
        // build 62.5: usa a tela cheia do próprio Krita em vez do modo foco do Nanquim
        QObject::connect(focus, &QToolButton::clicked, mw, [mw]() {
            if (QAction *a = act(mw, "view_show_canvas_only")) a->trigger();
        });
        top->addWidget(focus);
    }

    // Mais: o menu completo do Krita
    QToolButton *more = iconButton(top, i18n("Mais opções"), designIcon(Svg::MORE));
    QMenu *moreMenu = new QMenu(more);
    QObject::connect(moreMenu, &QMenu::aboutToShow, mw, [mw, moreMenu]() {
        moreMenu->clear();
        Q_FOREACH (QAction *a, mw->menuBar()->actions()) {
            moreMenu->addAction(a);
        }
    });
    more->setMenu(moreMenu);
    more->setPopupMode(QToolButton::InstantPopup);
    top->addWidget(more);
}
