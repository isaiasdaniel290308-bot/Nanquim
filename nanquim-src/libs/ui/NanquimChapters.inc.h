/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Capítulos: grupos de páginas, guardados nas configurações do app.
// Só guardam o caminho de cada desenho; os arquivos continuam onde estão.
// ---------------------------------------------------------------------------
class ChapterStore : public QObject
{
public:
    struct Chapter { QString id; QString name; QStringList pages; };

    static ChapterStore *instance()
    {
        static ChapterStore *s = new ChapterStore();
        return s;
    }
    std::function<void()> onChanged;   // a galeria redesenha
    QList<std::function<void()>> listeners;

    QList<Chapter> chapters() const
    {
        QList<Chapter> out;
        KConfigGroup cfg = KSharedConfig::openConfig()->group("NanquimChapters");
        Q_FOREACH (const QString &id, cfg.readEntry("list", QStringList())) {
            KConfigGroup c = KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id);
            out << Chapter{id, c.readEntry("name", QString()), c.readEntry("pages", QStringList())};
        }
        return out;
    }
    Chapter chapter(const QString &id) const
    {
        Q_FOREACH (const Chapter &c, chapters()) if (c.id == id) return c;
        return Chapter();
    }
    QString create(const QString &name)
    {
        const QString id = QUuid::createUuid().toString(QUuid::Id128).left(12);
        KConfigGroup cfg = KSharedConfig::openConfig()->group("NanquimChapters");
        QStringList list = cfg.readEntry("list", QStringList());
        list.prepend(id);
        cfg.writeEntry("list", list);
        KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id).writeEntry("name", name);
        changed();
        return id;
    }
    void rename(const QString &id, const QString &name)
    {
        KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id).writeEntry("name", name);
        changed();
    }
    void remove(const QString &id)
    {
        KConfigGroup cfg = KSharedConfig::openConfig()->group("NanquimChapters");
        QStringList list = cfg.readEntry("list", QStringList());
        list.removeAll(id);
        cfg.writeEntry("list", list);
        KSharedConfig::openConfig()->deleteGroup(QStringLiteral("NanquimChapter-") + id);
        changed();
    }
    bool addPage(const QString &id, const QString &path)
    {
        if (id.isEmpty() || path.isEmpty()) return false;
        KConfigGroup c = KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id);
        QStringList pages = c.readEntry("pages", QStringList());
        if (pages.contains(path)) return false;
        pages << path;
        c.writeEntry("pages", pages);
        changed();
        return true;
    }
    void removePage(const QString &id, const QString &path)
    {
        KConfigGroup c = KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id);
        QStringList pages = c.readEntry("pages", QStringList());
        pages.removeAll(path);
        c.writeEntry("pages", pages);
        changed();
    }
    // duas versões da mesma página viraram um arquivo só: ele fica no lugar que uma das duas tinha
    void joinPages(const QString &gone, const QString &kept)
    {
        Q_FOREACH (const Chapter &c, chapters()) {
            if (!c.pages.contains(gone)) continue;
            KConfigGroup g = KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + c.id);
            QStringList pages = c.pages;
            if (pages.contains(kept)) pages.removeAll(gone);
            else pages[pages.indexOf(gone)] = kept;
            const int stage = qMax(status(c.id, gone), status(c.id, kept));
            g.writeEntry("pages", pages);
            setStatus(c.id, gone, 0);
            setStatus(c.id, kept, stage);
        }
    }
    // etapa da página: 0 rascunho, 1 arte-final, 2 pronta
    int status(const QString &id, const QString &path) const
    {
        KConfigGroup c = KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id);
        Q_FOREACH (const QString &entry, c.readEntry("status", QStringList())) {
            const int sep = entry.indexOf(QLatin1Char('|'));
            if (sep > 0 && entry.mid(sep + 1) == path) return qBound(0, entry.left(sep).toInt(), 2);
        }
        return 0;
    }
    void setStatus(const QString &id, const QString &path, int value)
    {
        KConfigGroup c = KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id);
        QStringList list = c.readEntry("status", QStringList());
        for (int i = list.size() - 1; i >= 0; --i) {
            const int sep = list[i].indexOf(QLatin1Char('|'));
            if (sep > 0 && list[i].mid(sep + 1) == path) list.removeAt(i);
        }
        if (value > 0) list << QStringLiteral("%1|%2").arg(value).arg(path);
        c.writeEntry("status", list);
        changed();
    }
    // formato das páginas novas (índice em CHAPTER_FORMATS)
    int format(const QString &id) const
    {
        return qBound(0, KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id).readEntry("format", 0), 3);
    }
    void setFormat(const QString &id, int value)
    {
        KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id).writeEntry("format", value);
        changed();
    }
    // leitura das páginas em dupla: mangá (da direita para a esquerda) ou ocidental.
    // Sem escolha, capítulo de mangá B4 lê como mangá.
    bool rtl(const QString &id) const
    {
        return KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id).readEntry("rtl", format(id) == 0);
    }
    void setRtl(const QString &id, bool on)
    {
        KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id).writeEntry("rtl", on);
        changed();
    }
    // de que capítulo é a página, a etapa e a posição: lido das configurações uma
    // vez e guardado; a grade da tela inicial pergunta isso a cada página desenhada
    struct PageInfo { QString chapterId; QString chapterName; int stage = 0; int index = -1; };
    PageInfo info(const QString &path) const
    {
        if (m_dirty) rebuildIndex();
        return m_index.value(path);
    }
    void movePage(const QString &id, const QString &path, int delta)
    {
        KConfigGroup c = KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + id);
        QStringList pages = c.readEntry("pages", QStringList());
        const int i = pages.indexOf(path);
        const int j = i + delta;
        if (i < 0 || j < 0 || j >= pages.size()) return;
        pages.move(i, j);
        c.writeEntry("pages", pages);
        changed();
    }

