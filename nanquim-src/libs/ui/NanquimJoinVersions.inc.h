/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// Juntar duas versões do mesmo desenho (o original e uma cópia que nasceu de um salvamento
// automático): um arquivo só, no lugar do original, com o processo gravado dos dois.
// Incluído por NanquimTabletUi.cpp.

struct JoinVersions {
    QString drawing;   // de onde vem o desenho que fica
    QString keep;      // o arquivo que fica (o original)
    QString drop;      // o arquivo que some
    // resultado
    QString error;
    QString recording; // número da gravação que passa a ser deste arquivo
};

// Número e gravação de dentro de um .kra, sem abrir o desenho
QPair<QString, QByteArray> recordingInside(const QString &path)
{
    QScopedPointer<KoStore> store(KoStore::createStore(path, KoStore::Read, "", KoStore::Zip));
    if (!store || store->bad() || !store->open(QStringLiteral("maindoc.xml"))) return {};
    const QByteArray xml = store->read(store->size());
    store->close();
    QDomDocument doc;
    if (!doc.setContent(xml)) return {};
    const QString image = doc.documentElement().firstChildElement(QStringLiteral("IMAGE")).attribute(QStringLiteral("name"));
    const QString note = image + QStringLiteral("/annotations/") + QLatin1String(TimelapseStore::NOTE);
    if (!store->hasFile(note) || !store->open(note)) return {};
    const QByteArray data = store->read(store->size());
    store->close();
    const int nl = data.indexOf('\n');
    if (nl != 32) return {};
    return {QString::fromLatin1(data.left(nl)), data.mid(nl + 1)};
}

QByteArray contentHash(const QString &path)
{
    QFile f(path);
    QCryptographicHash hash(QCryptographicHash::Sha1);
    return f.open(QIODevice::ReadOnly) && hash.addData(&f) ? hash.result() : QByteArray();
}

// Escreve por cima sem trocar o arquivo: no Android o endereço dele precisa continuar o mesmo
bool overwriteFile(const QString &from, const QString &to)
{
    const QByteArray wanted = contentHash(from);
    if (wanted.isEmpty()) return false;
    {
        QFile in(from), out(to);
        if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
        while (!in.atEnd()) {
            const QByteArray part = in.read(1 << 20);
            if (part.isEmpty() || out.write(part) != part.size()) return false;
        }
        if (!out.flush()) return false;
    }
    return contentHash(to) == wanted;
}

// os mesmos backups que o Krita faz ao salvar: no Android numa pasta só, no PC ao lado do arquivo
QString backupFolder()
{
#ifdef Q_OS_ANDROID
    return KisAutoSaveRecoveryDialog::autoSaveLocation();
#else
    return QString();
#endif
}
QString backupOf(const QString &path)
{
    const QString dir = backupFolder();
    return (dir.isEmpty() ? path : dir + QLatin1Char('/') + QFileInfo(path).fileName()) + QLatin1Char('~');
}

