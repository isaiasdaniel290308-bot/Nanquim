/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Catálogo da Comunidade (patch 0122): lê um JSON curado hospedado no GitHub
// do Nanquim (com cache local e catálogo inicial embutido), permite filtrar,
// baixar e instalar pacotes .bundle / .kpp / .sut em 1 toque ou por link direto.
// ---------------------------------------------------------------------------
struct CommunityCatalogItem
{
    QString id;
    QString name;
    QString author;
    QString category;
    QString format;
    QString license;
    QString description;
    QStringList tags;
    QString downloadUrl;
    QString pageUrl;
    QString previewUrl;
};

QString defaultCommunityCatalogUrl()
{
    return QStringLiteral("https://raw.githubusercontent.com/isaiasdaniel290308-bot/Nanquim/main/catalogo-comunidade.json");
}

QString communityCatalogCachePath()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(base);
    return base + QStringLiteral("/nanquim-catalogo-cache.json");
}

QString communityDownloadsDir()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
            + QStringLiteral("/nanquim-downloads");
    QDir().mkpath(dir);
    return dir;
}

QVector<CommunityCatalogItem> builtinCommunityCatalog()
{
    return {
        {
            QStringLiteral("portal-krita-artists-brushes"),
            i18n("Krita-Artists · Pincéis e Pacotes"),
            i18n("Comunidade Krita"),
            QStringLiteral("Portais"),
            QStringLiteral("Portal"),
            QStringLiteral("Livre / CC"),
            i18n("Acervo oficial da comunidade com pacotes .bundle e .kpp de nanquim, lápis, pintura e mangá. Baixe ou copie o link direto do arquivo para instalar aqui."),
            {QStringLiteral("bundle"), QStringLiteral("kpp"), QStringLiteral("comunidade"), QStringLiteral("pincéis")},
            QString(),
            QStringLiteral("https://krita-artists.org/c/resources/brushes-and-bundles/32")
        },
        {
            QStringLiteral("portal-krita-artists-manga"),
            i18n("Krita-Artists · Mangá e Nanquim"),
            i18n("Comunidade Krita"),
            QStringLiteral("Nanquim"),
            QStringLiteral("Portal"),
            QStringLiteral("Livre / CC"),
            i18n("Busca direta de bicos-de-pena, g-pen, pincéis de nanquim texturizados e kits de quadrinhos feitos pela comunidade."),
            {QStringLiteral("mangá"), QStringLiteral("nanquim"), QStringLiteral("g-pen"), QStringLiteral("ink")},
            QString(),
            QStringLiteral("https://krita-artists.org/search?q=manga%20%23resources%3Abrushes-and-bundles")
        },
        {
            QStringLiteral("portal-krita-artists-pencils"),
            i18n("Krita-Artists · Lápis Texturizados"),
            i18n("Comunidade Krita"),
            QStringLiteral("Lápis"),
            QStringLiteral("Portal"),
            QStringLiteral("Livre / CC"),
            i18n("Lápis grafite, carvão e rascunho com textura orgânica de papel para esboços e arte-final."),
            {QStringLiteral("lápis"), QStringLiteral("grafite"), QStringLiteral("textura"), QStringLiteral("rascunho")},
            QString(),
            QStringLiteral("https://krita-artists.org/search?q=pencil%20%23resources%3Abrushes-and-bundles")
        },
        {
            QStringLiteral("portal-krita-artists-screentones"),
            i18n("Krita-Artists · Retículas e Padrões"),
            i18n("Comunidade Krita"),
            QStringLiteral("Retícula"),
            QStringLiteral("Portal"),
            QStringLiteral("Livre / CC"),
            i18n("Retículas de mangá, hachuras e texturas de papel prontas para importar no Nanquim."),
            {QStringLiteral("retícula"), QStringLiteral("screentone"), QStringLiteral("hachura"), QStringLiteral("padrões")},
            QString(),
            QStringLiteral("https://krita-artists.org/search?q=screentone%20%23resources")
        },
        {
            QStringLiteral("portal-krita-docs-resources"),
            i18n("Página Oficial de Recursos do Krita"),
            QStringLiteral("KDE / Krita"),
            QStringLiteral("Portais"),
            QStringLiteral("Portal"),
            QStringLiteral("GPL / CC0"),
            i18n("Lista curada pela equipe do Krita com os pacotes clássicos de pintura, tinta e quadrinhos mais testados."),
            {QStringLiteral("oficial"), QStringLiteral("kde"), QStringLiteral("bundle"), QStringLiteral("pintura")},
            QString(),
            QStringLiteral("https://docs.krita.org/en/resources_page.html")
        }
    };
}

QVector<CommunityCatalogItem> parseCommunityCatalogJson(const QByteArray &raw, bool *okOut = nullptr)
{
    QVector<CommunityCatalogItem> items;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
    if (err.error != QJsonParseError::NoError) {
        if (okOut) *okOut = false;
        return items;
    }
    QJsonArray arr;
    if (doc.isObject()) arr = doc.object().value(QStringLiteral("items")).toArray();
    else if (doc.isArray()) arr = doc.array();

    for (const QJsonValue &val : arr) {
        if (!val.isObject()) continue;
        const QJsonObject o = val.toObject();
        CommunityCatalogItem it;
        it.id = o.value(QStringLiteral("id")).toString().trimmed();
        it.name = o.value(QStringLiteral("name")).toString().trimmed();
        if (it.name.isEmpty()) continue;
        if (it.id.isEmpty()) it.id = it.name.toLower().replace(QLatin1Char(' '), QLatin1Char('-'));
        it.author = o.value(QStringLiteral("author")).toString().trimmed();
        it.category = o.value(QStringLiteral("category")).toString().trimmed();
        if (it.category.isEmpty()) it.category = QStringLiteral("Nanquim");
        it.format = o.value(QStringLiteral("format")).toString().trimmed();
        it.license = o.value(QStringLiteral("license")).toString().trimmed();
        it.description = o.value(QStringLiteral("description")).toString().trimmed();
        it.downloadUrl = o.value(QStringLiteral("download_url")).toString().trimmed();
        it.pageUrl = o.value(QStringLiteral("page_url")).toString().trimmed();
        it.previewUrl = o.value(QStringLiteral("preview_url")).toString().trimmed();
        const QJsonArray tagsArr = o.value(QStringLiteral("tags")).toArray();
        for (const QJsonValue &tv : tagsArr) {
            const QString s = tv.toString().trimmed();
            if (!s.isEmpty()) it.tags << s;
        }
        if (it.format.isEmpty()) {
            if (!it.downloadUrl.isEmpty()) {
                const QString ext = QFileInfo(QUrl(it.downloadUrl).path()).suffix().toLower();
                it.format = ext.isEmpty() ? QStringLiteral(".bundle") : (QLatin1Char('.') + ext);
            } else {
                it.format = QStringLiteral("Portal");
            }
        }
        items << it;
    }
    if (okOut) *okOut = !items.isEmpty();
    return items;
}

QString resolveCatalogDownloadName(const QNetworkReply *reply, const QByteArray &data,
                                   const QString &fallbackBase, const QString &fallbackFormat)
{
    QString name;
    if (reply) {
        const QString cd = QString::fromUtf8(reply->rawHeader("Content-Disposition"));
        if (!cd.isEmpty()) {
            const QRegularExpression re(QStringLiteral("filename\\s*=\\s*\"?([^\";\\r\\n]+)\"?"),
                                        QRegularExpression::CaseInsensitiveOption);
            const QRegularExpressionMatch m = re.match(cd);
            if (m.hasMatch()) name = QFileInfo(m.captured(1).trimmed()).fileName();
        }
        if (name.isEmpty()) {
            name = QFileInfo(reply->url().path()).fileName();
        }
    }
    name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]")), QStringLiteral("_"));
    if (name.isEmpty() || name == QStringLiteral("_")) {
        name = fallbackBase.isEmpty() ? QStringLiteral("pacote_comunidade") : fallbackBase;
        name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]")), QStringLiteral("_"));
    }

    // pacote do Krita publicado como .zip (ex.: Deevad): o conteúdo manda, vira .bundle
    if (name.toLower().endsWith(QLatin1String(".zip")) && data.startsWith("PK\x03\x04")
            && data.left(512).contains("x-krita-resourcebundle")) {
        name = name.left(name.size() - 4) + QStringLiteral(".bundle");
    }
    const QString lower = name.toLower();
    const bool hasKnownExt = lower.endsWith(QLatin1String(".bundle"))
            || lower.endsWith(QLatin1String(".kpp"))
            || lower.endsWith(QLatin1String(".sut"))
            || lower.endsWith(QLatin1String(".zip"));
    if (!hasKnownExt) {
        QString ext;
        if (data.size() >= 16 && data.startsWith("SQLite format 3")) ext = QStringLiteral(".sut");
        else if (data.size() >= 8 && data.startsWith("\x89PNG")) ext = QStringLiteral(".kpp");
        else if (data.size() >= 4 && data.startsWith("PK\x03\x04")) {
            ext = data.left(256).contains("x-krita-resourcebundle") ? QStringLiteral(".bundle") : QStringLiteral(".zip");
        } else {
            const QString f = fallbackFormat.toLower().trimmed();
            if (f.contains(QLatin1String("sut"))) ext = QStringLiteral(".sut");
            else if (f.contains(QLatin1String("kpp"))) ext = QStringLiteral(".kpp");
            else if (f.contains(QLatin1String("zip"))) ext = QStringLiteral(".zip");
            else ext = QStringLiteral(".bundle");
        }
        name += ext;
    }
    return name;
}

