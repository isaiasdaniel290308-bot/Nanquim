/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Janela do time-lapse: o vídeo toca aqui mesmo, já com a duração, a forma e a marca escolhidas.
// ---------------------------------------------------------------------------
QString timelapseClock(int frames)
{
    const int s = qRound(frames / double(NanquimTimelapse::FPS));
    return QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}

// O palco: mostra o quadro da vez. Quem monta o quadro é outra thread, um por vez; se ela atrasa,
// o vídeo pula quadros em vez de ficar lento.
class TimelapseStage : public QWidget
{
public:
    explicit TimelapseStage(QWidget *parent) : QWidget(parent)
    {
        setMinimumSize(260, 220);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setCursor(Qt::PointingHandCursor);
        m_timer.setTimerType(Qt::PreciseTimer);
        QObject::connect(&m_timer, &QTimer::timeout, this, [this]() { step(); });
        QObject::connect(&m_watcher, &QFutureWatcher<QImage>::finished, this, [this]() {
            const QImage image = m_watcher.result();
            if (!image.isNull()) m_image = image;
            update();
            if (m_again) request();
        });
    }
    ~TimelapseStage() override { m_watcher.waitForFinished(); }

    std::function<void()> onMove;      // mudou o ponto ou começou/parou
    QString message;                   // no lugar do vídeo

    void setRecording(std::shared_ptr<NanquimTimelapse::Reader> reader)
    {
        m_watcher.waitForFinished();
        m_reader = std::move(reader);
        m_image = QImage();
        m_shown = -1;
        update();
    }
    void setVideo(const QVector<int> &frames, const NanquimTimelapse::Look &look)
    {
        const double at = m_frames.size() > 1 ? position() / double(m_frames.size() - 1) : 0;
        m_frames = frames;
        m_look = look;
        m_from = qRound(at * qMax(0, frames.size() - 1));
        m_clock.restart();
        m_shown = -1;
        request();
        if (onMove) onMove();
    }
    int length() const { return m_frames.size(); }
    int position() const
    {
        if (m_frames.isEmpty()) return 0;
        const int run = playing() ? int(m_clock.elapsed() * NanquimTimelapse::FPS / 1000) : 0;
        return qBound(0, m_from + run, m_frames.size() - 1);
    }
    bool playing() const { return m_timer.isActive(); }
    void play(bool on)
    {
        if (on == playing() || m_frames.isEmpty()) return;
        const int now = position();
        m_timer.stop();
        m_from = on && now >= m_frames.size() - 1 ? 0 : now;   // no fim, tocar recomeça
        m_clock.restart();
        if (on) m_timer.start(1000 / NanquimTimelapse::FPS);
        request();
        if (onMove) onMove();
    }
    void seek(int frame)
    {
        m_from = qBound(0, frame, qMax(0, m_frames.size() - 1));
        m_clock.restart();
        request();
        if (onMove) onMove();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const NanquimTheme::Palette &c = NanquimTheme::palette();
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        g.setPen(Qt::NoPen);
        g.setBrush(c.bg);
        g.drawRoundedRect(rect(), NanquimTheme::Ui::RadiusCard, NanquimTheme::Ui::RadiusCard);
        if (!message.isEmpty() || m_image.isNull()) {
            g.setPen(c.textMuted);
            g.drawText(rect().adjusted(32, 0, -32, 0), Qt::AlignCenter | Qt::TextWordWrap, message);
            return;
        }
        const QSize size = m_image.size().scaled(stage().size(), Qt::KeepAspectRatio);
        const QRect at(QPoint((width() - size.width()) / 2, (height() - size.height()) / 2), size);
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        g.drawImage(at, m_image);
        g.setBrush(Qt::NoBrush);
        g.setPen(c.line);
        g.setRenderHint(QPainter::Antialiasing, false);
        g.drawRect(at.adjusted(-1, -1, 0, 0));
    }
    void mousePressEvent(QMouseEvent *) override { play(!playing()); }
    void resizeEvent(QResizeEvent *) override { m_shown = -1; request(); }

private:
    QRect stage() const { return rect().adjusted(14, 14, -14, -14); }