private:
    void rebuildIndex() const
    {
        m_index.clear();
        Q_FOREACH (const Chapter &c, chapters()) {
            QHash<QString, int> stages;
            KConfigGroup g = KSharedConfig::openConfig()->group(QStringLiteral("NanquimChapter-") + c.id);
            Q_FOREACH (const QString &entry, g.readEntry("status", QStringList())) {
                const int sep = entry.indexOf(QLatin1Char('|'));
                if (sep > 0) stages.insert(entry.mid(sep + 1), qBound(0, entry.left(sep).toInt(), 2));
            }
            for (int i = 0; i < c.pages.size(); i++) {
                if (m_index.contains(c.pages[i])) continue;   // página em dois capítulos: vale o primeiro
                PageInfo pi;
                pi.chapterId = c.id;
                pi.chapterName = c.name;
                pi.stage = stages.value(c.pages[i], 0);
                pi.index = i;
                m_index.insert(c.pages[i], pi);
            }
        }
        m_dirty = false;
    }
    mutable QHash<QString, PageInfo> m_index;
    mutable bool m_dirty = true;

    void changed()
    {
        m_dirty = true;
        KSharedConfig::openConfig()->sync();
        for (const auto &f : listeners) f();
    }
};

QString chapterNameOf(const QString &path)
{
    if (path.isEmpty()) return QString();
    return ChapterStore::instance()->info(path).chapterName;
}

// ícone (miniatura) de um desenho, pelo mesmo cache dos recentes
QUrl urlForPath(const QString &path)
{
    Q_FOREACH (const QUrl &url, KisRecentFilesManager::instance()->recentUrlsLatestFirst()) {
#ifdef Q_OS_ANDROID
        if (url.toLocalFile() == path) return url;
#else
        if (url.toDisplayString(QUrl::PreferLocalFile) == path) return url;
#endif
    }
    return QUrl::fromLocalFile(path);
}

QString displayNameFor(const QString &path)
{
    QString name = QUrl(path).fileName();
    if (name.isEmpty()) name = QFileInfo(path).fileName();
    const QUrl url = urlForPath(path);
    if (!url.fileName().isEmpty()) name = url.fileName();
    return name;
}

// página nova criada dentro de um capítulo: entra nele quando for salva pela primeira vez
void attachDocumentToChapter(KisDocument *doc, const QString &chapterId)
{
    if (!doc || chapterId.isEmpty()) return;
    QPointer<KisDocument> guard(doc);
    auto connection = std::make_shared<QMetaObject::Connection>();
    *connection = QObject::connect(doc, &KisDocument::sigSavingFinished, doc, [guard, chapterId, connection](const QString &filePath) {
        if (filePath.contains(QLatin1String("krita-backup")) || filePath.contains(QLatin1String("autosave"))) return;
        ChapterStore::instance()->addPage(chapterId, filePath);
        QObject::disconnect(*connection);
    });
}