// Links de serviços conhecidos viram link de download direto
// (Dropbox dl=0 -> dl=1, Google Drive "view" -> download, GitHub "blob" -> "raw").
QUrl normalizeCatalogDownloadUrl(const QUrl &in)
{
    QUrl url = in;
    const QString host = url.host().toLower();
    if (host.endsWith(QLatin1String("dropbox.com"))) {
        QUrlQuery q(url);
        q.removeAllQueryItems(QStringLiteral("dl"));
        q.addQueryItem(QStringLiteral("dl"), QStringLiteral("1"));
        url.setQuery(q);
    } else if (host == QLatin1String("drive.google.com")) {
        const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("/file/d/([A-Za-z0-9_-]+)")).match(url.path());
        const QString id = m.hasMatch() ? m.captured(1) : QUrlQuery(url).queryItemValue(QStringLiteral("id"));
        if (!id.isEmpty()) {
            url = QUrl(QStringLiteral("https://drive.usercontent.google.com/download?id=%1&export=download&confirm=t").arg(id));
        }
    } else if (host == QLatin1String("github.com") && url.path().contains(QLatin1String("/blob/"))) {
        QString path = url.path();
        path.replace(QLatin1String("/blob/"), QLatin1String("/raw/"));
        url.setPath(path);
    }
    return url;
}

// O arquivo baixado é mesmo um pacote? (.bundle/.zip = PK, .kpp = PNG, .sut = SQLite)
bool looksLikeBrushPayload(const QByteArray &data)
{
    return data.startsWith("PK\x03\x04") || data.startsWith("\x89PNG") || data.startsWith("SQLite format 3");
}

// Miniatura com cantos arredondados, cortada para preencher o tamanho
QPixmap catalogPreviewPixmap(const QImage &img, const QSize &size, qreal dpr)
{
    const QSize px = size * dpr;
    QImage scaled = img.scaled(px, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    scaled = scaled.copy((scaled.width() - px.width()) / 2, (scaled.height() - px.height()) / 2, px.width(), px.height());
    QPixmap out(px);
    out.fill(Qt::transparent);
    QPainter g(&out);
    g.setRenderHint(QPainter::Antialiasing);
    g.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addRoundedRect(QRectF(QPointF(0, 0), QSizeF(px)), 10 * dpr, 10 * dpr);
    g.setClipPath(clip);
    g.drawImage(0, 0, scaled);
    g.end();
    out.setDevicePixelRatio(dpr);
    return out;
}

QString catalogPreviewCacheFile(const QString &url)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
            + QStringLiteral("/nanquim-catalogo-previas");
    QDir().mkpath(dir);
    return dir + QLatin1Char('/')
            + QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Md5).toHex())
            + QStringLiteral(".jpg");
}

bool looksLikeHtmlResponse(const QNetworkReply *reply, const QByteArray &data)
{
    if (reply) {
        const QString ct = reply->header(QNetworkRequest::ContentTypeHeader).toString().toLower();
        if (ct.contains(QLatin1String("text/html"))) return true;
    }
    const QByteArray head = data.left(256).trimmed().toLower();
    return head.startsWith("<!doctype html") || head.startsWith("<html");
}

// Quando o usuário cola uma página HTML (ex.: tópico do Krita-Artists ou site de artista),
// procura no HTML o primeiro link direto de .bundle, .kpp, .sut, .zip ou anexo Discourse.
QString extractDownloadUrlFromHtml(const QByteArray &htmlBytes, const QUrl &baseUrl)
{
    const QString text = QString::fromUtf8(htmlBytes);
    const QRegularExpression anchorRe(
                QStringLiteral("<a\\b([^>]*)>(.*?)</a>"),
                QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpression hrefRe(
                QStringLiteral("href\\s*=\\s*[\"']([^\"']+)[\"']"),
                QRegularExpression::CaseInsensitiveOption);
    const QRegularExpression extRe(
                QStringLiteral("\\.(bundle|kpp|sut|zip)(?:$|[?#\\s\"')\\]])"),
                QRegularExpression::CaseInsensitiveOption);

    auto scoreExt = [](const QString &ext) {
        const QString e = ext.toLower();
        if (e == QLatin1String("bundle")) return 0;
        if (e == QLatin1String("kpp")) return 1;
        if (e == QLatin1String("sut")) return 2;
        return 3;
    };

    int bestScore = 999;
    QString bestUrl;
    QRegularExpressionMatchIterator it = anchorRe.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QString attrs = m.captured(1);
        const QString inner = m.captured(2);
        const QRegularExpressionMatch hm = hrefRe.match(attrs);
        if (!hm.hasMatch()) continue;

        QString rawHref = hm.captured(1).trimmed();
        rawHref.replace(QLatin1String("&amp;"), QLatin1String("&"));
        const QUrl resolved = baseUrl.resolved(QUrl(rawHref));
        if (!resolved.isValid()) continue;
        if (resolved.scheme() != QLatin1String("https") && resolved.scheme() != QLatin1String("http")) continue;

        const bool isAttachment = attrs.contains(QLatin1String("attachment"), Qt::CaseInsensitive)
                || resolved.path().contains(QLatin1String("/uploads/short-url/"), Qt::CaseInsensitive)
                || resolved.path().contains(QLatin1String("/uploads/default/original/"), Qt::CaseInsensitive);
        const QRegularExpressionMatch emUrl = extRe.match(resolved.path());
        const QRegularExpressionMatch emInner = extRe.match(inner);
        if (!emUrl.hasMatch() && !emInner.hasMatch()) continue;

        const QString ext = emUrl.hasMatch() ? emUrl.captured(1) : emInner.captured(1);
        const int score = scoreExt(ext) + (isAttachment ? 0 : 10);
        if (score < bestScore) {
            bestScore = score;
            bestUrl = resolved.toString();
        }
    }
    return bestUrl;
}

