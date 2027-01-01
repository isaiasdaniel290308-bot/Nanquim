/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Time-lapse: grava sozinho um passo depois de cada traço, só com os quadradinhos da página que
// mudaram (NanquimTimelapseFile.h). Parado não grava nada, então o vídeo já sai sem as pausas.
//
// A gravação fica num arquivo do app e acompanha o desenho: o .kra leva o número dela numa
// anotação, então renomear ou mudar de pasta não perde nada. Com "Guardar a gravação no .kra",
// salvar põe a gravação inteira na anotação, e o desenho continua gravando em outro aparelho.
// ---------------------------------------------------------------------------
// Cópia da projeção feita pelo agendador da imagem, como no Gravador do Krita.
// O agendador não roda este job junto com traços, salvamentos ou a montagem da
// imagem; ler a projeção direto de outra thread fechava o app (sinal 11).
class NanquimTimelapseCopyJob : public KisSpontaneousJob
{
public:
    NanquimTimelapseCopyJob(KisPaintDeviceSP device, const QRect &rect, std::function<void(KisPaintDeviceSP)> done)
        : m_device(device), m_rect(rect), m_done(std::move(done)) {}
    void run() override
    {
        KisPaintDeviceSP copy = new KisPaintDevice(m_device->colorSpace());
        copy->makeCloneFromRough(m_device, m_rect);
        m_done(copy);
    }
    bool overrides(const KisSpontaneousJob *) override { return false; }
    int levelOfDetail() const override { return 0; }
    QString debugName() const override { return QStringLiteral("NanquimTimelapseCopyJob"); }
private:
    KisPaintDeviceSP m_device;
    QRect m_rect;
    std::function<void(KisPaintDeviceSP)> m_done;
};

namespace TimelapseStore
{
const char *NOTE = "nanquim-timelapse";

QString dir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/timelapse/");
}
QString fileOf(const QString &id) { return dir() + id + QStringLiteral(".nqtl"); }
QString newId() { return QUuid::createUuid().toString(QUuid::Id128); }
QString hashOf(const QString &path)
{
    return QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha1).toHex().left(20));
}
QSettings &index()
{
    static QSettings s(dir() + QStringLiteral("indice.ini"), QSettings::IniFormat);
    return s;
}
QString idOfPath(const QString &path) { return index().value(QStringLiteral("arquivo/") + hashOf(path)).toString(); }
QString pathOfId(const QString &id) { return index().value(QStringLiteral("gravacao/") + id).toString(); }
QString parentOfId(const QString &id) { return index().value(QStringLiteral("origem/") + id).toString(); }
void remember(const QString &id, const QString &path)
{
    index().setValue(QStringLiteral("arquivo/") + hashOf(path), id);
    index().setValue(QStringLiteral("gravacao/") + id, path);
}

std::atomic<bool> &embedCache()
{
    static std::atomic<bool> on{KSharedConfig::openConfig()->group("Nanquim").readEntry("timelapseEmbed", true)};
    return on;
}

// "número\n" + a gravação (que pode vir vazia)
QByteArray payload(const QString &id)
{
    QByteArray data = id.toLatin1() + '\n';
    if (embedCache()) {
        QMutexLocker lock(&NanquimTimelapse::fileMutex());
        QFile file(fileOf(id));
        if (file.size() <= NanquimTimelapse::MAX_BYTES * 2 && file.open(QIODevice::ReadOnly)) data += file.readAll();
    }
    return data;
}

// Gravação que veio dentro de um .kra: entra no lugar da daqui se for mais nova.
void adopt(const QString &id, const QByteArray &recording)
{
    if (recording.isEmpty()) return;
    QBuffer coming;
    coming.setData(recording);
    coming.open(QIODevice::ReadOnly);
    const QVector<NanquimTimelapse::Frame> theirs = NanquimTimelapse::scan(coming);
    if (theirs.isEmpty()) return;
    QMutexLocker lock(&NanquimTimelapse::fileMutex());
    QFile here(fileOf(id));
    if (here.open(QIODevice::ReadOnly)) {
        const QVector<NanquimTimelapse::Frame> ours = NanquimTimelapse::scan(here);
        here.close();
        if (!ours.isEmpty() && ours.last().time >= theirs.last().time) return;
    }
    QDir().mkpath(dir());
    QSaveFile out(fileOf(id));
    if (out.open(QIODevice::WriteOnly) && out.write(recording) == recording.size()) out.commit();
}