    void step()
    {
        if (position() >= m_frames.size() - 1) {
            m_from = m_frames.size() - 1;
            m_timer.stop();
        }
        request();
        if (onMove) onMove();
    }

    void request()
    {
        m_again = false;
        if (!m_reader || m_frames.isEmpty() || stage().isEmpty()) return;
        const int frame = m_frames[position()];
        if (frame == m_shown) return;
        if (m_watcher.isRunning()) { m_again = true; return; }
        m_shown = frame;
        const std::shared_ptr<NanquimTimelapse::Reader> reader = m_reader;
        const NanquimTimelapse::Look look = m_look;
        const NanquimTimelapse::Frame last = reader->frames().last();
        const QSize video = NanquimTimelapse::videoSize(QSize(last.w, last.h), look);
        const QSize target = video.scaled(stage().size() * devicePixelRatioF(), Qt::KeepAspectRatio);
        m_watcher.setFuture(QtConcurrent::run([reader, look, frame, video, target]() {
            return NanquimTimelapse::compose(reader->page(frame), video, look, target);
        }));
    }

    std::shared_ptr<NanquimTimelapse::Reader> m_reader;
    QVector<int> m_frames;
    NanquimTimelapse::Look m_look;
    QImage m_image;
    QFutureWatcher<QImage> m_watcher;
    QTimer m_timer;
    QElapsedTimer m_clock;
    int m_from = 0;
    int m_shown = -1;
    bool m_again = false;
};

