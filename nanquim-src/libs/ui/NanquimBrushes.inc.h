/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Pincéis no estilo do protótipo: no modo Tablet, uma janela com categorias e
// uma lista com nome, descrição e traço de amostra; no modo Clássico, uma
// coluna de pincéis rápidos ao lado da tela.
// ---------------------------------------------------------------------------
enum StrokeStyle { StrokePressure, StrokeFine, StrokeThick, StrokeTexture, StrokePencil,
                   StrokeFlat, StrokeSoft, StrokeDots, StrokeBlend, StrokeEraser };

struct NanquimBrush {
    const char *file;       // arquivo do pacote padrão do Krita (ou "prefixo*")
    const char *name;
    const char *shortName;  // nome curto, na coluna do modo Clássico
    const char *category;
    const char *detail;
    StrokeStyle style;
    qreal weight;           // espessura da amostra, de 0 a 1
    bool classic;           // aparece na coluna do modo Clássico
};

const NanquimBrush NANQUIM_BRUSHES[] = {
    {"d)_Ink-3_Gpen.kpp",           "Caneta G",          "Caneta G",  "Tinta",    "pressão",   StrokePressure, 0.55, true},
    {"d)_Ink-2_Fineliner.kpp",      "Caneta Maru",       "Maru",      "Tinta",    "fina",      StrokeFine,     0.22, true},
    {"d)_Ink-7_Brush_Rough.kpp",    "Pincel nanquim",    "Nanquim",   "Tinta",    "grossa",    StrokeThick,    0.95, true},
    {"d)_Ink-4_Pen_Rough.kpp",      "Pena seca",         "Pena seca", "Tinta",    "textura",   StrokeTexture,  0.6,  true},
    {"d)_Ink-1_Precision.kpp",      "Caneta técnica",    "Técnica",   "Tinta",    "precisão",  StrokeFine,     0.14, false},
    {"e)_Marker_Details.kpp",       "Marcador",          "Marcador",  "Tinta",    "detalhes",  StrokeFlat,     0.45, false},
    {"c)_Pencil-2.kpp",             "Lápis de rascunho", "Lápis",     "Lápis",    "rascunho",  StrokePencil,   0.35, true},
    {"c)_Pencil-1_Hard.kpp",        "Lápis duro",        "Lápis duro","Lápis",    "fino",      StrokePencil,   0.2,  false},
    {"c)_Pencil-4_Soft.kpp",        "Lápis macio",       "Macio",     "Lápis",    "suave",     StrokePencil,   0.55, false},
    {"c)_Pencil-6_Quick_Shade.kpp", "Sombra rápida",     "Sombra",    "Lápis",    "sombreado", StrokeSoft,     0.7,  false},
    {"b)_Basic-5_Size_default.kpp", "Preenchimento",     "Chapado",   "Pintura",  "chapado",   StrokeFlat,     1.0,  true},
    {"b)_Airbrush_Soft.kpp",        "Aerógrafo",         "Aerógrafo", "Pintura",  "suave",     StrokeSoft,     1.0,  true},
    {"i)_Blend*",                   "Mistura",           "Mistura",   "Pintura",  "esfumar",   StrokeBlend,    0.9,  true},
    {"a)_Eraser_Circle.kpp",        "Borracha",          "Borracha",  "Pintura",  "dura",      StrokeEraser,   0.7,  false},
    {"a)_Eraser_Small.kpp",         "Borracha fina",     "Borr. fina","Pintura",  "detalhe",   StrokeEraser,   0.3,  false},
    {"a)_Eraser_Soft.kpp",          "Borracha macia",    "Borr. macia","Pintura", "suave",     StrokeEraser,   0.9,  false},
    {"y)_Screentone_Pressure.kpp",  "Retícula",          "Retícula",  "Retícula", "pressão",   StrokeDots,     0.8,  true},
    {"y)_Screentones_Regular.kpp",  "Retícula regular",  "Pontos",    "Retícula", "pontos",    StrokeDots,     0.55, false},
};

const QString BRUSH_IMPORTED = QStringLiteral("Importados");
const QString BRUSH_ALL = QStringLiteral("Todos");
const QString BRUSH_FAVORITES = QStringLiteral("Favoritos");