QString s_pendingChapter;   // capítulo aberto na galeria quando a página nova foi criada

// ---------------------------------------------------------------------------
// Abrir página com aviso: páginas grandes levavam ~10 s sem nenhum sinal na
// tela. Um véu escuro com o nome e o tamanho aparece antes de o Krita começar
// a ler o arquivo (o carregamento trava a tela, então o véu é pintado e só
// depois a leitura começa) e some quando a página aparece.
// ---------------------------------------------------------------------------
// De onde a página sai ao abrir (a miniatura tocada, em coordenadas da janela)
// e a foto dela. Quem abre preenche logo antes de chamar openPageWithFeedback.
QRect s_openFrom;
// QPixmap não pode existir antes do QGuiApplication (o Qt aborta ao carregar a
// biblioteca), então ele nasce no primeiro uso e nunca é destruído
QPixmap &openShot() { static QPixmap *p = new QPixmap; return *p; }

// Onde fica a área de desenho na janela (a última vez que um desenho apareceu).
// A página da transição cresce até caber nela, como o "Ajustar visualização".
QRect &canvasAreaSlot() { static QRect r; return r; }

QRect storedCanvasArea(QWidget *window)
{
    QRect r = canvasAreaSlot();
    if (r.isEmpty()) {
        r = KSharedConfig::openConfig()->group("Nanquim").readEntry("canvasArea", QRect());
        canvasAreaSlot() = r;
    }
    // girar o tablet muda a janela: área guardada que não cabe mais não vale
    if (!window || r.isEmpty() || !window->rect().contains(r)) return QRect();
    return r;
}

void rememberCanvasArea(KisMainWindow *mw)
{
    if (!mw) return;
    KisView *view = mw->activeView();
    if (!view || !view->isVisible() || view->width() < 200 || view->height() < 200) return;
    const QRect r(view->mapTo(mw, QPoint(0, 0)), view->size());
    if (r == canvasAreaSlot()) return;
    canvasAreaSlot() = r;
    KSharedConfig::openConfig()->group("Nanquim").writeEntry("canvasArea", r);
}

// a página do tamanho da imagem, centrada e cabendo na área (como o Krita mostra ao abrir)
QRectF fitPageInto(const QSizeF &page, const QRect &area)
{
    if (page.isEmpty() || area.isEmpty()) return QRectF();
    QSizeF to = page;
    to.scale(QSizeF(area.size()), Qt::KeepAspectRatio);
    return QRectF(area.center().x() + 0.5 - to.width() / 2, area.center().y() + 0.5 - to.height() / 2,
                  to.width(), to.height());
}

void setOpenOrigin(QWidget *from, const QRect &local, const QPixmap &shot)
{
    s_openFrom = QRect();
    openShot() = QPixmap();
    if (!from || shot.isNull() || local.isEmpty()) return;
    QWidget *win = from->window();
    s_openFrom = QRect(from->mapTo(win, local.topLeft()), local.size());
    openShot() = shot;
}

