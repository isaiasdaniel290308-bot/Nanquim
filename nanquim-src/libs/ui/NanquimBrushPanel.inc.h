/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Traço de verdade: o próprio pincel desenha a amostra, fora da tela, pelo
// mesmo caminho da prévia ao vivo do editor de pincéis do Krita. Um traço de
// cada vez, com uma pausa entre eles para a lista continuar rolando; o
// resultado fica guardado. Enquanto não fica pronto, a amostra desenhada à
// mão segura o lugar.
// ---------------------------------------------------------------------------
QPointer<KisMainWindow> s_strokeMw;
struct StrokeJob { QString key; int id; QSize px; QColor ink; };
QVector<StrokeJob> s_strokeJobs;
QHash<QString, QImage> s_strokeCache;
QSet<QString> s_strokeFailed;
QList<QPointer<QWidget>> s_strokeViewers;

QImage renderPresetStroke(KisMainWindow *mw, const KisPaintOpPresetSP &preset, const QSize &px, const QColor &ink)
{
    KoCanvasResourceProvider *rm = resources(mw);
    if (!rm || !preset || !preset->settings() || px.isEmpty()) return QImage();
    const QString op = preset->paintOp().id();
    // os mesmos que a prévia do Krita não desenha, e os que precisam de algo por baixo
    if (op == QLatin1String("roundmarker") || op == QLatin1String("experimentbrush")
            || op == QLatin1String("duplicate") || op == QLatin1String("filter")
            || op == QLatin1String("colorsmudge") || op == QLatin1String("deformbrush")) {
        return QImage();
    }
    const KoColorSpace *cs = KoColorSpaceRegistry::instance()->rgb8();
    KisImageSP image = new KisImage(0, px.width(), px.height(), cs, QStringLiteral("nanquim stroke preview"));
    KisPaintLayerSP layer = new KisPaintLayer(image, QStringLiteral("preview"), OPACITY_OPAQUE_U8, cs);

    KisPaintOpPresetSP proxy = preset->clone().dynamicCast<KisPaintOpPreset>();
    if (!proxy || !proxy->settings()) return QImage();
    KisPaintOpSettingsSP settings = proxy->settings();
    // grosso demais não cabe na faixa; fino demais some
    settings->setPaintOpSize(qBound<qreal>(2.0, settings->paintOpSize(), px.height() * 0.42));
    const int textureOffset = qMax(settings->getInt(QStringLiteral("Texture/Pattern/MaximumOffsetX")),
                                   settings->getInt(QStringLiteral("Texture/Pattern/MaximumOffsetY"))) * 2;
    const double textureScale = settings->getDouble(QStringLiteral("Texture/Pattern/Scale"));
    if (textureOffset > 0 && textureOffset * textureScale > 200) {
        settings->setProperty(QStringLiteral("Texture/Pattern/Scale"), 200.0 / textureOffset);
    }
    proxy->setSettings(settings);

    KisResourcesSnapshotSP snapshot = new KisResourcesSnapshot(image, layer, rm, 0, KisNodeList(), proxy);
    snapshot->setOpacity(settings->paintOpOpacity());
    snapshot->setMirroring(false, false);
    snapshot->setFGColorOverride(KoColor(ink, cs));
    KisFreehandStrokeInfo *info = new KisFreehandStrokeInfo();
    KisStrokeId id = image->startStroke(new FreehandStrokeStrategy(snapshot, info, kundo2_noi18n("nanquim_preview")));

    // um S deitado: começa leve, engrossa no meio e afina no fim
    const qreal w = px.width(), h = px.height();
    KisPaintInformation a, b, c;
    a.setPos(QPointF(w * 0.06, h * 0.66));
    a.setPressure(0.05);
    a.setCurrentTime(0);
    b.setPos(QPointF(w * 0.50, h * 0.46));
    b.setPressure(1.0);
    b.setCurrentTime(320);
    c.setPos(QPointF(w * 0.94, h * 0.34));
    c.setPressure(0.05);
    c.setCurrentTime(640);
    image->addJob(id, new FreehandStrokeStrategy::Data(0, a, QPointF(w * 0.20, h * 0.36), QPointF(w * 0.34, h * 0.50), b));
    image->addJob(id, new FreehandStrokeStrategy::Data(0, b, QPointF(w * 0.66, h * 0.42), QPointF(w * 0.80, h * 0.30), c));
    image->addJob(id, new KisAsynchronousStrokeUpdateHelper::UpdateData(true));
    image->endStroke(id);
    image->waitForDone();

    QImage out = layer->paintDevice()->convertToQImage(0, image->bounds());
    // nada desenhado (pincel que depende do que há por baixo): fica a amostra
    bool any = false;
    for (int y = 0; y < out.height() && !any; y += 2) {
        const QRgb *line = reinterpret_cast<const QRgb*>(out.constScanLine(y));
        for (int x = 0; x < out.width(); x += 2) {
            if (qAlpha(line[x]) > 24) { any = true; break; }
        }
    }
    return any ? out : QImage();
}

void runStrokeQueue()
{
    if (s_strokeJobs.isEmpty()) return;
    const StrokeJob job = s_strokeJobs.takeFirst();
    if (!s_strokeCache.contains(job.key) && !s_strokeFailed.contains(job.key)) {
        KisPaintOpPresetSP preset = presetForId(job.id);
        const QImage img = (s_strokeMw && preset) ? renderPresetStroke(s_strokeMw, preset, job.px, job.ink) : QImage();
        if (img.isNull()) {
            s_strokeFailed.insert(job.key);
        } else {
            if (s_strokeCache.size() >= 160) s_strokeCache.clear();   // teto de memória
            s_strokeCache.insert(job.key, img);
            QList<QPointer<QWidget>> alive;
            for (const QPointer<QWidget> &v : s_strokeViewers) {
                if (v) {
                    v->update();
                    alive << v;
                }
            }
            s_strokeViewers = alive;
        }
    }
    if (!s_strokeJobs.isEmpty()) QTimer::singleShot(24, qApp, []() { runStrokeQueue(); });
}

// o traço pronto, ou nulo enquanto ele é desenhado (quem pediu é avisado depois)
// interruptor: o traço de verdade fica desligado até a queda ao abrir páginas
// (build 77) ser explicada; sem ele, a amostra desenhada à mão segura o lugar
const bool NANQUIM_LIVE_STROKES = false;
// build 82: a tela de desenho está sendo refeita do zero. Com isto desligado, as
// peças flutuantes (estúdio) nem são criadas e o desenho abre com a barra do topo
// e a barra lateral, que funcionavam na build 74.
const bool NANQUIM_ESTUDIO = false;