struct BrushItem {
    KisPaintOpPresetSP preset;   // nulo em "Todos" até a linha aparecer
    int id = -1;
    QString name;
    QString shortName;
    QString subtitle;
    StrokeStyle style = StrokePressure;
    qreal weight = 0.5;
};

KisResourceModel *allPresetsModel()
{
    static QPointer<KisResourceModel> s_model;
    if (!s_model) {
        s_model = new KisResourceModel(ResourceType::PaintOpPresets, qApp);
    }
    return s_model;
}

KisPaintOpPresetSP presetForId(int id)
{
    static QHash<int, KisPaintOpPresetSP> s_cache;
    if (id < 0) return KisPaintOpPresetSP();
    auto it = s_cache.find(id);
    if (it != s_cache.end()) return it.value();
    KisPaintOpPresetSP preset = allPresetsModel()->resourceForId(id).dynamicCast<KisPaintOpPreset>();
    if (preset) s_cache.insert(id, preset);
    return preset;
}

qreal weightForPreset(const KisPaintOpPresetSP &preset)
{
    if (!preset || !preset->settings()) return 0.5;
    const qreal size = qMax<qreal>(1.0, preset->settings()->paintOpSize());
    return qBound<qreal>(0.12, std::log(size) / std::log(120.0), 1.0);
}

KisPaintOpPresetSP findBundledPreset(const QString &file)
{
    if (!file.endsWith(QLatin1Char('*'))) {
        KisPaintOpPresetResourceServer *server = KisResourceServerProvider::instance()->paintOpPresetServer();
        return server->resource(QString(), file, QString());
    }
    // pincel cujo nome exato muda entre versões do pacote: o primeiro que bate
    const QString prefix = file.left(file.size() - 1);
    KisResourceModel *model = allPresetsModel();
    for (int row = 0; row < model->rowCount(); ++row) {
        const QModelIndex idx = model->index(row, KisAbstractResourceModel::Filename);
        if (idx.data().toString().startsWith(prefix, Qt::CaseInsensitive)) {
            return model->resourceForIndex(model->index(row, 0)).dynamicCast<KisPaintOpPreset>();
        }
    }
    return KisPaintOpPresetSP();
}

QVector<BrushItem> nanquimBrushItems(const QString &category, bool classicOnly)
{
    static QHash<QString, KisPaintOpPresetSP> s_found;
    QVector<BrushItem> items;
    for (const NanquimBrush &b : NANQUIM_BRUSHES) {
        if (classicOnly ? !b.classic : (category != QString::fromUtf8(b.category))) continue;
        const QString file = QString::fromUtf8(b.file);
        KisPaintOpPresetSP preset = s_found.value(file);
        if (!preset) {
            preset = findBundledPreset(file);
            if (!preset) continue;
            s_found.insert(file, preset);
        }
        BrushItem item;
        item.preset = preset;
        item.id = preset->resourceId();
        item.name = QString::fromUtf8(b.name);
        item.shortName = QString::fromUtf8(b.shortName);
        item.subtitle = QStringLiteral("%1 · %2").arg(QString::fromUtf8(b.category), QString::fromUtf8(b.detail));
        item.style = b.style;
        item.weight = b.weight;
        items << item;
    }
    return items;
}

bool isBundledNanquimFile(const QString &filename)
{
    for (const NanquimBrush &b : NANQUIM_BRUSHES) {
        const QString file = QString::fromUtf8(b.file);
        if (file.endsWith(QLatin1Char('*')) ? filename.startsWith(file.left(file.size() - 1)) : filename == file) {
            return true;
        }
    }
    return false;
}

// um pincel qualquer: usa o nome e a amostra do Nanquim se for um dos nossos
BrushItem itemForPreset(const KisPaintOpPresetSP &preset)
{
    BrushItem item;
    item.preset = preset;
    item.id = preset->resourceId();
    const QString filename = preset->filename();
    for (const NanquimBrush &b : NANQUIM_BRUSHES) {
        const QString file = QString::fromUtf8(b.file);
        if (file.endsWith(QLatin1Char('*')) ? filename.startsWith(file.left(file.size() - 1)) : filename == file) {
            item.name = QString::fromUtf8(b.name);
            item.shortName = QString::fromUtf8(b.shortName);
            item.subtitle = QStringLiteral("%1 · %2").arg(QString::fromUtf8(b.category), QString::fromUtf8(b.detail));
            item.style = b.style;
            item.weight = b.weight;
            return item;
        }
    }
    item.name = preset->name().replace(QLatin1Char('_'), QLatin1Char(' '));
    item.shortName = item.name;
    item.weight = weightForPreset(preset);
    item.subtitle = QStringLiteral("%1 px").arg(qRound(preset->settings() ? preset->settings()->paintOpSize() : 0));
    return item;
}