// Sai sozinha depois de 3 dias a gravação de um desenho que nunca foi salvo ou que só foi aberto.
void removeOrphans()
{
    const QDateTime limit = QDateTime::currentDateTime().addDays(-3);
    QSettings known(dir() + QStringLiteral("indice.ini"), QSettings::IniFormat);
    const QDir folder(dir());
    Q_FOREACH (const QFileInfo &info, folder.entryInfoList({QStringLiteral("novo-*")}, QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (info.lastModified() < limit) QDir(info.absoluteFilePath()).removeRecursively();
    }
    Q_FOREACH (const QFileInfo &info, folder.entryInfoList({QStringLiteral("*.nqtl*")}, QDir::Files)) {
        if (info.lastModified() >= limit) continue;
        bool useless = !known.contains(QStringLiteral("gravacao/") + info.completeBaseName());
        if (!useless) {
            NanquimTimelapse::Reader reader;
            useless = !reader.open(info.absoluteFilePath()) || reader.frames().size() < 2;
        }
        if (useless) QFile::remove(info.absoluteFilePath());
    }
}
}

// A anotação do desenho aberto guarda só o número. A gravação entra na cópia que o Krita faz da
// imagem para salvar (KisImage::clone), e sai da memória quando o salvamento termina.
class NanquimTimelapseNote : public KisAnnotation
{
public:
    explicit NanquimTimelapseNote(const QString &id)
        : KisAnnotation(QLatin1String(TimelapseStore::NOTE), i18n("Time-lapse do Nanquim"), id.toLatin1() + '\n'), m_id(id) {}
    const QString &id() const { return m_id; }
    QString displayText() const override { return i18n("Gravação do processo deste desenho."); }
    KisAnnotation *clone() const override
    {
        // quem gera uma animação copia a imagem várias vezes ao mesmo tempo: dividem a mesma leitura
        static QMutex mutex;
        static std::weak_ptr<Loaded> recent;
        QMutexLocker lock(&mutex);
        const QFileInfo info(TimelapseStore::fileOf(m_id));
        const QString key = m_id + QString::number(info.size()) + (TimelapseStore::embedCache() ? "+" : "-");
        std::shared_ptr<Loaded> loaded = recent.lock();
        if (!loaded || loaded->key != key) {
            loaded = std::make_shared<Loaded>(Loaded{key, TimelapseStore::payload(m_id)});
            recent = loaded;
        }
        return new Copy(type(), description(), loaded);
    }

private:
    struct Loaded { QString key; QByteArray data; };
    class Copy : public KisAnnotation
    {
    public:
        Copy(const QString &type, const QString &description, std::shared_ptr<Loaded> loaded)
            : KisAnnotation(type, description, loaded->data), m_loaded(std::move(loaded)) {}
        KisAnnotation *clone() const override { return new Copy(*this); }
        QString displayText() const override { return QString(); }
    private:
        std::shared_ptr<Loaded> m_loaded;
    };
    QString m_id;
};

class NanquimTimelapseRecorder : public QObject
{
public:
    explicit NanquimTimelapseRecorder(KisMainWindow *mw)
        : QObject(mw), m_mw(mw)
    {
        m_sinceCapture.start();
        m_sinceChange.start();
        m_sinceTracked.start();
        m_sinceBusy.start();
        m_sinceDirty.start();
        m_pool->setMaxThreadCount(1);   // um passo de cada vez, na ordem
        m_timer.setSingleShot(true);
        QObject::connect(&m_timer, &QTimer::timeout, this, [this]() { tick(); });
        QObject::connect(mw, &KisMainWindow::activeViewChanged, this, [this]() { attachActiveImage(); });
        QDir().mkpath(TimelapseStore::dir());
        attachActiveImage();
        QtConcurrent::run([]() { TimelapseStore::removeOrphans(); });
    }
    ~NanquimTimelapseRecorder() override
    {
        *m_stop = true;
        m_pool->waitForDone();
    }