QImage strokePreview(const KisPaintOpPresetSP &preset, const QSizeF &logical, const QColor &ink, QWidget *viewer)
{
    if (!NANQUIM_LIVE_STROKES) return QImage();
    if (!preset || !s_strokeMw) return QImage();
    const qreal dpr = qApp->devicePixelRatio();
    const QSize px(qRound(logical.width() * dpr), qRound(logical.height() * dpr));
    if (px.width() < 8 || px.height() < 8) return QImage();
    const QString key = QStringLiteral("%1:%2:%3x%4:%5").arg(preset->resourceId()).arg(preset->version())
            .arg(px.width()).arg(px.height()).arg(ink.rgba());
    const auto it = s_strokeCache.constFind(key);
    if (it != s_strokeCache.constEnd()) return it.value();
    if (s_strokeFailed.contains(key)) return QImage();
    if (viewer && !s_strokeViewers.contains(QPointer<QWidget>(viewer))) s_strokeViewers << QPointer<QWidget>(viewer);
    for (const StrokeJob &j : s_strokeJobs) {
        if (j.key == key) return QImage();
    }
    const bool idle = s_strokeJobs.isEmpty();
    s_strokeJobs << StrokeJob{key, preset->resourceId(), px, ink};
    if (idle) QTimer::singleShot(0, qApp, []() { runStrokeQueue(); });
    return QImage();
}

// linha da lista (modo Tablet)
class BrushRowDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
    {
        const QListView *view = qobject_cast<const QListView*>(parent());
        return QSize(view ? view->viewport()->width() : 320, 70);
    }
    void paint(QPainter *g, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        resolveLazyBrush(index);
        g->save();
        g->setRenderHint(QPainter::Antialiasing);
        const QRectF card = QRectF(option.rect).adjusted(0, 3, -1, -3);
        if (isCurrentBrush(index)) {
            g->setPen(QPen(NanquimTheme::palette().accent, 1.4));
            g->setBrush(NanquimTheme::palette().accentTint);
            g->drawRoundedRect(card.adjusted(0.7, 0.7, -0.7, -0.7), 10, 10);
        } else if (option.state & QStyle::State_Sunken) {
            g->setPen(Qt::NoPen);
            g->setBrush(NanquimTheme::palette().surface2);
            g->drawRoundedRect(card, 10, 10);
        } else if (parent() && parent()->property("nanquimHoverRow").toInt() == index.row()
                   && parent()->property("nanquimHoverRows").toBool()) {
            g->setPen(Qt::NoPen);
            g->setBrush(QColor(255, 255, 255, 14));
            g->drawRoundedRect(card, 10, 10);
        }
        // arte do pincel à esquerda, nome no meio, traço de amostra e estrela à direita
        const qreal thumbS = card.height() - 12;
        paintBrushThumb(*g, QRectF(card.left() + 8, card.center().y() - thumbS / 2, thumbS, thumbS), index);
        const qreal textL = card.left() + 8 + thumbS + 10;
        const bool removable = index.data(BrushRemovableRole).toBool();
        const qreal rightPad = removable ? 136.0 : 92.0;
        const bool showSample = !removable || NANQUIM_LIVE_STROKES;
        const qreal plateW = showSample ? qMin<qreal>(removable ? 116.0 : 176.0, card.width() * (removable ? 0.26 : 0.4)) : 0.0;
        const QRectF sample(card.right() - rightPad - plateW, card.center().y() - 22, plateW, 44);
        const qreal textW = qMax<qreal>(60.0, (showSample ? sample.left() : (card.right() - rightPad)) - 8 - textL);
        QFont nameFont = option.font;
        nameFont.setPixelSize(15);
        nameFont.setWeight(QFont::DemiBold);
        QFont subFont = option.font;
        subFont.setPixelSize(12);
        const QRectF nameRect(textL, card.top() + 12, textW, 22);
        const QRectF subRect(textL, card.top() + 34, textW, 18);
        g->setFont(nameFont);
        g->setPen(NanquimTheme::palette().text);
        g->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter,
                    QFontMetrics(nameFont).elidedText(index.data(BrushNameRole).toString(), Qt::ElideRight, int(nameRect.width())));
        g->setFont(subFont);
        g->setPen(QColor(145, 140, 130));
        g->drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter,
                    QFontMetrics(subFont).elidedText(index.data(BrushSubtitleRole).toString(), Qt::ElideRight, int(subRect.width())));
        if (showSample) {
            // o traço sobre um pedaço de papel: desenhado pelo próprio pincel
            g->setPen(Qt::NoPen);
            g->setBrush(QColor(0xf3, 0xee, 0xe3));
            g->drawRoundedRect(sample, 8, 8);
            const QListView *listView = qobject_cast<const QListView*>(parent());
            const QImage real = strokePreview(presetForId(index.data(BrushIdRole).toInt()), sample.size(),
                                              QColor(0x1b, 0x1a, 0x18), listView ? listView->viewport() : nullptr);
            if (!real.isNull()) {
                g->drawImage(sample, real);
            } else {
                paintStrokeSample(*g, sample.adjusted(8, 6, -8, -6), StrokeStyle(index.data(BrushStyleRole).toInt()),
                                  qMax<qreal>(0.12, index.data(BrushWeightRole).toReal()), QColor(0x1b, 0x1a, 0x18));
            }
        }
        // lixeira (só nos pincéis importados) + engrenagem de ajustes
        if (index.data(BrushIdRole).toInt() >= 0) {
            if (removable) {
                static QPixmap trashIcon;
                if (trashIcon.isNull()) trashIcon = svgPixmap(QString::fromUtf8(Svg::TRASH), QColor(217, 118, 108), 20);
                const QPointF tc(card.right() - 112, card.center().y());
                g->drawPixmap(QPointF(tc.x() - 10, tc.y() - 10), trashIcon);
            }
            static QPixmap gear;
            if (gear.isNull()) gear = svgPixmap(QString::fromUtf8(Svg::SETTINGS), NanquimTheme::palette().textMuted, 22);
            const QPointF gc(card.right() - (removable ? 60 : 68), card.center().y());
            g->drawPixmap(QPointF(gc.x() - 11, gc.y() - 11), gear);
        }
        // estrela: toca para pôr ou tirar dos favoritos
        const bool fav = index.data(BrushFavoriteRole).toBool();
        const QPointF c(card.right() - 20, card.center().y());
        QPolygonF star;
        for (int i = 0; i < 10; ++i) {
            const qreal a = -M_PI / 2 + i * M_PI / 5;
            const qreal rad = (i % 2 == 0) ? 8.5 : 3.8;
            star << c + QPointF(std::cos(a) * rad, std::sin(a) * rad);
        }
        g->setPen(QPen(fav ? NanquimTheme::palette().accentLight : NanquimTheme::palette().textFaint, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g->setBrush(fav ? NanquimTheme::palette().accentLight : QColor(Qt::transparent));
        g->drawPolygon(star);
        g->restore();
    }
};