// ---------------------------------------------------------------------------
// Baixa e instala um item do catálogo. Usado pela aba Comunidade da tela inicial.
// onProgress recebe 0..100; onDone recebe se deu certo e o texto para o usuário.
// ---------------------------------------------------------------------------
void installCatalogItem(KisMainWindow *mw, QNetworkAccessManager *net, QObject *ctx,
                        const QString &urlStr, const QString &itemId, const QString &displayName,
                        const QString &formatHint, const std::function<void(int)> &onProgress,
                        const std::function<void(bool, const QString &)> &onDone, int depth = 0)
{
    const QUrl url = QUrl::fromUserInput(urlStr.trimmed());
    if (!url.isValid() || (url.scheme() != QLatin1String("https") && url.scheme() != QLatin1String("http"))) {
        onDone(false, i18n("Link inválido para download."));
        return;
    }
    QNetworkRequest req(normalizeCatalogDownloadUrl(url));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);
    req.setMaximumRedirectsAllowed(10);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("Mozilla/5.0 (Linux; Android 16; Tablet) AppleWebKit/537.36 (KHTML, like Gecko) Nanquim/1.0"));
    req.setRawHeader("Accept", "application/octet-stream,application/zip,*/*;q=0.8");
    QNetworkReply *reply = net->get(req);
    QObject::connect(reply, &QNetworkReply::redirected, reply, &QNetworkReply::redirectAllowed);
    QObject::connect(reply, &QNetworkReply::downloadProgress, ctx, [onProgress](qint64 got, qint64 tot) {
        if (tot > 0) onProgress(qBound(0, int((got * 100) / tot), 99));
    });
    QPointer<KisMainWindow> mwGuard(mw);
    QPointer<QNetworkAccessManager> netGuard(net);
    QPointer<QObject> ctxGuard(ctx);
    QObject::connect(reply, &QNetworkReply::finished, ctx, [=]() {
        const auto netErr = reply->error();
        const QString errMsg = reply->errorString();
        const QUrl finalUrl = reply->url();
        const QByteArray payload = (netErr == QNetworkReply::NoError) ? reply->readAll() : QByteArray();
        const bool isHtml = (netErr == QNetworkReply::NoError) && looksLikeHtmlResponse(reply, payload);
        const QString fileName = resolveCatalogDownloadName(reply, payload, itemId, formatHint);
        reply->deleteLater();

        if (netErr != QNetworkReply::NoError) {
            onDone(false, i18n("Falha ao baixar: %1", errMsg));
            return;
        }
        if (isHtml && depth == 0 && netGuard && ctxGuard) {
            const QString found = extractDownloadUrlFromHtml(payload, finalUrl);
            if (!found.isEmpty() && found != finalUrl.toString()) {
                installCatalogItem(mwGuard, netGuard, ctxGuard, found, itemId, displayName, formatHint,
                                   onProgress, onDone, 1);
                return;
            }
        }
        if (payload.isEmpty() || isHtml) {
            onDone(false, i18n("O site mostrou uma página em vez do arquivo (ele pode pedir login). Use \"Ver no site\"."));
            return;
        }
        if (!looksLikeBrushPayload(payload)) {
            onDone(false, i18n("O arquivo baixado não é um pacote de pincel."));
            return;
        }
        const QString outPath = communityDownloadsDir() + QLatin1Char('/') + fileName;
        QFile f(outPath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            onDone(false, i18n("Não foi possível salvar o arquivo no tablet."));
            return;
        }
        f.write(payload);
        f.close();
        if (!mwGuard) return;
        QString importMsg;
        if (!importBrushFileQuietly(mwGuard, outPath, &importMsg)) {
            onDone(false, importMsg.isEmpty() ? i18n("O Nanquim não reconheceu \"%1\" como pacote de pincel.", fileName)
                                              : importMsg);
            return;
        }
        markBrushPanelDirty(mwGuard);
        refreshFavoriteIds();
        refreshStudioBrushes(mwGuard);
        if (!itemId.isEmpty()) {
            KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
            QStringList saved = cfg.readEntry("installedCatalogIds", QStringList());
            if (!saved.contains(itemId)) saved << itemId;
            cfg.writeEntry("installedCatalogIds", saved);
            cfg.sync();
        }
        onDone(true, i18n("Instalado · %1 (Pincéis → Importados)", displayName.isEmpty() ? fileName : displayName));
    });
}

// Chama uma função quando o widget muda de tamanho (a grade refaz as colunas).
class NanquimResizeWatcher : public QObject
{
public:
    NanquimResizeWatcher(QWidget *target, std::function<void()> cb)
        : QObject(target), m_cb(std::move(cb)) { target->installEventFilter(this); }
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Resize && m_cb) m_cb();
        return QObject::eventFilter(o, e);
    }
private:
    std::function<void()> m_cb;
};

// ---------------------------------------------------------------------------
// Aba Comunidade da tela inicial (como os Assets do Clip Studio): destaque,
// grade de pacotes com prévia, painel de detalhes e instalação no próprio app.
// ---------------------------------------------------------------------------
// no máximo duas linhas, com reticências no fim da segunda
QString twoLines(const QString &text, const QFont &font, int width)
{
    QTextLayout layout(text, font);
    QTextOption wrap;
    wrap.setWrapMode(QTextOption::WordWrap);
    layout.setTextOption(wrap);
    layout.beginLayout();
    int second = -1;
    for (int n = 0; n < 2; ++n) {
        QTextLine line = layout.createLine();
        if (!line.isValid()) break;
        line.setLineWidth(width);
        if (n == 1) second = line.textStart();
    }
    layout.endLayout();
    if (second < 0) return text;
    return text.left(second) + QFontMetrics(font).elidedText(text.mid(second), Qt::ElideRight, width);
}