class OpeningVeil : public QWidget
{
public:
    OpeningVeil(QWidget *parent, const QString &name, const QString &detail,
                const QRect &from = QRect(), const QPixmap &shot = QPixmap())
        : QWidget(parent), m_name(name), m_detail(detail), m_from(from), m_shot(shot)
    {
        setObjectName(QStringLiteral("nanquimOpeningVeil"));
        setAttribute(Qt::WA_TransparentForMouseEvents, false);
        setFocusPolicy(Qt::NoFocus);
        m_spin.setInterval(16);
        QObject::connect(&m_spin, &QTimer::timeout, this, [this]() { m_angle = (m_angle + 6) % 360; update(); });
        // com a página crescendo não há círculo: a leitura do arquivo trava a tela e ele congelaria
        if (!hasGrowth()) m_spin.start();
        if (hasGrowth()) {
            // a página cresce da miniatura até caber na tela (curva de saída forte)
            m_grow = new QVariantAnimation(this);
            nqTrackAnimation(m_grow, QStringLiteral("Página crescendo ao abrir"));
            m_grow->setStartValue(0.0);
            m_grow->setEndValue(1.0);
            m_grow->setDuration(GROW_MS);
            m_grow->setEasingCurve(uiEaseOut());
            QObject::connect(m_grow, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
                m_p = v.toReal();
                update();
            });
        }
    }
    static const int GROW_MS = NanquimTheme::Ui::MotionSlow;
    bool hasGrowth() const { return !m_shot.isNull() && !m_from.isEmpty(); }
    void start() { if (m_grow) m_grow->start(); }
    // some em 180 ms com curva de saída e se apaga (a área de desenho já está por baixo, alinhada)
    void fadeAndClose()
    {
        if (m_closing) return;
        m_closing = true;
        QVariantAnimation *fade = new QVariantAnimation(this);
        nqTrackAnimation(fade, QStringLiteral("Véu de abertura sumindo"));
        fade->setStartValue(1.0);
        fade->setEndValue(0.0);
        fade->setDuration(NanquimTheme::Ui::MotionFast);
        fade->setEasingCurve(uiEaseOut());
        QObject::connect(fade, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_alpha = v.toReal();
            update();
        });
        QObject::connect(fade, &QVariantAnimation::finished, this, [this]() { deleteLater(); });
        fade->start();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        g.setOpacity(m_alpha);
        if (hasGrowth()) {
            // o fundo vira a cor da área de desenho junto com o crescimento; a página vai até o
            // lugar exato em que o Krita vai mostrá-la, então a troca no fim não dá pulo
            QColor fade = KisConfig(true).canvasBorderColor();
            fade.setAlpha(qRound(255 * qMin(1.0, m_p * 1.4)));
            g.fillRect(rect(), fade);
            const QSizeF pageSize = QSizeF(m_shot.size()) / m_shot.devicePixelRatio();
            QRectF target = fitPageInto(pageSize, storedCanvasArea(this));
            if (target.isEmpty()) {
                QSizeF to = pageSize;
                to.scale(QSizeF(rect().adjusted(32, 32, -32, -140).size()), Qt::KeepAspectRatio);
                target = QRectF(width() / 2.0 - to.width() / 2, 32 + (height() - 172 - to.height()) / 2,
                                to.width(), to.height());
            }
            const QRectF start(m_from);
            const QRectF now(start.left() + (target.left() - start.left()) * m_p,
                             start.top() + (target.top() - start.top()) * m_p,
                             start.width() + (target.width() - start.width()) * m_p,
                             start.height() + (target.height() - start.height()) * m_p);
            QPainterPath clip;
            clip.addRoundedRect(now, 4, 4);
            g.save();
            g.setClipPath(clip);
            g.fillPath(clip, QColor(0xf3, 0xee, 0xe3));
            g.drawPixmap(now, m_shot, QRectF(m_shot.rect()));
            g.restore();
            if (m_p < 1.0) return;   // o aviso só aparece com a página já no lugar
            // "Abrindo…" escrito uma vez, embaixo da página (ou numa pílula sobre ela, se não couber)
            QFont lf = font();
            lf.setPixelSize(14);
            lf.setWeight(QFont::DemiBold);
            g.setFont(lf);
            const QString label = QFontMetrics(lf).elidedText(m_name, Qt::ElideMiddle, width() - 64);
            const int lw = QFontMetrics(lf).horizontalAdvance(label) + 32;
            QRectF pill(width() / 2.0 - lw / 2.0, target.bottom() + 12, lw, 34);
            if (pill.bottom() > height() - 8) pill.moveBottom(target.bottom() - 16);
            g.setPen(Qt::NoPen);
            g.setBrush(nqAlpha(NanquimTheme::palette().bg, 215));
            g.drawRoundedRect(pill, 17, 17); // pílula
            g.setPen(QColor(0xcf, 0xca, 0xbf));
            g.drawText(pill, Qt::AlignCenter, label);
            return;
        } else {
            g.fillRect(rect(), nqAlpha(NanquimTheme::palette().bg, 215));
        }
        QFont f = font();
        f.setPixelSize(16);
        f.setWeight(QFont::DemiBold);
        QFont s = font();
        s.setPixelSize(12);
        const int textW = qMax(QFontMetrics(f).horizontalAdvance(m_name), QFontMetrics(s).horizontalAdvance(m_detail));
        const int w = qMin(width() - 48, textW + 120);
        const QRectF card((width() - w) / 2.0, height() / 2.0 - 44, w, 88);
        g.setPen(QPen(QColor(0x61, 0x5e, 0x56), 1));
        g.setBrush(QColor(0x3d, 0x3c, 0x37));
        g.drawRoundedRect(card, 14, 14);
        const QRectF ring(card.left() + 24, card.center().y() - 16, 32, 32);
        g.setPen(QPen(NanquimTheme::palette().border3, 4));
        g.drawEllipse(ring);
        g.setPen(QPen(NanquimTheme::palette().accentLight, 4, Qt::SolidLine, Qt::RoundCap));
        g.drawArc(ring, -m_angle * 16, 100 * 16);
        const QRectF text(ring.right() + 16, card.top() + 18, card.right() - ring.right() - 36, 52);
        g.setFont(f);
        g.setPen(NanquimTheme::palette().text);
        g.drawText(QRectF(text.left(), text.top(), text.width(), 26), Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetrics(f).elidedText(m_name, Qt::ElideMiddle, int(text.width())));
        g.setFont(s);
        g.setPen(NanquimTheme::palette().textMuted);
        g.drawText(QRectF(text.left(), text.top() + 28, text.width(), 22), Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetrics(s).elidedText(m_detail, Qt::ElideRight, int(text.width())));
    }
    void mousePressEvent(QMouseEvent *e) override { e->accept(); }   // toques não passam enquanto abre