// quadradinho da coluna (modo Clássico)
class BrushTileDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
    {
        const QListView *view = qobject_cast<const QListView*>(parent());
        return QSize(qMax(64, view ? view->viewport()->width() : 76), 84);
    }
    void paint(QPainter *g, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        resolveLazyBrush(index);
        g->save();
        g->setRenderHint(QPainter::Antialiasing);
        const QRectF tile = QRectF(option.rect).adjusted(5, 4, -5, -4);
        if (index.data(BrushIdRole).toInt() == BRUSH_MORE_ID) {
            QPen dash(NanquimTheme::palette().border3, 1.2, Qt::DashLine);
            g->setPen(dash);
            g->setBrush(Qt::NoBrush);
            g->drawRoundedRect(tile.adjusted(0.5, 0.5, -0.5, -0.5), 9, 9);
            QFont plus = option.font;
            plus.setPixelSize(22);
            g->setFont(plus);
            g->setPen(NanquimTheme::palette().textMuted);
            g->drawText(QRectF(tile.left(), tile.top() + 4, tile.width(), tile.height() * 0.5), Qt::AlignCenter, QStringLiteral("+"));
            QFont f = option.font;
            f.setPixelSize(11);
            g->setFont(f);
            g->drawText(QRectF(tile.left() + 3, tile.bottom() - 22, tile.width() - 6, 18), Qt::AlignCenter, i18n("Pincéis"));
            g->restore();
            return;
        }
        const bool current = isCurrentBrush(index);
        g->setPen(QPen(current ? NanquimTheme::palette().accent : NanquimTheme::palette().line, current ? 1.4 : 1.0));
        g->setBrush(current ? NanquimTheme::palette().accentTint : NanquimTheme::palette().elevated);
        g->drawRoundedRect(tile.adjusted(0.5, 0.5, -0.5, -0.5), 9, 9);
        const qreal thumbS = qMin(tile.width() - 14, tile.height() - 30);
        paintBrushThumb(*g, QRectF(tile.center().x() - thumbS / 2, tile.top() + 6, thumbS, thumbS), index);
        QFont f = option.font;
        f.setPixelSize(11);
        g->setFont(f);
        const NanquimTheme::Palette &pal = NanquimTheme::palette();
        g->setPen(current ? pal.text : NanquimTheme::mixColor(pal.text, pal.textMuted, 0.4));
        const QRectF label(tile.left() + 3, tile.bottom() - 22, tile.width() - 6, 18);
        g->drawText(label, Qt::AlignCenter,
                    QFontMetrics(f).elidedText(index.data(BrushShortRole).toString(), Qt::ElideRight, int(label.width())));
        g->restore();
    }
};

void fillBrushModel(QStandardItemModel *model, const QVector<BrushItem> &items, bool removable = false)
{
    model->clear();
    for (const BrushItem &b : items) {
        QStandardItem *it = new QStandardItem(b.name);
        it->setEditable(false);
        it->setData(b.id, BrushIdRole);
        it->setData(b.name, BrushNameRole);
        it->setData(b.shortName, BrushShortRole);
        it->setData(b.subtitle, BrushSubtitleRole);
        it->setData(int(b.style), BrushStyleRole);
        it->setData(b.weight, BrushWeightRole);
        it->setData(s_favoriteIds.contains(b.id), BrushFavoriteRole);
        it->setData(removable, BrushRemovableRole);
        model->appendRow(it);
    }
}

void selectBrush(KisMainWindow *mw, const QModelIndex &index)
{
    // lido de novo do banco: o pincel pode ter sido salvo com ajustes novos
    const int id = index.data(BrushIdRole).toInt();
    KisPaintOpPresetSP preset = id >= 0 ? allPresetsModel()->resourceForId(id).dynamicCast<KisPaintOpPreset>() : KisPaintOpPresetSP();
    if (!preset) {
        // pincéis do pacote: o id pode ter mudado; procura pelo nome
        KisPaintOpPresetResourceServer *server = KisResourceServerProvider::instance()->paintOpPresetServer();
        preset = server->resource(QString(), QString(), index.data(BrushNameRole).toString());
    }
    KisViewManager *vm = mw->viewManager();
    if (!preset || !vm || !vm->canvasResourceProvider()) return;
    vm->canvasResourceProvider()->setPaintOpPreset(preset);
}

void syncCurrentBrush(KisMainWindow *mw)
{
    KisViewManager *vm = mw->viewManager();
    KisPaintOpPresetSP cur = vm && vm->canvasResourceProvider() ? vm->canvasResourceProvider()->currentPreset() : KisPaintOpPresetSP();
    s_currentBrushId = cur ? cur->resourceId() : -1;
    s_currentBrushName = cur ? cur->name() : QString();
}

QListView *makeBrushList(QWidget *parent, bool tiles)
{
    QListView *list = new QListView(parent);
    list->setModel(new QStandardItemModel(list));
    list->setItemDelegate(tiles ? static_cast<QStyledItemDelegate*>(new BrushTileDelegate(list))
                                : static_cast<QStyledItemDelegate*>(new BrushRowDelegate(list)));
    list->setFrameShape(QFrame::NoFrame);
    list->setSelectionMode(QAbstractItemView::NoSelection);
    list->setFocusPolicy(Qt::NoFocus);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list->setUniformItemSizes(true);
    list->setSpacing(0);
    list->setResizeMode(QListView::Adjust);
    list->viewport()->setAutoFillBackground(false);
    list->setStyleSheet(QStringLiteral("QListView { background: transparent; border: none; }"));
    list->setProperty("nanquimHoverRows", !tiles);   // pairar da S Pen destaca a linha
    KisKineticScroller::createPreconfiguredScroller(list);
    return list;
}

// cópia local de um arquivo vindo do seletor do Android (content://)
QString localCopyOf(const QString &file)
{
    if (!file.startsWith(QLatin1String("content:"))) {
        return file.startsWith(QLatin1String("file://")) ? QUrl(file).toLocalFile() : file;
    }
    QString name = QUrl::fromPercentEncoding(file.toUtf8());
    name = name.mid(name.lastIndexOf(QLatin1Char('/')) + 1);
    name = name.mid(name.lastIndexOf(QLatin1Char(':')) + 1);
    if (name.isEmpty()) name = QStringLiteral("pincel");
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation));
    dir.mkpath(QStringLiteral("imports"));
    const QString dst = dir.filePath(QStringLiteral("imports/") + name);
    QFile src(file);
    if (!src.open(QIODevice::ReadOnly)) return file;
    QFile::remove(dst);
    QFile out(dst);
    if (!out.open(QIODevice::WriteOnly)) return file;
    const QByteArray payload = src.readAll();
    out.write(payload);
    out.close();
    // No Android (content://), o nome pode vir sem extensão (ex.: msf:1000048219).
    // Se faltar extensão conhecida, renomeia usando o conteúdo real do arquivo.
    const QString detected = detectBrushFormatByContent(dst);
    if (!detected.isEmpty()) {
        return ensureExtensionForImport(dst, detected);
    }
    return dst;
}

void importBrushFiles(KisMainWindow *mw)
{
    KoFileDialog dialog(mw, KoFileDialog::OpenFiles, QStringLiteral("NanquimBrushImport"));
    dialog.setCaption(i18n("Importar pincéis (.kpp, .bundle, .sut, .zip)"));
#ifndef Q_OS_ANDROID
    dialog.setNameFilter(i18n("Pincéis (*.kpp *.bundle *.sut *.zip)"));
#endif
    const QStringList files = dialog.filenames();
    QStringList rejected;
    QString lastOkMsg;
    int okCount = 0;
    Q_FOREACH (const QString &f, files) {
        const QString local = localCopyOf(f);
        QString msg;
        if (importBrushFileQuietly(mw, local, &msg)) {
            ++okCount;
            lastOkMsg = msg;
        } else {
            rejected << QFileInfo(local).fileName();
        }
    }
    if (files.isEmpty()) return;
    markBrushPanelDirty(mw);
    if (rejected.isEmpty()) {
        if (okCount == 1 && !lastOkMsg.isEmpty()) {
            const QString firstLine = lastOkMsg.section(QLatin1Char('\n'), 0, 0);
            showToast(mw, firstLine);
        } else {
            showToast(mw, i18n("%1 importado(s) · Pincéis → Importados", okCount));
        }
    } else {
        showToast(mw, i18n("Não deu para importar: %1", rejected.join(QStringLiteral(", "))));
    }
}