// pincéis que o artista trouxe (.kpp, .sut ou criados com "+"): ficam na etiqueta "Nanquim"
// Pincéis de pacotes (.bundle) instalados pelo usuário entram na etiqueta "Nanquim",
// que é o que a aba Importados mostra. Os pacotes que vêm com o Krita ficam de fora.
// Roda sempre que a aba é montada, então os pacotes já baixados também aparecem.
int syncImportedBundleBrushes()
{
    KisTagModel tagModel(ResourceType::PaintOpPresets);
    KisTagSP tag = tagModel.tagForUrl(QStringLiteral("Nanquim"));
    if (!tag) tag = tagModel.addTag(QStringLiteral("Nanquim"), false, QVector<KoResourceSP>());
    if (!tag) return 0;

    QSet<int> userStorages;
    KisStorageModel *storages = KisStorageModel::instance();
    for (int r = 0; r < storages->rowCount(); ++r) {
        const QString location = storages->index(r, KisStorageModel::Location).data().toString();
        if (!location.endsWith(QLatin1String(".bundle"), Qt::CaseInsensitive)) continue;
        if (storages->index(r, KisStorageModel::PreInstalled).data().toBool()) continue;
        if (QFileInfo(location).fileName().contains(QLatin1String("Default_Resources"), Qt::CaseInsensitive)) continue;
        userStorages.insert(storages->index(r, KisStorageModel::Id).data().toInt());
    }
    QSet<int> already;
    {
        KisTagResourceModel tagged(ResourceType::PaintOpPresets);
        tagged.setTagsFilter(QVector<int>() << tag->id());
        for (int r = 0; r < tagged.rowCount(); ++r) {
            already.insert(tagged.index(r, KisAbstractResourceModel::Id).data().toInt());
        }
    }
    QVector<int> toTag;
    KisResourceModel *all = allPresetsModel();
    for (int r = 0; r < all->rowCount(); ++r) {
        const int storageId = all->index(r, KisAbstractResourceModel::StorageId).data().toInt();
        const QString fn = all->index(r, KisAbstractResourceModel::Filename).data().toString();
        const bool isUserBundle = userStorages.contains(storageId);
        const bool isSutBrush = fn.startsWith(QLatin1String("sut_"), Qt::CaseInsensitive);
        if (!isUserBundle && !isSutBrush) continue;
        const int id = all->index(r, KisAbstractResourceModel::Id).data().toInt();
        if (id >= 0 && !already.contains(id)) toTag << id;
    }
    if (toTag.isEmpty()) return 0;
    KisTagResourceModel model(ResourceType::PaintOpPresets);
    model.tagResources(tag, toTag);
    KisUsageLogger::log(QStringLiteral("[Nanquim] %1 pincéis de pacotes instalados foram para Importados").arg(toTag.size()));
    return toTag.size();
}

// Detecta o formato real pelo conteúdo (magic bytes), mesmo quando o Android entrega
// o arquivo sem extensão ou com extensão genérica (.bin/.zip).
QString detectBrushFormatByContent(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QString();
    const QByteArray head = f.read(512);
    if (head.size() >= 8 && head.startsWith(QByteArray("\x89PNG\r\n\x1a\n", 8))) {
        return QStringLiteral("kpp");
    }
    if (head.startsWith("SQLite format 3")) {
        return QStringLiteral("sut");
    }
    if (head.size() >= 4 && head[0] == 'P' && head[1] == 'K'
        && (head[2] == 3 || head[2] == 5 || head[2] == 7)) {
        if (head.contains("x-krita-resourcebundle")) {
            return QStringLiteral("bundle");
        }
        return QStringLiteral("zip");
    }
    return QString();
}

