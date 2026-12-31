/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Cor: roda de cor do Krita, tinta e correção, cinzas de mangá e cores recentes
// ---------------------------------------------------------------------------
const QString COLOR_DOCK_ID = QStringLiteral("NanquimColorDock");

void setForeground(KisMainWindow *mw, const QColor &c)
{
    KisViewManager *vm = mw->viewManager();
    if (!vm || !vm->canvasResourceProvider()) return;
    vm->canvasResourceProvider()->setFGColor(KoColor(c, KoColorSpaceRegistry::instance()->rgb8()));
}

// ---------------------------------------------------------------------------
// Roda de atalhos (versão A): botão lateral da S Pen ou toque longo na cor
// atual. Centro na ponta da caneta; camadas, matiz e triângulo de cor.
// ---------------------------------------------------------------------------
// pincéis usados por último (ids), o mais novo primeiro
QList<int> s_recentBrushes;
QVector<KisPaintOpPresetSP> s_wheelPresets;   // um por setor; nulo = borracha ou vazio

void trackRecentBrushes(KisMainWindow *mw)
{
    {
        const QStringList saved = KSharedConfig::openConfig()->group("Nanquim").readEntry("recentBrushes", QStringList());
        for (const QString &id : saved) if (id.toInt() > 0) s_recentBrushes << id.toInt();
    }
    KoCanvasResourceProvider *r = resources(mw);
    if (!r) return;
    QPointer<KisMainWindow> guard(mw);
    QObject::connect(r, &KoCanvasResourceProvider::canvasResourceChanged, mw, [guard](int key, const QVariant &) {
        if (key != KoCanvasResource::CurrentPaintOpPreset || !guard) return;
        KisViewManager *vm = guard->viewManager();
        KisPaintOpPresetSP p = vm && vm->canvasResourceProvider() ? vm->canvasResourceProvider()->currentPreset() : KisPaintOpPresetSP();
        if (!p || p->resourceId() < 0) return;
        s_recentBrushes.removeAll(p->resourceId());
        s_recentBrushes.prepend(p->resourceId());
        while (s_recentBrushes.size() > 12) s_recentBrushes.removeLast();
        QStringList out;
        for (int id : s_recentBrushes) out << QString::number(id);
        KSharedConfig::openConfig()->group("Nanquim").writeEntry("recentBrushes", out);
    });
}

void togglePanelFrom(KisMainWindow *mw, QDockWidget *dw, QWidget *anchor);

NanquimWheel *wheelFor(KisMainWindow *mw)
{
    NanquimWheel *wheel = mw->findChild<NanquimWheel*>(QStringLiteral("nanquimWheel"));
    if (wheel) return wheel;
    wheel = new NanquimWheel(mw);
    wheel->hide();
    QPointer<KisMainWindow> guard(mw);
    wheel->onColor = [guard](const QColor &c) { if (guard) setForeground(guard, c); };
    wheel->onBrush = [guard, wheel](int index) {
        if (!guard || index < 0 || index >= s_wheelPresets.size()) return;
        KisViewManager *vm = guard->viewManager();
        if (!vm || !vm->canvasResourceProvider()) return;
        QAction *erase = act(guard, "erase_action");
        if (QAction *brush = act(guard, "KritaShape/KisToolBrush")) brush->trigger();
        KisPaintOpPresetSP preset = s_wheelPresets[index];
        if (preset) {
            vm->canvasResourceProvider()->setPaintOpPreset(preset);
            if (erase && erase->isChecked()) erase->trigger();
        } else if (erase && !erase->isChecked()) {
            erase->trigger();   // borracha: o mesmo pincel com a borracha ligada
        }
        QTimer::singleShot(140, wheel, [wheel]() { wheel->hide(); });
    };
    wheel->onLayers = [guard, wheel]() {
        wheel->hide();
        if (!guard) return;
        QDockWidget *layers = findDock(guard, {QStringLiteral("KisLayerBox")});
        // âncora: o botão da barra tem nome estável (o tooltip é tradução)
        QToolButton *anchor = guard->findChild<QToolButton*>(QStringLiteral("nanquimPanel_KisLayerBox"));
        if (!anchor) {
            if (QToolBar *top = guard->findChild<QToolBar*>(TOP_ID)) {
                Q_FOREACH (QToolButton *b, top->findChildren<QToolButton*>()) {
                    if (b->toolTip() == i18n("Camadas")) anchor = b;
                }
            }
        }
        if (layers && !panelOpen(guard, layers)) togglePanelFrom(guard, layers, anchor);
    };
    wheel->onClose = [wheel]() { wheel->hide(); };
    return wheel;
}