// "+": guarda o pincel atual, com os ajustes que estão valendo, como um pincel novo
bool saveCurrentAsNewBrush(KisMainWindow *mw)
{
    KisViewManager *vm = mw->viewManager();
    KisPaintOpPresetSP cur = vm && vm->canvasResourceProvider() ? vm->canvasResourceProvider()->currentPreset() : KisPaintOpPresetSP();
    if (!cur) return false;
    bool ok = false;
    const QString name = QInputDialog::getText(mw, i18n("Novo pincel"),
                                               i18n("Guarda o pincel atual, com os ajustes de agora, com outro nome:"),
                                               QLineEdit::Normal, cur->name().replace(QLatin1Char('_'), QLatin1Char(' ')) + i18n(" (meu)"), &ok).trimmed();
    if (!ok || name.isEmpty()) return false;
    KisPaintOpPresetSP preset = cur->clone().dynamicCast<KisPaintOpPreset>();
    QString file = name;
    file.replace(QLatin1Char(' '), QLatin1Char('_')).replace(QLatin1Char('.'), QLatin1Char('_'));
    preset->setResourceId(-1);
    preset->setFilename(file + preset->defaultFileExtension());
    preset->setName(name);
    preset->setValid(true);
    preset->setStorageLocation(QString());
    if (!KisResourceUserOperations::addResourceWithUserInput(mw, preset)) return false;
    KisTagModel tagModel(ResourceType::PaintOpPresets);
    KisTagSP tag = tagModel.tagForUrl(QStringLiteral("Nanquim"));
    if (tag && preset->resourceId() >= 0) {
        KisTagResourceModel tagResources(ResourceType::PaintOpPresets);
        tagResources.tagResources(tag, QVector<int>() << preset->resourceId());
    }
    vm->canvasResourceProvider()->setPaintOpPreset(preset);
    markBrushPanelDirty(mw);
    return true;
}

void openBrushEditor(KisMainWindow *mw)
{
    KisViewManager *vm = mw->viewManager();
    if (!vm || !vm->paintOpBox()) return;
    // o editor do Krita abre preso ao botão dele, que no modo Tablet fica escondido:
    // a animação de entrada o coloca embaixo da barra, à direita
    if (QToolBar *top = mw->findChild<QToolBar*>(TOP_ID)) {
        qApp->setProperty("nanquimEditorAnchor", top->mapToGlobal(QPoint(top->width() - 12, top->height() + 6)));
    }
    QMetaObject::invokeMethod(static_cast<QObject*>(vm->paintOpBox()), "togglePresetEditor");
}

const QString BRUSH_PANEL_ID = QStringLiteral("nanquimBrushPanel");
const QString BRUSH_DOCK_ID = QStringLiteral("NanquimBrushDock");
QPointer<NanquimOverlay> s_brushOverlay;

const char *BRUSH_PANEL_STYLE =
    "QFrame#nanquimBrushPanel { background: " NQ_RELEVO3_BG "; border: 1px solid " NQ_RELEVO3_BORDA "; border-radius: 16px; }"
    "QLabel#nanquimBrushTitle { color: #eeeae0; font-size: 16px; font-weight: 700; background: transparent; }"
    "QToolButton#nanquimBrushAdd { color: #eeeae0; background: transparent; border: none; border-radius: 10px;"
    "  font-size: 24px; padding: 0px 8px 3px 8px; }"
    "QToolButton#nanquimBrushAdd:pressed { background: #4a4842; }"
    "QPushButton.nanquimChip { color: #eeeae0; background: #34332e; border: 1px solid #4a4842; border-radius: 10px;"
    "  font-size: 13px; font-weight: 600; padding: 6px 14px; min-height: 18px; }"
    "QPushButton.nanquimChip:checked { color: #ffffff; border: none;"
    "  background: #2f7568; }"
    "QPushButton.nanquimTab { background: #34332e; border: 1px solid #4a4842; border-radius: 10px; padding: 0px; }"
    "QPushButton.nanquimTab:checked { border: none;"
    "  background: #2f7568; }"
    "QPushButton.nanquimTab:pressed { background: #4a4842; }"
    "QPushButton.nanquimBrushAction { color: #eeeae0; background: #34332e; border: 1px solid #4a4842; border-radius: 10px;"
    "  font-size: 14px; font-weight: 600; padding: 12px 10px; }"
    "QPushButton.nanquimBrushAction:pressed { background: #4a4842; border-color: #3e8e7e; }"
    "QPushButton#nanquimBrushCommunity { background: #34332e; border: 1px solid #5a574f; color: #eeeae0; font-weight: 600; }"
    "QPushButton#nanquimBrushCommunity:pressed { background: #4a4842; color: #eeeae0; }"
    "QLineEdit#nanquimBrushSearch { background: #24231f; color: #eeeae0; border: 1px solid #4a4842;"
    "  border-radius: 10px; padding: 0 12px; min-height: 44px; font-size: 14px; }"
    "QLineEdit#nanquimBrushSearch:focus { border: 1.5px solid #3e8e7e; }";

void setBrushPanelVisible(KisMainWindow *mw, bool visible);