// Garante que o arquivo no cache tenha a extensão coerente com seu formato real,
// pois o Krita (KisStorageModel / importResourceFile) valida a extensão do caminho.
QString ensureExtensionForImport(const QString &path, const QString &expectedExt)
{
    const QFileInfo info(path);
    if (expectedExt.isEmpty() || info.suffix().compare(expectedExt, Qt::CaseInsensitive) == 0) {
        return path;
    }
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation));
    dir.mkpath(QStringLiteral("imports"));
    const QString base = info.completeBaseName().isEmpty() ? QStringLiteral("pincel") : info.completeBaseName();
    const QString dst = dir.filePath(QStringLiteral("imports/") + base + QLatin1Char('.') + expectedExt);
    if (QFileInfo(dst).absoluteFilePath() != info.absoluteFilePath()) {
        QFile::remove(dst);
        if (QFile::copy(path, dst)) return dst;
    }
    return path;
}

// Instala um pincel ou pacote sem abrir caixa de mensagem nenhuma (as caixas nativas
// saem quebradas no Android). Quem chama mostra o resultado no próprio botão ou num aviso.
bool importBrushFileQuietly(QWidget *parent, const QString &path, QString *message)
{
    const QFileInfo origInfo(path);
    QString ext = detectBrushFormatByContent(path);
    if (ext.isEmpty()) ext = origInfo.suffix().toLower();
    const QString workPath = ensureExtensionForImport(path, ext);
    const QFileInfo info(workPath);

    QString msg;
    bool ok = false;
    if (ext == QLatin1String("zip")) {
        ok = NanquimSutImport::importZipArchive(parent, workPath, &msg);
    } else if (ext == QLatin1String("sut")) {
        ok = NanquimSutImport::importFile(parent, workPath, &msg);
    } else if (ext == QLatin1String("kpp")) {
        KoResourceSP res = KisResourceUserOperations::importResourceFileWithUserInput(
                    parent, QString(), ResourceType::PaintOpPresets, workPath);
        ok = !res.isNull();
        if (ok && res->resourceId() >= 0) {
            KisTagModel tagModel(ResourceType::PaintOpPresets);
            KisTagSP tag = tagModel.tagForUrl(QStringLiteral("Nanquim"));
            if (!tag) tag = tagModel.addTag(QStringLiteral("Nanquim"), false, QVector<KoResourceSP>());
            if (tag) {
                KisTagResourceModel tagged(ResourceType::PaintOpPresets);
                tagged.tagResources(tag, QVector<int>() << res->resourceId());
            }
        }
        msg = ok ? i18n("Pincel importado: %1", res->name()) : i18n("Não consegui importar %1.", info.fileName());
    } else if (ext == QLatin1String("bundle")) {
        // 1) Tenta importar nativamente como storage .bundle do Krita (se ainda não instalado)
        bool alreadyStored = false;
        KisStorageModel *storages = KisStorageModel::instance();
        for (int r = 0; r < storages->rowCount(); ++r) {
            const QString location = storages->index(r, KisStorageModel::Location).data().toString();
            if (QFileInfo(location).fileName().compare(info.fileName(), Qt::CaseInsensitive) == 0) {
                alreadyStored = true;
                break;
            }
        }
        bool nativeOk = false;
        if (!alreadyStored) {
            nativeOk = storages->importStorage(workPath, KisStorageModel::None);
        }
        const int syncedNow = syncImportedBundleBrushes();

        // 2) Se o storage nativo falhou, já existia (reinstalação), ou não expôs nenhum pincel novo
        //    no banco do Krita, extrai diretamente as pontas (brushes/), texturas (patterns/) e
        //    presets (.kpp) do .bundle — funciona com qualquer .bundle de Krita 4/5 ou da comunidade!
        if (!nativeOk || syncedNow == 0) {
            QString zipMsg;
            if (NanquimSutImport::importZipArchive(parent, workPath, &zipMsg)) {
                ok = true;
                msg = zipMsg;
            } else {
                ok = nativeOk || alreadyStored;
                msg = ok ? i18n("Pacote importado: %1", info.completeBaseName())
                         : i18n("Não consegui importar o pacote %1.", info.fileName());
            }
        } else {
            ok = true;
            msg = i18n("Pacote importado: %1 (%2 pincéis)", info.completeBaseName(), syncedNow);
        }
    } else {
        msg = i18n("%1 não é um pincel que o Nanquim abre (.kpp, .bundle, .sut ou .zip).", origInfo.fileName());
    }
    syncImportedBundleBrushes();
    KisUsageLogger::log(QStringLiteral("[Nanquim] importação silenciosa %1 (tipo=%2): %3")
                        .arg(origInfo.fileName(), ext, ok ? QStringLiteral("ok") : QStringLiteral("falhou")));
    if (message) *message = msg;
    return ok;
}