private:
    QString m_name, m_detail;
    QRect m_from;
    QPixmap m_shot;
    QTimer m_spin;
    QVariantAnimation *m_grow = nullptr;
    int m_angle = 0;
    qreal m_p = 0.0;
    qreal m_alpha = 1.0;
    bool m_closing = false;
};

void openPageWithFeedback(KisMainWindow *mw, const QString &path)
{
    if (!mw || path.isEmpty()) return;
    if (mw->findChild<QWidget*>(QStringLiteral("nanquimOpeningVeil"))) return;   // já está abrindo uma
    const qint64 bytes = QFileInfo(path).size();
    const QString size = bytes >= 1048576 ? i18n("%1 MB", QLocale().toString(bytes / 1048576.0, 'f', 0))
                                          : QString();
    const QString detail = bytes >= 50 * 1048576
            ? i18n("%1 · páginas grandes levam alguns segundos", size)
            : (size.isEmpty() ? i18n("Só um instante") : size);
    QString name = QFileInfo(path).completeBaseName();
    // a página sai da miniatura tocada (se quem chamou disse de onde)
    const QRect from = s_openFrom;
    const QPixmap shot = openShot();
    s_openFrom = QRect();
    openShot() = QPixmap();
    OpeningVeil *veil = new OpeningVeil(mw, i18n("Abrindo %1…", name), detail, from, shot);
    veil->setGeometry(mw->rect());
    veil->show();
    veil->raise();
    veil->repaint();
    veil->start();
    QPointer<OpeningVeil> veilGuard(veil);
    QPointer<KisMainWindow> mwGuard(mw);
    auto close = [veilGuard]() { if (veilGuard) veilGuard->fadeAndClose(); };
    // tempo de abertura da página (medidor em Configurações > Desempenho)
    auto openClock = std::make_shared<QElapsedTimer>();
    openClock->start();
    const QString openName = QStringLiteral("%1 (%2 MB)").arg(QFileInfo(path).fileName())
                                 .arg(qRound(QFileInfo(path).size() / 1048576.0));
    QObject::connect(KisPart::instance(), &KisPart::sigViewAdded, veil, [close, mwGuard, openClock, openName](KisView *) {
        KisUsageLogger::log(QStringLiteral("[Nanquim] abertura: sigViewAdded disparado"));
        nqLogTiming(QStringLiteral("Abrir página até aparecer: ") + openName, openClock->elapsed());
        QTimer::singleShot(200, close);
        QTimer::singleShot(600, mwGuard.data(), [mwGuard]() { rememberCanvasArea(mwGuard); });
    });
    QTimer::singleShot(60000, veil, close);   // nunca fica preso
    // espera o véu chegar à tela (e a página terminar de crescer) antes de a
    // leitura travar o app
    const int delay = veil->hasGrowth() ? OpeningVeil::GROW_MS + 40 : 60;
    QTimer::singleShot(delay, mw, [mwGuard, path, close, openName]() {
        if (!mwGuard) { close(); return; }
        KisUsageLogger::log(QStringLiteral("[Nanquim] abertura: iniciando openDocument (%1)")
                            .arg(QFileInfo(path).fileName()));
        QElapsedTimer readClock;
        readClock.start();
        const bool ok = mwGuard->openDocument(path, KisMainWindow::None);
        nqLogTiming(QStringLiteral("Ler o arquivo: ") + openName, readClock.elapsed());
        KisUsageLogger::log(QStringLiteral("[Nanquim] abertura: openDocument retornou %1")
                            .arg(ok ? QStringLiteral("ok") : QStringLiteral("falhou")));
        if (!ok) close();
        else QTimer::singleShot(400, mwGuard.data(), close);
    });
}