void placeBrushPanel(KisMainWindow *mw, QFrame *panel)
{
    if (QWidget *fp = mw->findChild<QWidget*>(QStringLiteral("nanquimFocusPanels"))) {
        if (fp->isVisible()) {
            const QRect r(fp->mapTo(mw, QPoint(0, 0)), fp->size());
            const int w = qMin(420, mw->width() - 24);
            const int y = r.bottom() + 10;
            const int h = qMin(620, mw->height() - y - 16);
            const int x = railOnRight() ? qMax(12, r.left())
                                        : qBound(12, r.right() - w + 1, mw->width() - 12 - w);
            panel->setGeometry(NanquimWindowFit::fitRect(QRect(x, y, w, qMax(260, h)), NanquimWindowFit::usableInside(mw)));
            return;
        }
    }
    for (const char *railId : {"nanquimStudioRail", "nanquimFocusBar"}) {
        QWidget *rail = mw->findChild<QWidget*>(QLatin1String(railId));
        if (rail && rail->isVisible()) {
            // coluna lateral ou barra unificada do modo foco: abre logo ao lado
            const QRect r(rail->mapTo(mw, QPoint(0, 0)), rail->size());
            const int w = qMin(440, mw->width() - r.width() - 48);
            const int h = qMax(qMin(420, mw->height() - r.top() - 12), r.height());
            const int x = railOnRight() ? r.left() - 12 - w : r.right() + 13;
            panel->setGeometry(NanquimWindowFit::fitRect(QRect(x, r.top(), w, h), NanquimWindowFit::usableInside(mw)));
            return;
        }
    }
    QToolBar *top = mw->findChild<QToolBar*>(TOP_ID);
    QToolButton *button = mw->findChild<QToolButton*>(QStringLiteral("nanquimBrushButton"));
    if (top && button && button->isVisible()) {
        const int topBottom = top->mapTo(mw, QPoint(0, top->height())).y();
        const int w = qMin(460, mw->width() - 24);
        const int h = qMin(640, mw->height() - topBottom - 24);
        const QRect a(button->mapTo(mw, QPoint(0, 0)), button->size());
        const int x = qBound(12, a.center().x() - w / 2, mw->width() - 12 - w);
        panel->setGeometry(NanquimWindowFit::fitRect(QRect(x, topBottom + 8, w, h), NanquimWindowFit::usableInside(mw, 8)));
        return;
    }
    const int topBottom = top ? top->mapTo(mw, QPoint(0, top->height())).y()
                              : (mw->centralWidget() ? mw->centralWidget()->mapTo(mw, QPoint(0, 0)).y() : 60);
    const int w = qMin(460, mw->width() - 24);
    const int h = qMin(640, mw->height() - topBottom - 24);
    int right = mw->width() - 14;
    if (!top) {
        // modo Clássico: abre ao lado da coluna de pincéis
        if (QDockWidget *dock = mw->findChild<QDockWidget*>(BRUSH_DOCK_ID)) {
            if (dock->isVisible()) right = dock->mapTo(mw, QPoint(0, 0)).x() - 8;
        }
    }
    int x = qMax(8, right - w);
    if (top && railOnRight()) {
        // barra à direita: a janela de pincéis abre do outro lado
        QWidget *central = mw->centralWidget();
        x = (central ? central->mapTo(mw, QPoint(0, 0)).x() : 0) + 14;
    }
    panel->setGeometry(NanquimWindowFit::fitRect(QRect(x, topBottom + 8, w, h), NanquimWindowFit::usableInside(mw, 8)));
}