    static bool &enabledCache()
    {
        static bool cached = KSharedConfig::openConfig()->group("Nanquim").readEntry("timelapseAuto", true);
        return cached;
    }
    static bool enabled() { return enabledCache(); }
    static void setEnabled(bool on)
    {
        enabledCache() = on;
        KSharedConfig::openConfig()->group("Nanquim").writeEntry("timelapseAuto", on);
    }
    static bool embeds() { return TimelapseStore::embedCache(); }
    static void setEmbeds(bool on)
    {
        TimelapseStore::embedCache() = on;
        KSharedConfig::openConfig()->group("Nanquim").writeEntry("timelapseEmbed", on);
    }

    /// Arquivo da gravação do desenho ativo (vazio sem desenho aberto).
    QString currentFile() const { return m_live ? TimelapseStore::fileOf(m_live->id) : QString(); }
    /// Grava como o desenho está agora, sem esperar a pausa. Acompanhe com settled().
    void captureNow()
    {
        attachActiveImage();
        if (!m_live || !enabled()) return;
        // só depois de abrir, a página igual à do último passo não vira outro passo
        m_force = m_first || m_changed || (m_dirty && !m_live->whole);
        if (m_force) tick();
    }
    bool settled() const { return !m_force && (!m_live || (!m_live->busy && m_live->queued == 0)); }

    void clearCurrent()
    {
        if (!m_live) return;
        std::shared_ptr<Live> live = m_live;
        queue(live, [live]() {
            QMutexLocker lock(&NanquimTimelapse::fileMutex());
            QFile::remove(TimelapseStore::fileOf(live->id));
            live->writer.reset();
            live->whole = true;
        });
        m_first = true;   // recomeça do estado atual do desenho
        m_timer.start(50);
    }

private:
    // O que a thread de gravação usa. Trocar de desenho cria outro; o antigo termina sozinho.
    struct Live {
        QString id;
        std::unique_ptr<NanquimTimelapse::Writer> writer;   // só na thread de gravação
        std::atomic<bool> busy{false};                      // um passo a caminho
        std::atomic<int> queued{0};
        std::atomic<int> cost{0};                           // ms do último passo
        std::atomic<bool> whole{true};                      // o próximo passo confere a página toda
    };

    void queue(std::shared_ptr<Live> live, std::function<void()> work)
    {
        live->queued++;
        QtConcurrent::run(m_pool.get(), [live, work]() {
            QThread::currentThread()->setPriority(QThread::LowPriority);
            work();
            live->queued--;
        });
    }

    static KisAnnotationSP noteOf(KisImageSP image)
    {
        for (vKisAnnotationSP_it it = image->beginAnnotations(); it != image->endAnnotations(); ++it) {
            if (*it && (*it)->type() == QLatin1String(TimelapseStore::NOTE)) return *it;
        }
        return KisAnnotationSP();
    }

    // Deixa o número da gravação no desenho. Trocar a anotação que já existe não marca o desenho
    // como modificado; criar marca, então só entra quando ele já tem algo para salvar.
    static void leaveNote(KisDocument *doc, KisImageSP image, const QString &id)
    {
        for (vKisAnnotationSP_it it = image->beginAnnotations(); it != image->endAnnotations(); ++it) {
            if (!*it || (*it)->type() != QLatin1String(TimelapseStore::NOTE)) continue;
            const NanquimTimelapseNote *note = dynamic_cast<const NanquimTimelapseNote*>(it->data());
            if (!note || note->id() != id) *it = KisAnnotationSP(new NanquimTimelapseNote(id));
            return;
        }
        if (doc->isModified()) image->addAnnotation(KisAnnotationSP(new NanquimTimelapseNote(id)));
    }

    static bool stillThere(const QString &path)
    {
        return QFile::exists(path) || path.startsWith(QLatin1String("content:"));
    }