void focusBarOpenPage(KisMainWindow *mw, const QString &path)
{
    openPageWithFeedback(mw, path);
}

void refreshFocusBarInfo(KisMainWindow *mw)
{
    if (!mw) return;
    QFrame *bar = mw->findChild<QFrame*>(QStringLiteral("nanquimFocusBar"));
    if (!bar) return;
    KisView *view = mw->activeView();
    const QString path = (view && view->document()) ? view->document()->path() : QString();
    QString title = path.isEmpty()
            ? (view && view->document() ? view->document()->caption().trimmed() : QStringLiteral("Nanquim"))
            : displayNameFor(path);
    if (title.endsWith(QLatin1String(".kra"), Qt::CaseInsensitive)) title.chop(4);
    if (title.isEmpty()) title = QStringLiteral("Nanquim");

    const ChapterStore::PageInfo info = ChapterStore::instance()->info(path);
    int curIdx = 1;
    int total = 1;
    QString prevPath;
    QString nextPath;
    if (!info.chapterId.isEmpty()) {
        const QStringList pages = ChapterStore::instance()->chapter(info.chapterId).pages;
        const int i = pages.indexOf(path);
        total = qMax(1, pages.size());
        curIdx = qMax(1, i + 1);
        if (i > 0) prevPath = pages.at(i - 1);
        if (i >= 0 && i + 1 < pages.size()) nextPath = pages.at(i + 1);
    }
    bar->setProperty("nanquimFocusPrevPath", prevPath);
    bar->setProperty("nanquimFocusNextPath", nextPath);

    if (QPushButton *hdr = bar->findChild<QPushButton*>(QStringLiteral("nanquimFocusHeader"))) {
        const QFontMetrics fm(hdr->font());
        const QString shortName = fm.elidedText(title, Qt::ElideRight, 48);
        hdr->setText(QStringLiteral("%1\np. %2").arg(shortName).arg(curIdx));
    }
    if (QLabel *lbl = bar->findChild<QLabel*>(QStringLiteral("nanquimFocusPageLabel"))) {
        lbl->setText(QStringLiteral("%1/%2").arg(curIdx).arg(total));
    }
    if (QToolButton *prev = bar->findChild<QToolButton*>(QStringLiteral("nanquimFocusPrev"))) {
        prev->setEnabled(!prevPath.isEmpty());
    }
    if (QToolButton *next = bar->findChild<QToolButton*>(QStringLiteral("nanquimFocusNext"))) {
        next->setEnabled(!nextPath.isEmpty());
    }
}

void createPage(const PagePreset &p)
{
    const KoColorSpace *cs = KoColorSpaceRegistry::instance()->rgb8();
    KisDocument *doc = KisPart::instance()->createDocument();
    KoColor white(Qt::white, cs);
    if (!doc->newImage(i18n(p.name), p.width, p.height, cs, white, KisConfig::RASTER_LAYER, 2, QString(), p.dpi / 72.0)) {
        delete doc;
        return;
    }
    doc->setModified(false);
    attachDocumentToChapter(doc, s_pendingChapter);
    KisPart::instance()->startCustomDocument(doc);
}

QToolButton *makeMoreButton(KisMainWindow *mw, QWidget *parent)
{
    QToolButton *more = new QToolButton(parent);
    more->setIcon(designIcon(Svg::MORE));
    more->setIconSize(QSize(22, 22));
    more->setToolTip(i18n("Mais opções"));
    more->setFocusPolicy(Qt::NoFocus);
    QMenu *moreMenu = new QMenu(more);
    QObject::connect(moreMenu, &QMenu::aboutToShow, mw, [mw, moreMenu]() {
        moreMenu->clear();
        Q_FOREACH (QAction *a, mw->menuBar()->actions()) {
            moreMenu->addAction(a);
        }
    });
    more->setMenu(moreMenu);
    more->setPopupMode(QToolButton::InstantPopup);
    return more;
}