void buildBrushPanel(KisMainWindow *mw)
{
    s_strokeMw = mw;
    QFrame *panel = new QFrame(mw);
    panel->setObjectName(BRUSH_PANEL_ID);
    panel->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(BRUSH_PANEL_STYLE))
                         + NanquimTheme::panelTextureRule(QStringLiteral("QFrame#nanquimBrushPanel")));
    panel->hide();

    QVBoxLayout *root = new QVBoxLayout(panel);
    root->setContentsMargins(16, 14, 14, 14);
    root->setSpacing(10);

    QHBoxLayout *head = new QHBoxLayout();
    QLabel *title = new QLabel(i18n("Pincéis"), panel);
    title->setObjectName(QStringLiteral("nanquimBrushTitle"));
    QToolButton *add = new QToolButton(panel);
    add->setObjectName(QStringLiteral("nanquimBrushAdd"));
    add->setText(QStringLiteral("+"));
    add->setToolTip(i18n("Guardar o pincel atual como um pincel novo"));
    add->setFocusPolicy(Qt::NoFocus);
    QPushButton *clearImported = new QPushButton(i18n("Limpar"), panel);
    clearImported->setFocusPolicy(Qt::NoFocus);
    clearImported->setStyleSheet(QStringLiteral(
        "QPushButton { color: #e28b82; background: transparent; border: 1px solid #593533; "
        "border-radius: 10px; font-size: 12px; font-weight: 600; padding: 6px 10px; }"
        "QPushButton:pressed { background: #593533; color: #ffffff; }"));
    clearImported->hide();
    head->addWidget(title);
    head->addStretch(1);
    head->addWidget(clearImported);
    head->addWidget(add);
    root->addLayout(head);

    QListView *list = makeBrushList(panel, false);
    QStandardItemModel *model = static_cast<QStandardItemModel*>(list->model());

    // categorias por ícone: o nome aparece no título da janela
    struct Tab { QString category; const char *icon; };
    const QVector<Tab> tabs = {
        {QStringLiteral("Tinta"), Svg::NIB}, {QStringLiteral("Lápis"), Svg::PEN},
        {QStringLiteral("Pintura"), Svg::BRUSH}, {QStringLiteral("Retícula"), Svg::ALL_TOOLS},
        {BRUSH_FAVORITES, Svg::STAR}, {BRUSH_IMPORTED, Svg::IMPORT}, {BRUSH_ALL, Svg::LIST}};
    QButtonGroup *group = new QButtonGroup(panel);
    group->setExclusive(true);
    QHBoxLayout *tabRow = new QHBoxLayout();
    tabRow->setSpacing(6);
    const QString saved = KSharedConfig::openConfig()->group("Nanquim").readEntry("brushCategory", QStringLiteral("Tinta"));
    for (int i = 0; i < tabs.size(); ++i) {
        QPushButton *tab = new QPushButton(panel);
        tab->setProperty("class", QStringLiteral("nanquimTab"));
        tab->setFixedSize(44, 44);
        tab->setIconSize(QSize(22, 22));
        const QString body = QString::fromUtf8(tabs[i].icon);
        QIcon icon;
        icon.addPixmap(svgPixmap(body, C_TEXT, 22), QIcon::Normal, QIcon::Off);
        icon.addPixmap(svgPixmap(body, QColor(0x13, 0x23, 0x20), 22), QIcon::Normal, QIcon::On);
        tab->setIcon(icon);
        tab->setCheckable(true);
        tab->setFocusPolicy(Qt::NoFocus);
        tab->setToolTip(tabs[i].category);
        tab->setAccessibleName(tabs[i].category);
        tab->setProperty("nanquimCategory", tabs[i].category);
        tab->setChecked(tabs[i].category == saved);
        group->addButton(tab, i);
        tabRow->addWidget(tab);
    }
    if (!group->checkedButton()) group->button(0)->setChecked(true);
    tabRow->addStretch(1);
    root->addLayout(tabRow);

    QLineEdit *searchBox = new QLineEdit(panel);
    searchBox->setObjectName(QStringLiteral("nanquimBrushSearch"));
    searchBox->setPlaceholderText(i18n("Buscar pincel…"));
    searchBox->setClearButtonEnabled(true);
    root->addWidget(searchBox);
    root->addWidget(list, 1);

    QLabel *empty = new QLabel(panel);
    empty->setWordWrap(true);
    empty->setAlignment(Qt::AlignCenter);
    empty->setStyleSheet(QStringLiteral("color: #918c82; font-size: 13px; background: transparent; padding: 24px;"));
    empty->setText(i18n("Nenhum pincel importado ainda.\nToque em \"Importar pincéis\" para trazer arquivos .kpp, .bundle ou .sut, "
                        "ou em + para guardar o pincel atual."));
    empty->hide();
    root->addWidget(empty, 1);

    QHBoxLayout *actions = new QHBoxLayout();
    actions->setSpacing(10);
    QPushButton *settings = new QPushButton(i18n("Ajustes do pincel"), panel);
    QPushButton *importButton = new QPushButton(i18n("Importar pincéis"), panel);
    for (QPushButton *b : {settings, importButton}) {
        b->setProperty("class", QStringLiteral("nanquimBrushAction"));
        b->setFocusPolicy(Qt::NoFocus);
        actions->addWidget(b, 1);
    }
    root->addLayout(actions);

    QPushButton *communityButton = new QPushButton(i18n("Catálogo da comunidade (pincéis e retículas)"), panel);
    communityButton->setObjectName(QStringLiteral("nanquimBrushCommunity"));
    communityButton->setProperty("class", QStringLiteral("nanquimBrushAction"));
    communityButton->setFocusPolicy(Qt::NoFocus);
    root->addWidget(communityButton);

    auto cachedItems = std::make_shared<QVector<BrushItem>>();
    auto cachedAllItems = std::make_shared<QVector<BrushItem>>();
    auto cachedCat = std::make_shared<QString>();
    auto applyFilter = [model, list, empty, clearImported, searchBox, title, cachedItems, cachedAllItems, cachedCat]() {
        const QString cat = *cachedCat;
        const bool isImportedTab = (cat == BRUSH_IMPORTED);
        const QString q = searchBox->text().trimmed().toLower();
        QVector<BrushItem> shown;
        if (q.isEmpty()) {
            shown = *cachedItems;
            title->setText(i18n("Pincéis — %1", cat));
        } else {
            // Busca global em todos os pincéis (incluindo importados e bundles), independente da aba ativa
            if (cachedAllItems->isEmpty()) {
                *cachedAllItems = allBrushItems();
            }
            shown.reserve(cachedAllItems->size());
            for (const BrushItem &b : *cachedAllItems) {
                if (b.name.toLower().contains(q) || b.subtitle.toLower().contains(q)) {
                    shown << b;
                }
            }
            title->setText(i18n("Busca global (%1)", shown.size()));
        }
        fillBrushModel(model, shown, q.isEmpty() && isImportedTab);
        clearImported->setVisible(q.isEmpty() && isImportedTab && !cachedItems->isEmpty());
        const bool showEmpty = shown.isEmpty() && (!q.isEmpty() || isImportedTab || cat == BRUSH_FAVORITES);
        if (!q.isEmpty() && shown.isEmpty()) {
            empty->setText(i18n("Nenhum pincel encontrado para \"%1\".", searchBox->text().trimmed()));
        } else {
            empty->setText(cat == BRUSH_FAVORITES
                           ? i18n("Nenhum favorito ainda.\nToque na estrela ao lado de um pincel para colocá-lo aqui "
                                  "e na coluna do modo Clássico.")
                           : i18n("Nenhum pincel importado ainda.\nToque em \"Importar pincéis\" para trazer arquivos .kpp, .bundle ou .sut, "
                                  "ou em + para guardar o pincel atual."));
        }
        list->setVisible(!showEmpty);
        empty->setVisible(showEmpty);
    };
    auto reload = [group, title, cachedItems, cachedAllItems, cachedCat, applyFilter]() {
        QAbstractButton *chip = group->checkedButton();
        const QString cat = chip ? chip->property("nanquimCategory").toString() : QStringLiteral("Tinta");
        title->setText(i18n("Pincéis — %1", cat));
        *cachedCat = cat;
        cachedAllItems->clear();
        QVector<BrushItem> items;
        refreshFavoriteIds();
        const bool isImportedTab = (cat == BRUSH_IMPORTED);
        if (isImportedTab) items = importedBrushItems();
        else if (cat == BRUSH_ALL) {
            items = allBrushItems();
            *cachedAllItems = items;
        } else if (cat == BRUSH_FAVORITES) {
            for (const KisPaintOpPresetSP &p : favoritePresets()) items << itemForPreset(p);
        } else {
            items = nanquimBrushItems(cat, false);
        }
        *cachedItems = items;
        applyFilter();
    };
    QObject::connect(searchBox, &QLineEdit::textChanged, panel, [applyFilter](const QString &) { applyFilter(); });
    QObject::connect(group, &QButtonGroup::idClicked, panel, [group, reload](int) {
        if (QAbstractButton *chip = group->checkedButton()) {
            KSharedConfig::openConfig()->group("Nanquim").writeEntry("brushCategory", chip->property("nanquimCategory").toString());
        }
        reload();
    });
    // só recarrega o modelo quando algo mudou (evita reconstruir a lista 2x a cada abertura)
    panel->setProperty("nanquimDirty", true);
    QTimer *warmTrigger = new QTimer(panel);
    warmTrigger->setObjectName(QStringLiteral("nanquimBrushWarmup"));
    warmTrigger->setSingleShot(true);
    warmTrigger->setInterval(0);
    QObject::connect(warmTrigger, &QTimer::timeout, panel, [mw, panel, reload]() {
        if (!panel->property("nanquimDirty").toBool()) return;
        syncCurrentBrush(mw);
        reload();
        panel->setProperty("nanquimDirty", false);
    });
    class ShowReload : public QObject {
    public:
        ShowReload(QObject *parent, std::function<void()> f) : QObject(parent), m_f(std::move(f)) {}
        bool eventFilter(QObject *, QEvent *e) override { if (e->type() == QEvent::Show) m_f(); return false; }
    private:
        std::function<void()> m_f;
    };
    panel->installEventFilter(new ShowReload(panel, [mw, panel, reload]() {
        syncCurrentBrush(mw);
        if (panel->property("nanquimDirty").toBool()) {
            reload();
            panel->setProperty("nanquimDirty", false);
        }
    }));

    // guarda onde o dedo soltou, para saber se o toque foi na estrela
    class ReleaseSpy : public QObject {
    public:
        using QObject::QObject;
        bool eventFilter(QObject *obj, QEvent *e) override {
            if (e->type() == QEvent::MouseButtonRelease || e->type() == QEvent::MouseButtonPress) {
                obj->setProperty("nanquimLastX", static_cast<QMouseEvent*>(e)->pos().x());
            }
            return false;
        }
    };
    list->viewport()->installEventFilter(new ReleaseSpy(list));
    QObject::connect(clearImported, &QPushButton::clicked, panel, [mw, reload]() {
        const QVector<BrushItem> imported = importedBrushItems();
        if (imported.isEmpty()) return;
        if (!nqConfirm(mw, i18n("Pincéis"), i18n("Remover todos os importados?"),
                       i18n("%1 pincel(is) importado(s) vão sair da lista. Os pincéis nativos do Nanquim e do Krita não são apagados.",
                            imported.size()),
                       i18n("Remover tudo"))) {
            return;
        }
        QVector<int> ids;
        ids.reserve(imported.size());
        for (const BrushItem &b : imported) {
            if (b.id >= 0) ids << b.id;
        }
        if (removeImportedBrushesById(mw, ids)) {
            reload();
            showToast(mw, i18n("%1 pincel(is) importado(s) removido(s)", ids.size()));
        }
    });
    QObject::connect(list, &QListView::clicked, panel, [mw, list, reload, group](const QModelIndex &index) {
        const int x = list->viewport()->property("nanquimLastX").toInt();
        const int vw = list->viewport()->width();
        const int brushId = index.data(BrushIdRole).toInt();
        const bool removable = index.data(BrushRemovableRole).toBool();
        if (removable && brushId >= 0 && x > vw - 138 && x <= vw - 92) {
            const QString bName = index.data(BrushNameRole).toString();
            if (nqConfirm(mw, i18n("Pincéis"), i18n("Remover este pincel?"),
                          i18n("\"%1\" vai sair da lista de importados.", bName), i18n("Remover"))) {
                if (removeImportedBrushesById(mw, QVector<int>() << brushId)) {
                    reload();
                    showToast(mw, i18n("Pincel removido · %1", bName));
                }
            }
            return;
        }
        const int gearLeft = removable ? (vw - 88) : (vw - 96);
        if (x > gearLeft && x <= vw - 44 && brushId >= 0) {
            // engrenagem: escolhe o pincel e abre os ajustes dele (com o teste ao vivo)
            selectBrush(mw, index);
            syncCurrentBrush(mw);
            setBrushPanelVisible(mw, false);
            QTimer::singleShot(160, mw, [mw]() {
                // se o modo mudou no meio do intervalo (tela cheia, modo foco), o
                // pop-up não pode aparecer com a âncora invisível
                if (!s_focusMode && !canvasOnlyActive(mw)) showBrushSettings(mw);
            });
            return;
        }
        if (x > vw - 44 && index.data(BrushIdRole).toInt() >= 0) {
            const bool fav = !index.data(BrushFavoriteRole).toBool();
            setFavorite(mw, index.data(BrushIdRole).toInt(), fav);
            QAbstractButton *chip = group->checkedButton();
            if (chip && chip->property("nanquimCategory").toString() == BRUSH_FAVORITES) {
                reload();
            } else {
                const_cast<QAbstractItemModel*>(index.model())->setData(index, fav, BrushFavoriteRole);
            }
            return;
        }
        selectBrush(mw, index);
        syncCurrentBrush(mw);
        list->viewport()->update();
        QTimer::singleShot(120, mw, [mw]() { setBrushPanelVisible(mw, false); });
    });
    QObject::connect(settings, &QPushButton::clicked, mw, [mw]() {
        setBrushPanelVisible(mw, false);
        QTimer::singleShot(200, mw, [mw]() {
            if (!s_focusMode && !canvasOnlyActive(mw)) showBrushSettings(mw);
        });
    });
    QObject::connect(importButton, &QPushButton::clicked, mw, [mw, group]() {
        setBrushPanelVisible(mw, false);
        if (QAbstractButton *chip = group->button(5)) chip->setChecked(true);
        KSharedConfig::openConfig()->group("Nanquim").writeEntry("brushCategory", BRUSH_IMPORTED);
        QTimer::singleShot(200, mw, [mw]() { importBrushFiles(mw); });
    });
    QObject::connect(communityButton, &QPushButton::clicked, mw, [mw]() {
        setBrushPanelVisible(mw, false);
        QTimer::singleShot(160, mw, [mw]() { showCommunityCatalogSheet(mw); });
    });
    QObject::connect(add, &QToolButton::clicked, mw, [mw, group, reload]() {
        if (saveCurrentAsNewBrush(mw)) {
            if (QAbstractButton *chip = group->button(5)) chip->setChecked(true);
            KSharedConfig::openConfig()->group("Nanquim").writeEntry("brushCategory", BRUSH_IMPORTED);
            syncCurrentBrush(mw);
            reload();
        }
    });

    if (KoCanvasResourceProvider *r = resources(mw)) {
        QObject::connect(r, &KoCanvasResourceProvider::canvasResourceChanged, list, [mw, list](int key, const QVariant &) {
            if (key == KoCanvasResource::CurrentPaintOpPreset) {
                syncCurrentBrush(mw);
                list->viewport()->update();
            }
        });
    }
}

