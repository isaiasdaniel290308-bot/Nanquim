/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Time-lapse (como no ibis Paint): grava sozinho um quadro da página inteira
// depois de cada traço. Parado não grava nada, então o vídeo já sai sem as
// pausas. Os quadros ficam numa pasta do app, por desenho, e o vídeo é montado
// pelo codificador do aparelho (NanquimTimelapse.java).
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
        m_timer.setSingleShot(true);
        QObject::connect(&m_timer, &QTimer::timeout, this, [this]() { tick(); });
        QObject::connect(mw, &KisMainWindow::activeViewChanged, this, [this]() { attachActiveImage(); });
        attachActiveImage();
        QtConcurrent::run([]() { removeOrphans(); });
    }

    static bool &enabledCache()
    {
        static bool initialized = false;
        static bool cached = true;
        if (!initialized) {
            cached = KSharedConfig::openConfig()->group("Nanquim").readEntry("timelapseAuto", true);
            initialized = true;
        }
        return cached;
    }
    static bool enabled()
    {
        return enabledCache();
    }
    static void setEnabled(bool on)
    {
        enabledCache() = on;
        KSharedConfig::openConfig()->group("Nanquim").writeEntry("timelapseAuto", on);
    }

    // pasta dos quadros do desenho ativo (vazia se não há desenho)
    QString currentDir() const
    {
        KisView *view = m_mw->activeView();
        return view && view->document() ? dirFor(view->document()) : QString();
    }
    // espaço que a gravação do desenho ativo ocupa, em bytes
    qint64 currentBytes() const
    {
        const QString dir = currentDir();
        qint64 total = 0;
        if (!dir.isEmpty()) {
            Q_FOREACH (const QFileInfo &info, QDir(dir).entryInfoList({QStringLiteral("frame_*.jpg")}, QDir::Files)) {
                total += info.size();
            }
        }
        return total;
    }
    int frameCount() const
    {
        const QString dir = currentDir();
        return dir.isEmpty() ? 0 : QDir(dir).entryList({QStringLiteral("frame_*.jpg")}, QDir::Files).count();
    }
    void clearCurrent()
    {
        const QString dir = currentDir();
        if (!dir.isEmpty()) {
            QDir(dir).removeRecursively();
        }
        if (KisView *view = m_mw->activeView()) {
            if (view->document()) view->document()->setProperty("nanquimTimelapseNext", QVariant());
        }
        m_dirty = true;   // recomeça do estado atual do desenho
    }