// Roda fora da interface. Só mexe no arquivo que fica depois de guardar como ele estava.
void joinVersionsWork(JoinVersions &job, const QString &drawingKnown, const QString &otherKnown)
{
    const QString other = job.drawing == job.keep ? job.drop : job.keep;
    // como a versão que sai estava: fica ao lado dos outros backups, com ~ no nome
    const QString backupDir = backupFolder();
    if (!KisBackup::simpleBackupFile(other, backupDir)) {
        job.error = i18n("Não deu para guardar uma cópia de segurança. Veja se há espaço livre.");
        return;
    }
    const QString backup = backupOf(other);

    // as gravações: a que está neste aparelho vale mais que a de dentro do arquivo, que é de quando salvou
    QTemporaryDir temp;
    const auto fetch = [&temp](const QString &path, const QString &known, const QString &name, QString *noted) {
        const QPair<QString, QByteArray> inside = recordingInside(path);
        *noted = inside.first;
        Q_FOREACH (const QString &id, QStringList({known, inside.first})) {
            if (!id.isEmpty() && QFile::exists(TimelapseStore::fileOf(id))) return TimelapseStore::fileOf(id);
        }
        QFile out(temp.filePath(name));
        if (inside.second.isEmpty() || !out.open(QIODevice::WriteOnly) || out.write(inside.second) != inside.second.size()) return QString();
        return out.fileName();
    };
    QString drawingNoted, otherNoted;
    const QString after = fetch(job.drawing, drawingKnown, QStringLiteral("depois"), &drawingNoted);
    const QString before = fetch(other, otherKnown, QStringLiteral("antes"), &otherNoted);
    // o número de dentro do desenho que fica é o que vai ser procurado quando ele abrir
    job.recording = !drawingNoted.isEmpty() ? drawingNoted : !drawingKnown.isEmpty() ? drawingKnown
                  : !otherKnown.isEmpty() ? otherKnown : otherNoted;
    const QString joined = temp.filePath(QStringLiteral("junto"));
    const bool any = NanquimTimelapse::join(before, after, joined);

    if (job.drawing != job.keep && !overwriteFile(job.drawing, job.keep)) {
        const bool back = overwriteFile(backup, job.keep);
        job.error = back ? i18n("Não deu para gravar no arquivo original. Ele continua como estava.")
                         : i18n("Não deu para gravar no arquivo original. Uma cópia dele ficou em %1", backup);
        return;
    }
    if (any && !job.recording.isEmpty()) {
        QDir().mkpath(TimelapseStore::dir());
        QMutexLocker lock(&NanquimTimelapse::fileMutex());
        QFile in(joined);
        QSaveFile out(TimelapseStore::fileOf(job.recording));
        if (in.open(QIODevice::ReadOnly) && out.open(QIODevice::WriteOnly)) {
            while (!in.atEnd()) out.write(in.read(1 << 20));
            out.commit();
        }
    }
}

bool deletePageFile(const QString &path)
{
#ifdef Q_OS_ANDROID
    if (path.startsWith(QLatin1String("content:"))) {
        QAndroidJniEnvironment env;
        const QAndroidJniObject resolver = QtAndroid::androidContext().callObjectMethod("getContentResolver", "()Landroid/content/ContentResolver;");
        const QAndroidJniObject uri = QAndroidJniObject::callStaticObjectMethod("android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
                                                                                QAndroidJniObject::fromString(path).object<jstring>());
        const bool ok = QAndroidJniObject::callStaticMethod<jboolean>("android/provider/DocumentsContract", "deleteDocument",
                                                                      "(Landroid/content/ContentResolver;Landroid/net/Uri;)Z", resolver.object(), uri.object());
        if (env->ExceptionCheck()) {   // a pasta não deixa apagar
            env->ExceptionClear();
            return false;
        }
        return ok;
    }
#endif
    return QFile::remove(path);
}

void finishJoin(KisMainWindow *mw, const JoinVersions &job)
{
    // a gravação agora é do arquivo que fica; a outra não serve mais para nada
    const QString ofKeep = TimelapseStore::idOfPath(job.keep), ofDrop = TimelapseStore::idOfPath(job.drop);
    TimelapseStore::index().remove(QStringLiteral("arquivo/") + TimelapseStore::hashOf(job.drop));
    if (!job.recording.isEmpty()) {
        TimelapseStore::remember(job.recording, job.keep);
        Q_FOREACH (const QString &id, QStringList({ofKeep, ofDrop})) {
            if (id.isEmpty() || id == job.recording || !QFile::exists(TimelapseStore::fileOf(job.recording))) continue;
            TimelapseStore::index().remove(QStringLiteral("gravacao/") + id);
            TimelapseStore::index().remove(QStringLiteral("origem/") + id);
            QFile::remove(TimelapseStore::fileOf(id));
        }
    }
    ChapterStore::instance()->joinPages(job.drop, job.keep);
    const QUrl url = urlForPath(job.keep);
    mw->removeRecentFile(job.drop);
    const bool gone = deletePageFile(job.drop);
    // o backup antigo da cópia também sai: o desenho dela já está no arquivo que fica
    if (job.drawing == job.drop && backupOf(job.drop) != backupOf(job.keep)) QFile::remove(backupOf(job.drop));
    KisPart::instance()->addRecentURLToAllMainWindows(url);
    KisRecentFileIconCache::instance()->reloadFileIcon(url);
    s_subtitleCache.clear();
    showToast(mw, gone ? i18n("As duas versões agora são um arquivo só: %1", displayNameFor(job.keep))
                       : i18n("Pronto. O Android não deixou apagar %1; ele saiu da lista e pode ser apagado na pasta", displayNameFor(job.drop)));
}