// Marca em branco, no tamanho do vídeo de 1080. A cor certa sai na hora, pelo que estiver embaixo.
QImage timelapseMark(int kind, const QString &signature)
{
    const QString text = kind == 1 ? QStringLiteral("NANQUIM") : kind == 2 ? signature.trimmed() : QString();
    if (text.isEmpty()) return QImage();
    QFont font = QApplication::font();
    font.setPixelSize(34);
    font.setWeight(kind == 1 ? QFont::Black : QFont::DemiBold);
    if (kind == 1) font.setLetterSpacing(QFont::PercentageSpacing, 122);
    const QFontMetrics fm(font);
    const QString shown = fm.elidedText(text, Qt::ElideRight, 700);
    QImage image(fm.horizontalAdvance(shown) + 8, fm.height() + 4, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter g(&image);
    g.setFont(font);
    g.setPen(Qt::white);
    g.drawText(image.rect(), Qt::AlignCenter, shown);
    return image;
}

QString timelapseWork(int seconds)
{
    if (seconds >= 3600) return i18n("%1 h %2 min desenhando", seconds / 3600, seconds % 3600 / 60);
    return seconds >= 60 ? i18n("%1 min desenhando", seconds / 60) : i18n("menos de 1 min desenhando");
}

void showTimelapse(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    if (!view || !view->document() || !view->image() || !s_recorder) {
        if (mw) showToast(mw, i18n("Abra um desenho para ver o time-lapse"));
        return;
    }
    using namespace NanquimTimelapse;
    struct State {
        std::shared_ptr<Reader> reader;
        QVector<int> frames;
        std::shared_ptr<TimelapseVideo> job;
        QString uri, path;
    };
    auto state = std::make_shared<State>();
    const KConfigGroup saved = KSharedConfig::openConfig()->group("NanquimTimelapse");
    const QString title = exportBaseName(view->document());

    QDialog *d = makeSheet(mw, qMin(mw->width() - 28, 1040), qMin(mw->height() - 24, 720));
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(24, 18, 24, 18);
    root->setSpacing(NanquimTheme::Ui::Space3);
    root->addLayout(sheetHeader(d, title, i18n("Time-lapse")));

    QHBoxLayout *body = new QHBoxLayout();
    body->setSpacing(20);
    root->addLayout(body, 1);

    // --- o vídeo ---------------------------------------------------------------
    QVBoxLayout *left = new QVBoxLayout();
    left->setSpacing(NanquimTheme::Ui::Space2);
    TimelapseStage *stage = new TimelapseStage(d);
    stage->message = i18n("Preparando a gravação…");
    left->addWidget(stage, 1);
    QHBoxLayout *transport = new QHBoxLayout();
    transport->setSpacing(NanquimTheme::Ui::Space3);
    QPushButton *playButton = nqButton(QString(), d);
    playButton->setFixedWidth(52);
    playButton->setStyleSheet(QStringLiteral("QPushButton { padding: 0; }"));
    playButton->setIconSize(QSize(22, 22));
    QSlider *scrub = new QSlider(Qt::Horizontal, d);
    scrub->setProperty("nanquimSliderScale", 1.0 / FPS);
    scrub->setProperty("nanquimSliderUnit", QStringLiteral(" s"));
    QLabel *clock = nqLabel(QStringLiteral("0:00 / 0:00"), "nqSmall", d);
    transport->addWidget(playButton);
    transport->addWidget(scrub, 1);
    transport->addWidget(clock);
    left->addLayout(transport);
    body->addLayout(left, 1);

    // --- opções ----------------------------------------------------------------
    QScrollArea *scroll = new QScrollArea(d);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedWidth(336);
    QWidget *side = new QWidget(scroll);
    QVBoxLayout *sl = new QVBoxLayout(side);
    sl->setContentsMargins(0, 0, 14, 0);
    sl->setSpacing(NanquimTheme::Ui::Space2);
    scroll->setWidget(side);
    body->addWidget(scroll);

    QLabel *facts = nqLabel(QString(), "nqBody", side, true);
    sl->addWidget(facts);
    const auto choices = [side, sl](const QString &name, const QStringList &labels, int columns, int checked) {
        QLabel *label = nqLabel(name, "nqSmall", side);
        QButtonGroup *group = new QButtonGroup(side);
        QWidget *box = new QWidget(side);
        QGridLayout *grid = new QGridLayout(box);
        grid->setContentsMargins(0, 0, 0, NanquimTheme::Ui::Space1);
        grid->setSpacing(NanquimTheme::Ui::Space2);
        for (int i = 0; i < labels.size(); i++) {
            QPushButton *chip = nqChip(labels[i], box, group, i);
            chip->setStyleSheet(QStringLiteral("QPushButton { padding: 0 6px; }"));
            chip->setChecked(i == checked);
            grid->addWidget(chip, i / columns, i % columns);
        }
        for (int i = 0; i < columns; i++) grid->setColumnStretch(i, 1);
        sl->addWidget(label);
        sl->addWidget(box);
        group->setProperty("nqBox", QVariant::fromValue<QWidget *>(box));
        group->setProperty("nqLabel", QVariant::fromValue<QWidget *>(label));
        return group;
    };
    QButtonGroup *length = choices(i18n("Duração"), {i18n("15 s"), i18n("30 s"), i18n("1 min"), i18n("Tudo")}, 4,
                                   qBound(0, saved.readEntry("length", 1), 3));
    QLabel *few = nqLabel(QString(), "nqSmall", side, true);
    few->hide();
    sl->addWidget(few);
    QButtonGroup *shape = choices(i18n("Formato"), {i18n("Do desenho"), QStringLiteral("9:16"), QStringLiteral("1:1"),
                                                    QStringLiteral("4:5"), QStringLiteral("16:9"), QStringLiteral("4:3")}, 3,
                                  qBound(0, saved.readEntry("shape", 0), 5));
    QButtonGroup *back = choices(i18n("Em volta do desenho"), {i18n("Preto"), i18n("Branco")}, 2, qBound(0, saved.readEntry("back", 0), 1));
    QButtonGroup *size = choices(i18n("Tamanho"), {i18n("720p"), i18n("1080p")}, 2, qBound(0, saved.readEntry("size", 1), 1));
    QButtonGroup *mark = choices(i18n("Marca no canto"), {i18n("Nenhuma"), i18n("Nanquim"), i18n("Assinatura")}, 3,
                                 qBound(0, saved.readEntry("mark", 0), 2));
    QLineEdit *signature = new QLineEdit(saved.readEntry("signature", QString()), side);
    signature->setPlaceholderText(i18n("Seu nome ou @"));
    signature->setMaxLength(40);
    sl->addWidget(signature);
    QCheckBox *skipUndone = new QCheckBox(i18n("Pular o que foi desfeito"), side);
    skipUndone->setChecked(saved.readEntry("skipUndone", true));
    QCheckBox *startFinished = new QCheckBox(i18n("Começar pelo desenho pronto"), side);
    startFinished->setChecked(saved.readEntry("startFinished", false));
    sl->addWidget(skipUndone);
    sl->addWidget(startFinished);
    sl->addSpacing(NanquimTheme::Ui::Space1);
    sl->addWidget(nqDivider(side));
    sl->addSpacing(NanquimTheme::Ui::Space1);
    QCheckBox *autoRecord = new QCheckBox(i18n("Gravar enquanto desenho"), side);
    autoRecord->setChecked(NanquimTimelapseRecorder::enabled());
    QObject::connect(autoRecord, &QCheckBox::toggled, d, [](bool on) { NanquimTimelapseRecorder::setEnabled(on); });
    QCheckBox *embed = new QCheckBox(i18n("Guardar a gravação no .kra"), side);
    embed->setChecked(NanquimTimelapseRecorder::embeds());
    QObject::connect(embed, &QCheckBox::toggled, d, [](bool on) { NanquimTimelapseRecorder::setEmbeds(on); });
    sl->addWidget(autoRecord);
    sl->addWidget(embed);
    QLabel *weight = nqLabel(i18n("Assim ela continua quando você abre o desenho em outro aparelho."), "nqSmall", side, true);
    sl->addWidget(weight);
    sl->addStretch(1);

    // --- rodapé ----------------------------------------------------------------
    QHBoxLayout *foot = new QHBoxLayout();
    foot->setSpacing(NanquimTheme::Ui::Space3);
    QPushButton *erase = nqButton(i18n("Apagar a gravação"), d, "nqDanger");
    QLabel *status = nqLabel(QString(), "nqSmall", d);
    QProgressBar *bar = new QProgressBar(d);
    bar->setTextVisible(false);
    bar->setFixedHeight(10);
    bar->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
        "QProgressBar { background: #4a4842; border: none; border-radius: 5px; }"
        "QProgressBar::chunk { border-radius: 5px; background: #6fbfad; }")));
    bar->hide();
    QPushButton *second = nqButton(QString(), d);
    second->hide();
    QPushButton *go = nqButton(i18n("Salvar vídeo"), d, "nqPrimary");
    foot->addWidget(erase);
    foot->addWidget(bar, 1);
    foot->addWidget(status);
    foot->addStretch(0);
    foot->addWidget(second);
    foot->addWidget(go);
    root->addLayout(foot);

    // --- o que acontece ----------------------------------------------------------
    const auto look = [shape, back, size, mark, signature]() {
        Look l;
        l.shape = Shape(qMax(0, shape->checkedId()));
        l.size = size->checkedId() == 0 ? 720 : 1080;
        l.background = back->checkedId() == 1 ? Qt::white : Qt::black;
        l.mark = timelapseMark(mark->checkedId(), signature->text());
        return l;
    };
    const auto showPlay = [playButton, stage]() {
        const char *play = "<path d='M8 5.5v13l10.5-6.5z' fill='currentColor'/>";
        const char *pause = "<path d='M8.5 6v12M15.5 6v12'/>";
        playButton->setIcon(QIcon(svgPixmap(QLatin1String(stage->playing() ? pause : play), NanquimTheme::palette().text, 22)));
        playButton->setToolTip(stage->playing() ? i18n("Pausar") : i18n("Tocar"));
    };
    auto wasPlaying = std::make_shared<int>(-1);
    stage->onMove = [stage, scrub, clock, showPlay, wasPlaying]() {
        const QSignalBlocker quiet(scrub);
        scrub->setRange(0, qMax(1, stage->length() - 1));
        if (!scrub->isSliderDown()) scrub->setValue(stage->position());
        clock->setText(QStringLiteral("%1 / %2").arg(timelapseClock(stage->position()), timelapseClock(stage->length())));
        if (*wasPlaying != int(stage->playing())) {
            *wasPlaying = stage->playing();
            showPlay();
        }
    };
    QObject::connect(playButton, &QPushButton::clicked, d, [stage]() { stage->play(!stage->playing()); });
    QObject::connect(scrub, &QSlider::valueChanged, d, [stage](int v) { stage->play(false); stage->seek(v); });

    const auto refresh = [=]() {
        const bool ready = state->reader != nullptr;
        const bool busy = state->job != nullptr;
        static_cast<QWidget *>(back->property("nqBox").value<QWidget *>())->setVisible(shape->checkedId() != 0);
        static_cast<QWidget *>(back->property("nqLabel").value<QWidget *>())->setVisible(shape->checkedId() != 0);
        signature->setVisible(mark->checkedId() == 2);
        for (QWidget *w : {static_cast<QWidget *>(playButton), static_cast<QWidget *>(scrub)}) w->setEnabled(ready && !busy);
        erase->setVisible(ready && !busy);
        go->setEnabled(ready || busy);
        scroll->setEnabled(!busy);
        go->setText(busy ? i18n("Cancelar") : i18n("Salvar vídeo"));
        bar->setVisible(busy);
        if (!ready) return;
        Options o;
        o.seconds = length->checkedId() == 0 ? 15 : length->checkedId() == 1 ? 30 : length->checkedId() == 2 ? 60 : 0;
        o.skipUndone = skipUndone->isChecked();
        o.startFinished = startFinished->isChecked();
        state->frames = plan(state->reader->frames(), o);
        stage->setVideo(state->frames, look());
        few->setVisible(o.seconds > 0 && state->frames.size() < o.seconds * FPS);
        few->setText(i18n("Ainda há poucos passos: o vídeo sai com %1 s.", qRound(state->frames.size() / double(FPS))));
        KConfigGroup keep = KSharedConfig::openConfig()->group("NanquimTimelapse");
        keep.writeEntry("length", length->checkedId());
        keep.writeEntry("shape", shape->checkedId());
        keep.writeEntry("back", back->checkedId());
        keep.writeEntry("size", size->checkedId());
        keep.writeEntry("mark", mark->checkedId());
        keep.writeEntry("signature", signature->text());
        keep.writeEntry("skipUndone", o.skipUndone);
        keep.writeEntry("startFinished", o.startFinished);
    };
    // opção nova: o vídeo que já foi salvo não é mais este
    const auto changed = [=]() { status->clear(); second->hide(); refresh(); };
    for (QButtonGroup *g : {length, shape, back, size, mark}) QObject::connect(g, &QButtonGroup::idClicked, d, [changed](int) { changed(); });
    QObject::connect(signature, &QLineEdit::textChanged, d, [changed](const QString &) { changed(); });
    QObject::connect(skipUndone, &QCheckBox::toggled, d, [changed](bool) { changed(); });
    QObject::connect(startFinished, &QCheckBox::toggled, d, [changed](bool) { changed(); });

    // a gravação fica pronta depois do último passo (e da conversão de uma gravação antiga)
    QTimer *waiting = new QTimer(d);
    const auto load = [=]() {
        if (!s_recorder || !s_recorder->settled()) return;
        waiting->stop();
        auto reader = std::make_shared<Reader>();
        if (!reader->open(s_recorder->currentFile())) {
            stage->message = NanquimTimelapseRecorder::enabled()
                ? i18n("Ainda não há nada gravado. Desenhe um pouco e volte aqui.")
                : i18n("A gravação está desligada. Ligue \"Gravar enquanto desenho\" e desenhe um pouco.");
            facts->setText(i18n("Nada gravado neste desenho."));
            stage->update();
            refresh();
            return;
        }
        const QVector<Frame> &frames = reader->frames();
        const double mb = QFileInfo(s_recorder->currentFile()).size() / 1048576.0;
        facts->setText((frames.size() == 1 ? i18n("1 passo") : i18n("%1 passos", frames.size())) + QStringLiteral(" · ")
                       + timelapseWork(workSeconds(frames)));
        weight->setText(i18n("Assim ela continua quando você abre o desenho em outro aparelho. Ocupa %1 MB.",
                             QLocale().toString(qMax(0.1, mb), 'f', mb < 10 ? 1 : 0)));
        stage->message.clear();
        stage->setRecording(reader);
        state->reader = reader;
        refresh();
        stage->play(true);
    };
    QObject::connect(waiting, &QTimer::timeout, d, load);

    QObject::connect(erase, &QPushButton::clicked, d, [=]() {
        if (!nqConfirm(mw, i18n("Time-lapse"), i18n("Apagar a gravação?"),
                       i18n("O desenho não muda. O processo gravado até aqui some e não dá para recuperar."), i18n("Apagar"))) return;
        stage->play(false);
        stage->setRecording(nullptr);
        state->reader.reset();
        if (s_recorder) s_recorder->clearCurrent();
        d->accept();
        showToast(mw, i18n("Gravação apagada"));
    });

    QPointer<KisMainWindow> guard(mw);
    QPointer<QDialog> open(d);
    QObject::connect(go, &QPushButton::clicked, d, [=]() {
        if (state->job) {
            state->job->cancel = true;
            go->setEnabled(false);
            return;
        }
        if (!s_recorder || !state->reader) return;
        static std::weak_ptr<TimelapseVideo> running;
        if (running.lock()) {
            showToast(mw, i18n("Já tem um vídeo sendo gerado"));
            return;
        }
        stage->play(false);
        auto job = std::make_shared<TimelapseVideo>();
        job->recording = s_recorder->currentFile();
        job->frames = state->frames;
        job->look = look();
        const QString name = i18n("%1 time-lapse %2.mp4", title, QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH.mm.ss")));
#ifdef Q_OS_ANDROID
        job->file = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/time-lapse.mp4");
#else
        job->ffmpeg = KisFFMpegWrapper::configuredFFMpegLocation();
        QDir movies(QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + QStringLiteral("/Nanquim"));
        movies.mkpath(QStringLiteral("."));
        job->file = movies.filePath(name);
#endif
        state->job = job;
        running = job;
        second->hide();
        refresh();
        bar->setRange(0, job->frames.size());
        QFutureWatcher<void> *watcher = new QFutureWatcher<void>(mw);   // continua se a janela fechar
        QTimer *tick = new QTimer(watcher);
        QObject::connect(tick, &QTimer::timeout, watcher, [=]() {
            if (!open) return;
            bar->setValue(job->done);
            status->setText(i18n("%1%", job->done * 100 / qMax(1, job->frames.size())));
        });
        tick->start(120);
        QObject::connect(watcher, &QFutureWatcher<void>::finished, mw, [=]() {
            watcher->deleteLater();
            if (!guard) return;
            QString place, uri;
            if (job->error.isEmpty() && !job->cancel) {
#ifdef Q_OS_ANDROID
                place = publishExport(job->file, name, QStringLiteral("video/mp4"), &uri);
                QFile::remove(job->file);
                if (place.isEmpty()) job->error = i18n("veja se há espaço livre no tablet");
#else
                place = QDir::toNativeSeparators(job->file);
#endif
            }
            const bool ok = !place.isEmpty();
            const QString text = job->cancel ? i18n("Cancelado")
                               : ok ? i18n("Salvo em %1", QFileInfo(job->file).exists() ? i18n("Vídeos › Nanquim") : place)
                                    : i18n("Não consegui gerar o vídeo: %1", job->error);
            if (open) {
                state->job.reset();
                state->uri = uri;
                state->path = job->file;
                refresh();
                status->setText(ok || job->cancel ? text : i18n("Não deu certo"));
                status->setToolTip(place);
                second->setText(uri.isEmpty() ? i18n("Abrir o vídeo") : i18n("Compartilhar"));
#ifdef Q_OS_ANDROID
                second->setVisible(ok && !uri.isEmpty());
#else
                second->setVisible(ok);
#endif
            }
            if (!job->cancel && (!open || !ok)) showToast(guard, text);
        });
        watcher->setFuture(QtConcurrent::run([job]() { renderTimelapse(job); }));
    });
    QObject::connect(second, &QPushButton::clicked, d, [state]() {
        if (!state->uri.isEmpty()) shareExport(state->uri, QStringLiteral("video/mp4"));
        else QDesktopServices::openUrl(QUrl::fromLocalFile(state->path));
    });

    showPlay();
    refresh();
#if NANQUIM_HAS_KACCEL
    KAcceleratorManager::setNoAccel(d);
#endif
    d->open();
    s_recorder->captureNow();
    waiting->start(80);
    load();
}