    // Qual é a gravação deste desenho. Só trabalha de verdade ao abrir e quando o arquivo muda de nome.
    QString resolve(KisDocument *doc, KisImageSP image)
    {
        QString path = doc->path();
        // cópia automática recuperada: a gravação é a do desenho de onde ela saiu
        if (path.endsWith(QLatin1String("-autosave.kra"))) path = doc->property("nanquimAutoSaveOrigin").toString();
        QString id = doc->property("nanquimTimelapseId").toString();
        if (!id.isEmpty() && doc->property("nanquimTimelapsePath").toString() == path) return id;

        QString copyFrom;
        if (id.isEmpty()) {
            QString noted;
            QByteArray recording;
            const KisAnnotationSP note = noteOf(image);
            if (note) {
                const QByteArray data = note->annotation();
                const int nl = data.indexOf('\n');
                if (nl == 32) {
                    noted = QString::fromLatin1(data.left(nl));
                    recording = data.mid(nl + 1);
                }
            }
            const QString known = path.isEmpty() ? QString() : TimelapseStore::idOfPath(path);
            // o número de dentro do arquivo manda, a não ser que este arquivo seja uma cópia que já
            // ganhou o seu e ainda não foi salva de novo
            id = !known.isEmpty() && (noted.isEmpty() || TimelapseStore::parentOfId(known) == noted) ? known : noted;
            if (!noted.isEmpty()) TimelapseStore::adopt(id, recording);
        }
        if (id.isEmpty()) id = TimelapseStore::newId();
        const QString owner = TimelapseStore::pathOfId(id);
        if (!owner.isEmpty() && owner != path && stillThere(owner)) {
            // "Salvar como" ou arquivo copiado: os dois seguem com a sua gravação
            copyFrom = id;
            id = TimelapseStore::newId();
            TimelapseStore::index().setValue(QStringLiteral("origem/") + id, copyFrom);
        }
        if (!path.isEmpty()) TimelapseStore::remember(id, path);
        doc->setProperty("nanquimTimelapseId", id);
        doc->setProperty("nanquimTimelapsePath", path);
        leaveNote(doc, image, id);
        if (!m_live || m_live->id != id) {
            m_live = std::make_shared<Live>();
            m_live->id = id;
        }
        if (!copyFrom.isEmpty()) {
            const QString from = TimelapseStore::fileOf(copyFrom), to = TimelapseStore::fileOf(id);
            queue(m_live, [from, to]() {
                QMutexLocker lock(&NanquimTimelapse::fileMutex());
                QFile::copy(from, to);
            });
        }
        return id;
    }

    void attachActiveImage()
    {
        KisView *view = m_mw ? m_mw->activeView() : nullptr;
        KisImageSP image;
        if (view && view->document()) image = view->image();
        if (image.data() == m_tracked.data()) return;

        Q_FOREACH (const QMetaObject::Connection &c, m_connections) QObject::disconnect(c);
        m_connections.clear();
        m_tracked = image.data();
        m_live.reset();
        m_timer.stop();
        m_grid.clear();
        m_page = QSize();
        m_first = m_changed = m_force = false;
        m_sinceTracked.restart();
        if (!image) return;

        const QString path = view->document()->path();
        const QString id = resolve(view->document(), image);
        if (!m_live) {
            m_live = std::make_shared<Live>();
            m_live->id = id;
        }
        const QString file = TimelapseStore::fileOf(id);
        // gravação no formato antigo (um JPEG por quadro): convertida uma vez, em segundo plano
        const QString oldDir = TimelapseStore::dir() + TimelapseStore::hashOf(path);
        if (!path.isEmpty() && !QFile::exists(file) && QDir(oldDir).exists()) {
            std::shared_ptr<std::atomic<bool>> stop = m_stop;
            queue(m_live, [oldDir, file, stop]() {
                QStringList frames;
                Q_FOREACH (const QFileInfo &f, QDir(oldDir).entryInfoList({QStringLiteral("frame_*.jpg")}, QDir::Files, QDir::Name)) {
                    frames << f.absoluteFilePath();
                }
                if (frames.isEmpty() || NanquimTimelapse::convertOld(frames, file, *stop)) QDir(oldDir).removeRecursively();
            });
        } else if (m_live->queued == 0) {
            m_first = !QFile::exists(file);   // primeiro passo: como o desenho estava ao abrir
        }

        m_connections << QObject::connect(image.data(), &KisImage::sigImageUpdated, this, [this](const QRect &rect) { mark(rect); });
        // só vale o que mexe no desenho: trocar de quadro numa animação também redesenha a página
        m_connections << QObject::connect(image.data(), &KisImage::sigImageModified, this, [this]() {
            m_changed = true;
            wake();
        });
        // salvou com outro nome: guarda de quem é a gravação antes que o desenho feche
        QPointer<KisDocument> doc(view->document());
        m_connections << QObject::connect(doc.data(), &KisDocument::sigPathChanged, this, [this, doc](const QString &) {
            if (doc && m_tracked && doc->image() == m_tracked.data()) resolve(doc, m_tracked.data());
        });
        if (m_first && enabled()) m_timer.start(2600);
    }