// Uma das versões, para escolher qual desenho fica
class VersionCard : public QAbstractButton
{
public:
    VersionCard(const QString &path, QWidget *parent) : QAbstractButton(parent), m_url(urlForPath(path)), m_name(displayNameFor(path))
    {
        const QDateTime when = QFileInfo(path).lastModified();
        m_when = when.isValid() ? i18n("Salvo em %1", QLocale().toString(when, QStringLiteral("dd/MM 'às' HH:mm"))) : QString();
        setCheckable(true);
        setMinimumSize(220, 260);
        setAccessibleName(m_name);
        QObject::connect(KisRecentFileIconCache::instance(), &KisRecentFileIconCache::fileIconChanged, this, [this]() { update(); });
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        const NanquimTheme::Palette &tp = NanquimTheme::palette();
        QPainter g(this);
        g.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        g.setPen(QPen(isChecked() ? tp.text : tp.border3, isChecked() ? 2.5 : 1));
        g.setBrush(isDown() ? tp.elevated : tp.bg);
        g.drawRoundedRect(QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5), 10, 10);
        const QRect area = rect().adjusted(14, 14, -14, -64);
        const QPixmap shot = trimmedThumb(KisRecentFileIconCache::instance()->getOrQueueFileIcon(m_url));
        if (!shot.isNull()) {
            const QSize s = shot.size().scaled(area.size(), Qt::KeepAspectRatio);
            g.drawPixmap(QRect(area.center() - QPoint(s.width() / 2, s.height() / 2), s), shot);
        }
        QFont f = font();
        f.setPixelSize(14);
        f.setBold(true);
        g.setFont(f);
        g.setPen(tp.text);
        g.drawText(QRect(14, height() - 54, width() - 28, 22), Qt::AlignCenter, QFontMetrics(f).elidedText(m_name, Qt::ElideMiddle, width() - 28));
        f.setPixelSize(12);
        f.setBold(false);
        g.setFont(f);
        g.setPen(tp.textMuted);
        g.drawText(QRect(14, height() - 32, width() - 28, 20), Qt::AlignCenter, m_when);
    }
private:
    QUrl m_url;
    QString m_name, m_when;
};

