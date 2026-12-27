/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Nova página: formatos de quadrinho, resolução, papel e como começar
// ---------------------------------------------------------------------------
struct PageFormat { const char *name; const char *detail; double wmm; double hmm; int wpx; int hpx; };
const PageFormat PAGE_FORMATS[] = {
    {"Mangá B4", "257 × 364 mm", 257, 364, 0, 0},
    {"Mangá A4", "210 × 297 mm", 210, 297, 0, 0},
    {"Mangá B5", "182 × 257 mm · tankobon", 182, 257, 0, 0},
    {"Comic americano", "6,63 × 10,25 pol", 168.3, 260.4, 0, 0},
    {"Webtoon", "800 × 12800 px · rolagem", 0, 0, 800, 12800},
    {"Quadrado", "2160 × 2160 px · redes", 0, 0, 2160, 2160},
    {"Personalizado", "você escolhe", 0, 0, 0, 0},
};

// capa de capítulo para a janela de novo capítulo: três folhas com requadros
QPixmap chapterCoverArt(int w)
{
    const int h = qRound(w * 1.414);
    const qreal dpr = qApp->devicePixelRatio();
    QPixmap pm(QSize(w + 14, h + 14) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter g(&pm);
    g.setRenderHint(QPainter::Antialiasing);
    const QRectF front(0, 14, w, h);
    g.setPen(Qt::NoPen);
    g.setBrush(QColor(0xbd, 0xbd, 0xb6));
    g.drawRoundedRect(front.translated(14, -14), 6, 6);
    g.setBrush(QColor(0xda, 0xda, 0xd3));
    g.drawRoundedRect(front.translated(7, -7), 6, 6);
    g.setBrush(QColor(0, 0, 0, 70));
    g.drawRoundedRect(front.translated(0, 4), 6, 6);
    g.setBrush(QColor(0xfa, 0xfa, 0xf7));
    g.drawRoundedRect(front, 6, 6);
    g.setPen(QPen(QColor(0x15, 0x15, 0x15), 1.6));
    g.setBrush(Qt::NoBrush);
    const qreal m = w * 0.08;
    const QRectF inner = front.adjusted(m, m, -m, -m);
    const qreal gap = w * 0.04;
    const qreal top = inner.height() * 0.42;
    g.drawRect(QRectF(inner.left(), inner.top(), inner.width(), top));
    g.drawRect(QRectF(inner.left(), inner.top() + top + gap, inner.width() * 0.45, inner.height() - top - gap));
    g.drawRect(QRectF(inner.left() + inner.width() * 0.45 + gap, inner.top() + top + gap,
                      inner.width() * 0.55 - gap, inner.height() - top - gap));
    return pm;
}

void showChapterSheet(KisMainWindow *mw, const QString &chapterId, std::function<void(const QString &)> done)
{
    const bool editing = !chapterId.isEmpty();
    const ChapterStore::Chapter existing = ChapterStore::instance()->chapter(chapterId);
    QDialog *d = makeSheet(mw, 720);
    d->setStyleSheet(d->styleSheet() + NanquimTheme::recolorStyle(QStringLiteral(
        "QFrame#nqSideArt { background: #2e2d29; border: none; border-right: 1px solid #4a4842;"
        "  border-top-left-radius: 18px; border-bottom-left-radius: 18px; }"
        "QLineEdit#nqNameField { min-height: 46px; font-size: 16px; border: 1.5px solid #3e8e7e; background: #24231f; }")));
    QHBoxLayout *root = new QHBoxLayout(d);
    root->setContentsMargins(1, 1, 1, 1);
    root->setSpacing(0);

    QFrame *side = new QFrame(d);
    side->setObjectName(QStringLiteral("nqSideArt"));
    side->setFixedWidth(220);
    QVBoxLayout *sl = new QVBoxLayout(side);
    sl->setContentsMargins(16, 28, 16, 28);
    sl->setSpacing(10);
    QLabel *cover = new QLabel(side);
    cover->setPixmap(chapterCoverArt(120));
    cover->setAlignment(Qt::AlignCenter);
    QLabel *coverName = nqLabel(QString(), "nqItem", side);
    coverName->setAlignment(Qt::AlignCenter);
    QLabel *coverInfo = nqLabel(QString(), "nqSmall", side);
    coverInfo->setAlignment(Qt::AlignCenter);
    sl->addStretch(1);
    sl->addWidget(cover);
    sl->addWidget(coverName);
    sl->addWidget(coverInfo);
    sl->addStretch(1);
    root->addWidget(side);

    QWidget *right = new QWidget(d);
    QVBoxLayout *rl = new QVBoxLayout(right);
    rl->setContentsMargins(26, 22, 22, 22);
    rl->setSpacing(12);
    rl->addLayout(sheetHeader(d, editing ? i18n("Capítulo") : i18n("Novo capítulo"),
                              editing ? i18n("Renomear e escolher o formato") : i18n("Dê um nome ao capítulo")));
    rl->addWidget(nqLabel(i18n("Nome"), "nqSmall", right));
    QLineEdit *name = new QLineEdit(right);
    name->setObjectName(QStringLiteral("nqNameField"));
    name->setText(editing ? existing.name : i18n("Capítulo %1", ChapterStore::instance()->chapters().size() + 1));
    name->selectAll();
    rl->addWidget(name);
    rl->addSpacing(4);
    rl->addWidget(nqLabel(i18n("Formato das páginas novas"), "nqSmall", right));
    QButtonGroup *formatGroup = new QButtonGroup(right);
    QStringList labels;
    for (int i = 0; i < CHAPTER_FORMAT_COUNT; i++) labels << i18n(CHAPTER_FORMATS[i].name);
    rl->addLayout(chipRow(right, formatGroup, labels, editing ? ChapterStore::instance()->format(chapterId) : 0));
    rl->addWidget(nqLabel(i18n("Usado pelo botão \"+ Nova página\" de dentro do capítulo. Dá para mudar depois."),
                          "nqHint", right, true));
    rl->addStretch(1);
    QHBoxLayout *foot = new QHBoxLayout();
    foot->addStretch(1);
    QPushButton *cancel = nqButton(i18n("Cancelar"), right, "nqGhost");
    QPushButton *ok = nqButton(editing ? i18n("Salvar") : i18n("Criar capítulo"), right, "nqPrimary");
    foot->addWidget(cancel);
    foot->addWidget(ok);
    rl->addLayout(foot);
    root->addWidget(right, 1);

    auto updatePreview = [name, coverName, coverInfo, formatGroup, existing, editing]() {
        coverName->setText(name->text().trimmed().isEmpty() ? i18n("Sem nome") : name->text().trimmed());
        const int f = qMax(0, formatGroup->checkedId());
        const int n = editing ? existing.pages.size() : 0;
        coverInfo->setText(n == 1 ? i18n("1 página · %1", i18n(CHAPTER_FORMATS[f].name))
                                  : i18n("%1 páginas · %2", n, i18n(CHAPTER_FORMATS[f].name)));
    };
    updatePreview();
    QObject::connect(name, &QLineEdit::textChanged, d, [updatePreview](const QString &) { updatePreview(); });
    QObject::connect(formatGroup, &QButtonGroup::idClicked, d, [updatePreview](int) { updatePreview(); });
    QObject::connect(cancel, &QPushButton::clicked, d, &QDialog::reject);
    auto accept = [d, name, formatGroup, chapterId, editing, done]() {
        const QString n = name->text().trimmed();
        if (n.isEmpty()) {
            name->setFocus();
            return;
        }
        const int f = qMax(0, formatGroup->checkedId());
        QString id = chapterId;
        if (editing) {
            ChapterStore::instance()->rename(id, n);
        } else {
            id = ChapterStore::instance()->create(n);
        }
        ChapterStore::instance()->setFormat(id, f);
        d->accept();
        if (done) done(id);
    };
    QObject::connect(ok, &QPushButton::clicked, d, accept);
    QObject::connect(name, &QLineEdit::returnPressed, d, accept);
    d->open();
    name->setFocus();
}

void showComicsSheet(KisMainWindow *mw, int tab);

void showNewPage(KisMainWindow *mw)
{
    QDialog *d = makeSheet(mw, 1060, 660);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(26, 22, 26, 20);
    root->setSpacing(14);
    root->addLayout(sheetHeader(d, i18n("Nova página"), i18n("Escolha o formato")));

    QHBoxLayout *mid = new QHBoxLayout();
    mid->setSpacing(22);
    QGridLayout *grid = new QGridLayout();
    grid->setSpacing(12);
    QButtonGroup *formats = new QButtonGroup(d);
    const int nFormats = int(sizeof(PAGE_FORMATS) / sizeof(PAGE_FORMATS[0]));
    for (int i = 0; i < nFormats; i++) {
        const PageFormat &f = PAGE_FORMATS[i];
        const double ratio = f.wmm > 0 ? f.wmm / f.hmm : (f.wpx > 0 ? double(f.wpx) / f.hpx : 0.8);
        PaperTile *card = new PaperTile(i18n(f.name), i18n(f.detail), ratio, true, d);
        card->setCheckable(true);
        formats->addButton(card, i);
        grid->addWidget(card, i / 3, i % 3);
    }
    QVBoxLayout *gridWrap = new QVBoxLayout();
    gridWrap->addLayout(grid);
    gridWrap->addStretch(1);
    mid->addLayout(gridWrap, 1);

    QFrame *side = new QFrame(d);
    side->setObjectName(QStringLiteral("nqPanel"));
    side->setFixedWidth(340);
    QVBoxLayout *sl = new QVBoxLayout(side);
    sl->setContentsMargins(18, 16, 18, 16);
    sl->setSpacing(10);
    QHBoxLayout *sizeRow = new QHBoxLayout();
    QSpinBox *wBox = new QSpinBox(side);
    QSpinBox *hBox = new QSpinBox(side);
    for (QSpinBox *s : {wBox, hBox}) {
        s->setRange(64, 30000);
        s->setSuffix(QStringLiteral(" px"));
        s->setButtonSymbols(QAbstractSpinBox::NoButtons);
    }
    QVBoxLayout *wl = new QVBoxLayout();
    wl->addWidget(nqLabel(i18n("Largura"), "nqSmall", side));
    wl->addWidget(wBox);
    QVBoxLayout *hl = new QVBoxLayout();
    hl->addWidget(nqLabel(i18n("Altura"), "nqSmall", side));
    hl->addWidget(hBox);
    sizeRow->addLayout(wl);
    sizeRow->addLayout(hl);
    sl->addLayout(sizeRow);

    sl->addWidget(nqLabel(i18n("Resolução"), "nqSmall", side));
    QButtonGroup *dpiGroup = new QButtonGroup(side);
    sl->addLayout(chipRow(side, dpiGroup, {QStringLiteral("300 dpi"), QStringLiteral("600 dpi"), i18n("Tela")}, 1));

    sl->addWidget(nqLabel(i18n("Papel"), "nqSmall", side));
    QHBoxLayout *paperRow = new QHBoxLayout();
    paperRow->setSpacing(8);
    QButtonGroup *paperGroup = new QButtonGroup(side);
    const QList<QPair<QColor, QString>> papers = {
        {QColor(Qt::white), i18n("Branco")}, {QColor(0xf3, 0xec, 0xdc), i18n("Creme")}, {QColor(0xdd, 0xdd, 0xdd), i18n("Transparente")}};
    for (int i = 0; i < papers.size(); i++) {
        QPushButton *b = swatchButton(side, papers[i].first, papers[i].second);
        b->setCheckable(true);
        b->setChecked(i == 0);
        if (i == 2) {
            b->setStyleSheet(QStringLiteral("background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #ffffff, stop:0.49 #ffffff,"
                                            " stop:0.5 #b8b8b8, stop:1 #b8b8b8);"));
        }
        paperGroup->addButton(b, i);
        paperRow->addWidget(b);
    }
    paperRow->addStretch(1);
    sl->addLayout(paperRow);

    sl->addWidget(nqLabel(i18n("Começar com"), "nqSmall", side));
    QCheckBox *draft = new QCheckBox(i18n("Camada de rascunho"), side);
    draft->setChecked(true);
    QCheckBox *guides = new QCheckBox(i18n("Guias de sangria e área segura"), side);
    guides->setChecked(true);
    QCheckBox *panels = new QCheckBox(i18n("Escolher requadros depois"), side);
    sl->addWidget(draft);
    sl->addWidget(guides);
    sl->addWidget(panels);

    sl->addWidget(nqLabel(i18n("Capítulo"), "nqSmall", side));
    QComboBox *chapter = new QComboBox(side);
    chapter->addItem(i18n("Nenhum"), QString());
    Q_FOREACH (const ChapterStore::Chapter &c, ChapterStore::instance()->chapters()) {
        chapter->addItem(i18n("%1 · página %2", c.name, c.pages.size() + 1), c.id);
        if (c.id == s_pendingChapter) chapter->setCurrentIndex(chapter->count() - 1);
    }
    sl->addWidget(chapter);
    sl->addStretch(1);
    mid->addWidget(side);
    root->addLayout(mid, 1);

    QHBoxLayout *foot = new QHBoxLayout();
    QLabel *estimate = nqLabel(QString(), "nqSmall", d, true);
    foot->addWidget(estimate, 1);
    QPushButton *cancel = nqButton(i18n("Cancelar"), d, "nqGhost");
    QPushButton *create = nqButton(i18n("Criar página"), d, "nqPrimary");
    foot->addWidget(cancel);
    foot->addWidget(create);
    root->addLayout(foot);

    auto dpiValue = [dpiGroup]() { const int id = dpiGroup->checkedId(); return id == 0 ? 300 : id == 1 ? 600 : 72; };
    auto updating = std::make_shared<bool>(false);
    auto applyFormat = [formats, wBox, hBox, dpiValue, updating]() {
        const int i = formats->checkedId();
        if (i < 0) return;
        const PageFormat &f = PAGE_FORMATS[i];
        *updating = true;
        if (f.wmm > 0) {
            wBox->setValue(qRound(f.wmm / 25.4 * dpiValue()));
            hBox->setValue(qRound(f.hmm / 25.4 * dpiValue()));
        } else if (f.wpx > 0) {
            wBox->setValue(f.wpx);
            hBox->setValue(f.hpx);
        }
        *updating = false;
    };
    auto updateEstimate = [wBox, hBox, draft, estimate]() {
        const qint64 layers = draft->isChecked() ? 3 : 2;
        const double mb = double(wBox->value()) * hBox->value() * 4 * (layers + 1) / (1024.0 * 1024.0);
        // só avisa quando pesa: a conta de sempre não ajuda a escolher
        estimate->setText(mb > 900
            ? i18n("Cerca de %1 MB abertos. É pesado para o tablet: prefira 300 dpi ou um formato menor.", qRound(mb))
            : QString());
    };
    QObject::connect(formats, &QButtonGroup::idClicked, d, [applyFormat, updateEstimate](int) { applyFormat(); updateEstimate(); });
    QObject::connect(dpiGroup, &QButtonGroup::idClicked, d, [applyFormat, updateEstimate](int) { applyFormat(); updateEstimate(); });
    for (QSpinBox *s : {wBox, hBox}) {
        QObject::connect(s, QOverload<int>::of(&QSpinBox::valueChanged), d, [formats, updating, updateEstimate, nFormats](int) {
            if (!*updating) {
                if (QAbstractButton *custom = formats->button(nFormats - 1)) custom->setChecked(true);
            }
            updateEstimate();
        });
    }
    QObject::connect(draft, &QCheckBox::toggled, d, [updateEstimate](bool) { updateEstimate(); });
    formats->button(0)->setChecked(true);
    applyFormat();
    updateEstimate();

    QObject::connect(cancel, &QPushButton::clicked, d, &QDialog::reject);
    QObject::connect(create, &QPushButton::clicked, d, [=]() {
        const int w = wBox->value(), h = hBox->value();
        const int dpi = dpiValue();
        const int paper = paperGroup->checkedId();
        const QString chapterId = chapter->currentData().toString();
        const int fmt = qMax(0, formats->checkedId());
        const bool wantDraft = draft->isChecked();
        const bool wantGuides = guides->isChecked();
        const bool wantPanels = panels->isChecked();
        d->accept();

        const KoColorSpace *cs = KoColorSpaceRegistry::instance()->rgb8();
        QColor bgColor = paper == 1 ? QColor(0xf3, 0xec, 0xdc) : QColor(Qt::white);
        KoColor bg(bgColor, cs);
        if (paper == 2) bg.setOpacity(OPACITY_TRANSPARENT_U8);
        KisDocument *doc = KisPart::instance()->createDocument();
        if (!doc->newImage(i18n(PAGE_FORMATS[fmt].name), w, h, cs, bg, KisConfig::RASTER_LAYER, 2, QString(), dpi / 72.0)) {
            delete doc;
            return;
        }
        KisImageSP image = doc->image();
        if (wantDraft && image) {
            KisPaintLayerSP layer = new KisPaintLayer(image, i18n("Rascunho"), OPACITY_OPAQUE_U8);
            image->addNode(layer, image->root());
        }
        if (wantGuides && image) {
            // sangria de 3 mm e área segura de 10 mm, em pontos (unidade do documento)
            const qreal ptW = w / qreal(dpi) * 72.0, ptH = h / qreal(dpi) * 72.0;
            const qreal bleed = 3.0 / 25.4 * 72.0, safe = 10.0 / 25.4 * 72.0;
            KisGuidesConfig g = doc->guidesConfig();
            g.setVerticalGuideLines({bleed, safe, ptW - safe, ptW - bleed});
            g.setHorizontalGuideLines({bleed, safe, ptH - safe, ptH - bleed});
            g.setShowGuides(true);
            g.setLockGuides(true);
            doc->setGuidesConfig(g);
        }
        doc->setModified(false);
        attachDocumentToChapter(doc, chapterId);
        KisPart::instance()->startCustomDocument(doc);
        if (wantPanels) {
            QTimer::singleShot(900, mw, [mw]() { if (mw->activeView()) showComicsSheet(mw, 0); });
        }
    });
    d->open();
}

// ---------------------------------------------------------------------------
// Exportar: página, capítulo ou time-lapse
// ---------------------------------------------------------------------------
QString publishExport(const QString &path, const QString &name, const QString &mime, QString *uriOut)
{
#ifdef Q_OS_ANDROID
    QAndroidJniObject result = QAndroidJniObject::callStaticObjectMethod(
        "org/krita/android/NanquimMedia", "publish",
        "(Landroid/app/Activity;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;",
        QtAndroid::androidActivity().object(),
        QAndroidJniObject::fromString(path).object<jstring>(),
        QAndroidJniObject::fromString(name).object<jstring>(),
        QAndroidJniObject::fromString(mime).object<jstring>());
    const QString r = result.isValid() ? result.toString() : QString();
    if (r.isEmpty()) return QString();
    const int nl = r.indexOf(QLatin1Char('\n'));
    if (uriOut) *uriOut = nl > 0 ? r.left(nl) : QString();
    return nl >= 0 ? r.mid(nl + 1) : r;
#else
    Q_UNUSED(mime);
    if (uriOut) uriOut->clear();
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
    dir.mkpath(QStringLiteral("Nanquim"));
    const QString dst = dir.filePath(QStringLiteral("Nanquim/") + name);
    QFile::remove(dst);
    return QFile::copy(path, dst) ? dst : QString();
#endif
}

void shareExport(const QString &uri, const QString &mime)
{
#ifdef Q_OS_ANDROID
    if (uri.isEmpty()) return;
    QAndroidJniObject::callStaticMethod<void>(
        "org/krita/android/NanquimMedia", "share",
        "(Landroid/app/Activity;Ljava/lang/String;Ljava/lang/String;)V",
        QtAndroid::androidActivity().object(),
        QAndroidJniObject::fromString(uri).object<jstring>(),
        QAndroidJniObject::fromString(mime).object<jstring>());
#else
    Q_UNUSED(uri);
    Q_UNUSED(mime);
#endif
}

bool isDraftLayerName(const QString &name)
{
    const QString n = name.toLower();
    return n.contains(QLatin1String("rascunho")) || n.contains(QLatin1String("sketch")) || n.contains(QLatin1String("esboço"));
}

// imagem final da página, sem as camadas de rascunho se pedido
QImage renderPage(KisImageSP image, bool hideDraft)
{
    if (!image) return QImage();
    QList<KisNodeSP> hidden;
    if (hideDraft) {
        std::function<void(KisNodeSP)> walk = [&](KisNodeSP node) {
            for (KisNodeSP child = node->firstChild(); child; child = child->nextSibling()) {
                if (isDraftLayerName(child->name()) && child->visible()) {
                    child->setVisible(false);
                    child->setDirty();
                    hidden << child;
                } else {
                    walk(child);
                }
            }
        };
        walk(image->root());
    }
    image->waitForDone();
    QImage out = image->convertToQImage(image->bounds(), nullptr);
    Q_FOREACH (KisNodeSP node, hidden) {
        node->setVisible(true);
        node->setDirty();
    }
    return out;
}

QImage finishImage(QImage img, int sizeMode, bool blackWhite, bool opaque)
{
    if (img.isNull()) return img;
    if (sizeMode == 1) {
        img = img.scaled(img.width() / 2, img.height() / 2, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    } else if (sizeMode == 2 && qMax(img.width(), img.height()) > 2048) {
        img = img.scaled(2048, 2048, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    if (opaque || blackWhite) {
        QImage flat(img.size(), QImage::Format_RGB32);
        flat.fill(Qt::white);
        {
            QPainter g(&flat);
            g.drawImage(0, 0, img);
        }
        img = flat;
    }
    if (blackWhite) {
        img = img.convertToFormat(QImage::Format_Grayscale8)
                 .convertToFormat(QImage::Format_Mono, Qt::ThresholdDither | Qt::MonoOnly);
    }
    return img;
}

QString exportBaseName(KisDocument *doc)
{
    QString title = doc ? doc->caption().trimmed() : QString();
    if (title.endsWith(QLatin1String(".kra"), Qt::CaseInsensitive)) title.chop(4);
    title.remove(QLatin1Char('*'));
    title = title.trimmed();
    if (title.isEmpty() || title.startsWith(QLatin1Char('['))) title = QStringLiteral("nanquim");
    title.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("_"));
    return title;
}

QString chapterOf(const QString &path)
{
    if (path.isEmpty()) return QString();
    return ChapterStore::instance()->info(path).chapterId;
}

void showExport(KisMainWindow *mw)
{
    KisView *view = mw->activeView();
    if (!view || !view->document() || !view->image()) return;
    KisDocument *doc = view->document();
    const QString chapterId = chapterOf(doc->path());
    const ChapterStore::Chapter chapter = ChapterStore::instance()->chapter(chapterId);

    QDialog *d = makeSheet(mw, 620);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(26, 22, 26, 20);
    root->setSpacing(14);
    root->addLayout(sheetHeader(d, i18n("Exportar"), QString()));

    QButtonGroup *what = new QButtonGroup(d);
    QHBoxLayout *cards = new QHBoxLayout();
    cards->setSpacing(8);
    const QStringList titles = {i18n("Esta página"), i18n("Capítulo"), i18n("Time-lapse")};
    const QStringList details = {exportBaseName(doc),
                                 chapterId.isEmpty() ? i18n("fora de capítulo") : i18n("%1 páginas", chapter.pages.size()),
                                 i18n("vídeo MP4")};
    for (int i = 0; i < 3; i++) {
        QPushButton *c = nqButton(QString(), d);
        c->setProperty("class", QStringLiteral("nqCard"));
        c->setCheckable(true);
        QVBoxLayout *cl = new QVBoxLayout(c);
        cl->setContentsMargins(8, 8, 8, 8);
        cl->setSpacing(2);
        QLabel *t = nqLabel(titles[i], "nqItem", c);
        QLabel *s = nqLabel(details[i], "nqSmall", c);
        t->setAlignment(Qt::AlignCenter);
        s->setAlignment(Qt::AlignCenter);
        t->setAttribute(Qt::WA_TransparentForMouseEvents);
        s->setAttribute(Qt::WA_TransparentForMouseEvents);
        cl->addWidget(t);
        cl->addWidget(s);
        c->setEnabled(i != 1 || !chapterId.isEmpty());
        what->addButton(c, i);
        cards->addWidget(c, 1);
    }
    what->button(0)->setChecked(true);
    root->addLayout(cards);

    QStackedWidget *pages = new QStackedWidget(d);
    // --- página e capítulo -----------------------------------------------------
    QWidget *imagePage = new QWidget(pages);
    QVBoxLayout *il = new QVBoxLayout(imagePage);
    il->setContentsMargins(0, 0, 0, 0);
    il->setSpacing(10);
    il->addWidget(nqLabel(i18n("Formato"), "nqSmall", imagePage));
    QButtonGroup *format = new QButtonGroup(imagePage);
    il->addLayout(chipRow(imagePage, format, {QStringLiteral("PNG"), QStringLiteral("JPG"), QStringLiteral("PSD"),
                                              QStringLiteral("PDF"), i18n("Cópia .kra")}, 0));
    il->addWidget(nqLabel(i18n("Tamanho"), "nqSmall", imagePage));
    QButtonGroup *size = new QButtonGroup(imagePage);
    il->addLayout(chipRow(imagePage, size, {i18n("Original"), i18n("Metade"), i18n("Para redes · 2048 px")}, 0));
    QCheckBox *hideDraft = new QCheckBox(i18n("Esconder camadas de rascunho"), imagePage);
    hideDraft->setChecked(true);
    QCheckBox *blackWhite = new QCheckBox(i18n("Só preto e branco (para gráfica)"), imagePage);
    il->addWidget(hideDraft);
    il->addWidget(blackWhite);
    pages->addWidget(imagePage);

    // --- time-lapse --------------------------------------------------------------
    QWidget *videoPage = new QWidget(pages);
    QVBoxLayout *vl = new QVBoxLayout(videoPage);
    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(10);
    NanquimTimelapseRecorder *recorder = s_recorder.data();
    const int frames = recorder ? recorder->frameCount() : 0;
    vl->addWidget(nqLabel(frames > 0 ? i18n("%1 quadros gravados neste desenho, sem as pausas.", frames)
                                     : i18n("Nada gravado ainda neste desenho."), "nqBody", videoPage, true));
    vl->addWidget(nqLabel(i18n("Duração"), "nqSmall", videoPage));
    QButtonGroup *duration = new QButtonGroup(videoPage);
    vl->addLayout(chipRow(videoPage, duration, {i18n("30 segundos"), i18n("1 minuto"), i18n("Completo")}, 0));
    QCheckBox *autoRecord = new QCheckBox(i18n("Gravar sozinho enquanto desenho"), videoPage);
    autoRecord->setChecked(NanquimTimelapseRecorder::enabled());
    QObject::connect(autoRecord, &QCheckBox::toggled, d, [](bool on) { NanquimTimelapseRecorder::setEnabled(on); });
    vl->addWidget(autoRecord);
    vl->addStretch(1);
    pages->addWidget(videoPage);
    root->addWidget(pages);

    QLabel *where = nqLabel(i18n("Salva em Imagens › Nanquim. PSD, PDF e .kra vão para Downloads › Nanquim."),
                            "nqSmall", d, true);
    root->addWidget(where);
    QHBoxLayout *actions = new QHBoxLayout();
    actions->setSpacing(10);
    QPushButton *share = nqButton(i18n("Compartilhar"), d);
    QPushButton *go = nqButton(i18n("Exportar"), d, "nqPrimary");
    actions->addStretch(1);
    actions->addWidget(share);
    actions->addWidget(go);
    root->addLayout(actions);

    auto refresh = [what, pages, format, size, hideDraft, blackWhite, where, share, go, frames]() {
        const int w = what->checkedId();
        pages->setCurrentIndex(w == 2 ? 1 : 0);
        const int f = format->checkedId();
        const bool chapterMode = w == 1;
        // capítulo: só imagens soltas ou um PDF
        if (QAbstractButton *psd = format->button(2)) psd->setEnabled(!chapterMode);
        if (QAbstractButton *kra = format->button(4)) kra->setEnabled(!chapterMode);
        if (chapterMode && (f == 2 || f == 4)) format->button(3)->setChecked(true);
        const bool layered = !chapterMode && (format->checkedId() == 2 || format->checkedId() == 4);
        for (QAbstractButton *b : size->buttons()) b->setEnabled(!layered);
        hideDraft->setEnabled(!layered);
        blackWhite->setEnabled(!layered);
        where->setVisible(w != 2);
        share->setVisible(w == 0);
        go->setText(w == 2 ? i18n("Exportar vídeo") : chapterMode ? i18n("Exportar capítulo") : i18n("Exportar"));
        go->setEnabled(w != 2 || frames > 0);
    };
    QObject::connect(what, &QButtonGroup::idClicked, d, [refresh](int) { refresh(); });
    QObject::connect(format, &QButtonGroup::idClicked, d, [refresh](int) { refresh(); });
    refresh();

    auto run = [=](bool thenShare) {
        const int w = what->checkedId();
        if (w == 2) {
            const int id = duration->checkedId();
            d->accept();
            if (s_recorder) exportTimelapse(mw, s_recorder.data(), id == 0 ? 30 : id == 1 ? 60 : 0);
            return;
        }
        const int f = format->checkedId();
        const int sizeMode = size->checkedId();
        const bool hide = hideDraft->isChecked();
        const bool bw = blackWhite->isChecked();
        d->accept();

        QDir cache(QStandardPaths::writableLocation(QStandardPaths::CacheLocation));
        cache.mkpath(QStringLiteral("export"));
        const QString base = exportBaseName(doc);
        static const char *exts[] = {"png", "jpg", "psd", "pdf", "kra"};
        static const char *mimes[] = {"image/png", "image/jpeg", "image/vnd.adobe.photoshop", "application/pdf", "application/x-krita"};
        QApplication::setOverrideCursor(Qt::WaitCursor);
        QString location, uri, error;
        // janela de progresso (capítulo e PDF): barra azul e verde, "Página X de N"
        QPointer<QDialog> prog;
        QPointer<QProgressBar> progBar;
        QPointer<QLabel> progTitle, progInfo;
        QPointer<QPushButton> progButton;
        qint64 exportedBytes = 0;
        int exportedPages = 0;
        const char *barStyle =
            "QProgressBar { background: #4a4842; border: none; border-radius: 5px; }"
            "QProgressBar::chunk { border-radius: 5px;"
            "  background: #6fbfad; }";

        if (w == 0 && (f == 2 || f == 4)) {
            const QString path = cache.filePath(QStringLiteral("export/%1.%2").arg(base, QLatin1String(exts[f])));
            QFile::remove(path);
            if (doc->exportDocumentSync(path, QByteArray(mimes[f]))) {
                location = publishExport(path, QFileInfo(path).fileName(), QLatin1String(mimes[f]), &uri);
            }
        } else if (w == 0 && f != 3) {
            const QImage img = finishImage(renderPage(view->image(), hide), sizeMode, bw, f == 1);
            const QString path = cache.filePath(QStringLiteral("export/%1.%2").arg(base, QLatin1String(exts[f])));
            if (!img.isNull() && img.save(path, f == 1 ? "JPG" : "PNG", f == 1 ? 92 : -1)) {
                location = publishExport(path, QFileInfo(path).fileName(), QLatin1String(mimes[f]), &uri);
            }
        } else {
            // PDF da página, ou o capítulo inteiro (imagens soltas ou PDF)
            QStringList paths;
            if (w == 1) paths = ChapterStore::instance()->chapter(chapterId).pages;
            else paths << doc->path();
            const QString pdfPath = cache.filePath(QStringLiteral("export/%1.pdf").arg(w == 1 ? chapter.name : base));
            QScopedPointer<QPdfWriter> pdf;
            QScopedPointer<QPainter> pdfPainter;
            if (f == 3) {
                QFile::remove(pdfPath);
                pdf.reset(new QPdfWriter(pdfPath));
                pdf->setCreator(QStringLiteral("Nanquim"));
                pdf->setPageMargins(QMarginsF(0, 0, 0, 0));
            }
            auto cancelled = std::make_shared<bool>(false);
            prog = makeSheet(mw, 460);
            {
                QVBoxLayout *pl = new QVBoxLayout(prog);
                pl->setContentsMargins(26, 22, 26, 20);
                pl->setSpacing(12);
                progTitle = nqLabel(w == 1 ? i18n("Exportando o capítulo") : i18n("Exportando"), "nqTitle", prog);
                pl->addWidget(progTitle);
                progBar = new QProgressBar(prog);
                progBar->setRange(0, qMax(1, paths.size()));
                progBar->setValue(0);
                progBar->setTextVisible(false);
                progBar->setFixedHeight(10);
                progBar->setStyleSheet(QLatin1String(barStyle));
                pl->addWidget(progBar);
                progInfo = nqLabel(QString(), "nqSmall", prog);
                pl->addWidget(progInfo);
                QHBoxLayout *pa = new QHBoxLayout();
                pa->addStretch(1);
                progButton = nqButton(i18n("Cancelar"), prog);
                pa->addWidget(progButton);
                pl->addLayout(pa);
                QPointer<QDialog> pg = prog;
                QObject::connect(progButton.data(), &QPushButton::clicked, prog.data(), [cancelled, pg]() {
                    if (pg && pg->property("nanquimDone").toBool()) pg->close();
                    else *cancelled = true;
                });
                prog->show();
            }
            int done = 0;
            for (int i = 0; i < paths.size() && !*cancelled; i++) {
                if (progBar) progBar->setValue(i);
                if (progInfo) progInfo->setText(i18n("Página %1 de %2", i + 1, paths.size()));
                QApplication::processEvents();
                QImage img;
                qreal dpi = 300;
                if (paths[i] == doc->path() || paths[i].isEmpty()) {
                    img = renderPage(view->image(), hide);
                    dpi = view->image()->xRes() * 72.0;
                } else {
                    QScopedPointer<KisDocument> page(KisPart::instance()->createDocument());
                    page->setFileBatchMode(true);
                    if (page->openPath(paths[i], KisDocument::DontAddToRecent) && page->image()) {
                        img = renderPage(page->image(), hide);
                        dpi = page->image()->xRes() * 72.0;
                    }
                }
                img = finishImage(img, sizeMode, bw, f != 0);
                if (img.isNull()) continue;
                if (sizeMode == 1) dpi /= 2;
                if (f == 3) {
                    const QSizeF mm(img.width() / dpi * 25.4, img.height() / dpi * 25.4);
                    if (done == 0) {
                        pdf->setPageSize(QPageSize(mm, QPageSize::Millimeter));
                        pdf->setResolution(qRound(dpi));
                        pdfPainter.reset(new QPainter(pdf.data()));
                    } else {
                        pdf->setPageSize(QPageSize(mm, QPageSize::Millimeter));
                        pdf->newPage();
                    }
                    const QRect target = pdfPainter->viewport();
                    pdfPainter->drawImage(target, img);
                } else {
                    const QString path = cache.filePath(QStringLiteral("export/%1_%2.%3")
                                                        .arg(chapter.name).arg(i + 1, 2, 10, QLatin1Char('0'))
                                                        .arg(QLatin1String(exts[f])));
                    if (img.save(path, f == 1 ? "JPG" : "PNG", f == 1 ? 92 : -1)) {
                        exportedBytes += QFileInfo(path).size();
                        location = publishExport(path, QFileInfo(path).fileName(), QLatin1String(mimes[f]), &uri);
                    }
                }
                done++;
            }
            if (progBar) progBar->setValue(progBar->maximum());
            exportedPages = done;
            if (f == 3 && pdfPainter) {
                pdfPainter->end();
                pdfPainter.reset();
                pdf.reset();
                exportedBytes = QFileInfo(pdfPath).size();
                location = publishExport(pdfPath, QFileInfo(pdfPath).fileName(), QStringLiteral("application/pdf"), &uri);
            }
            if (done == 0) location.clear();
        }
        QApplication::restoreOverrideCursor();
        if (location.isEmpty()) {
            if (prog) prog->close();
            QMessageBox::warning(mw, QStringLiteral("Nanquim"), i18n("Não consegui exportar. Veja se há espaço livre no tablet."));
            return;
        }
        if (prog) {
            // pronto: a janela fica verde com o tamanho e fecha sozinha
            prog->setProperty("nanquimDone", true);
            if (progTitle) progTitle->setText(i18n("Exportado"));
            if (progBar) {
                progBar->setValue(progBar->maximum());
                progBar->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
                    "QProgressBar { background: #4a4842; border: none; border-radius: 5px; }"
                    "QProgressBar::chunk { border-radius: 5px; background: #5ec98c; }")));
            }
            if (progInfo) {
                const QString mb = QLocale().toString(exportedBytes / 1048576.0, 'f', 1);
                progInfo->setText(exportedPages == 1 ? i18n("1 página · %1 MB · %2", mb, location)
                                                     : i18n("%1 páginas · %2 MB · %3", exportedPages, mb, location));
                progInfo->setStyleSheet(QStringLiteral("color: #5ec98c; font-weight: 600;"));
            }
            if (progButton) progButton->setText(i18n("Fechar"));
            QPointer<QDialog> pg = prog;
            QTimer::singleShot(1800, mw, [pg]() { if (pg) pg->close(); });
        }
        showToast(mw, i18n("Exportado · %1", location));
        if (thenShare) shareExport(uri, QLatin1String(mimes[f]));
    };
    QObject::connect(go, &QPushButton::clicked, d, [run]() { run(false); });
    QObject::connect(share, &QPushButton::clicked, d, [run]() { run(true); });
    d->open();
}
