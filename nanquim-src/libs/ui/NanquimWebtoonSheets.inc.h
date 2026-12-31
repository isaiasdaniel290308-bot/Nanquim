/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// Aplica os ajustes da Lata de Tinta ao vivo nos controles já criados pelo KisToolFill
// (evita ter que reabrir o documento para a mudança fazer efeito).
static void syncLiveFillToolOptions(KisMainWindow *mw, bool comicMode)
{
    if (!mw) return;
    const QString fgTip = i18n("Foreground color");
    const QString refTip = comicMode
            ? i18n("Fill regions found from the merging of all layers")
            : i18n("Fill regions found from the active layer");
    for (QAbstractButton *btn : mw->findChildren<QAbstractButton *>()) {
        if (!btn) continue;
        const QString tip = btn->toolTip();
        if (tip == fgTip && !btn->isChecked()) {
            btn->click();
        } else if (tip == refTip && !btn->isChecked()) {
            btn->click();
        }
    }
    const QString threshPrefix = i18nc("The 'threshold' spinbox prefix in fill tool options", "Threshold: ");
    const QString gapPrefix = i18nc("The 'close gap' spinbox prefix in fill tool options", "Close Gap: ");
    const QString growPrefix = i18nc("The 'grow/shrink' spinbox prefix in fill tool options", "Grow: ");
    for (QSpinBox *sb : mw->findChildren<QSpinBox *>()) {
        if (!sb) continue;
        const QString pre = sb->prefix();
        if (pre == threshPrefix) sb->setValue(comicMode ? 18 : 8);
        else if (pre == gapPrefix) sb->setValue(comicMode ? 2 : 0);
        else if (pre == growPrefix) sb->setValue(comicMode ? 2 : 0);
    }
}

// Alterna a Lata de Tinta entre "Modo Quadrinho" (expande 2 px, fecha lacunas,
// usa todas as camadas como referência) e o padrão do Krita, sempre usando Cor de frente.
void toggleComicBucketPreset(KisMainWindow *mw)
{
    if (!mw) return;
    KConfigGroup nq = KSharedConfig::openConfig()->group("Nanquim");
    const bool enable = !nq.readEntry("comicBucketMode", false);
    nq.writeEntry("comicBucketMode", enable);

    KConfigGroup fill = KSharedConfig::openConfig()->group("KritaFill/KisToolFill");
    // Garante sempre Cor de frente (evita ficar travado em Cor de fundo preta ou Padrão)
    fill.writeEntry("fillWith", QStringLiteral("foregroundColor"));
    fill.writeEntry("usePattern", false);
    fill.writeEntry("whatToFill", QStringLiteral("fillContiguousRegion"));
    fill.writeEntry("fillSelection", false);
    fill.writeEntry("useCustomBlendingOptions", false);

    if (enable) {
        fill.writeEntry("sampleLayersMode", QStringLiteral("allLayers"));
        fill.writeEntry("sampleMerged", true);
        fill.writeEntry("thresholdAmount", 18);
        fill.writeEntry("growSelection", 2);
        fill.writeEntry("featherAmount", 0);
        fill.writeEntry("antiAlias", true);
        fill.writeEntry("closeGapAmount", 2);
        fill.writeEntry("useSelectionAsBoundary", true);
    } else {
        fill.writeEntry("sampleLayersMode", QStringLiteral("currentLayer"));
        fill.writeEntry("sampleMerged", false);
        fill.writeEntry("thresholdAmount", 8);
        fill.writeEntry("growSelection", 0);
        fill.writeEntry("featherAmount", 0);
        fill.writeEntry("antiAlias", false);
        fill.writeEntry("closeGapAmount", 0);
    }
    KSharedConfig::openConfig()->sync();
    KisConfigNotifier::instance()->notifyConfigChanged();

    if (QAction *bucket = act(mw, "KritaFill/KisToolFill")) bucket->trigger();
    syncLiveFillToolOptions(mw, enable);

    if (enable) {
        showToast(mw, i18n("Lata de tinta: Modo Quadrinho (cor atual, expande 2 px, todas as camadas)"));
    } else {
        showToast(mw, i18n("Lata de tinta: padrão do Krita restaurado (cor atual)"));
    }
}