QVector<BrushItem> importedBrushItems()
{
    syncImportedBundleBrushes();
    QVector<BrushItem> items;
    KisTagModel tagModel(ResourceType::PaintOpPresets);
    KisTagSP tag = tagModel.tagForUrl(QStringLiteral("Nanquim"));
    if (!tag) return items;

    QSet<int> taggedIds;
    {
        KisTagResourceModel tagged(ResourceType::PaintOpPresets);
        tagged.setTagsFilter(QVector<int>() << tag->id());
        for (int row = 0; row < tagged.rowCount(); ++row) {
            const int id = tagged.index(row, KisAbstractResourceModel::Id).data().toInt();
            if (id >= 0) taggedIds.insert(id);
        }
    }
    if (taggedIds.isEmpty()) return items;

    QSet<int> bundleStorages;
    KisStorageModel *storages = KisStorageModel::instance();
    for (int r = 0; r < storages->rowCount(); ++r) {
        const QString loc = storages->index(r, KisStorageModel::Location).data().toString();
        if (loc.endsWith(QLatin1String(".bundle"), Qt::CaseInsensitive)) {
            bundleStorages.insert(storages->index(r, KisStorageModel::Id).data().toInt());
        }
    }

    // só id e nome agora; cada preset é lido sob demanda quando a linha aparece (como em allBrushItems)
    // pincéis .sut e soltos vêm no topo (mais recentes primeiro), antes dos pacotes .bundle
    QVector<BrushItem> sutItems;
    QVector<BrushItem> looseItems;
    QVector<BrushItem> bundleItems;
    KisResourceModel *all = allPresetsModel();
    for (int row = 0; row < all->rowCount(); ++row) {
        const int id = all->index(row, KisAbstractResourceModel::Id).data().toInt();
        if (!taggedIds.contains(id)) continue;
        const QString filename = all->index(row, KisAbstractResourceModel::Filename).data().toString();
        if (isBundledNanquimFile(filename)) continue;
        BrushItem item;
        item.id = id;
        item.name = all->index(row, KisAbstractResourceModel::Name).data().toString().replace(QLatin1Char('_'), QLatin1Char(' '));
        item.shortName = item.name;
        item.weight = -1;   // ainda não lido
        if (filename.startsWith(QLatin1String("sut_"), Qt::CaseInsensitive)) {
            sutItems << item;
        } else if (!bundleStorages.contains(all->index(row, KisAbstractResourceModel::StorageId).data().toInt())) {
            looseItems << item;
        } else {
            bundleItems << item;
        }
    }
    auto newestFirst = [](const BrushItem &a, const BrushItem &b) { return a.id > b.id; };
    std::stable_sort(sutItems.begin(), sutItems.end(), newestFirst);
    std::stable_sort(looseItems.begin(), looseItems.end(), newestFirst);
    items.reserve(sutItems.size() + looseItems.size() + bundleItems.size());
    items << sutItems << looseItems << bundleItems;
    return items;
}

// todos os pincéis do Krita: só nome e id; o resto é lido quando a linha aparece
QVector<BrushItem> allBrushItems()
{
    QVector<BrushItem> items;
    KisResourceModel *model = allPresetsModel();
    items.reserve(model->rowCount());
    for (int row = 0; row < model->rowCount(); ++row) {
        BrushItem item;
        item.id = model->index(row, KisAbstractResourceModel::Id).data().toInt();
        item.name = model->index(row, KisAbstractResourceModel::Name).data().toString().replace(QLatin1Char('_'), QLatin1Char(' '));
        item.shortName = item.name;
        item.weight = -1;   // ainda não lido
        items << item;
    }
    return items;
}