    void wake()
    {
        if (enabled() && !m_timer.isActive()) m_timer.start(QUIET + 10);
    }

    void cleanGrid(const QSize &page)
    {
        m_page = page;
        m_reduced = NanquimTimelapse::recordedSize(page);
        m_grid.fill('\0', NanquimTimelapse::blocksAcross(m_reduced.width()) * NanquimTimelapse::blocksAcross(m_reduced.height()));
        m_area = QRect();
    }

    void mark(const QRect &rect)
    {
        if (!m_tracked || !enabled()) return;
        const QSize page = m_tracked->size();
        if (page != m_page) {
            cleanGrid(page);
            m_grid.fill('\1');
            m_area = QRect(QPoint(0, 0), page);
        } else {
            NanquimTimelapse::markBlocks(m_grid, m_page, m_reduced, rect);
            m_area |= rect;
        }
        if (!m_dirty) m_sinceDirty.restart();
        m_dirty = true;
        m_sinceChange.restart();
        if (m_changed) wake();
    }

    void tick()
    {
        attachActiveImage();
        KisView *view = m_mw ? m_mw->activeView() : nullptr;
        KisImageSP image;
        if (view && view->document()) image = view->image();
        if (!image || !m_live || !enabled()) { m_force = false; return; }
        if (!m_force && !m_first && !(m_changed && m_dirty)) return;

        qint64 waitMs = 0;
        if (!m_force) {
            // espera a caneta parar um instante, mas quem desenha sem parar também é gravado
            if (m_dirty && m_sinceDirty.elapsed() < 2500) waitMs = QUIET - m_sinceChange.elapsed();
            // página pesada de ler é lida menos vezes: gravar nunca passa de um décimo do tempo
            waitMs = qMax(waitMs, qMax<qint64>(GAP, m_live->cost * 10) - m_sinceCapture.elapsed());
            if (m_first) waitMs = qMax(waitMs, 2500 - m_sinceTracked.elapsed());
        }
        // nada de passo enquanto o desenho é salvo (inclusive o salvamento automático)
        if (view->document()->isSaving()) waitMs = qMax<qint64>(waitMs, 1500);
        if (m_live->queued > 0) waitMs = qMax<qint64>(waitMs, 300);
        if (m_live->busy) {
            if (m_sinceBusy.elapsed() < 30000) {
                waitMs = qMax<qint64>(waitMs, 120);
            } else {
                // um passo que nunca terminou não trava a gravação
                const QString id = m_live->id;
                m_live = std::make_shared<Live>();
                m_live->id = id;
                m_grid.clear();
            }
        }
        if (waitMs > 0) {
            m_timer.start(int(waitMs) + 10);
            return;
        }

        const QString id = resolve(view->document(), image);
        if (m_live->queued > 0) { m_timer.start(300); return; }   // a cópia da gravação vem antes
        leaveNote(view->document(), image, id);

        const QSize page = image->size();
        if (page.isEmpty()) { m_force = m_first = false; return; }
        const bool everything = m_force || m_first || m_grid.isEmpty() || page != m_page || m_live->whole;
        const QByteArray grid = everything ? QByteArray() : m_grid;
        const int reach = (NanquimTimelapse::BLOCK + 2) * qMax(page.width(), page.height()) / NanquimTimelapse::LONG_SIDE + NanquimTimelapse::BLOCK + 4;
        const QRect area = everything ? QRect(QPoint(0, 0), page)
                                      : m_area.adjusted(-reach, -reach, reach, reach) & QRect(QPoint(0, 0), page);
        m_live->whole = false;
        cleanGrid(page);
        m_dirty = m_changed = m_first = m_force = false;
        m_sinceCapture.restart();
        m_sinceBusy.restart();

        std::shared_ptr<Live> live = m_live;
        std::shared_ptr<std::atomic<bool>> stop = m_stop;
        const quint32 now = quint32(QDateTime::currentSecsSinceEpoch());
        live->busy = true;
        // 1) o agendador da imagem copia a projeção (cópia leve, blocos compartilhados);
        // 2) a redução e a gravação rodam fora da interface, só sobre a cópia
        std::shared_ptr<QThreadPool> pool = m_pool;
        image->addSpontaneousJob(new NanquimTimelapseCopyJob(image->projection(), area,
                [live, stop, pool, page, grid, now](KisPaintDeviceSP copy) {
            QtConcurrent::run(pool.get(), [live, stop, page, grid, now, copy]() {
                QThread::currentThread()->setPriority(QThread::LowPriority);
                if (!*stop) record(*live, *stop, page, grid, now, copy);
                live->busy = false;
            });
        }));
    }