bool openWheel(KisMainWindow *mw, const QPoint &mwPos)
{
    if (s_classic || !mw->activeView()) return false;
    KisViewManager *vm = mw->viewManager();
    if (!vm || !vm->image() || !vm->canvasResourceProvider()) return false;
    NanquimWheel *wheel = wheelFor(mw);
    if (wheel->isVisible()) {
        wheel->hide();
        return true;
    }
    // borracha no topo, três favoritos e quatro recentes (sem repetir)
    QVector<NanquimWheel::Brush> brushes;
    s_wheelPresets.clear();
    QAction *erase = act(mw, "erase_action");
    const bool erasing = erase && erase->isChecked();
    const KisPaintOpPresetSP current = vm->canvasResourceProvider()->currentPreset();
    int active = -1;
    {
        NanquimWheel::Brush eraser;
        eraser.name = i18n("Borracha");
        eraser.kind = NanquimWheel::Eraser;
        brushes << eraser;
        s_wheelPresets << KisPaintOpPresetSP();
        if (erasing) active = 0;
    }
    QList<int> used;
    auto add = [&](const KisPaintOpPresetSP &p, int kind) {
        if (!p || used.contains(p->resourceId())) return false;
        used << p->resourceId();
        const BrushItem item = itemForPreset(p);
        NanquimWheel::Brush b;
        b.name = item.name;
        b.size = QStringLiteral("%1 px").arg(qRound(p->settings() ? p->settings()->paintOpSize() : 0));
        b.thumb = brushThumb(p);
        b.kind = kind;
        if (!erasing && current && current->resourceId() == p->resourceId()) active = brushes.size();
        brushes << b;
        s_wheelPresets << p;
        return true;
    };
    refreshFavoriteIds();
    const QVector<KisPaintOpPresetSP> favs = favoritePresets();
    for (int i = 0, n = 0; i < favs.size() && n < 3; i++) if (add(favs[i], NanquimWheel::Favorite)) n++;
    for (int i = 0, n = 0; i < s_recentBrushes.size() && brushes.size() < NanquimWheel::SECTORS; i++) {
        KisPaintOpPresetSP p = presetForId(s_recentBrushes[i]);
        if (add(p, NanquimWheel::Recent)) n++;
    }
    // ainda sobrou lugar: mais favoritos
    for (int i = 0; i < favs.size() && brushes.size() < NanquimWheel::SECTORS; i++) add(favs[i], NanquimWheel::Favorite);
    while (brushes.size() < NanquimWheel::SECTORS) {
        brushes << NanquimWheel::Brush();
        s_wheelPresets << KisPaintOpPresetSP();
    }
    const KisNodeSP node = vm->nodeManager()->activeNode();
    wheel->setBrushes(brushes, active, node ? node->name() : QString());
    wheel->setColor(vm->canvasResourceProvider()->fgColor().toQColor());
    wheel->showAt(mwPos);
    return true;
}

