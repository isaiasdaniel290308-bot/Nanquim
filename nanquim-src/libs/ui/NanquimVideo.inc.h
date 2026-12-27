// Motor de vídeo do PC: por onde a página chega à placa.
//
// No Windows o Krita desenha pelo Direct3D (ANGLE). Nesse caminho ele desliga os buffers de
// textura, porque cada pedaço da página seria copiado várias vezes (kis_opengl.cpp). O OpenGL
// da própria placa aceita os buffers, então vale oferecer a troca.
//
// "Processador" mostra a página sem passar pela placa, como o Clip Studio. Pela placa, cada quadro
// espera a fila dela e a janela inteira é remontada; numa tela transmitida (Prancheta) a tinta
// chegava uns 90 ms depois da do Clip Studio. O patch 0012 deixa esse caminho rápido.
//
// Este arquivo é compilado em todos os sistemas para a checagem pegar erro de API, mas só o PC
// mostra e usa.

#ifdef Q_OS_WIN
constexpr bool NQ_PC = true;
#else
constexpr bool NQ_PC = false;
#endif

QString videoRendererInUse()
{
    return NanquimVideoInfo::rendererLine(KisOpenGL::getDebugText());
}

// O motor com que o app abriu (o salvo pode já ser outro, esperando reabrir)
bool &pageOnProcessor()
{
    static bool on = false;
    return on;
}

QString videoTrial()
{
    return KSharedConfig::openConfig()->group("Nanquim").readEntry("videoTrial", QString());
}

void setVideoTrial(const QString &state)
{
    KConfigGroup nq = KSharedConfig::openConfig()->group("Nanquim");
    if (state.isEmpty()) nq.deleteEntry("videoTrial");
    else nq.writeEntry("videoTrial", state);
    KSharedConfig::openConfig()->sync();
}

void setVideoEngine(KisOpenGL::OpenGLRenderer engine)
{
    KisOpenGL::setUserPreferredOpenGLRendererConfig(engine);
    setVideoTrial(engine == KisOpenGL::RendererDesktopGL ? QStringLiteral("pedido") : QString());
}

// Rede de segurança do OpenGL. O Krita guarda "comecei a pintar a página" num arquivo e lê de
// outro, então não percebe quando o driver derruba o app: ele cairia em toda página aberta.
// Aqui a primeira página aberta marca "abrindo", e só vira "ok" depois de 8 segundos de pé
// (ou ao fechar normalmente). Se o app volta com "abrindo", o OpenGL falhou: volta ao automático.
void guardVideoEngine(KisMainWindow *mw)
{
    pageOnProcessor() = !KisConfig(true).useOpenGL();
    const QString trial = videoTrial();
    if (KisOpenGL::getUserPreferredOpenGLRendererConfig() != KisOpenGL::RendererDesktopGL) return;
    if (trial == QLatin1String("abrindo")) {
        setVideoEngine(KisOpenGL::RendererAuto);
        KisUsageLogger::log(QStringLiteral("[Nanquim] motor de vídeo: OpenGL falhou, de volta ao automático"));
        QPointer<KisMainWindow> guard(mw);
        QTimer::singleShot(1500, mw, [guard]() {
            showToast(guard, i18n("O OpenGL falhou da última vez · voltei ao Automático, feche e abra o Nanquim"));
        });
        return;
    }
    if (trial != QLatin1String("pedido")) return;
    const auto confirm = []() {
        if (videoTrial() == QLatin1String("abrindo")) setVideoTrial(QStringLiteral("ok"));
    };
    QObject::connect(KisPart::instance(), &KisPart::sigViewAdded, mw, [confirm](KisView *) {
        if (videoTrial() != QLatin1String("pedido")) return;
        setVideoTrial(QStringLiteral("abrindo"));
        QTimer::singleShot(8000, qApp, confirm);
    });
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, mw, confirm);
}

// Linha "Motor de vídeo" de Configurações > Desempenho
QWidget *videoEngineRow(KisMainWindow *mw, QWidget *p)
{
    const QString renderer = videoRendererInUse();
    const QString card = NanquimVideoInfo::cardName(renderer);
    QString info;
    if (pageOnProcessor()) {
        info = i18n("Em uso: o processador, sem passar pela placa de vídeo. A tinta chega mais cedo à tela, "
                    "o que ajuda a desenhar pela Prancheta. Vale ao reabrir.");
    } else if (card.isEmpty()) {
        info = i18n("A página está sendo mostrada sem a placa de vídeo. Automático tenta usar a placa de novo.");
    } else if (NanquimVideoInfo::isSoftware(renderer)) {
        info = i18n("O Windows não achou a placa de vídeo e mostra a página pelo processador. Atualize o driver da placa.");
    } else {
        info = i18n("Em uso: %1, pelo %2. Se a tinta aparecer atrasada, experimente Processador. "
                    "Se pincéis grandes ficarem lentos, experimente OpenGL. Vale ao reabrir.",
                    card, NanquimVideoInfo::isDirect3D(renderer) ? QStringLiteral("Direct3D") : QStringLiteral("OpenGL"));
    }
    const KisOpenGL::OpenGLRenderer saved = KisOpenGL::getUserPreferredOpenGLRendererConfig();
    QWidget *box = new QWidget(p);
    QHBoxLayout *l = new QHBoxLayout(box);
    l->setContentsMargins(0, 0, 0, 0);
    QButtonGroup *group = new QButtonGroup(box);
    l->addLayout(chipRow(box, group, {i18n("Automático"), i18n("Direct3D"), i18n("OpenGL"), i18n("Processador")},
                         saved == KisOpenGL::RendererOpenGLES ? 1 : saved == KisOpenGL::RendererDesktopGL ? 2
                         : saved == KisOpenGL::RendererNone ? 3 : 0));
    if (QAbstractButton *gl = group->button(2)) {
        gl->setEnabled(KisOpenGL::getSupportedOpenGLRenderers().testFlag(KisOpenGL::RendererDesktopGL));
    }
    QPointer<KisMainWindow> guard(mw);
    QObject::connect(group, &QButtonGroup::idClicked, box, [guard](int id) {
        setVideoEngine(id == 1 ? KisOpenGL::RendererOpenGLES : id == 2 ? KisOpenGL::RendererDesktopGL
                       : id == 3 ? KisOpenGL::RendererNone : KisOpenGL::RendererAuto);
        showToast(guard, id == 3 ? i18n("Processador escolhido · feche e abra o Nanquim para usar")
                                 : id == 2 ? i18n("OpenGL escolhido · feche e abra o Nanquim para usar")
                                 : id == 1 ? i18n("Direct3D escolhido · feche e abra o Nanquim para usar")
                                           : i18n("Motor de vídeo automático · feche e abra o Nanquim para usar"));
    });
    return settingRow(p, i18n("Motor de vídeo"), info, box);
}