QWidget *buildCommunityPage(KisMainWindow *mw, QWidget *parent)
{
    QWidget *page = new QWidget(parent);
    page->setObjectName(QStringLiteral("nanquimCommunityPage"));
    page->setAttribute(Qt::WA_StyledBackground);
    page->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
        "QWidget#nanquimCommunityPage { background: #24231f; }"
        "QWidget#nqComHost { background: transparent; }"
        "QScrollArea#nqComScroll { background: transparent; border: none; }"
        "QFrame#nqComCard { background: #2e2d29; border: 1px solid #4a4842; border-radius: 14px; }"
        "QFrame#nqComFeatured { background: #2a2925; border: 1px solid #3a3934; border-radius: 14px; }"
        "QFrame#nqComPanel { background: #2a2925; border-left: 1px solid #4a4842; }"
        "QLabel#nqComKicker { color: #6fbfad; font-size: 12px; font-weight: 700; background: transparent; }"
        "QLabel#nqComTitle { color: #eeeae0; font-size: 14px; font-weight: 700; background: transparent; }"
        "QLabel#nqComBig { color: #eeeae0; font-size: 24px; font-weight: 700; background: transparent; }"
        "QLabel#nqComMeta { color: #a8a398; font-size: 12px; background: transparent; }"
        "QLabel#nqComDesc { color: #cfcabf; font-size: 14px; background: transparent; }"
        "QLabel#nqComStatus { color: #a8a398; font-size: 12px; background: transparent; }"
        "QLabel#nqComBadge { background: rgba(29, 28, 25, 215); color: #eeeae0; border-radius: 6px;"
        "  padding: 2px 8px; font-size: 12px; font-weight: 700; }"
        "QLabel#nqComPreview { background: #3a3934; border-radius: 10px; }"
        "QLabel#nqComEmpty { color: #a8a398; font-size: 14px; border: 2px dashed #4a4842; border-radius: 14px; background: transparent; }"
        "QPushButton#nqComInstall { min-height: 44px; border-radius: 10px; border: none; background: #2f7568;"
        "  color: #ffffff; font-size: 14px; font-weight: 700; padding: 0 18px; }"
        "QPushButton#nqComInstall:pressed { background: #253d37; }"
        "QPushButton#nqComInstall:disabled { background: #253d37; color: #6fbfad; border: 1px solid #3e8e7e; }"
        "QPushButton#nqComGhost { min-height: 44px; border-radius: 10px; border: 1px solid #4a4842; background: transparent;"
        "  color: #eeeae0; font-size: 14px; font-weight: 700; padding: 0 18px; }"
        "QPushButton#nqComGhost:pressed { background: #3a3934; }"
        "QPushButton#nqComOpen { border: none; background: transparent; padding: 0; text-align: left; }"
        "QPushButton#nqComScrim { border: none; background: rgba(12, 12, 10, 160); }"
        "QCheckBox#nqComOnly { color: #cfcabf; font-size: 14px; font-weight: 700; spacing: 10px; background: transparent; }"
        "QCheckBox#nqComOnly::indicator { width: 22px; height: 22px; border-radius: 6px; border: 1px solid #6b675d; background: #2e2d29; }"
        "QCheckBox#nqComOnly::indicator:checked { background: #2f7568; border-color: #6fbfad; image: nq-visto; }")));

    QVBoxLayout *pl = new QVBoxLayout(page);
    pl->setContentsMargins(32, 14, 26, 0);
    pl->setSpacing(12);

    // busca, filtro e atualizar
    QHBoxLayout *row1 = new QHBoxLayout();
    row1->setSpacing(12);
    QLineEdit *search = new QLineEdit(page);
    search->setObjectName(QStringLiteral("nanquimSearch"));
    search->setPlaceholderText(i18n("Buscar pincel, autor ou estilo"));
    search->setClearButtonEnabled(true);
    search->addAction(designIcon(Svg::SEARCH, 18), QLineEdit::LeadingPosition);
    search->setMaximumWidth(460);
    row1->addWidget(search, 1);
    row1->addStretch(0);
    QCheckBox *onlyHere = new QCheckBox(i18n("Só o que instala aqui"), page);
    onlyHere->setObjectName(QStringLiteral("nqComOnly"));
    onlyHere->setFocusPolicy(Qt::NoFocus);
    onlyHere->setChecked(true);
    row1->addWidget(onlyHere);
    QPushButton *refresh = galleryButton(i18n("Atualizar"), nullptr, page);
    row1->addWidget(refresh);
    pl->addLayout(row1);

    // categorias + contagem
    const QStringList cats = {i18n("Tudo"), QStringLiteral("Nanquim"), QStringLiteral("Lápis"),
                              QStringLiteral("Pintura"), QStringLiteral("Retícula"), QStringLiteral("Portais")};
    QHBoxLayout *chips = new QHBoxLayout();
    chips->setSpacing(8);
    QButtonGroup *catGroup = new QButtonGroup(page);
    catGroup->setExclusive(true);
    for (int i = 0; i < cats.size(); ++i) {
        QPushButton *c = new QPushButton(cats[i], page);
        c->setProperty("class", QStringLiteral("nanquimChip"));
        c->setCheckable(true);
        c->setChecked(i == 0);
        c->setFocusPolicy(Qt::NoFocus);
        catGroup->addButton(c, i);
        chips->addWidget(c);
    }
    chips->addStretch(1);
    QLabel *status = new QLabel(page);
    status->setObjectName(QStringLiteral("nqComStatus"));
    chips->addWidget(status);
    pl->addLayout(chips);

    QScrollArea *scroll = new QScrollArea(page);
    scroll->setObjectName(QStringLiteral("nqComScroll"));
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn); // a barra entra na conta da largura dos cartões
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setProperty("nanquimSmooth", true);
    tuneSmoothScroller(KisKineticScroller::createPreconfiguredScroller(scroll));
    QWidget *host = new QWidget();
    host->setObjectName(QStringLiteral("nqComHost"));
    QVBoxLayout *hostLayout = new QVBoxLayout(host);
    hostLayout->setContentsMargins(0, 6, 6, 32);
    hostLayout->setSpacing(20);
    scroll->setWidget(host);
    pl->addWidget(scroll, 1);

    struct ComState {
        QVector<CommunityCatalogItem> items;
        QHash<QString, int> progress;
        QSet<QString> installed;
        QSet<QString> failed;
        QHash<QString, QImage> previews;
        QSet<QString> pending;
        int cols = 0;
        int avail = 0;
    };
    auto st = std::make_shared<ComState>();
    Q_FOREACH (const QString &id, KSharedConfig::openConfig()->group("Nanquim").readEntry("installedCatalogIds", QStringList())) {
        st->installed.insert(id);
    }
    QNetworkAccessManager *net = new QNetworkAccessManager(page);
    QPointer<KisMainWindow> mwGuard(mw);
    auto rebuild = std::make_shared<std::function<void()>>();

    // --- prévias: memória -> disco -> rede ---
    auto applyPreview = [page, st](const QString &url) {
        const QImage img = st->previews.value(url);
        if (img.isNull()) return;
        Q_FOREACH (QLabel *lbl, page->findChildren<QLabel*>(QStringLiteral("nqComPreview"))) {
            if (lbl->property("nqPreviewUrl").toString() == url) {
                lbl->setPixmap(catalogPreviewPixmap(img, lbl->size(), lbl->devicePixelRatioF()));
            }
        }
    };
    auto requestPreview = [=](const QString &url) {
        if (url.isEmpty()) return;
        if (st->previews.contains(url)) {
            applyPreview(url);
            return;
        }
        const QString cacheFile = catalogPreviewCacheFile(url);
        const QImage disk(cacheFile);
        if (!disk.isNull()) {
            st->previews.insert(url, disk);
            applyPreview(url);
            return;
        }
        if (st->pending.contains(url)) return;
        st->pending.insert(url);
        QNetworkRequest req{QUrl(url)};
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Mozilla/5.0 (Linux; Android 16) Nanquim/1.0"));
        QNetworkReply *reply = net->get(req);
        QObject::connect(reply, &QNetworkReply::finished, page, [=]() {
            const QByteArray data = reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray();
            reply->deleteLater();
            st->pending.remove(url);
            QImage img = QImage::fromData(data);
            if (img.isNull()) return;
            if (img.width() > 640 || img.height() > 400) {
                img = img.scaled(640, 400, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            }
            img = img.convertToFormat(QImage::Format_RGB32);
            img.save(cacheFile, "JPG", 85);
            st->previews.insert(url, img);
            applyPreview(url);
        });
    };
    auto makePreview = [=](QWidget *parentW, const CommunityCatalogItem &it, const QSize &size) {
        QLabel *p = new QLabel(parentW);
        p->setObjectName(QStringLiteral("nqComPreview"));
        p->setFixedSize(size);
        p->setAlignment(Qt::AlignCenter);
        p->setAttribute(Qt::WA_TransparentForMouseEvents);
        p->setProperty("nqPreviewUrl", it.previewUrl);
        p->setPixmap(svgPixmap(QString::fromUtf8(it.downloadUrl.isEmpty() ? Svg::BOOK : Svg::BRUSH),
                               NanquimTheme::palette().textFaint, 34));
        requestPreview(it.previewUrl);
        return p;
    };

    // --- botões de instalar: o texto acompanha o estado ---
    auto paintButton = [st](QPushButton *b) {
        const QString id = b->property("nqItemId").toString();
        if (st->progress.contains(id)) {
            b->setEnabled(false);
            b->setText(i18n("Instalando %1%", st->progress.value(id)));
        } else if (st->installed.contains(id)) {
            b->setEnabled(false);
            b->setText(i18n("Instalado"));
        } else {
            b->setEnabled(true);
            b->setText(st->failed.contains(id) ? i18n("Tentar de novo") : i18n("Instalar"));
        }
    };
    auto refreshButtons = [page, paintButton](const QString &id) {
        Q_FOREACH (QPushButton *b, page->findChildren<QPushButton*>(QStringLiteral("nqComInstall"))) {
            if (b->property("nqItemId").toString() == id) paintButton(b);
        }
    };
    auto startInstall = [=](const CommunityCatalogItem &it) {
        if (st->progress.contains(it.id) || it.downloadUrl.isEmpty()) return;
        const QString id = it.id;
        st->failed.remove(id);
        st->progress.insert(id, 0);
        refreshButtons(id);
        installCatalogItem(mw, net, page, it.downloadUrl, id, it.name, it.format,
                           [st, refreshButtons, id](int pct) {
                               st->progress[id] = pct;
                               refreshButtons(id);
                           },
                           [st, refreshButtons, id, mwGuard, status](bool ok, const QString &msg) {
                               st->progress.remove(id);
                               if (ok) st->installed.insert(id);
                               else st->failed.insert(id);
                               refreshButtons(id);
                               status->setText(msg);
                               if (mwGuard) showToast(mwGuard, msg);
                           });
    };
    auto makeInstall = [=](QWidget *parentW, const CommunityCatalogItem &it) {
        QPushButton *b = new QPushButton(parentW);
        b->setObjectName(QStringLiteral("nqComInstall"));
        b->setFocusPolicy(Qt::NoFocus);
        b->setProperty("nqItemId", it.id);
        paintButton(b);
        const CommunityCatalogItem copy = it;
        QObject::connect(b, &QPushButton::clicked, page, [startInstall, copy]() { startInstall(copy); });
        return b;
    };
    auto makePageButton = [page](QWidget *parentW, const QString &text, const QString &url) {
        QPushButton *b = new QPushButton(text, parentW);
        b->setObjectName(QStringLiteral("nqComGhost"));
        b->setFocusPolicy(Qt::NoFocus);
        QObject::connect(b, &QPushButton::clicked, page, [url]() { QDesktopServices::openUrl(QUrl::fromUserInput(url)); });
        return b;
    };
    auto label = [](const QString &text, const char *name, QWidget *parentW, bool wrap) {
        QLabel *l = new QLabel(text, parentW);
        l->setObjectName(QLatin1String(name));
        l->setWordWrap(wrap);
        l->setAttribute(Qt::WA_TransparentForMouseEvents);
        return l;
    };
    auto metaOf = [](const CommunityCatalogItem &it) {
        QStringList parts;
        if (!it.author.isEmpty()) parts << it.author;
        if (!it.license.isEmpty()) parts << it.license;
        return parts.join(QStringLiteral(" · "));
    };

    // --- painel de detalhes, entra pela direita ---
    auto openDetail = [=](const CommunityCatalogItem &it) {
        if (QWidget *old = page->findChild<QWidget*>(QStringLiteral("nqComOverlay"))) old->deleteLater();
        QWidget *overlay = new QWidget(page);
        overlay->setObjectName(QStringLiteral("nqComOverlay"));
        overlay->setGeometry(page->rect());
        QPushButton *scrim = new QPushButton(overlay);
        scrim->setObjectName(QStringLiteral("nqComScrim"));
        scrim->setFocusPolicy(Qt::NoFocus);
        scrim->setGeometry(overlay->rect());
        const int pw = qMin(480, page->width() - 40);
        QFrame *panel = new QFrame(overlay);
        panel->setObjectName(QStringLiteral("nqComPanel"));
        panel->setGeometry(page->width() - pw, 0, pw, page->height());
        QVBoxLayout *v = new QVBoxLayout(panel);
        v->setContentsMargins(24, 20, 24, 24);
        v->setSpacing(14);
        QHBoxLayout *top = new QHBoxLayout();
        top->addWidget(label(it.category, "nqComKicker", panel, false));
        top->addStretch(1);
        QPushButton *close = new QPushButton(QStringLiteral("×"), panel);
        close->setObjectName(QStringLiteral("nqComGhost"));
        close->setFocusPolicy(Qt::NoFocus);
        close->setFixedSize(44, 44);
        close->setToolTip(i18n("Fechar"));
        top->addWidget(close);
        v->addLayout(top);
        const int pvW = pw - 48;
        v->addWidget(makePreview(panel, it, QSize(pvW, pvW * 9 / 16)));
        v->addWidget(label(it.name, "nqComBig", panel, true));
        QString meta = metaOf(it);
        if (!it.format.isEmpty()) meta += (meta.isEmpty() ? QString() : QStringLiteral(" · ")) + it.format;
        v->addWidget(label(meta, "nqComMeta", panel, true));
        if (!it.description.isEmpty()) v->addWidget(label(it.description, "nqComDesc", panel, true));
        v->addWidget(label(i18n("Depois de instalar, os pincéis ficam em Pincéis → Importados, dentro de um desenho. "
                                "Dá para remover na lixeira de cada um."), "nqComMeta", panel, true));
        v->addStretch(1);
        if (!it.downloadUrl.isEmpty()) {
            QPushButton *inst = makeInstall(panel, it);
            inst->setMinimumHeight(52);
            v->addWidget(inst);
        }
        if (!it.pageUrl.isEmpty()) v->addWidget(makePageButton(panel, i18n("Ver no site"), it.pageUrl));
        QPointer<QWidget> overlayGuard(overlay);
        auto closeOverlay = [overlayGuard]() { if (overlayGuard) overlayGuard->deleteLater(); };
        QObject::connect(scrim, &QPushButton::clicked, overlay, closeOverlay);
        QObject::connect(close, &QPushButton::clicked, overlay, closeOverlay);
        overlay->show();
        overlay->raise();
        QPropertyAnimation *slide = new QPropertyAnimation(panel, "pos", panel);
        nqTrackAnimation(slide, QStringLiteral("Comunidade: painel entrando"));
        slide->setDuration(NanquimTheme::Ui::MotionMedium);
        slide->setStartValue(QPoint(page->width(), 0));
        slide->setEndValue(QPoint(page->width() - pw, 0));
        slide->setEasingCurve(uiEaseOut());
        slide->start(QAbstractAnimation::DeleteWhenStopped);
    };

    // --- monta destaque e grade ---
    *rebuild = [=]() {
        while (hostLayout->count() > 0) {
            QLayoutItem *li = hostLayout->takeAt(0);
            if (QWidget *w = li->widget()) w->deleteLater();
            else if (QLayout *l = li->layout()) {
                while (l->count() > 0) {
                    QLayoutItem *ci = l->takeAt(0);
                    if (QWidget *cw = ci->widget()) cw->deleteLater();
                    delete ci;
                }
            }
            delete li;
        }

        const int catIdx = qMax(0, catGroup->checkedId());
        const bool portals = catIdx == cats.size() - 1;
        const QString query = search->text().trimmed().toLower();
        QVector<CommunityCatalogItem> filtered;
        for (const CommunityCatalogItem &it : st->items) {
            if (onlyHere->isChecked() && it.downloadUrl.isEmpty() && !portals) continue;
            if (catIdx > 0 && it.category.compare(cats[catIdx], Qt::CaseInsensitive) != 0) continue;
            if (!query.isEmpty()) {
                const QString hay = (it.name + QLatin1Char(' ') + it.author + QLatin1Char(' ')
                                     + it.description + QLatin1Char(' ') + it.tags.join(QLatin1Char(' '))).toLower();
                if (!hay.contains(query)) continue;
            }
            filtered << it;
        }
        std::stable_sort(filtered.begin(), filtered.end(), [](const CommunityCatalogItem &a, const CommunityCatalogItem &b) {
            return !a.downloadUrl.isEmpty() && b.downloadUrl.isEmpty();
        });
        const int total = filtered.size();

        // destaque: o mais curtido que instala aqui (só em "Tudo", sem busca), fora da grade
        if (catIdx == 0 && query.isEmpty() && !filtered.isEmpty() && !filtered.first().downloadUrl.isEmpty()) {
            const CommunityCatalogItem feat = filtered.takeFirst();
            QFrame *f = new QFrame(host);
            f->setObjectName(QStringLiteral("nqComFeatured"));
            QHBoxLayout *fl = new QHBoxLayout(f);
            fl->setContentsMargins(18, 18, 22, 18);
            fl->setSpacing(24);
            fl->addWidget(makePreview(f, feat, QSize(380, 214)), 0, Qt::AlignTop);
            QVBoxLayout *fr = new QVBoxLayout();
            fr->setSpacing(8);
            fr->addWidget(label(i18n("O mais curtido"), "nqComKicker", f, false));
            fr->addWidget(label(feat.name, "nqComBig", f, true));
            fr->addWidget(label(metaOf(feat), "nqComMeta", f, true));
            if (!feat.description.isEmpty()) fr->addWidget(label(feat.description, "nqComDesc", f, true));
            fr->addStretch(1);
            QHBoxLayout *fb = new QHBoxLayout();
            fb->setSpacing(10);
            fb->addWidget(makeInstall(f, feat));
            QPushButton *more = new QPushButton(i18n("Ver detalhes"), f);
            more->setObjectName(QStringLiteral("nqComGhost"));
            more->setFocusPolicy(Qt::NoFocus);
            QObject::connect(more, &QPushButton::clicked, page, [openDetail, feat]() { openDetail(feat); });
            fb->addWidget(more);
            fb->addStretch(1);
            fr->addLayout(fb);
            fl->addLayout(fr, 1);
            hostLayout->addWidget(f);
        }

        status->setText(total == 1 ? i18n("1 pacote") : i18n("%1 pacotes", total));

        if (total == 0) {
            QLabel *none = new QLabel(onlyHere->isChecked()
                                      ? i18n("Nada por aqui. Desligue \"Só o que instala aqui\" ou troque a categoria.")
                                      : i18n("Nada encontrado com esse filtro."), host);
            none->setObjectName(QStringLiteral("nqComEmpty"));
            none->setAlignment(Qt::AlignCenter);
            none->setWordWrap(true);
            none->setMinimumHeight(160);
            hostLayout->addWidget(none);
        }

        const int avail = qMax(320, scroll->viewport()->width() - 6);
        const int gap = 16;
        const int cols = qBound(2, (avail + gap) / (260 + gap), 5);
        st->cols = cols;
        st->avail = avail;
        const int cardW = (avail - gap * (cols - 1)) / cols;
        QGridLayout *grid = new QGridLayout();
        grid->setHorizontalSpacing(gap);
        grid->setVerticalSpacing(gap);
        for (int i = 0; i < filtered.size(); ++i) {
            const CommunityCatalogItem it = filtered[i];
            QFrame *card = new QFrame(host);
            card->setObjectName(QStringLiteral("nqComCard"));
            card->setFixedWidth(cardW);
            QVBoxLayout *cv = new QVBoxLayout(card);
            cv->setContentsMargins(0, 0, 0, 0);
            cv->setSpacing(0);

            QPushButton *openBtn = new QPushButton(card);
            openBtn->setObjectName(QStringLiteral("nqComOpen"));
            openBtn->setFocusPolicy(Qt::NoFocus);
            openBtn->setToolTip(i18n("Ver detalhes"));
            QVBoxLayout *ob = new QVBoxLayout(openBtn);
            ob->setContentsMargins(8, 8, 8, 0);
            ob->setSpacing(8);
            QLabel *prev = makePreview(openBtn, it, QSize(cardW - 18, 132));
            if (!it.format.isEmpty()) {
                QLabel *badge = new QLabel(it.format, prev);
                badge->setObjectName(QStringLiteral("nqComBadge"));
                badge->adjustSize();
                badge->move(10, 10);
            }
            ob->addWidget(prev);
            QVBoxLayout *tb = new QVBoxLayout();
            tb->setContentsMargins(6, 2, 6, 0);
            tb->setSpacing(4);
            QLabel *title = label(it.name, "nqComTitle", openBtn, true);
            title->ensurePolished();
            title->setText(twoLines(it.name, title->font(), cardW - 32));
            title->setFixedHeight(QFontMetrics(title->font()).lineSpacing() * 2 + 2);
            title->setAlignment(Qt::AlignLeft | Qt::AlignTop);
            tb->addWidget(title);
            tb->addWidget(label(metaOf(it), "nqComMeta", openBtn, false));
            ob->addLayout(tb);
            openBtn->setMinimumHeight(8 + 132 + 8 + 44 + 4 + 18 + 4);
            QObject::connect(openBtn, &QPushButton::clicked, page, [openDetail, it]() { openDetail(it); });
            cv->addWidget(openBtn);

            QHBoxLayout *act = new QHBoxLayout();
            act->setContentsMargins(14, 8, 14, 14);
            if (!it.downloadUrl.isEmpty()) act->addWidget(makeInstall(card, it), 1);
            else if (!it.pageUrl.isEmpty()) act->addWidget(makePageButton(card, i18n("Ver no site"), it.pageUrl), 1);
            cv->addLayout(act);
            grid->addWidget(card, i / cols, i % cols, Qt::AlignTop | Qt::AlignLeft);
        }
        hostLayout->addLayout(grid);
        hostLayout->addStretch(1);
    };

    // a grade refaz as colunas quando a largura muda (girar o tablet, abrir a tela)
    new NanquimResizeWatcher(scroll->viewport(), [=]() {
        const int avail = qMax(320, scroll->viewport()->width() - 6);
        if (avail != st->avail) (*rebuild)();
        if (QWidget *ov = page->findChild<QWidget*>(QStringLiteral("nqComOverlay"))) ov->deleteLater();
    });

    // catálogo: o salvo aparece na hora; o online chega depois
    {
        bool okCache = false;
        QFile cf(communityCatalogCachePath());
        if (cf.open(QIODevice::ReadOnly)) {
            const auto cached = parseCommunityCatalogJson(cf.readAll(), &okCache);
            if (okCache) st->items = cached;
        }
        if (!okCache) st->items = builtinCommunityCatalog();
    }
    auto fetch = [=]() {
        const QString catalogUrl = KSharedConfig::openConfig()->group("Nanquim")
                .readEntry("catalogUrl", defaultCommunityCatalogUrl()).trimmed();
        QNetworkRequest req(QUrl::fromUserInput(catalogUrl.isEmpty() ? defaultCommunityCatalogUrl() : catalogUrl));
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Nanquim/1.0 (Krita)"));
        status->setText(i18n("Atualizando catálogo…"));
        QNetworkReply *reply = net->get(req);
        QObject::connect(reply, &QNetworkReply::finished, page, [=]() {
            const auto err = reply->error();
            const QByteArray raw = err == QNetworkReply::NoError ? reply->readAll() : QByteArray();
            reply->deleteLater();
            bool ok = false;
            const auto parsed = raw.isEmpty() ? QVector<CommunityCatalogItem>() : parseCommunityCatalogJson(raw, &ok);
            if (ok) {
                st->items = parsed;
                QFile cf(communityCatalogCachePath());
                if (cf.open(QIODevice::WriteOnly | QIODevice::Truncate)) cf.write(raw);
                (*rebuild)();
            } else {
                (*rebuild)();
                status->setText(i18n("Sem internet: mostrando o catálogo salvo."));
            }
        });
    };

    QObject::connect(catGroup, &QButtonGroup::idClicked, page, [rebuild](int) { (*rebuild)(); });
    QObject::connect(onlyHere, &QCheckBox::toggled, page, [rebuild](bool) { (*rebuild)(); });
    QObject::connect(search, &QLineEdit::textChanged, page, [rebuild](const QString &) { (*rebuild)(); });
    QObject::connect(refresh, &QPushButton::clicked, page, [fetch]() { fetch(); });

    (*rebuild)();
    QTimer::singleShot(60, page, [fetch]() { fetch(); });
    return page;
}