// Prévia de celular + Fatiador 800x1280 + Nova tira Webtoon
void showWebtoonToolsSheet(KisMainWindow *mw, int initialTab)
{
    if (!mw) return;
    KisView *view = mw->activeView();
    KisImageSP image;
    if (view) image = view->image();

    QDialog *d = makeSheet(mw, 620, 640);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addLayout(sheetHeader(d, i18n("Webtoon"), i18n("Prévia de celular e fatiador")));

    QButtonGroup *tabs = new QButtonGroup(d);
    root->addLayout(chipRow(d, tabs, {i18n("Prévia de celular"), i18n("Fatiar e Nova tira")}, qBound(0, initialTab, 1)));

    QStackedWidget *stack = new QStackedWidget(d);
    root->addWidget(stack, 1);

    // --- Aba 0: Prévia de celular (9:19,5 com rolagem suave e marcas de corte) ---
    QWidget *previewPage = new QWidget(stack);
    QVBoxLayout *pvl = new QVBoxLayout(previewPage);
    pvl->setContentsMargins(0, 4, 0, 0);
    pvl->setSpacing(10);

    QCheckBox *showCuts = new QCheckBox(i18n("Mostrar linhas de corte a cada 1280 px"), previewPage);
    showCuts->setChecked(true);
    showCuts->setFocusPolicy(Qt::NoFocus);
    pvl->addWidget(showCuts);

    QFrame *phone = new QFrame(previewPage);
    phone->setFixedWidth(292);
    phone->setMinimumHeight(240);
    phone->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
        "QFrame { background: #24231f; border: 3px solid #524f48; border-radius: 14px; }")));
    QVBoxLayout *phl = new QVBoxLayout(phone);
    phl->setContentsMargins(8, 12, 8, 12);
    phl->setSpacing(0);

    QScrollArea *scroll = new QScrollArea(phone);
    scroll->setWidgetResizable(false);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: #ffffff; border: none; border-radius: 10px; }"));
    scroll->setProperty("nanquimSmooth", true);
    tuneSmoothScroller(KisKineticScroller::createPreconfiguredScroller(scroll));

    QLabel *stripLabel = new QLabel(scroll);
    stripLabel->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
    scroll->setWidget(stripLabel);
    phl->addWidget(scroll);
    pvl->addWidget(phone, 1, Qt::AlignHCenter);

    QLabel *previewMeta = nqLabel(QString(), "nqSmall", previewPage, true);
    previewMeta->setAlignment(Qt::AlignCenter);
    pvl->addWidget(previewMeta);

    QImage basePhoneImg;
    int sliceCountPreview = 1;
    int sliceStepPhone = 432;
    if (image) {
        const QRect b = image->bounds();
        const QImage proj = image->convertToQImage(b, nullptr);
        if (!proj.isNull() && proj.width() > 0 && proj.height() > 0) {
            const int phoneW = 270;
            const int phoneH = qMax(1, qRound(qreal(proj.height()) * phoneW / proj.width()));
            basePhoneImg = proj.scaled(phoneW, phoneH, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                               .convertToFormat(QImage::Format_ARGB32);
            const qreal scaled800H = qreal(proj.height()) * 800.0 / proj.width();
            sliceCountPreview = qMax(1, int(std::ceil(scaled800H / 1280.0)));
            sliceStepPhone = qMax(10, qRound(1280.0 * phoneW / 800.0));
            previewMeta->setText(i18n("Página atual: %1 × %2 px · equivale a %3 fatia(s) de 800 × 1280 px",
                                      proj.width(), proj.height(), sliceCountPreview));
        }
    } else {
        previewMeta->setText(i18n("Abra uma página para visualizar na proporção de celular."));
    }

    auto refreshPhone = [stripLabel, basePhoneImg, showCuts, sliceStepPhone]() {
        if (basePhoneImg.isNull()) {
            stripLabel->setText(i18n("Sem página aberta"));
            stripLabel->resize(270, 320);
            return;
        }
        QImage drawn = basePhoneImg.copy();
        if (showCuts->isChecked() && sliceStepPhone > 0) {
            QPainter p(&drawn);
            QPen dash(nqAlpha(NanquimTheme::palette().accent, 220), 1.5, Qt::DashLine);
            p.setPen(dash);
            QFont f = p.font();
            f.setPixelSize(11);
            f.setWeight(QFont::Bold);
            p.setFont(f);
            int idx = 1;
            for (int y = sliceStepPhone; y < drawn.height(); y += sliceStepPhone, ++idx) {
                p.drawLine(0, y, drawn.width(), y);
                const QRect badge(drawn.width() - 62, y - 16, 56, 15);
                p.fillRect(badge, nqAlpha(NanquimTheme::palette().bg, 210));
                p.setPen(NanquimTheme::palette().accentLight);
                p.drawText(badge, Qt::AlignCenter, i18n("Corte %1", idx));
                p.setPen(dash);
            }
            p.end();
        }
        stripLabel->setPixmap(QPixmap::fromImage(drawn));
        stripLabel->resize(drawn.size());
    };
    QObject::connect(showCuts, &QCheckBox::toggled, d, [refreshPhone](bool) { refreshPhone(); });
    refreshPhone();
    stack->addWidget(previewPage);

    // --- Aba 1: Fatiar página atual + Criar nova tira Webtoon ---
    QWidget *toolsPage = new QWidget(stack);
    QVBoxLayout *tvl = new QVBoxLayout(toolsPage);
    tvl->setContentsMargins(0, 6, 0, 0);
    tvl->setSpacing(12);

    tvl->addWidget(nqLabel(i18n("Fatiar página atual para publicação"), "nqItem", toolsPage));
    tvl->addWidget(nqLabel(i18n("Largura final da fatia"), "nqSmall", toolsPage));
    const QList<int> widths = {800, 1280};
    QButtonGroup *widthGroup = new QButtonGroup(toolsPage);
    tvl->addLayout(chipRow(toolsPage, widthGroup, {i18n("800 px (WEBTOON / Tapas)"), i18n("1280 px (HD)")}, 0));

    tvl->addWidget(nqLabel(i18n("Altura máxima de cada fatia"), "nqSmall", toolsPage));
    const QList<int> heights = {1280, 1600};
    QButtonGroup *heightGroup = new QButtonGroup(toolsPage);
    tvl->addLayout(chipRow(toolsPage, heightGroup, {QStringLiteral("1280 px"), QStringLiteral("1600 px")}, 0));

    tvl->addWidget(nqLabel(i18n("Formato"), "nqSmall", toolsPage));
    QButtonGroup *fmtGroup = new QButtonGroup(toolsPage);
    tvl->addLayout(chipRow(toolsPage, fmtGroup, {QStringLiteral("PNG"), QStringLiteral("JPG")}, 0));

    QLabel *sliceSummary = nqLabel(QString(), "nqSmall", toolsPage, true);
    tvl->addWidget(sliceSummary);

    QPushButton *exportSlicesBtn = nqButton(i18n("Exportar fatias agora"), toolsPage, "nqPrimary");
    exportSlicesBtn->setEnabled(image != nullptr);
    tvl->addWidget(exportSlicesBtn, 0, Qt::AlignLeft);

    tvl->addWidget(nqDivider(toolsPage));
    tvl->addWidget(nqLabel(i18n("Criar nova tira Webtoon"), "nqItem", toolsPage));
    tvl->addWidget(nqLabel(i18n("Já abre com camada Rascunho pronta para desenhar na vertical."), "nqSmall", toolsPage, true));

    QHBoxLayout *newStripsRow = new QHBoxLayout();
    newStripsRow->setSpacing(8);
    struct StripSpec { const char *label; int w; int h; };
    const StripSpec specs[] = {
        {"Curta (800×5120)", 800, 5120},
        {"Média (800×7680)", 800, 7680},
        {"HD 2× (1600×10240)", 1600, 10240},
    };
    QPointer<KisMainWindow> mwGuard(mw);
    for (const StripSpec &sp : specs) {
        QPushButton *b = nqButton(i18n(sp.label), toolsPage);
        QObject::connect(b, &QPushButton::clicked, d, [d, mwGuard, sp]() {
            d->accept();
            const KoColorSpace *cs = KoColorSpaceRegistry::instance()->rgb8();
            KoColor bg(Qt::white, cs);
            KisDocument *doc = KisPart::instance()->createDocument();
            if (!doc->newImage(i18n("Tira Webtoon"), sp.w, sp.h, cs, bg,
                               KisConfig::RASTER_LAYER, 2, QString(), 300.0 / 72.0)) {
                delete doc;
                return;
            }
            if (KisImageSP imgSp = doc->image()) {
                KisPaintLayerSP draft = new KisPaintLayer(imgSp, i18n("Rascunho"), OPACITY_OPAQUE_U8);
                imgSp->addNode(draft, imgSp->root());
            }
            doc->setModified(false);
            KisPart::instance()->startCustomDocument(doc);
            if (mwGuard) showToast(mwGuard, i18n("Tira Webtoon criada (%1 × %2 px)", sp.w, sp.h));
        });
        newStripsRow->addWidget(b);
    }
    tvl->addLayout(newStripsRow);
    tvl->addStretch(1);
    stack->addWidget(toolsPage);

    auto updateSummary = [sliceSummary, image, widthGroup, widths, heightGroup, heights]() {
        if (!image) {
            sliceSummary->setText(i18n("Nenhuma página aberta para fatiar."));
            return;
        }
        const int targetW = widths.value(qMax(0, widthGroup->checkedId()), 800);
        const int sliceH = heights.value(qMax(0, heightGroup->checkedId()), 1280);
        const int scaledH = qMax(1, qRound(qreal(image->height()) * targetW / qMax(1, image->width())));
        const int count = qMax(1, (scaledH + sliceH - 1) / sliceH);
        sliceSummary->setText(i18n("Vai gerar %1 arquivo(s) de até %2 × %3 px na pasta de exportação.",
                                   count, targetW, sliceH));
    };
    QObject::connect(widthGroup, &QButtonGroup::idClicked, d, [updateSummary](int) { updateSummary(); });
    QObject::connect(heightGroup, &QButtonGroup::idClicked, d, [updateSummary](int) { updateSummary(); });
    updateSummary();

    QObject::connect(exportSlicesBtn, &QPushButton::clicked, d, [=]() {
        const int targetW = widths.value(qMax(0, widthGroup->checkedId()), 800);
        const int sliceH = heights.value(qMax(0, heightGroup->checkedId()), 1280);
        const bool isJpg = (fmtGroup->checkedId() == 1);
        d->accept();

        if (!mwGuard) return;
        KisView *v = mwGuard->activeView();
        if (!v || !v->image()) return;
        KisImageSP imgSp = v->image();
        const QImage proj = imgSp->convertToQImage(imgSp->bounds(), nullptr);
        if (proj.isNull() || proj.width() <= 0 || proj.height() <= 0) return;

        // garante fundo branco caso haja áreas transparentes
        QImage flat(proj.size(), QImage::Format_RGB32);
        flat.fill(Qt::white);
        QPainter fp(&flat);
        fp.drawImage(0, 0, proj);
        fp.end();

        const int scaledH = qMax(1, qRound(qreal(flat.height()) * targetW / flat.width()));
        const QImage scaled = (flat.width() == targetW)
                ? flat
                : flat.scaled(targetW, scaledH, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

        QString base = (v->document() && !v->document()->path().isEmpty())
                ? QFileInfo(v->document()->path()).completeBaseName()
                : QStringLiteral("webtoon");
        if (base.isEmpty()) base = QStringLiteral("webtoon");

        const QString ext = isJpg ? QStringLiteral("jpg") : QStringLiteral("png");
        const QString mime = isJpg ? QStringLiteral("image/jpeg") : QStringLiteral("image/png");
        const int total = qMax(1, (scaled.height() + sliceH - 1) / sliceH);
        int saved = 0;
        QString lastLoc;

        for (int i = 0; i < total; ++i) {
            const int y = i * sliceH;
            const int h = qMin(sliceH, scaled.height() - y);
            if (h <= 0) break;
            const QImage slice = scaled.copy(0, y, scaled.width(), h);
            const QString fileName = QStringLiteral("%1_f%2.%3")
                    .arg(base)
                    .arg(i + 1, 2, 10, QLatin1Char('0'))
                    .arg(ext);
            const QString tmpPath = QDir::tempPath() + QLatin1Char('/') + fileName;
            const bool ok = isJpg ? slice.save(tmpPath, "JPG", 92) : slice.save(tmpPath, "PNG");
            if (ok) {
                const QString loc = publishExport(tmpPath, fileName, mime, nullptr);
                if (!loc.isEmpty()) lastLoc = loc;
                QFile::remove(tmpPath);
                ++saved;
            }
        }
        if (saved > 0) {
            showToast(mwGuard, lastLoc.isEmpty()
                      ? i18n("%1 fatias Webtoon exportadas", saved)
                      : i18n("%1 fatias Webtoon salvas · %2", saved, lastLoc));
        } else {
            showToast(mwGuard, i18n("Não foi possível exportar as fatias"));
        }
    });

    QObject::connect(tabs, &QButtonGroup::idClicked, d, [stack](int id) { stack->setCurrentIndex(id); });
    stack->setCurrentIndex(qBound(0, initialTab, 1));
    d->open();
}