    static void record(Live &live, const std::atomic<bool> &stop, const QSize &page, const QByteArray &grid,
                       quint32 now, KisPaintDeviceSP copy)
    {
        QElapsedTimer clock;
        clock.start();
        const QString file = TimelapseStore::fileOf(live.id);
        if (!live.writer) live.writer.reset(new NanquimTimelapse::Writer(file));
        const KoColorSpace *from = copy->colorSpace();
        const KoColorSpace *rgb = KoColorSpaceRegistry::instance()->rgb8();
        QByteArray raw;
        live.writer->capture(page, grid, [&](const QRect &r, QRgb *to) {
            if (*from == *rgb) {
                copy->readBytes(reinterpret_cast<quint8 *>(to), r);
                return;
            }
            const int n = r.width() * r.height();
            raw.resize(n * int(from->pixelSize()));
            copy->readBytes(reinterpret_cast<quint8 *>(raw.data()), r);
            from->convertPixelsTo(reinterpret_cast<const quint8 *>(raw.constData()), reinterpret_cast<quint8 *>(to), rgb, quint32(n),
                                  KoColorConversionTransformation::internalRenderingIntent(),
                                  KoColorConversionTransformation::internalConversionFlags());
        }, now);
        live.cost = int(clock.elapsed());
        if (live.writer->failed()) {
            live.writer.reset();
            live.whole = true;
            return;
        }
        if (live.writer->fileBytes() > NanquimTimelapse::MAX_BYTES && NanquimTimelapse::readers() == 0) {
            bool done = true;
            for (int i = 0; i < 4 && done && QFileInfo(file).size() > NanquimTimelapse::MAX_BYTES * 6 / 10; i++) {
                done = NanquimTimelapse::condense(file, stop);
            }
            live.writer.reset();
            live.whole = true;
        }
    }

    static constexpr int QUIET = 200;    // caneta parada por este tempo
#ifdef Q_OS_ANDROID
    static constexpr int GAP = 1000;     // entre um passo e outro
#else
    static constexpr int GAP = 700;
#endif

    KisMainWindow *m_mw;
    QPointer<KisImage> m_tracked;
    QVector<QMetaObject::Connection> m_connections;
    std::shared_ptr<Live> m_live;
    QSize m_page, m_reduced;
    QByteArray m_grid;           // quadradinhos que mudaram desde o último passo
    QRect m_area;
    bool m_dirty = false;        // a tela da página mudou
    bool m_changed = false;      // o desenho mudou
    bool m_first = false;
    bool m_force = false;
    QElapsedTimer m_sinceChange, m_sinceDirty, m_sinceCapture, m_sinceTracked, m_sinceBusy;
    QTimer m_timer;
    std::shared_ptr<QThreadPool> m_pool = std::make_shared<QThreadPool>();
    std::shared_ptr<std::atomic<bool>> m_stop = std::make_shared<std::atomic<bool>>(false);
};

QPointer<NanquimTimelapseRecorder> s_recorder;
void showTimelapse(KisMainWindow *mw);   // NanquimTimelapseSheet.inc.h

// ---------------------------------------------------------------------------
// O vídeo: os quadros são montados aqui e vão prontos para o codificador, o do aparelho no
// Android (NanquimTimelapse.java) e o ffmpeg que acompanha o Nanquim no PC.
// ---------------------------------------------------------------------------
struct TimelapseVideo {
    QString recording, file;
    QVector<int> frames;
    NanquimTimelapse::Look look;
    QString ffmpeg;                     // local escolhido no Krita, se houver
    std::atomic<int> done{0};
    std::atomic<bool> cancel{false};
    QString error;                      // vazio = deu certo
};

class TimelapseEncoder
{
public:
    virtual ~TimelapseEncoder() = default;
    // devolvem o erro (vazio = tudo certo)
    virtual QString begin(const QString &file, const QSize &size, int bitrate) = 0;
    virtual QString frame(const QByteArray &yuv) = 0;
    virtual QString finish() = 0;
    virtual void abort() = 0;
};