private:
    static QString baseDir()
    {
        return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/timelapse/");
    }

    // Limite por desenho: passando de 1500 quadros, fica um sim, um não (750).
    // O vídeo continua cobrindo o processo inteiro, só com menos passos.
    static void thinFrames(const QString &dir)
    {
        QDir d(dir);
        const QStringList frames = d.entryList({QStringLiteral("frame_*.jpg")}, QDir::Files, QDir::Name);
        if (frames.size() <= 1500) return;
        for (int i = 1; i < frames.size() - 1; i += 2) {
            d.remove(frames[i]);
        }
    }

    // Gravações de desenhos que nunca foram salvos: somem depois de 3 dias.
    static void removeOrphans()
    {
        const QDateTime limit = QDateTime::currentDateTime().addDays(-3);
        Q_FOREACH (const QFileInfo &info, QDir(baseDir()).entryInfoList({QStringLiteral("novo-*")}, QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (info.lastModified() < limit) {
                QDir(info.absoluteFilePath()).removeRecursively();
            }
        }
    }

    // Desenho salvo: pasta pelo caminho do arquivo (continua entre sessões).
    // Desenho ainda sem nome: pasta provisória, renomeada quando ele for salvo.
    static QString dirFor(KisDocument *doc)
    {
        const QString path = doc->path();
        QString current = doc->property("nanquimTimelapseDir").toString();
        if (path.isEmpty()) {
            if (current.isEmpty()) {
                current = baseDir() + QStringLiteral("novo-") + QUuid::createUuid().toString(QUuid::Id128);
                doc->setProperty("nanquimTimelapseDir", current);
            }
            return current;
        }
        const QString wanted = baseDir() + QString::fromLatin1(
                    QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha1).toHex().left(20));
        if (current != wanted) {
            if (!current.isEmpty() && QDir(current).exists() && !QDir(wanted).exists()) {
                QDir().mkpath(baseDir());
                QDir().rename(current, wanted);
            }
            doc->setProperty("nanquimTimelapseDir", wanted);
            doc->setProperty("nanquimTimelapseNext", QVariant());
        }
        return wanted;
    }

    void attachActiveImage()
    {
        KisView *view = m_mw ? m_mw->activeView() : nullptr;
        KisImageSP image;
        if (view) image = view->image();
        if (image.data() == m_tracked.data()) return;

        if (m_tracked) {
            QObject::disconnect(m_connection);
        }
        m_tracked = image.data();
        m_dirty = !image.isNull();   // primeiro quadro: o estado em que o desenho foi aberto
        m_sinceChange.restart();
        m_sinceTracked.restart();
        m_timer.stop();
        if (image) {
            m_connection = QObject::connect(image.data(), &KisImage::sigImageUpdated, this, [this](const QRect &) {
                m_dirty = true;
                m_sinceChange.restart();
                if (enabled()) m_timer.start(2600);
            });
            if (enabled()) m_timer.start(4100);
        }
    }

    void tick()
    {
        attachActiveImage();
        KisView *view = m_mw ? m_mw->activeView() : nullptr;
        KisImageSP image;
        if (view) image = view->image();
        if (!image || !view->document() || !m_dirty || !enabled()) return;
        // só grava com a caneta parada de verdade (2,5 s sem mudanças) e no mínimo 6 s
        // entre quadros: antes, cada pausa de 0,7 s entre traços de hachura disparava a
        // redução da página inteira e disputava o processador com o pincel
        const qint64 waitChange = 2500 - m_sinceChange.elapsed();
        const qint64 waitCapture = 6000 - m_sinceCapture.elapsed();
        const qint64 waitTracked = 4000 - m_sinceTracked.elapsed();
        const qint64 waitMs = qMax(waitChange, qMax(waitCapture, waitTracked));
        if (waitMs > 0) {
            m_timer.start(int(waitMs) + 60);
            return;
        }
        // nada de quadro enquanto o desenho é salvo (inclusive o salvamento automático)
        if (view->document()->isSaving()) {
            m_timer.start(1500);
            return;
        }
        // proteção de RAM no Android: em páginas muito pesadas (>= 1,5 GiB em RAM),
        // evita cópia e redução em segundo plano para não empurrar o app ao limite do LMKD
        {
            const KisMemoryStatisticsServer::Statistics st =
                KisMemoryStatisticsServer::instance()->fetchMemoryStatistics(image);
            const qint64 highRamBytes = qint64(1500) * 1024 * 1024;
            if (st.realMemorySize >= highRamBytes) {
                m_dirty = false;
                m_sinceCapture.restart();
                return;
            }
        }
        if (m_busy->load()) {
            if (m_sinceBusy.elapsed() < 30000) {
                m_timer.start(1500);
                return;
            }
            m_busy->store(false);    // um quadro que nunca terminou não trava a gravação
        }

        KisDocument *doc = view->document();
        const QString dir = dirFor(doc);
        int next = doc->property("nanquimTimelapseNext").toInt();
        if (next <= 0) {
            const QStringList existing = QDir(dir).entryList({QStringLiteral("frame_*.jpg")}, QDir::Files, QDir::Name);
            next = existing.isEmpty() ? 1 : existing.last().mid(6, 6).toInt() + 1;
        }
        doc->setProperty("nanquimTimelapseNext", next + 1);

        const QRect bounds = image->bounds();
        if (bounds.isEmpty()) return;
        // lado maior com 1600 px: nítido no celular e leve para gravar
        const qreal scale = qMin(1.0, 1600.0 / qMax(bounds.width(), bounds.height()));
        const int w = qMax(16, qRound(bounds.width() * scale) & ~1);
        const int h = qMax(16, qRound(bounds.height() * scale) & ~1);
        KisPaintDeviceSP projection = image->projection();
        const QString file = dir + QStringLiteral("/frame_%1.jpg").arg(next, 6, 10, QLatin1Char('0'));

        m_dirty = false;
        m_sinceCapture.restart();
        m_sinceBusy.restart();
        std::shared_ptr<std::atomic_bool> busy = m_busy;
        busy->store(true);
        // 1) o agendador da imagem copia a projeção (cópia leve, blocos compartilhados);
        // 2) a redução e a gravação do JPEG rodam fora da interface, só sobre a cópia
        image->addSpontaneousJob(new NanquimTimelapseCopyJob(projection, bounds,
                [bounds, w, h, dir, file, busy, next](KisPaintDeviceSP copy) {
        QtConcurrent::run([copy, bounds, w, h, dir, file, busy, next]() mutable {
            QImage thumb = copy->createThumbnailUncached(w, h, bounds, 1);
            if (!thumb.isNull()) {
                QImage frame(w, h, QImage::Format_RGB32);
                frame.fill(Qt::white);
                QPainter g(&frame);
                g.setRenderHint(QPainter::SmoothPixmapTransform);
                g.drawImage(QRect(0, 0, w, h), thumb);
                g.end();
                QDir().mkpath(dir);
                frame.save(file, "JPG", 82);
                if (next % 100 == 0) {
                    thinFrames(dir);
                }
            }
            busy->store(false);
        });
        }));
    }

    KisMainWindow *m_mw;
    QPointer<KisImage> m_tracked;
    QMetaObject::Connection m_connection;
    bool m_dirty = false;
    QElapsedTimer m_sinceChange;
    QElapsedTimer m_sinceCapture;
    QElapsedTimer m_sinceTracked;
    QElapsedTimer m_sinceBusy;
    QTimer m_timer;
    std::shared_ptr<std::atomic_bool> m_busy = std::make_shared<std::atomic_bool>(false);
};