void showJoinVersionsSheet(KisMainWindow *mw, const QStringList &paths, std::function<void()> done)
{
    if (paths.size() != 2) return;
    Q_FOREACH (const QString &p, paths) {
        if (KisMimeDatabase::mimeTypeForFile(displayNameFor(p), false) != QLatin1String("application/x-krita")) {
            showToast(mw, i18n("Só dá para juntar arquivos .kra"));
            return;
        }
        if (!QFile::exists(p)) {
            showToast(mw, i18n("Não encontrei %1", displayNameFor(p)));
            return;
        }
        Q_FOREACH (const QPointer<KisDocument> &doc, KisPart::instance()->documents()) {
            if (doc && (doc->path() == p || doc->localFilePath() == p)) {
                showToast(mw, i18n("Feche %1 antes de juntar", displayNameFor(p)));
                return;
            }
        }
    }
    const auto when = [&paths](int i) { return QFileInfo(paths[i]).lastModified(); };
    const int newest = when(1).isValid() && (!when(0).isValid() || when(1) > when(0)) ? 1 : 0;
    // o original: aquele de quem a gravação da outra saiu, ou o que está num capítulo, ou o mais antigo
    int original = 1 - newest;
    const QString ids[] = {TimelapseStore::idOfPath(paths[0]), TimelapseStore::idOfPath(paths[1])};
    const auto comesFrom = [](QString id, const QString &from) {
        for (int i = 0; i < 20 && !id.isEmpty() && !from.isEmpty(); i++) {
            id = TimelapseStore::parentOfId(id);
            if (id == from) return true;
        }
        return false;
    };
    const bool inChapter[] = {!chapterNameOf(paths[0]).isEmpty(), !chapterNameOf(paths[1]).isEmpty()};
    if (comesFrom(ids[0], ids[1])) original = 1;
    else if (comesFrom(ids[1], ids[0])) original = 0;
    else if (inChapter[0] != inChapter[1]) original = inChapter[0] ? 0 : 1;

    QDialog *d = makeSheet(mw, 560);
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(14);
    root->addLayout(sheetHeader(d, i18n("Juntar versões"), i18n("Qual desenho fica?")));
    QHBoxLayout *cards = new QHBoxLayout();
    cards->setSpacing(12);
    QButtonGroup *pick = new QButtonGroup(d);
    for (int i : {original, 1 - original}) {
        VersionCard *card = new VersionCard(paths[i], d);
        pick->addButton(card, i);
        card->setChecked(i == newest);
        cards->addWidget(card, 1);
    }
    root->addLayout(cards);
    auto keep = std::make_shared<int>(original);
    QHBoxLayout *target = new QHBoxLayout();
    QLabel *where = nqLabel(QString(), "nqItem", d, true);
    QPushButton *swap = nqButton(i18n("Usar o outro arquivo"), d, "nqGhost");
    target->addWidget(where, 1);
    target->addWidget(swap);
    root->addLayout(target);
    root->addWidget(nqLabel(i18n("O time-lapse dos dois vira um só. O outro arquivo é apagado, "
                                 "e a versão que não ficou vira uma cópia de segurança com ~ no nome."), "nqSmall", d, true));
    const auto describe = [where, keep, paths]() { where->setText(i18n("Fica no arquivo %1", displayNameFor(paths[*keep]))); };
    describe();
    QObject::connect(swap, &QPushButton::clicked, d, [keep, describe]() { *keep = 1 - *keep; describe(); });
    QHBoxLayout *row = new QHBoxLayout();
    row->setSpacing(10);
    QPushButton *cancel = nqButton(i18n("Cancelar"), d, "nqGhost");
    QPushButton *ok = nqButton(i18n("Juntar"), d, "nqPrimary");
    row->addStretch(1);
    row->addWidget(cancel);
    row->addWidget(ok);
    root->addLayout(row);
    QObject::connect(cancel, &QPushButton::clicked, d, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, d, [=]() {
        for (QWidget *w : std::initializer_list<QWidget*>{ok, cancel, swap}) w->setEnabled(false);
        Q_FOREACH (QAbstractButton *b, pick->buttons()) b->setEnabled(false);
        ok->setText(i18n("Juntando…"));
        auto job = std::make_shared<JoinVersions>();
        job->drawing = paths[pick->checkedId()];
        job->keep = paths[*keep];
        job->drop = paths[1 - *keep];
        const QString drawingId = ids[pick->checkedId()], otherId = ids[1 - pick->checkedId()];
        QPointer<QDialog> sheet(d);
        // pendurado na janela principal: fechar a folha no meio não deixa o trabalho pela metade
        QFutureWatcher<void> *watch = new QFutureWatcher<void>(mw);
        QObject::connect(watch, &QFutureWatcher<void>::finished, mw, [=]() {
            watch->deleteLater();
            if (sheet) sheet->accept();
            if (!job->error.isEmpty()) {
                showToast(mw, job->error);
                return;
            }
            finishJoin(mw, *job);
            if (done) done();
        });
        watch->setFuture(QtConcurrent::run([job, drawingId, otherId]() { joinVersionsWork(*job, drawingId, otherId); }));
    });
    d->open();
}