// fecha a roda com um toque fora dela; o toque não vira traço
class WheelCloser : public QObject
{
public:
    explicit WheelCloser(KisMainWindow *mw) : QObject(mw), m_mw(mw) {}
protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        const QEvent::Type t = e->type();
        if (t == QEvent::ApplicationStateChange) m_eating = false;
        if (m_eating) {
            // segurança: a solta pode se perder (caneta saiu de proximidade etc.)
            if (t == QEvent::TabletLeaveProximity
                    || (m_eatStart.isValid() && m_eatStart.elapsed() > 2500)) {
                m_eating = false;
            } else if (t == QEvent::TabletMove || t == QEvent::MouseMove || t == QEvent::TouchUpdate
                    || t == QEvent::TabletPress || t == QEvent::TabletRelease || t == QEvent::MouseButtonRelease
                    || t == QEvent::TouchEnd || t == QEvent::TouchCancel) {
                if (t == QEvent::TabletRelease || t == QEvent::MouseButtonRelease || t == QEvent::TouchEnd
                        || t == QEvent::TouchCancel) {
                    if (t != QEvent::MouseButtonRelease || !m_waitMouse) {
                        m_eating = false;
                    }
                    m_waitMouse = false;
                }
                return true;
            }
        }
        if (t != QEvent::TabletPress && t != QEvent::MouseButtonPress && t != QEvent::TouchBegin) return false;
        if (!m_mw || QApplication::activePopupWidget() || QApplication::activeModalWidget()) return false;
        NanquimWheel *wheel = this->wheel();
        if (!wheel || !wheel->isVisible()) return false;
        QPoint global;
        if (t == QEvent::MouseButtonPress) {
            global = static_cast<QMouseEvent*>(e)->globalPos();
        } else if (t == QEvent::TabletPress) {
            global = static_cast<QTabletEvent*>(e)->globalPos();
        } else {
            const auto points = static_cast<QTouchEvent*>(e)->touchPoints();
            if (points.isEmpty()) return false;
            global = points.first().screenPos().toPoint();
        }
        const QPoint local = wheel->mapFromGlobal(global);
        if (wheel->hits(local)) return false;
        wheel->hide();
        if (t == QEvent::TabletPress && nanquimPenDevice(static_cast<QTabletEvent*>(e))) {
            return false;   // caneta: fechar a roda não rouba o traço
        }
        m_eating = true;
        m_waitMouse = t == QEvent::TabletPress;
        m_eatStart.start();
        return true;
    }
private:
    NanquimWheel *wheel()
    {
        if (m_mw && !m_wheel) m_wheel = m_mw->findChild<NanquimWheel*>(QStringLiteral("nanquimWheel"));
        return m_wheel;
    }
    QPointer<KisMainWindow> m_mw;
    QPointer<NanquimWheel> m_wheel;
    bool m_eating = false;
    bool m_waitMouse = false;
    QElapsedTimer m_eatStart;
};