void setBrushPanelVisible(KisMainWindow *mw, bool visible)
{
    QFrame *panel = mw->findChild<QFrame*>(BRUSH_PANEL_ID);
    if (!panel) return;
    // a pílula do pincel no topo só fica clara enquanto o painel de Pincéis estiver aberto
    if (QToolButton *bb = mw->findChild<QToolButton*>(QStringLiteral("nanquimBrushButton"))) {
        if (bb->property("nanquimPanelOpen").toBool() != visible) {
            bb->setProperty("nanquimPanelOpen", visible);
            bb->style()->unpolish(bb);
            bb->style()->polish(bb);
        }
    }
    if (QToolButton *fb = mw->findChild<QToolButton*>(QStringLiteral("nanquimFocusBrushesToggle"))) {
        QSignalBlocker block(fb);
        fb->setChecked(visible);
    }
    if (s_brushOverlay) {
        s_brushOverlay->deleteLater();
        s_brushOverlay.clear();
    }
    if (panel->isVisible() == visible) return;
    const bool instant = reducedMotionEnabled();
    if (visible) {
        if (!s_classic) {
            if (QDockWidget *dw = hostedDock(mw)) closePanel(mw, dw, false);
            QWidget *rail = mw->findChild<QWidget*>(QStringLiteral("nanquimStudioRail"));
            s_popupAnchor = (rail && rail->isVisible()) ? rail
                                                        : mw->findChild<QToolButton*>(QStringLiteral("nanquimBrushButton"));
        }
        placeBrushPanel(mw, panel);
        if (instant) {
            panel->show();
            panel->raise();
            return;
        }
        panel->ensurePolished();
        if (panel->layout()) panel->layout()->activate();
        const QRect geom = panel->geometry();
        const QPixmap shot = lightShot(panel->grab());
        if (shot.isNull() || geom.isEmpty()) {
            panel->show();
            panel->raise();
            return;
        }
        const QRect bounds = geom.united(geom.translated(0, -14));
        const QPoint targetLocal = geom.topLeft() - bounds.topLeft();
        const QPoint startLocal = targetLocal + QPoint(0, -14);
        QPointer<QFrame> guard(panel);
        NanquimOverlay *o = new NanquimOverlay(mw, bounds, [shot, startLocal, targetLocal](QPainter &g, const QRect &, qreal p) {
            g.setOpacity(qBound(0.0, p * 1.4, 1.0));
            const QPoint pos(startLocal.x(), qRound(startLocal.y() + (targetLocal.y() - startLocal.y()) * p));
            g.drawPixmap(pos, shot);
        });
        runOverlay(s_brushOverlay, o, NanquimTheme::Ui::MotionFast, uiEaseOut(), [guard]() {
            if (guard) {
                guard->show();
                guard->raise();
            }
        }, QStringLiteral("Painel de pincéis entrando"));
    } else {
        if (instant) {
            panel->hide();
            return;
        }
        const QRect geom = panel->geometry();
        const QPixmap shot = panel->isVisible() ? lightShot(panel->grab()) : QPixmap();
        panel->hide();
        if (shot.isNull() || geom.isEmpty()) return;
        const QRect bounds = geom.united(geom.translated(0, -10));
        const QPoint startLocal = geom.topLeft() - bounds.topLeft();
        const QPoint endLocal = startLocal + QPoint(0, -10);
        NanquimOverlay *o = new NanquimOverlay(mw, bounds, [shot, startLocal, endLocal](QPainter &g, const QRect &, qreal p) {
            g.setOpacity(qBound(0.0, 1.0 - p, 1.0));
            const QPoint pos(startLocal.x(), qRound(startLocal.y() + (endLocal.y() - startLocal.y()) * p));
            g.drawPixmap(pos, shot);
        });
        runOverlay(s_brushOverlay, o, NanquimTheme::Ui::MotionFast, uiEaseExit(), {},
                   QStringLiteral("Painel de pincéis saindo"));
    }
}