void showCommunityCatalogSheet(KisMainWindow *mw)
{
    if (!mw) return;

    QDialog *d = makeSheet(mw, 720, 660);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addLayout(sheetHeader(d, i18n("Comunidade"), i18n("Catálogo de pincéis e materiais")));

    // Linha de busca + atualizar + fonte JSON
    QHBoxLayout *topRow = new QHBoxLayout();
    topRow->setSpacing(8);
    QLineEdit *searchEdit = new QLineEdit(d);
    searchEdit->setPlaceholderText(i18n("Buscar por nome, autor ou tag…"));
    searchEdit->setClearButtonEnabled(true);
    topRow->addWidget(searchEdit, 1);
    QPushButton *refreshBtn = nqButton(i18n("Atualizar"), d, "nqGhost");
    QPushButton *sourceBtn = nqButton(i18n("Fonte JSON"), d, "nqGhost");
    topRow->addWidget(refreshBtn);
    topRow->addWidget(sourceBtn);
    root->addLayout(topRow);

    // Filtros de categoria + botão "Só 1 toque"
    const QStringList categories = {
        i18n("Tudo"), QStringLiteral("Nanquim"), QStringLiteral("Lápis"),
        QStringLiteral("Pintura"), QStringLiteral("Retícula"), QStringLiteral("Portais")
    };
    QButtonGroup *catGroup = new QButtonGroup(d);
    QHBoxLayout *filterRow = chipRow(d, catGroup, categories, 0);
    QCheckBox *onlyDirectCheck = new QCheckBox(i18n("Só instalação direta"), d);
    onlyDirectCheck->setChecked(true);
    onlyDirectCheck->setFocusPolicy(Qt::NoFocus);
    onlyDirectCheck->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
        "QCheckBox { color: #cfcabf; font-size: 12px; font-weight: 600; spacing: 8px; background: transparent; }"
        "QCheckBox::indicator { width: 22px; height: 22px; border-radius: 6px; border: 1px solid #6b675d; background: #2e2d29; }"
        "QCheckBox::indicator:checked { background: #2f7568; border-color: #6fbfad; image: nq-visto; }")));
    filterRow->addWidget(onlyDirectCheck);
    root->addLayout(filterRow);

    // Barra de estado e progresso de download
    QLabel *statusLabel = nqLabel(i18n("Verificando catálogo online…"), "nqSmall", d, true);
    root->addWidget(statusLabel);

    QProgressBar *progress = new QProgressBar(d);
    progress->setFixedHeight(8);
    progress->setTextVisible(false);
    progress->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
        "QProgressBar { background: #3a3934; border: none; border-radius: 4px; }"
        "QProgressBar::chunk { background: #6fbfad; border-radius: 4px; }")));
    progress->hide();
    root->addWidget(progress);

    // Área rolável de cartões do catálogo
    QScrollArea *scroll = new QScrollArea(d);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setProperty("nanquimSmooth", true);
    tuneSmoothScroller(KisKineticScroller::createPreconfiguredScroller(scroll));

    QWidget *cardsHost = new QWidget(scroll);
    cardsHost->setAutoFillBackground(false);
    QVBoxLayout *cardsLayout = new QVBoxLayout(cardsHost);
    cardsLayout->setContentsMargins(0, 2, 6, 6);
    cardsLayout->setSpacing(10);
    cardsLayout->addStretch(1);
    scroll->setWidget(cardsHost);
    root->addWidget(scroll, 1);

    root->addWidget(nqDivider(d));

    // Instalação por link direto (.bundle / .kpp / .sut)
    QHBoxLayout *directRow = new QHBoxLayout();
    directRow->setSpacing(8);
    QLineEdit *urlEdit = new QLineEdit(d);
    urlEdit->setPlaceholderText(i18n("Cole um link direto (.bundle, .kpp, .sut ou .zip) para instalar em 1 toque…"));
    QPushButton *directBtn = nqButton(i18n("Instalar link"), d, "nqPrimary");
    directRow->addWidget(urlEdit, 1);
    directRow->addWidget(directBtn);
    root->addLayout(directRow);

    QNetworkAccessManager *net = new QNetworkAccessManager(d);
    QPointer<KisMainWindow> mwGuard(mw);
    QPointer<QDialog> dGuard(d);

    auto itemsState = std::make_shared<QVector<CommunityCatalogItem>>();
    auto installedIds = std::make_shared<QSet<QString>>();
    {
        const QStringList saved = KSharedConfig::openConfig()->group("Nanquim")
                .readEntry("installedCatalogIds", QStringList());
        for (const QString &id : saved) installedIds->insert(id);
    }
    auto busyDownload = std::make_shared<bool>(false);
    auto rebuildCards = std::make_shared<std::function<void()>>();

    // Prévias dos pacotes: memória -> disco -> rede (uma requisição por endereço)
    const QSize previewSize(128, 96);
    auto previewCache = std::make_shared<QHash<QString, QImage>>();
    auto previewPending = std::make_shared<QSet<QString>>();
    auto applyPreview = [cardsHost, previewSize](const QString &url, const QImage &img) {
        if (img.isNull()) return;
        Q_FOREACH (QLabel *lbl, cardsHost->findChildren<QLabel*>(QStringLiteral("nqCatalogPreview"))) {
            if (lbl->property("nqPreviewUrl").toString() == url) {
                lbl->setPixmap(catalogPreviewPixmap(img, previewSize, lbl->devicePixelRatioF()));
            }
        }
    };
    auto requestPreview = [=](const QString &url) {
        if (url.isEmpty()) return;
        if (previewCache->contains(url)) {
            applyPreview(url, previewCache->value(url));
            return;
        }
        const QString cacheFile = catalogPreviewCacheFile(url);
        const QImage disk(cacheFile);
        if (!disk.isNull()) {
            previewCache->insert(url, disk);
            applyPreview(url, disk);
            return;
        }
        if (previewPending->contains(url)) return;
        previewPending->insert(url);
        QNetworkRequest req{QUrl(url)};
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Mozilla/5.0 (Linux; Android 16) Nanquim/1.0"));
        QNetworkReply *reply = net->get(req);
        QObject::connect(reply, &QNetworkReply::finished, d, [=]() {
            const QByteArray data = reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray();
            reply->deleteLater();
            previewPending->remove(url);
            if (!dGuard) return;
            QImage img = QImage::fromData(data);
            if (img.isNull()) return;
            if (img.width() > 480 || img.height() > 360) {
                img = img.scaled(480, 360, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            }
            img = img.convertToFormat(QImage::Format_RGB32);
            img.save(cacheFile, "JPG", 85);
            previewCache->insert(url, img);
            applyPreview(url, img);
        });
    };

    auto startInstallUrl = std::make_shared<std::function<void(const QString &, const QString &, const QString &, const QString &, int)>>();
    *startInstallUrl = [=](const QString &urlStr, const QString &itemId,
                           const QString &displayName, const QString &formatHint, int depth) {
        if (*busyDownload && depth == 0) {
            statusLabel->setText(i18n("Aguarde o download atual terminar."));
            return;
        }
        const QUrl url = QUrl::fromUserInput(urlStr.trimmed());
        if (!url.isValid() || (url.scheme() != QLatin1String("https") && url.scheme() != QLatin1String("http"))) {
            statusLabel->setText(i18n("Link inválido. Use um endereço http:// ou https://."));
            return;
        }
        *busyDownload = true;
        directBtn->setEnabled(false);
        progress->setRange(0, 0);
        progress->show();
        statusLabel->setText(depth > 0
                             ? i18n("Link encontrado na página! Baixando %1…", url.fileName())
                             : i18n("Baixando %1…", displayName.isEmpty() ? url.fileName() : displayName));

        // files.kde.org manda para espelhos http://; o conteúdo é conferido depois (looksLikeBrushPayload)
        QNetworkRequest req(normalizeCatalogDownloadUrl(url));
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);
        req.setMaximumRedirectsAllowed(10);
        req.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("Mozilla/5.0 (Linux; Android 16; Tablet) AppleWebKit/537.36 (KHTML, like Gecko) Nanquim/1.0"));
        req.setRawHeader("Accept", "application/octet-stream,application/zip,*/*;q=0.8");
        QNetworkReply *reply = net->get(req);
        QObject::connect(reply, &QNetworkReply::redirected, reply, &QNetworkReply::redirectAllowed);

        QObject::connect(reply, &QNetworkReply::downloadProgress, d, [dGuard, progress](qint64 got, qint64 tot) {
            if (!dGuard) return;
            if (tot > 0) {
                progress->setRange(0, 100);
                progress->setValue(qBound(0, int((got * 100) / tot), 100));
            }
        });
        QObject::connect(reply, &QNetworkReply::finished, d, [=]() {
            const auto netErr = reply->error();
            const QString errMsg = reply->errorString();
            const QUrl finalUrl = reply->url();
            const QByteArray payload = (netErr == QNetworkReply::NoError) ? reply->readAll() : QByteArray();
            const bool isHtml = (netErr == QNetworkReply::NoError) && looksLikeHtmlResponse(reply, payload);
            const QString fileName = resolveCatalogDownloadName(reply, payload, itemId, formatHint);
            reply->deleteLater();

            if (!dGuard) return;

            if (netErr != QNetworkReply::NoError) {
                *busyDownload = false;
                directBtn->setEnabled(true);
                progress->hide();
                statusLabel->setText(i18n("Falha ao baixar: %1", errMsg));
                return;
            }

            if (isHtml && depth == 0) {
                const QString foundUrl = extractDownloadUrlFromHtml(payload, finalUrl);
                if (!foundUrl.isEmpty() && foundUrl != finalUrl.toString()) {
                    (*startInstallUrl)(foundUrl, itemId, displayName, formatHint, 1);
                    return;
                }
            }

            *busyDownload = false;
            directBtn->setEnabled(true);
            progress->hide();

            if (payload.isEmpty() || isHtml) {
                statusLabel->setText(i18n("O site mostrou uma página em vez do arquivo (ele pode pedir login). "
                                          "Toque em \"Ver página\", baixe por lá e abra o arquivo com o Nanquim."));
                return;
            }
            if (!looksLikeBrushPayload(payload)) {
                statusLabel->setText(i18n("O arquivo baixado não é um pacote de pincel (.bundle, .kpp, .sut ou .zip)."));
                return;
            }

            const QString outPath = communityDownloadsDir() + QLatin1Char('/') + fileName;
            QFile f(outPath);
            if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                statusLabel->setText(i18n("Não foi possível salvar o arquivo temporário no tablet."));
                return;
            }
            f.write(payload);
            f.close();

            if (!mwGuard) return;
            if (importBrushFileQuietly(mwGuard, outPath, nullptr)) {
                markBrushPanelDirty(mwGuard);
                refreshFavoriteIds();
                refreshStudioBrushes(mwGuard);
                if (!itemId.isEmpty()) {
                    installedIds->insert(itemId);
                    QStringList savedList;
                    for (const QString &sid : *installedIds) savedList << sid;
                    KSharedConfig::openConfig()->group("Nanquim").writeEntry("installedCatalogIds", savedList);
                    KSharedConfig::openConfig()->sync();
                }
                const QString shown = displayName.isEmpty() ? fileName : displayName;
                statusLabel->setText(i18n("Instalado com sucesso: %1 (abra Pincéis → Importados)", shown));
                showToast(mwGuard, i18n("Instalado · %1", shown));
                if (*rebuildCards) (*rebuildCards)();
            } else {
                statusLabel->setText(i18n("O Nanquim não reconheceu \"%1\" como pacote de pincel (.bundle, .kpp, .sut ou .zip).", fileName));
            }
        });
    };

    *rebuildCards = [=]() {
        while (cardsLayout->count() > 0) {
            QLayoutItem *li = cardsLayout->takeAt(0);
            if (QWidget *w = li->widget()) w->deleteLater();
            delete li;
        }

        const int catIdx = qMax(0, catGroup->checkedId());
        const QString chosenCat = categories.value(catIdx, categories.first());
        const QString query = searchEdit->text().trimmed().toLower();
        const bool directOnly = onlyDirectCheck->isChecked();

        QVector<CommunityCatalogItem> filtered;
        filtered.reserve(itemsState->size());
        for (const CommunityCatalogItem &it : *itemsState) {
            if (directOnly && it.downloadUrl.isEmpty() && catIdx != categories.size() - 1) continue;
            if (catIdx > 0 && it.category.compare(chosenCat, Qt::CaseInsensitive) != 0) continue;
            if (!query.isEmpty()) {
                const QString hay = (it.name + QLatin1Char(' ') + it.author + QLatin1Char(' ')
                                     + it.description + QLatin1Char(' ') + it.tags.join(QLatin1Char(' '))).toLower();
                if (!hay.contains(query)) continue;
            }
            filtered << it;
        }
        std::stable_sort(filtered.begin(), filtered.end(), [](const CommunityCatalogItem &a, const CommunityCatalogItem &b) {
            return !a.downloadUrl.isEmpty() && b.downloadUrl.isEmpty();
        });

        cardsHost->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::MinimumExpanding);

        for (const CommunityCatalogItem &it : filtered) {
            QFrame *card = new QFrame(cardsHost);
            card->setObjectName(QStringLiteral("nqPanel"));
            card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
            QHBoxLayout *outer = new QHBoxLayout(card);
            outer->setContentsMargins(12, 12, 14, 12);
            outer->setSpacing(14);
            QLabel *thumb = new QLabel(card);
            thumb->setObjectName(QStringLiteral("nqCatalogPreview"));
            thumb->setFixedSize(previewSize);
            thumb->setAlignment(Qt::AlignCenter);
            thumb->setProperty("nqPreviewUrl", it.previewUrl);
            thumb->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("background: #3a3934; border-radius: 10px;")));
            thumb->setPixmap(svgPixmap(QString::fromUtf8(it.downloadUrl.isEmpty() ? Svg::BOOK : Svg::BRUSH),
                                       NanquimTheme::palette().textFaint, 30));
            outer->addWidget(thumb, 0, Qt::AlignTop);
            QVBoxLayout *cl = new QVBoxLayout();
            cl->setContentsMargins(0, 0, 0, 0);
            cl->setSpacing(6);
            outer->addLayout(cl, 1);

            QHBoxLayout *head = new QHBoxLayout();
            head->setSpacing(8);
            QLabel *nameLbl = nqLabel(it.name, "nqItem", card, true);
            nameLbl->setMinimumWidth(0);
            nameLbl->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
            nameLbl->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("color: #eeeae0; font-size: 14px; font-weight: 700; background: transparent;")));
            head->addWidget(nameLbl, 1);

            const bool isInstalled = installedIds->contains(it.id);
            if (isInstalled) {
                QLabel *doneBadge = new QLabel(i18n("Instalado"), card);
                doneBadge->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
                doneBadge->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
                    "background: #253d37; color: #6fbfad; border: 1px solid #3e8e7e;"
                    " border-radius: 6px; padding: 2px 8px; font-size: 11px; font-weight: 700;")));
                head->addWidget(doneBadge, 0, Qt::AlignTop);
            }

            QLabel *fmtBadge = new QLabel(it.format, card);
            fmtBadge->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
            fmtBadge->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
                "background: #3a3934; color: #cfcabf; border: 1px solid #524f48;"
                " border-radius: 6px; padding: 2px 8px; font-size: 11px; font-weight: 600;")));
            head->addWidget(fmtBadge, 0, Qt::AlignTop);
            cl->addLayout(head);

            QString meta = it.category;
            if (!it.author.isEmpty()) meta += QStringLiteral(" · ") + it.author;
            if (!it.license.isEmpty()) meta += QStringLiteral(" · ") + it.license;
            QLabel *metaLbl = nqLabel(meta, "nqSmall", card, true);
            metaLbl->setMinimumWidth(0);
            cl->addWidget(metaLbl);

            if (!it.description.isEmpty()) {
                QLabel *descLbl = nqLabel(it.description, "nqSmall", card, true);
                descLbl->setMinimumWidth(0);
                cl->addWidget(descLbl);
            }

            QHBoxLayout *actRow = new QHBoxLayout();
            actRow->setSpacing(8);
            actRow->addStretch(1);
            if (!it.pageUrl.isEmpty()) {
                QPushButton *pageBtn = nqButton(it.downloadUrl.isEmpty() ? i18n("Abrir página") : i18n("Ver página"),
                                                card, "nqGhost");
                const QString pageUrl = it.pageUrl;
                QObject::connect(pageBtn, &QPushButton::clicked, d, [pageUrl]() {
                    QDesktopServices::openUrl(QUrl::fromUserInput(pageUrl));
                });
                actRow->addWidget(pageBtn);
            }
            if (!it.downloadUrl.isEmpty()) {
                QPushButton *instBtn = nqButton(isInstalled ? i18n("Reinstalar") : i18n("Instalar"), card, "nqPrimary");
                const QString dl = it.downloadUrl;
                const QString id = it.id;
                const QString nm = it.name;
                const QString fm = it.format;
                QObject::connect(instBtn, &QPushButton::clicked, d, [startInstallUrl, dl, id, nm, fm]() {
                    (*startInstallUrl)(dl, id, nm, fm, 0);
                });
                actRow->addWidget(instBtn);
            }
            cl->addLayout(actRow);
            cardsLayout->addWidget(card);
            if (!it.previewUrl.isEmpty()) requestPreview(it.previewUrl);
        }

        if (filtered.isEmpty()) {
            QLabel *none = nqLabel(i18n("Nenhum material encontrado com esse filtro."), "nqSmall", cardsHost, true);
            none->setAlignment(Qt::AlignCenter);
            none->setMinimumHeight(80);
            cardsLayout->addWidget(none);
        }
        cardsLayout->addStretch(1);
    };

    // Carrega cache local ou catálogo inicial imediatamente (zero espera)
    {
        bool okCache = false;
        QFile cf(communityCatalogCachePath());
        if (cf.open(QIODevice::ReadOnly)) {
            const auto cached = parseCommunityCatalogJson(cf.readAll(), &okCache);
            if (okCache) *itemsState = cached;
        }
        if (!okCache) *itemsState = builtinCommunityCatalog();
        (*rebuildCards)();
    }

    auto fetchRemoteCatalog = [=]() {
        const QString catalogUrl = KSharedConfig::openConfig()->group("Nanquim")
                .readEntry("catalogUrl", defaultCommunityCatalogUrl()).trimmed();
        const QUrl url = QUrl::fromUserInput(catalogUrl.isEmpty() ? defaultCommunityCatalogUrl() : catalogUrl);
        if (!url.isValid()) {
            statusLabel->setText(i18n("Catálogo local ativo (URL do catálogo inválida)."));
            return;
        }
        statusLabel->setText(i18n("Atualizando catálogo online…"));
        QNetworkRequest req(url);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Nanquim/1.0 (Krita)"));
        QNetworkReply *reply = net->get(req);
        QObject::connect(reply, &QNetworkReply::finished, d, [=]() {
            const auto err = reply->error();
            const QByteArray raw = (err == QNetworkReply::NoError) ? reply->readAll() : QByteArray();
            reply->deleteLater();
            if (!dGuard) return;

            if (err == QNetworkReply::NoError && !raw.isEmpty()) {
                bool ok = false;
                const auto parsed = parseCommunityCatalogJson(raw, &ok);
                if (ok) {
                    *itemsState = parsed;
                    QFile cf(communityCatalogCachePath());
                    if (cf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                        cf.write(raw);
                    }
                    statusLabel->setText(i18n("Catálogo online atualizado · %1 item(ns) disponíveis.", parsed.size()));
                    (*rebuildCards)();
                    return;
                }
            }
            statusLabel->setText(i18n("Usando catálogo inicial/cache · suba catalogo-comunidade.json no GitHub para sincronizar pacotes diretos."));
        });
    };

    QObject::connect(catGroup, &QButtonGroup::idClicked, d, [rebuildCards](int) { (*rebuildCards)(); });
    QObject::connect(onlyDirectCheck, &QCheckBox::toggled, d, [rebuildCards](bool) { (*rebuildCards)(); });
    QObject::connect(searchEdit, &QLineEdit::textChanged, d, [rebuildCards](const QString &) { (*rebuildCards)(); });
    QObject::connect(refreshBtn, &QPushButton::clicked, d, [fetchRemoteCatalog]() { fetchRemoteCatalog(); });
    QObject::connect(sourceBtn, &QPushButton::clicked, d, [d, fetchRemoteCatalog]() {
        const QString cur = KSharedConfig::openConfig()->group("Nanquim")
                .readEntry("catalogUrl", defaultCommunityCatalogUrl());
        bool ok = false;
        const QString next = QInputDialog::getText(
                    d, i18n("Fonte do catálogo JSON"),
                    i18n("Endereço HTTPS do arquivo catalogo-comunidade.json (deixe em branco para restaurar o padrão):"),
                    QLineEdit::Normal, cur, &ok).trimmed();
        if (!ok) return;
        const QString finalUrl = next.isEmpty() ? defaultCommunityCatalogUrl() : next;
        KSharedConfig::openConfig()->group("Nanquim").writeEntry("catalogUrl", finalUrl);
        KSharedConfig::openConfig()->sync();
        fetchRemoteCatalog();
    });
    QObject::connect(directBtn, &QPushButton::clicked, d, [urlEdit, startInstallUrl]() {
        const QString u = urlEdit->text().trimmed();
        if (u.isEmpty()) return;
        (*startInstallUrl)(u, QString(), QFileInfo(QUrl::fromUserInput(u).path()).fileName(), QString(), 0);
    });

    QTimer::singleShot(50, d, [fetchRemoteCatalog]() { fetchRemoteCatalog(); });
    d->open();
}