QDockWidget *buildColorDock(KisMainWindow *mw)
{
    QDockWidget *dock = new QDockWidget(i18n("Cor"), mw);
    dock->setObjectName(COLOR_DOCK_ID);
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetClosable);
    dock->setTitleBarWidget(new QWidget(dock));
    QWidget *body = new QWidget(dock);
    body->setObjectName(QStringLiteral("nanquimColorBody"));
    body->setAttribute(Qt::WA_StyledBackground);
    body->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(SHEET_STYLE) + QStringLiteral(
        "QWidget#nanquimColorBody { background: #2e2d29; }"
        "QWidget#nanquimColorBody QLabel { color: #eeeae0; background: transparent; }"))
        + NanquimTheme::panelTextureRule(QStringLiteral("QWidget#nanquimColorBody")));
    QVBoxLayout *root = new QVBoxLayout(body);
    root->setContentsMargins(16, 12, 16, 14);
    root->setSpacing(10);

    QHBoxLayout *head = new QHBoxLayout();
    head->setSpacing(8);
    QLabel *colorTitle = nqLabel(i18n("Cor"), "nqItem", body);
    colorTitle->setStyleSheet(QStringLiteral("font-size: 16px; font-weight: 700;"));
    head->addWidget(colorTitle);
    head->addStretch(1);

    QButtonGroup *colorTabs = new QButtonGroup(body);
    head->addLayout(chipRow(body, colorTabs, {i18n("Cor"), i18n("Cinzas")}, 0));

    QPushButton *picker = nqButton(QString(), body, "nqGhost");
    picker->setIcon(designIcon(Svg::PICKER, 20));
    picker->setToolTip(i18n("Conta-gotas"));
    picker->setFixedWidth(44);
    head->addWidget(picker);
    root->addLayout(head);

    QStackedWidget *colorStack = new QStackedWidget(body);
    root->addWidget(colorStack, 1);

    // --- Aba 1: Seletor principal + Tintas + Recentes ---
    QWidget *tabColor = new QWidget(colorStack);
    QVBoxLayout *colL = new QVBoxLayout(tabColor);
    colL->setContentsMargins(0, 2, 0, 0);
    colL->setSpacing(10);

    KisVisualColorSelector *selector = new KisVisualColorSelector(tabColor);
    selector->setAcceptTabletEvents(true);
    selector->setDisplayRenderer(KisDisplayColorConverter::dumbConverterInstance()->displayRendererInterface());
    selector->setConfig(false, false);
    {
        const KisColorSelectorConfiguration squareHue(KisColorSelectorConfiguration::Square,
                                                      KisColorSelectorConfiguration::Slider,
                                                      KisColorSelectorConfiguration::SV,
                                                      KisColorSelectorConfiguration::H);
        selector->setConfiguration(&squareHue);
        selector->setSliderPosition(Qt::TopEdge);
    }
    selector->setMinimumSize(230, 230);
    selector->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    colL->addWidget(selector, 1);

    QHBoxLayout *hexRow = new QHBoxLayout();
    hexRow->setSpacing(10);
    QLabel *current = new QLabel(tabColor);
    current->setFixedSize(36, 36);
    QLineEdit *hex = new QLineEdit(tabColor);
    hex->setMaxLength(7);
    hexRow->addWidget(current);
    hexRow->addWidget(hex, 1);
    colL->addLayout(hexRow);

    colL->addWidget(nqLabel(i18n("Tinta e correção"), "nqSmall", tabColor));
    QHBoxLayout *ink = new QHBoxLayout();
    ink->setSpacing(8);
    struct Swatch { QColor c; const char *tip; };
    const QList<Swatch> inks = {
        {QColor(0x15, 0x15, 0x15), "Preto nanquim"}, {QColor(0xfa, 0xfa, 0xf7), "Branco de correção"},
        {QColor(0x8f, 0xb3, 0xff), "Azul de rascunho"}, {QColor(0xe5, 0x48, 0x4d), "Vermelho de revisão"},
    };
    for (const Swatch &s : inks) {
        QPushButton *b = swatchButton(tabColor, s.c, i18n(s.tip));
        const QColor c = s.c;
        QObject::connect(b, &QPushButton::clicked, mw, [mw, c]() { setForeground(mw, c); });
        ink->addWidget(b);
    }
    ink->addStretch(1);
    colL->addLayout(ink);

    colL->addWidget(nqLabel(i18n("Usadas há pouco"), "nqSmall", tabColor));
    QHBoxLayout *recent = new QHBoxLayout();
    recent->setSpacing(8);
    QList<QPushButton*> recentButtons;
    for (int i = 0; i < 7; i++) {
        QPushButton *b = nqButton(QString(), tabColor);
        b->setFixedSize(32, 32);
        recentButtons << b;
        recent->addWidget(b);
    }
    recent->addStretch(1);
    colL->addLayout(recent);

    QPushButton *full = nqButton(i18n("Seletor completo do Krita"), tabColor, "nqGhost");
    colL->addWidget(full, 0, Qt::AlignLeft);
    colorStack->addWidget(tabColor);

    // --- Aba 2: Cinzas para mangá + Prévia de retícula ---
    QWidget *tabGrays = new QWidget(colorStack);
    QVBoxLayout *grayL = new QVBoxLayout(tabGrays);
    grayL->setContentsMargins(0, 6, 0, 0);
    grayL->setSpacing(12);

    grayL->addWidget(nqLabel(i18n("Cinzas para mangá"), "nqSmall", tabGrays));
    QGridLayout *grays = new QGridLayout();
    grays->setSpacing(8);
    const QString grayBorder = NanquimTheme::palette().line.name();
    for (int i = 1; i <= 9; i++) {
        const int v = qRound(255 * (1.0 - i / 10.0));
        const QColor c(v, v, v);
        QPushButton *b = nqButton(QStringLiteral("%1%").arg(i * 10), tabGrays);
        b->setToolTip(i18n("Cinza %1%", i * 10));
        b->setMinimumHeight(44);
        const QString txtCol = (i >= 5) ? QStringLiteral("#f5f5f5") : QStringLiteral("#18181a");
        b->setStyleSheet(QStringLiteral("QPushButton { background: %1; color: %2; border: 1px solid %3; border-radius: 10px; min-height: 44px; font-size: 12px; font-weight: 700; padding: 0; }")
                         .arg(c.name(), txtCol, grayBorder));
        QObject::connect(b, &QPushButton::clicked, mw, [mw, c]() { setForeground(mw, c); });
        grays->addWidget(b, (i - 1) / 3, (i - 1) % 3);
    }
    grayL->addLayout(grays);

    // prévia: como o tom da cor atual fica em retícula (60 linhas, 45°)
    QHBoxLayout *toneRow = new QHBoxLayout();
    toneRow->setSpacing(12);
    QLabel *tonePreview = new QLabel(tabGrays);
    tonePreview->setFixedSize(64, 64);
    tonePreview->setStyleSheet(QStringLiteral("border: 1px solid %1; border-radius: 10px;")
                               .arg(NanquimTheme::palette().border2.name()));
    QVBoxLayout *toneText = new QVBoxLayout();
    toneText->setSpacing(2);
    QLabel *toneTitle = nqLabel(QString(), "nqItem", tabGrays);
    toneText->addStretch(1);
    toneText->addWidget(toneTitle);
    toneText->addWidget(nqLabel(i18n("Como esta cor fica em retícula na impressão em P&B"), "nqSmall", tabGrays, true));
    toneText->addStretch(1);
    toneRow->addWidget(tonePreview);
    toneRow->addLayout(toneText, 1);
    grayL->addLayout(toneRow);
    grayL->addStretch(1);
    colorStack->addWidget(tabGrays);

    QObject::connect(colorTabs, &QButtonGroup::idClicked, colorStack, [colorStack](int id) {
        colorStack->setCurrentIndex(qBound(0, id, colorStack->count() - 1));
    });

    dock->setWidget(body);

    auto recentColors = std::make_shared<QList<QColor>>();
    auto sync = [mw, selector, current, hex, recentButtons, recentColors, tonePreview, toneTitle]() {
        KisViewManager *vm = mw->viewManager();
        if (!vm || !vm->canvasResourceProvider()) return;
        const KoColor fg = vm->canvasResourceProvider()->fgColor();
        {
            QSignalBlocker block(selector);
            selector->slotSetColor(fg);
        }
        const QColor qc = fg.toQColor();
        current->setStyleSheet(QStringLiteral("background: %1; border-radius: 18px; border: 2px solid %2;").arg(qc.name(), NanquimTheme::palette().text.name())); // pílula
        if (!hex->hasFocus()) hex->setText(qc.name());
        {
            // cobertura = quanto a cor escurece o papel
            const qreal cover = qBound(0.0, 1.0 - qGray(qc.rgb()) / 255.0, 1.0);
            const qreal dpr = qApp->devicePixelRatio();
            QPixmap pm(QSize(62, 62) * dpr);
            pm.setDevicePixelRatio(dpr);
            pm.fill(QColor(0xfa, 0xfa, 0xf7));
            QPainter tp(&pm);
            tp.setRenderHint(QPainter::Antialiasing);
            tp.setPen(Qt::NoPen);
            tp.setBrush(QColor(0x1a, 0x1a, 0x1a));
            const qreal step = 7.0;
            const qreal r = qMin(step * 0.72, step * std::sqrt(cover / 3.14159265358979));
            tp.translate(31, 31);
            tp.rotate(45);
            if (r > 0.25) {
                for (qreal y = -48; y <= 48; y += step) {
                    for (qreal x = -48; x <= 48; x += step) tp.drawEllipse(QPointF(x, y), r, r);
                }
            }
            tp.end();
            tonePreview->setPixmap(pm);
            toneTitle->setText(i18n("Retícula de %1%", qRound(cover * 100)));
        }
        recentColors->clear();
        if (vm->paintOpBox() && vm->paintOpBox()->favoriteResourcesManager()) {
            KisFavoriteResourceManager *fav = vm->paintOpBox()->favoriteResourcesManager();
            for (int i = 0; i < fav->recentColorsTotal() && recentColors->size() < recentButtons.size(); i++) {
                *recentColors << fav->recentColorAt(i).toQColor();
            }
        }
        const QString accBorder = QStringLiteral("3px solid %1").arg(NanquimTheme::palette().accentLight.name());
        for (int i = 0; i < recentButtons.size(); i++) {
            const bool has = i < recentColors->size();
            recentButtons[i]->setVisible(has);
            if (has) {
                const bool cur = recentColors->at(i).rgb() == qc.rgb();
                const int d = cur ? 40 : 32;
                recentButtons[i]->setFixedSize(d, d);
                recentButtons[i]->setStyleSheet(QStringLiteral(
                    "QPushButton { background: %1; border: %2; border-radius: %3px; min-height: %4px; padding: 0; }")
                    .arg(recentColors->at(i).name())
                    .arg(cur ? accBorder : QStringLiteral("1px solid #7a766d"))
                    .arg(d / 2).arg(d));
            }
        }
    };
    for (int i = 0; i < recentButtons.size(); i++) {
        QObject::connect(recentButtons[i], &QPushButton::clicked, mw, [mw, recentColors, i]() {
            if (i < recentColors->size()) setForeground(mw, recentColors->at(i));
        });
    }
    QObject::connect(selector, &KisVisualColorSelector::sigNewColor, mw, [mw](const KoColor &c) {
        KisViewManager *vm = mw->viewManager();
        if (vm && vm->canvasResourceProvider()) vm->canvasResourceProvider()->setFGColor(c);
    });
    QObject::connect(hex, &QLineEdit::editingFinished, mw, [mw, hex]() {
        const QColor c(hex->text().trimmed());
        if (c.isValid()) setForeground(mw, c);
    });
    QObject::connect(picker, &QPushButton::clicked, mw, [mw]() {
        if (QAction *a = act(mw, "KritaSelected/KisToolColorSampler")) a->trigger();
    });
    QObject::connect(full, &QPushButton::clicked, mw, [mw, dock]() {
        QDockWidget *krita = findDock(mw, {QStringLiteral("ColorSelectorNg"), QStringLiteral("WideGamutColorSelector")});
        if (krita) togglePanel(mw, krita);
        Q_UNUSED(dock);
    });
    if (KisViewManager *vm = mw->viewManager()) {
        if (vm->canvasResourceProvider()) {
            QObject::connect(vm->canvasResourceProvider(), &KisCanvasResourceProvider::sigFGColorChanged, dock,
                             [sync](const KoColor &) { sync(); });
        }
    }
    QObject::connect(dock, &QDockWidget::visibilityChanged, dock, [sync](bool on) { if (on) sync(); });

    mw->addDockWidget(Qt::RightDockWidgetArea, dock);
    dock->hide();
    return dock;
}