void exportTimelapse(KisMainWindow *mw, NanquimTimelapseRecorder *recorder, int seconds)
{
    KisView *view = mw->activeView();
    const QString dir = recorder->currentDir();
    if (!view || !view->document() || dir.isEmpty()) return;
    QString title = view->document()->caption().trimmed();
    if (title.endsWith(QLatin1String(".kra"), Qt::CaseInsensitive)) title.chop(4);
    if (title.startsWith(QLatin1Char('['))) title = i18n("desenho");
#ifdef Q_OS_ANDROID
    QAndroidJniObject::callStaticMethod<void>(
        "org/krita/android/NanquimTimelapse", "export",
        "(Landroid/app/Activity;Ljava/lang/String;Ljava/lang/String;I)V",
        QtAndroid::androidActivity().object(),
        QAndroidJniObject::fromString(dir).object<jstring>(),
        QAndroidJniObject::fromString(title).object<jstring>(),
        jint(seconds));
#else
    Q_UNUSED(seconds);
#endif
}

QPointer<NanquimTimelapseRecorder> s_recorder;

void fillTimelapseMenu(KisMainWindow *mw, QMenu *menu)
{
    menu->clear();
    NanquimTimelapseRecorder *recorder = s_recorder.data();
    if (!recorder) return;
    const int frames = recorder->frameCount();
    const qreal megabytes = recorder->currentBytes() / (1024.0 * 1024.0);
    QAction *info = menu->addAction(frames > 0
            ? i18n("%1 quadros gravados neste desenho (%2 MB)", frames, QString::number(megabytes, 'f', 0))
            : i18n("Nenhum quadro gravado ainda"));
    info->setEnabled(false);
    menu->addSeparator();
    struct Option { const char *label; int seconds; };
    for (const Option &o : {Option{"Exportar vídeo de 30 segundos", 30},
                            Option{"Exportar vídeo de 1 minuto", 60},
                            Option{"Exportar vídeo completo", 0}}) {
        QAction *a = menu->addAction(i18n(o.label));
        a->setEnabled(frames > 0);
        const int seconds = o.seconds;
        QObject::connect(a, &QAction::triggered, mw, [mw, seconds]() {
            if (s_recorder) exportTimelapse(mw, s_recorder.data(), seconds);
        });
    }
    menu->addSeparator();
    QAction *autoRecord = menu->addAction(i18n("Gravar sozinho enquanto desenho"));
    autoRecord->setCheckable(true);
    autoRecord->setChecked(NanquimTimelapseRecorder::enabled());
    QObject::connect(autoRecord, &QAction::toggled, mw, [](bool on) { NanquimTimelapseRecorder::setEnabled(on); });
    QAction *clear = menu->addAction(i18n("Apagar a gravação deste desenho"));
    clear->setEnabled(frames > 0);
    QObject::connect(clear, &QAction::triggered, mw, []() { if (s_recorder) s_recorder->clearCurrent(); });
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