// traço de amostra, desenhado na hora (sem renderizar o pincel de verdade)
void paintStrokeSample(QPainter &g, const QRectF &r, StrokeStyle style, qreal weight,
                       const QColor &inkColor = NanquimTheme::palette().text)
{
    g.save();
    g.setRenderHint(QPainter::Antialiasing);
    const int n = 64;
    auto at = [&r](qreal t) {
        return QPointF(r.left() + t * r.width(),
                       r.center().y() + std::sin(t * 2.0 * M_PI + 2.4) * r.height() * 0.26);
    };
    auto normal = [&at](qreal t) {
        const QPointF a = at(qMax(0.0, t - 0.01)), b = at(qMin(1.0, t + 0.01));
        QPointF d = b - a;
        const qreal len = std::hypot(d.x(), d.y());
        return len > 0 ? QPointF(-d.y() / len, d.x() / len) : QPointF(0, 1);
    };
    const qreal maxW = qMax<qreal>(1.4, r.height() * (0.06 + 0.34 * weight));
    QColor ink = inkColor;

    auto taperedPath = [&](qreal widthScale, qreal minPart, qreal offset) {
        QPolygonF left, right;
        for (int i = 0; i <= n; ++i) {
            const qreal t = qreal(i) / n;
            const qreal w = maxW * widthScale * (minPart + (1.0 - minPart) * std::pow(std::sin(M_PI * t), 0.7)) / 2.0;
            const QPointF c = at(t) + normal(t) * offset;
            left << c + normal(t) * w;
            right.prepend(c - normal(t) * w);
        }
        QPolygonF outline = left;
        outline += right;
        QPainterPath path;
        path.addPolygon(outline);
        path.closeSubpath();
        return path;
    };
    QPainterPath line;
    line.moveTo(at(0));
    for (int i = 1; i <= n; ++i) line.lineTo(at(qreal(i) / n));

    switch (style) {
    case StrokePressure:
    case StrokeThick:
        g.fillPath(taperedPath(1.0, 0.08, 0), ink);
        break;
    case StrokeFine:
        g.fillPath(taperedPath(1.0, 0.45, 0), ink);
        break;
    case StrokeTexture: {
        // pena seca: fios paralelos que falham no fim
        const qreal off[] = {-0.3, 0.0, 0.3};
        for (int k = 0; k < 3; ++k) {
            QColor c = ink;
            c.setAlpha(k == 1 ? 235 : 150);
            g.fillPath(taperedPath(0.45, 0.1, off[k] * maxW), c);
        }
        break;
    }
    case StrokePencil: {
        QRandomGenerator rnd(7);
        QColor c(198, 193, 182);
        for (int i = 0; i < n; ++i) {
            const qreal t = qreal(i) / n;
            c.setAlpha(110 + rnd.bounded(110));
            g.setPen(QPen(c, maxW * (0.55 + 0.35 * std::sin(M_PI * t)), Qt::SolidLine, Qt::RoundCap));
            g.drawLine(at(t), at(t + 1.0 / n));
        }
        break;
    }
    case StrokeFlat:
        g.setPen(QPen(ink, maxW, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.drawPath(line);
        break;
    case StrokeSoft:
        for (int k = 5; k >= 1; --k) {
            QColor c = ink;
            c.setAlpha(26 + (5 - k) * 12);
            g.setPen(QPen(c, maxW * (0.35 + 0.18 * k), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            g.drawPath(line);
        }
        break;
    case StrokeBlend:
        for (int i = 0; i < n; ++i) {
            const qreal t = qreal(i) / n;
            QColor c = ink;
            c.setAlpha(int(230 * (1.0 - t) + 25));
            g.setPen(QPen(c, maxW * (1.0 - 0.3 * t), Qt::SolidLine, Qt::RoundCap));
            g.drawLine(at(t), at(t + 1.0 / n));
        }
        break;
    case StrokeDots: {
        g.setPen(Qt::NoPen);
        g.setBrush(ink);
        const int dots = 22;
        for (int i = 0; i <= dots; ++i) {
            const qreal t = qreal(i) / dots;
            const qreal rad = maxW * 0.32 * (0.25 + 0.75 * std::sin(M_PI * t));
            g.drawEllipse(at(t), rad, rad);
        }
        break;
    }
    case StrokeEraser: {
        QColor c(145, 140, 130);
        g.setPen(QPen(c, 1.3));
        g.setBrush(Qt::NoBrush);
        g.drawPath(taperedPath(1.0, 0.5, 0));
        break;
    }
    }
    g.restore();
}


enum BrushRoles {
    BrushIdRole = Qt::UserRole + 40,
    BrushNameRole,
    BrushShortRole,
    BrushSubtitleRole,
    BrushStyleRole,
    BrushWeightRole,
    BrushFavoriteRole,
    BrushRemovableRole,
};

const int BRUSH_MORE_ID = -2;   // quadradinho "+ Pincéis" no fim da coluna

// Favoritos: a mesma etiqueta da paleta rápida do Krita (clique com o botão direito na tela)
KisTagSP favoritesTag()
{
    const QString url = KisConfig(true).readEntry<QString>("favoritePresetsTag", QStringLiteral("★ My Favorites"));
    KisTagModel tagModel(ResourceType::PaintOpPresets);
    KisTagSP tag = tagModel.tagForUrl(url);
    if (!tag && url != QStringLiteral("★ My Favorites")) tag = tagModel.tagForUrl(QStringLiteral("★ My Favorites"));
    if (!tag) tag = tagModel.addTag(QStringLiteral("★ My Favorites"), false, QVector<KoResourceSP>());
    return tag;
}

QVector<KisPaintOpPresetSP> favoritePresets()
{
    QVector<KisPaintOpPresetSP> out;
    KisTagSP tag = favoritesTag();
    if (!tag) return out;
    KisTagResourceModel model(ResourceType::PaintOpPresets);
    model.setTagsFilter(QVector<int>() << tag->id());
    for (int row = 0; row < model.rowCount(); ++row) {
        KisPaintOpPresetSP preset = model.resourceForIndex(model.index(row, 0)).dynamicCast<KisPaintOpPreset>();
        if (preset) out << preset;
    }
    return out;
}

QSet<int> s_favoriteIds;

void refreshFavoriteIds()
{
    s_favoriteIds.clear();
    KisTagSP tag = favoritesTag();
    if (!tag) return;
    KisTagResourceModel model(ResourceType::PaintOpPresets);
    model.setTagsFilter(QVector<int>() << tag->id());
    for (int row = 0; row < model.rowCount(); ++row) {
        const int id = model.index(row, KisAbstractResourceModel::Id).data().toInt();
        if (id >= 0) s_favoriteIds.insert(id);
    }
}

void notifyFavoritesChanged(KisMainWindow *mw)
{
    refreshFavoriteIds();
    KisViewManager *vm = mw->viewManager();
    if (vm && vm->paintOpBox() && vm->paintOpBox()->favoriteResourcesManager()) {
        vm->paintOpBox()->favoriteResourcesManager()->updateFavoritePresets();
    }
    if (QTimer *t = mw->findChild<QTimer*>(QStringLiteral("nanquimBrushDockReload"))) t->start();
    markBrushPanelDirty(mw);
    refreshStudioBrushes(mw);
}

void setFavorite(KisMainWindow *mw, int id, bool on)
{
    KisTagSP tag = favoritesTag();
    if (!tag || id < 0) return;
    KisTagResourceModel model(ResourceType::PaintOpPresets);
    if (on) model.tagResources(tag, QVector<int>() << id);
    else model.untagResources(tag, QVector<int>() << id);
    notifyFavoritesChanged(mw);
}

int s_currentBrushId = -1;
QString s_currentBrushName;
void syncCurrentBrush(KisMainWindow *mw);

bool removeImportedBrushesById(KisMainWindow *mw, const QVector<int> &ids)
{
    if (ids.isEmpty()) return false;
    KisTagModel tagModel(ResourceType::PaintOpPresets);
    if (KisTagSP nqTag = tagModel.tagForUrl(QStringLiteral("Nanquim"))) {
        KisTagResourceModel m(ResourceType::PaintOpPresets);
        m.untagResources(nqTag, ids);
    }
    if (KisTagSP favTag = favoritesTag()) {
        KisTagResourceModel m(ResourceType::PaintOpPresets);
        m.untagResources(favTag, ids);
    }
    QSet<int> idSet;
    for (int id : ids) idSet.insert(id);
    KisResourceModel *resModel = allPresetsModel();
    bool anyRemoved = false;
    for (int row = resModel->rowCount() - 1; row >= 0; --row) {
        const QModelIndex idx = resModel->index(row, KisAbstractResourceModel::Id);
        if (idSet.contains(idx.data().toInt())) {
            if (resModel->setResourceInactive(idx)) anyRemoved = true;
        }
    }
    if (mw && idSet.contains(s_currentBrushId)) {
        const QVector<BrushItem> fallback = nanquimBrushItems(QStringLiteral("Tinta"), false);
        KisViewManager *vm = mw->viewManager();
        if (!fallback.isEmpty() && fallback.first().preset && vm && vm->canvasResourceProvider()) {
            vm->canvasResourceProvider()->setPaintOpPreset(fallback.first().preset);
        }
    }
    if (mw) {
        syncCurrentBrush(mw);
        notifyFavoritesChanged(mw);
    }
    return anyRemoved;
}

bool isCurrentBrush(const QModelIndex &index)
{
    const int id = index.data(BrushIdRole).toInt();
    if (id >= 0 && id == s_currentBrushId) return true;
    return s_currentBrushId < 0 && !s_currentBrushName.isEmpty()
            && index.data(BrushNameRole).toString() == s_currentBrushName;
}

void resolveLazyBrush(const QModelIndex &index)
{
    if (index.data(BrushWeightRole).toReal() >= 0) return;
    QAbstractItemModel *model = const_cast<QAbstractItemModel*>(index.model());
    KisPaintOpPresetSP preset = presetForId(index.data(BrushIdRole).toInt());
    const qreal w = weightForPreset(preset);
    model->setData(index, w, BrushWeightRole);
    const int sizePx = qRound(preset && preset->settings() ? preset->settings()->paintOpSize() : 0);
    if (index.data(BrushRemovableRole).toBool()) {
        model->setData(index, QStringLiteral("Importado · %1 px").arg(sizePx), BrushSubtitleRole);
    } else {
        const QString engine = preset && preset->settings() ? preset->paintOp().name() : QString();
        model->setData(index, preset ? QStringLiteral("%1 · %2 px").arg(engine.isEmpty() ? QStringLiteral("Krita") : engine)
                                             .arg(sizePx)
                                     : QStringLiteral("Krita"),
                       BrushSubtitleRole);
    }
}


// a arte do pincel (a miniatura que vem dentro do preset), a mesma que o Krita
// mostra no seletor de presets. Guardada já em quadrado e no dobro do tamanho.
QImage brushThumb(const KisPaintOpPresetSP &preset)
{
    static QHash<int, QImage> s_cache;
    if (!preset) return QImage();
    const int id = preset->resourceId();
    const auto it = s_cache.constFind(id);
    if (it != s_cache.constEnd()) return it.value();
    QImage img = preset->image();
    if (!img.isNull()) {
        const int side = qMin(img.width(), img.height());
        img = img.copy((img.width() - side) / 2, (img.height() - side) / 2, side, side)
                  .scaled(128, 128, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                  .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }
    // teto: ~96 miniaturas de 128 px (~3 MB); com pacotes grandes, a memória
    // não cresce sem limite (e o primeiro a entrar é o primeiro a sair)
    if (s_cache.size() >= 96) s_cache.clear();
    s_cache.insert(id, img);
    return img;
}

void paintBrushThumb(QPainter &g, const QRectF &r, const QModelIndex &index)
{
    g.save();
    g.setRenderHint(QPainter::Antialiasing);
    g.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath shape;
    shape.addRoundedRect(r, 10, 10);
    g.setClipPath(shape);
    g.fillPath(shape, QColor(0xce, 0xce, 0xce));   // o cinza dos ícones do Krita
    const QImage img = brushThumb(presetForId(index.data(BrushIdRole).toInt()));
    if (!img.isNull()) {
        g.drawImage(r, img);
    } else {
        // preset sem arte: a onda desenhada segura o lugar
        paintStrokeSample(g, r.adjusted(5, 8, -5, -8), StrokeStyle(index.data(BrushStyleRole).toInt()),
                          qMax<qreal>(0.12, index.data(BrushWeightRole).toReal()), NanquimTheme::palette().surface2);
    }
    g.restore();
}