#ifdef Q_OS_ANDROID
class TimelapseDeviceEncoder : public TimelapseEncoder
{
public:
    ~TimelapseDeviceEncoder() override { if (m_array) m_env->DeleteLocalRef(m_array); }
    QString begin(const QString &file, const QSize &size, int bitrate) override
    {
        const int bytes = size.width() * size.height() * 3 / 2;
        if (m_array) m_env->DeleteLocalRef(m_array);
        m_array = m_env->NewByteArray(bytes);
        if (!m_array) return QStringLiteral("memória");
        return answer(QAndroidJniObject::callStaticObjectMethod(
            CLASS, "begin", "(Ljava/lang/String;III)Ljava/lang/String;",
            QAndroidJniObject::fromString(file).object<jstring>(), jint(size.width()), jint(size.height()), jint(bitrate)));
    }
    QString frame(const QByteArray &yuv) override
    {
        m_env->SetByteArrayRegion(m_array, 0, yuv.size(), reinterpret_cast<const jbyte *>(yuv.constData()));
        return answer(QAndroidJniObject::callStaticObjectMethod(CLASS, "frame", "([B)Ljava/lang/String;", m_array));
    }
    QString finish() override { return answer(QAndroidJniObject::callStaticObjectMethod(CLASS, "finish", "()Ljava/lang/String;")); }
    void abort() override { QAndroidJniObject::callStaticMethod<void>(CLASS, "abort", "()V"); }
private:
    static QString answer(const QAndroidJniObject &o) { return o.isValid() ? o.toString() : QString(); }
    static constexpr const char *CLASS = "org/krita/android/NanquimTimelapse";
    QAndroidJniEnvironment m_env;   // mantém esta thread ligada ao Java até o fim
    jbyteArray m_array = nullptr;
};
#else
class TimelapseFfmpegEncoder : public TimelapseEncoder
{
public:
    TimelapseFfmpegEncoder(const QString &program, const QString &codec) : m_program(program), m_codec(codec) {}
    QString begin(const QString &file, const QSize &size, int bitrate) override
    {
        const QStringList color{QStringLiteral("-color_range"), QStringLiteral("tv"), QStringLiteral("-colorspace"), QStringLiteral("bt709"),
                                QStringLiteral("-color_primaries"), QStringLiteral("bt709"), QStringLiteral("-color_trc"), QStringLiteral("bt709")};
        QStringList args{QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"), QStringLiteral("-y"),
                         QStringLiteral("-f"), QStringLiteral("rawvideo"), QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
                         QStringLiteral("-s"), QStringLiteral("%1x%2").arg(size.width()).arg(size.height()),
                         QStringLiteral("-r"), QString::number(NanquimTimelapse::FPS)};
        args += color;
        args += {QStringLiteral("-i"), QStringLiteral("-"), QStringLiteral("-an"), QStringLiteral("-c:v"), m_codec};
        if (m_codec == QLatin1String("libx264")) args += {QStringLiteral("-crf"), QStringLiteral("18")};
        else args += {QStringLiteral("-b:v"), QString::number(bitrate)};
        args += {QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p")};
        args += color;
        args += {QStringLiteral("-movflags"), QStringLiteral("+faststart"), file};
        m_process.start(m_program, args);
        return m_process.waitForStarted(15000) ? QString() : m_process.errorString();
    }
    QString frame(const QByteArray &yuv) override
    {
        if (m_process.state() != QProcess::Running) return complaint();
        m_process.write(yuv);
        while (m_process.bytesToWrite() > 0) {
            if (!m_process.waitForBytesWritten(30000)) return complaint();
        }
        return QString();
    }
    QString finish() override
    {
        m_process.closeWriteChannel();
        if (!m_process.waitForFinished(120000)) { abort(); return i18n("o codificador não respondeu"); }
        return m_process.exitStatus() == QProcess::NormalExit && m_process.exitCode() == 0 ? QString() : complaint();
    }
    void abort() override
    {
        m_process.kill();
        m_process.waitForFinished(3000);
    }
private:
    QString complaint()
    {
        m_process.waitForFinished(1000);
        const QString text = QString::fromLocal8Bit(m_process.readAllStandardError()).trimmed().right(300);
        return text.isEmpty() ? i18n("o codificador parou") : text;
    }
    QString m_program, m_codec;
    QProcess m_process;
};
#endif

// Roda fora da interface.
void renderTimelapse(std::shared_ptr<TimelapseVideo> job)
{
    using namespace NanquimTimelapse;
    std::vector<std::function<TimelapseEncoder *()>> encoders;
#ifdef Q_OS_ANDROID
    encoders.push_back([]() { return new TimelapseDeviceEncoder(); });
#else
    const QJsonObject found = KisFFMpegWrapper::findFFMpeg(job->ffmpeg);
    const QString program = found.value(QStringLiteral("path")).toString();
    if (!found.value(QStringLiteral("enabled")).toBool()) {
        job->error = i18n("não achei o ffmpeg, que acompanha o Nanquim");
        return;
    }
    const QJsonArray have = found.value(QStringLiteral("codecs")).toObject().value(QStringLiteral("h264")).toObject()
                                .value(QStringLiteral("encoders")).toArray();
    for (const char *codec : {"libx264", "libopenh264", "h264_mf"}) {
        const QString name = QLatin1String(codec);
        if (have.contains(name)) encoders.push_back([program, name]() { return new TimelapseFfmpegEncoder(program, name); });
    }
#endif
    Reader reader;
    if (!reader.open(job->recording) || job->frames.isEmpty()) {
        job->error = i18n("a gravação deste desenho está vazia");
        return;
    }
    const QSize canvas = QSize(reader.frames().last().w, reader.frames().last().h);
    job->error = i18n("este aparelho não tem um codificador de vídeo H.264");
    // tenta cada codificador, e o mesmo vídeo em 720 se 1080 não for aceito
    for (int size : {job->look.size, 720}) {
        if (size > job->look.size) continue;
        Look look = job->look;
        look.size = size;
        const QSize video = videoSize(canvas, look);
        QByteArray yuv(video.width() * video.height() * 3 / 2, Qt::Uninitialized);
        for (const auto &make : encoders) {
            std::unique_ptr<TimelapseEncoder> encoder(make());
            QString error = encoder->begin(job->file, video, bitrate(video));
            int shown = -1;
            job->done = 0;
            for (int i = 0; i < job->frames.size() && error.isEmpty(); i++) {
                if (job->cancel) break;
                if (job->frames[i] != shown) {
                    shown = job->frames[i];
                    toYuv(compose(reader.page(shown), video, look, video), reinterpret_cast<uchar *>(yuv.data()));
                }
                error = encoder->frame(yuv);
                job->done = i + 1;
            }
            if (job->cancel || !error.isEmpty()) encoder->abort();
            else error = encoder->finish();
            encoder.reset();
            if (job->cancel || !error.isEmpty()) QFile::remove(job->file);
            job->error = error;
            if (job->cancel || error.isEmpty()) return;
        }
        if (job->look.size == 720) break;
    }
}


// Inserir imagem como camada (como o "Inserir" do Photoshop): escolhe o arquivo,
// ele entra como camada nova e a ferramenta Transformar já abre para posicionar
// mesmo esquema do activateWhenReady: tenta de vez em quando, com limite
static void waitForLayerThenTransform(KisMainWindow *mw, QPointer<KisView> guard, int before, int tries)
{
    if (!guard || !guard->image()) return;
    if (guard->image()->nlayers() > before) {
        if (QAction *transform = act(mw, "KisToolTransform")) {
            transform->trigger();
        }
        return;
    }
    if (tries <= 0) return;
    QTimer::singleShot(300, mw, [mw, guard, before, tries]() {
        waitForLayerThenTransform(mw, guard, before, tries - 1);
    });
}

void insertImageAsLayer(KisMainWindow *mw)
{
    QAction *import = act(mw, "import_layer_as_paint_layer");
    KisView *view = mw->activeView();
    if (!import || !view || !view->image()) return;
    const int before = view->image()->nlayers();
    import->trigger();
    // espera a camada entrar de verdade (imagem grande pode levar segundos) e
    // só então entra na ferramenta Transformar
    QPointer<KisView> guard(view);
    if (!guard || !guard->image() || guard->image()->nlayers() <= before) {
        waitForLayerThenTransform(mw, guard, before, 16);
    }
}
