// Parte do NanquimTabletUi.cpp: incluído dentro do namespace, não compilar sozinho.
// Animação e camadas ocultas sem encher a RAM.
//
// O Krita deixa todos os quadros de todas as camadas abertos na memória, sem compressão: 72 quadros
// de 1080p com traço, cor e sombra são 27 MB no arquivo e 570 MiB na RAM. Só os quadros perto de
// onde a pessoa está fazem falta. Os outros vão comprimidos para o arquivo de troca e voltam
// sozinhos quando alguém pinta, olha ou exporta (KisTiledDataManager::hibernate). As camadas
// ocultas, em qualquer desenho, também: elas não entram na conta da imagem.
//
// O trabalho roda em outra thread, um pouco de cada vez, e nunca no meio de um traço. Durante a
// reprodução também: quem toca é a prévia já pronta, e montar essa prévia abre todos os quadros.

class NanquimFrameSleep : public QObject
{
public:
    static void install(KisMainWindow *mw)
    {
        if (mw->property("nanquimFrameSleep").toBool()) return;
        mw->setProperty("nanquimFrameSleep", true);
        new NanquimFrameSleep(mw);
    }

private:
    explicit NanquimFrameSleep(KisMainWindow *mw) : QObject(mw), m_mw(mw)
    {
        m_pool.setMaxThreadCount(1);
        auto *timer = new QTimer(this);
        timer->setInterval(1000);
        connect(timer, &QTimer::timeout, this, [this]() { tick(); });
        timer->start();
    }
    ~NanquimFrameSleep() override { m_pool.waitForDone(); }

    void tick()
    {
        KisTileDataStore *store = KisTileDataStore::instance();
        const int inMemory = store->numTilesInMemory();
        // menos de 128 MiB de imagem não pesa; e sem nada novo na RAM não há o que guardar
        if (inMemory < 8192 || inMemory < m_afterLast + 512) return;
        if (m_pool.activeThreadCount() > 0) return;

        // No motor Processador não existe a prévia pronta: tocar redesenha cada quadro, e guardar
        // um quadro que volta em um segundo só gastaria processador
        for (const QPointer<KisView> &view : KisPart::instance()->views()) {
            KisCanvas2 *canvas = view ? view->canvasBase() : nullptr;
            if (canvas && canvas->animationState() && !canvas->frameCache()
                && canvas->animationState()->playbackState() == PlaybackState::PLAYING) return;
        }

        QList<KisNodeSP> selected;
        if (KisViewManager *vm = m_mw->viewManager()) {
            if (vm->activeNode()) selected << vm->activeNode();
        }

        QVector<KisDataManagerSP> asleep;
        for (const QPointer<KisDocument> &doc : KisPart::instance()->documents()) {
            KisImageSP image;
            if (doc) image = doc->image();
            if (!image) continue;
            // Com uma janela de espera na frente (montar a prévia, exportar) ninguém está pintando,
            // e é aí que todos os quadros são abertos de uma vez
            if (!image->isIdle() && !QApplication::activeModalWidget()) return;
            collect(image, selected, asleep);
        }
        if (asleep.isEmpty()) return;

        QtConcurrent::run(&m_pool, [this, asleep, store]() {
            QElapsedTimer clock;
            clock.start();
            bool finished = true;
            for (const KisDataManagerSP &frame : asleep) {
                KisDataManagerSP data = frame;
                data->hibernate();
                // no máximo 0,4 s seguidos: se a pessoa voltou a pintar, o resto espera
                if (clock.elapsed() > 400) { finished = false; break; }
            }
            m_afterLast = finished ? store->numTilesInMemory() : 0;
        });
    }

    // O que pode dormir: camadas ocultas e quadros longe do atual, contando em desenhos e não em tempo
    static void collect(KisImageSP image, const QList<KisNodeSP> &selected, QVector<KisDataManagerSP> &asleep)
    {
        const int now = image->animationInterface()->currentUITime();
        KisLayerUtils::recursiveApplyNodes(KisNodeSP(image->root()), [&](KisNodeSP node) {
            KisPaintDeviceSP device = node->paintDevice();
            if (!device) return;
            KisRasterKeyframeChannel *channel = device->keyframeChannel();
            // visible(true) olha também os grupos em volta. A camada escolhida fica: pode-se
            // pintar nela mesmo oculta
            const bool hidden = !node->visible(true) && !selected.contains(node);
            if (hidden && !channel) asleep.append(device->dataManager());
            if (!channel) return;

            QList<int> times = channel->allKeyframeTimes().values();
            std::sort(times.begin(), times.end());
            const int here = times.indexOf(channel->activeKeyframeTime(now));
            // com a casca de cebola ligada, os vizinhos dela também ficam
            auto *layer = qobject_cast<KisPaintLayer *>(node.data());
            const int keep = hidden ? -1 : layer && layer->onionSkinEnabled() ? qMax(3, KisImageConfig(true).numberOfOnionSkins()) : 3;

            QSet<int> awake; // o mesmo desenho pode aparecer em vários tempos
            for (int i = qMax(0, here - keep); i <= qMin(times.size() - 1, here + keep); ++i) {
                if (auto key = channel->keyframeAt<KisRasterKeyframe>(times[i])) awake << key->frameID();
            }
            KisPaintDeviceFramesInterface *frames = device->framesInterface();
            if (!frames) return;
            for (int id : frames->frames()) {
                if (!awake.contains(id)) asleep.append(frames->frameDataManager(id));
            }
        });
    }

    KisMainWindow *m_mw;
    QThreadPool m_pool;
    std::atomic<int> m_afterLast{0}; // blocos na RAM quando a última passada terminou
};