void markBrushPanelDirty(KisMainWindow *mw)
{
    if (!mw) return;
    if (QFrame *panel = mw->findChild<QFrame*>(BRUSH_PANEL_ID)) {
        panel->setProperty("nanquimDirty", true);
    }
}

// pré-aquece os pop-ups (Pincéis, Cor e Camadas) logo após abrir a página para
// que o primeiro toque já abra em 1 quadro, sem montar estilos/modelos na hora
void warmUpPopups(KisMainWindow *mw)
{
    if (!mw || s_classic || mw->property("nanquimPopupsWarmed").toBool()) return;
    mw->setProperty("nanquimPopupsWarmed", true);
    if (QFrame *host = panelHost(mw)) {
        host->ensurePolished();
    }
    if (QFrame *panel = mw->findChild<QFrame*>(BRUSH_PANEL_ID)) {
        panel->ensurePolished();
        if (QTimer *t = panel->findChild<QTimer*>(QStringLiteral("nanquimBrushWarmup"))) {
            t->start();
        }
    }
    for (const QString &id : {QStringLiteral("NanquimColorDock"), QStringLiteral("KisLayerBox")}) {
        if (QDockWidget *dw = mw->dockWidget(id)) {
            ensurePanelHeader(mw, dw);
            dw->ensurePolished();
        }
    }
}

class BrushPanelCloser : public QObject
{
public:
    explicit BrushPanelCloser(KisMainWindow *mw) : QObject(mw), m_mw(mw) {}
protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() != QEvent::MouseButtonPress && e->type() != QEvent::TabletPress
                && e->type() != QEvent::TouchBegin) {
            return false;
        }
        if (qApp->activeModalWidget()) return false;
        QFrame *panel = m_mw->findChild<QFrame*>(BRUSH_PANEL_ID);
        if (!panel || !panel->isVisible()) return false;
        QPoint global;
        if (e->type() == QEvent::MouseButtonPress) {
            global = static_cast<QMouseEvent*>(e)->globalPos();
        } else if (e->type() == QEvent::TabletPress) {
            global = static_cast<QTabletEvent*>(e)->globalPos();
        } else {
            const auto points = static_cast<QTouchEvent*>(e)->touchPoints();
            if (points.isEmpty()) return false;
            global = points.first().screenPos().toPoint();
        }
        const QRect rect(panel->mapToGlobal(QPoint(0, 0)), panel->size());
        QToolButton *b = m_mw->findChild<QToolButton*>(QStringLiteral("nanquimBrushButton"));
        const QRect bRect = b ? QRect(b->mapToGlobal(QPoint(0, 0)), b->size()) : QRect();
        if (!rect.contains(global) && !bRect.contains(global)) {
            setBrushPanelVisible(m_mw, false);
        }
        return false;
    }
private:
    KisMainWindow *m_mw;
};

// coluna de pincéis do modo Clássico

QDockWidget *buildBrushDock(KisMainWindow *mw)
{
    QDockWidget *dock = new QDockWidget(i18n("Pincéis do Nanquim"), mw);
    dock->setObjectName(BRUSH_DOCK_ID);
    dock->setTitleBarWidget(new QWidget(dock));
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetClosable);
    QWidget *body = new QWidget(dock);
    body->setObjectName(QStringLiteral("nanquimBrushColumn"));
    // mesmo fundo das outras barras. A rolagem é fina para sobrar largura para o nome do pincel
    body->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
        "QWidget#nanquimBrushColumn { background: #24231f; }"
        "QScrollBar:vertical { background: transparent; width: 6px; margin: 0; }"
        "QScrollBar::handle:vertical { background: #5a574f; border-radius: 3px; min-height: 30px; }"
        "QScrollBar::add-line, QScrollBar::sub-line, QScrollBar::add-page, QScrollBar::sub-page"
        " { background: none; border: none; width: 0; height: 0; }")));
    QVBoxLayout *outer = new QVBoxLayout(body);
    outer->setContentsMargins(4, 8, 2, 8);
    QListView *list = makeBrushList(body, true);
    outer->addWidget(list);
    dock->setWidget(body);
    dock->setMinimumWidth(88);
    QStandardItemModel *model = static_cast<QStandardItemModel*>(list->model());

    // a coluna mostra os favoritos do artista; o último quadradinho abre a janela de pincéis
    auto reload = [mw, model]() {
        syncCurrentBrush(mw);
        refreshFavoriteIds();
        QVector<BrushItem> items;
        Q_FOREACH (const KisPaintOpPresetSP &p, favoritePresets()) items << itemForPreset(p);
        BrushItem more;
        more.id = BRUSH_MORE_ID;
        more.name = i18n("Pincéis");
        more.shortName = more.name;
        items << more;
        fillBrushModel(model, items);
    };
    QObject::connect(list, &QListView::clicked, dock, [mw, list](const QModelIndex &index) {
        if (index.data(BrushIdRole).toInt() == BRUSH_MORE_ID) {
            setBrushPanelVisible(mw, true);
            return;
        }
        selectBrush(mw, index);
        syncCurrentBrush(mw);
        list->viewport()->update();
    });
    list->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(list, &QListView::customContextMenuRequested, dock, [mw, list](const QPoint &pos) {
        const QModelIndex index = list->indexAt(pos);
        const int id = index.data(BrushIdRole).toInt();
        if (!index.isValid() || id < 0) return;
        QMenu menu(list);
        QAction *remove = menu.addAction(i18n("Tirar dos favoritos"));
        if (menu.exec(list->viewport()->mapToGlobal(pos)) == remove) setFavorite(mw, id, false);
    });
    if (KoCanvasResourceProvider *r = resources(mw)) {
        QObject::connect(r, &KoCanvasResourceProvider::canvasResourceChanged, list, [mw, list](int key, const QVariant &) {
            if (key == KoCanvasResource::CurrentPaintOpPreset) {
                syncCurrentBrush(mw);
                list->viewport()->update();
            }
        });
    }
    // pincéis novos ou importados entram na coluna
    QTimer *pending = new QTimer(dock);
    pending->setObjectName(QStringLiteral("nanquimBrushDockReload"));
    pending->setSingleShot(true);
    pending->setInterval(400);
    QObject::connect(pending, &QTimer::timeout, dock, reload);
    KisResourceModel *all = allPresetsModel();
    QObject::connect(all, &QAbstractItemModel::rowsInserted, pending, [pending]() { pending->start(); });
    QObject::connect(all, &QAbstractItemModel::modelReset, pending, [pending]() { pending->start(); });
    QObject::connect(dock, &QDockWidget::visibilityChanged, pending, [pending](bool on) { if (on) pending->start(); });

    mw->addDockWidget(Qt::RightDockWidgetArea, dock);
    dock->hide();
    return dock;
}

void setFocusMode(KisMainWindow *mw, bool on);
void showToast(KisMainWindow *mw, const QString &text);
void openPageWithFeedback(KisMainWindow *mw, const QString &path);