void showWelcome(KisMainWindow *mw, bool startAtGuide);
void showChapterSheet(KisMainWindow *mw, const QString &chapterId, std::function<void(const QString &)> done);
void showJoinVersionsSheet(KisMainWindow *mw, const QStringList &paths, std::function<void()> done);


// formato das páginas novas de um capítulo (o "+ Nova página" de dentro dele)
const PagePreset CHAPTER_FORMATS[] = {
    {"Mangá B4", "B4 · 600 dpi", 6071, 8598, 600},
    {"Comic americano", "400 dpi", 2650, 4100, 400},
    {"A4", "300 dpi", 2480, 3508, 300},
    {"Webtoon", "800 px", 800, 12800, 72},
};
const int CHAPTER_FORMAT_COUNT = int(sizeof(CHAPTER_FORMATS) / sizeof(CHAPTER_FORMATS[0]));

// recentes com filtro "sem capítulo" além da busca
const QString LOOSE_ID = QStringLiteral("__loose__");   // aba "Páginas soltas"

// dados extras que a grade da tela inicial lê de cada página
const int ROLE_STAGE = Qt::UserRole + 60;          // etapa (só páginas de capítulo)
const int ROLE_CHAPTER_NAME = Qt::UserRole + 61;
const int ROLE_CONTINUE = Qt::UserRole + 62;       // a página do "Continuar"
const int ROLE_SELECTED = Qt::UserRole + 63;       // marcada no modo Selecionar

// recentes filtrados por capítulo (ou páginas soltas), etapa e busca
class RecentsFilter : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;
    void setLooseOnly(bool on) { setChapter(on ? LOOSE_ID : QString()); }
    // "" todas; LOOSE_ID só as soltas; senão, as páginas desse capítulo, na ordem dele
    void setChapter(const QString &id) { m_chapter = id; refilter(); }
    QString chapter() const { return m_chapter; }
    // -1: todas as etapas; 0 rascunho, 1 arte-final, 2 pronta (só páginas de capítulo)
    void setStage(int stage) { m_stage = stage; invalidateFilter(); }
    int stage() const { return m_stage; }
    void setContinuePath(const QString &path) { if (path != m_continue) { m_continue = path; touchAll(); } }
    void setSelection(const QSet<QString> &paths) { m_selected = paths; touchAll(); }
    void refilter()
    {
        invalidate();
        sort(!m_chapter.isEmpty() && m_chapter != LOOSE_ID ? 0 : -1);
    }
    QVariant data(const QModelIndex &index, int role) const override
    {
        if (role == ROLE_STAGE || role == ROLE_CHAPTER_NAME || role == ROLE_CONTINUE || role == ROLE_SELECTED) {
            const QString path = QSortFilterProxyModel::data(index, Qt::ToolTipRole).toString();
            if (role == ROLE_CONTINUE) return !path.isEmpty() && path == m_continue;
            if (role == ROLE_SELECTED) return m_selected.contains(path);
            const ChapterStore::PageInfo pi = ChapterStore::instance()->info(path);
            if (pi.chapterId.isEmpty()) return QVariant();
            return role == ROLE_STAGE ? QVariant(pi.stage) : QVariant(pi.chapterName);
        }
        return QSortFilterProxyModel::data(index, role);
    }
protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override
    {
        if (!QSortFilterProxyModel::filterAcceptsRow(row, parent)) return false;
        if (m_chapter.isEmpty() && m_stage < 0) return true;
        const QString path = sourceModel()->index(row, 0, parent).data(Qt::ToolTipRole).toString();
        const ChapterStore::PageInfo pi = ChapterStore::instance()->info(path);
        if (m_chapter == LOOSE_ID) {
            if (!pi.chapterId.isEmpty()) return false;
        } else if (!m_chapter.isEmpty() && pi.chapterId != m_chapter) {
            return false;
        }
        if (m_stage >= 0) return !pi.chapterId.isEmpty() && pi.stage == m_stage;
        return true;
    }
    bool lessThan(const QModelIndex &l, const QModelIndex &r) const override
    {
        return ChapterStore::instance()->info(l.data(Qt::ToolTipRole).toString()).index
                < ChapterStore::instance()->info(r.data(Qt::ToolTipRole).toString()).index;
    }
private:
    void touchAll()
    {
        if (rowCount() > 0) Q_EMIT dataChanged(index(0, 0), index(rowCount() - 1, 0));
    }
    QString m_chapter;
    int m_stage = -1;
    QString m_continue;
    QSet<QString> m_selected;
};
