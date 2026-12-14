/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Cores do design (artboards "Desenho" e "Main")
// ---------------------------------------------------------------------------
const QColor C_HEADER(0x24, 0x23, 0x1f);
const QColor C_NAV(0x2e, 0x2d, 0x29);
const QColor C_TEXT(0xee, 0xea, 0xe0);
const QColor C_MUTED(0xa8, 0xa3, 0x98);
const QColor C_DISABLED(0x5e, 0x5b, 0x54);
const QColor C_ACCENT(0x3e, 0x8e, 0x7e);

// ---------------------------------------------------------------------------
// Cores com função fixa. Cada cor tem um papel só; patch novo usa estas, não
// inventa outra (lista completa em docs/CORES.md do repositório).
// Paleta do redesenho: grafite e papel, com verdete como único destaque. Os
// nomes antigos ficaram (AZUL, CIANO) para não mexer em todo o arquivo.
//   AZUL        verdete #3e8e7e: ativo, seleção, borda de foco
//               (botão principal: verdete escuro #2f7568 com texto branco)
//   CIANO       verdete claro #6fbfad: toque, ferramenta ativa, arte-final
//   coral       borracha, erro, ação que apaga
//   verde       pronto, salvo, concluído
//   âmbar       rascunho, atenção
//   AZUL_CLARO  verdete claro: texto e ícone ativos, números de medida
// ---------------------------------------------------------------------------
namespace Cor
{
const QColor AZUL(0x3e, 0x8e, 0x7e);
const QColor CIANO(0x6f, 0xbf, 0xad);
const QColor CORAL(0xff, 0x6b, 0x8b);
const QColor VERDE(0x5e, 0xc9, 0x8c);
const QColor AMBAR(0xe6, 0xb4, 0x5a);
const QColor AZUL_CLARO(0x6f, 0xbf, 0xad);
const QColor TEXTO(0xee, 0xea, 0xe0);
const QColor TEXTO_SUAVE(0xa8, 0xa3, 0x98);
const QColor FUNDO(0x2e, 0x2d, 0x29);
const QColor LINHA(0x4a, 0x48, 0x42);
}

// ---------------------------------------------------------------------------
// Três níveis de relevo: quanto mais perto do dedo, mais clara a borda. As
// superfícies são lisas, sem brilho no topo (fundo #2e2d29).
//   nível 1  barras fixas (topo, lateral): plano, borda #4a4842
//   nível 2  peças sobre a página (dock, cores rápidas, cápsula, cartões)
//   nível 3  pop-ups e janelas (painéis, pincéis, ferramentas, avisos)
// ---------------------------------------------------------------------------
#define NQ_RELEVO2_BG "rgba(46,45,41,0.96)"
#define NQ_RELEVO2_BORDA "#524f48"
#define NQ_RELEVO3_BG "#2e2d29"
#define NQ_RELEVO3_BORDA "#5a574f"

const QString TOP_ID = QStringLiteral("nanquimTop");
const QString NAV_ID = QStringLiteral("nanquimTools");
const QString OLD_TOP_ID = QStringLiteral("BrushesAndStuff");
const QString TOOLBOX_ID = QStringLiteral("ToolBox");
const char *NEEDS_CANVAS = "nanquimNeedsCanvas";
const char *WELCOME_ONLY = "nanquimWelcomeOnly";

bool s_canvasCleaned = false;
bool s_navCollapsed = false;
bool s_focusMode = false;   // modo foco: só a página, o dock do polegar, as 3 cores e a cápsula vertical de ferramentas
bool s_classic = false;   // modo de interface desta sessão (decidido ao abrir o app)

bool isClassicMode()
{
    return KSharedConfig::openConfig()->group("Nanquim").readEntry("uiMode", QStringLiteral("tablet"))
            == QLatin1String("classic");
}

// ---------------------------------------------------------------------------
// Ícones do design, desenhados a partir do SVG (traço 1.8, cantos redondos)
// ---------------------------------------------------------------------------
QPixmap svgPixmap(const QString &body, const QColor &color, int logicalSize)
{
    const qreal dpr = qApp->devicePixelRatio();
    const QString svg = QStringLiteral(
        "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' viewBox='0 0 24 24' "
        "fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>%2</svg>")
            .arg(color.name(), QString(body).replace(QLatin1String("currentColor"), color.name()));
    QByteArray data = svg.toUtf8();
    QBuffer buffer(&data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, "svg");
    const int px = qRound(logicalSize * dpr);
    reader.setScaledSize(QSize(px, px));
    QImage image = reader.read();
    if (image.isNull()) {
        return QPixmap();
    }
    image.setDevicePixelRatio(dpr);
    return QPixmap::fromImage(image);
}

QIcon designIcon(const char *body, int size = 22)
{
    const QString b = QString::fromUtf8(body);
    QIcon icon;
    icon.addPixmap(svgPixmap(b, C_TEXT, size), QIcon::Normal, QIcon::Off);
    icon.addPixmap(svgPixmap(b, C_ACCENT, size), QIcon::Normal, QIcon::On);
    icon.addPixmap(svgPixmap(b, C_DISABLED, size), QIcon::Disabled, QIcon::Off);
    icon.addPixmap(svgPixmap(b, C_DISABLED, size), QIcon::Disabled, QIcon::On);
    // versão maior para o pairar da S Pen (ícone cresce sem borrar)
    const int big = qRound(size * 1.15);
    icon.addPixmap(svgPixmap(b, C_TEXT, big), QIcon::Normal, QIcon::Off);
    icon.addPixmap(svgPixmap(b, C_ACCENT, big), QIcon::Normal, QIcon::On);
    return icon;
}

namespace Svg
{
const char *GALLERY = "<rect x='3.5' y='3.5' width='7' height='7' rx='1.5'/><rect x='13.5' y='3.5' width='7' height='7' rx='1.5'/><rect x='3.5' y='13.5' width='7' height='7' rx='1.5'/><rect x='13.5' y='13.5' width='7' height='7' rx='1.5'/>";
const char *BACK = "<path d='M15 6l-6 6 6 6'/>";
const char *FORWARD = "<path d='M9 6l6 6-6 6'/>";
const char *UNDO = "<path d='M9 14L4 9l5-5'/><path d='M4 9h10.5a5.5 5.5 0 0 1 0 11H11'/>";
const char *REDO = "<path d='M15 14l5-5-5-5'/><path d='M20 9H9.5a5.5 5.5 0 0 0 0 11H13'/>";
const char *PEN = "<path d='M15 4l5 5L9.5 19.5 4 20l.5-5.5z'/><path d='M13 6l5 5'/>";
const char *LAYERS = "<path d='M12 3.5l8.5 4.5-8.5 4.5L3.5 8z'/><path d='M3.5 12.5l8.5 4.5 8.5-4.5'/><path d='M3.5 16.5L12 21l8.5-4.5'/>";
const char *RULER = "<path d='M3 17L17 3l4 4L7 21z'/><path d='M7 13l2 2M10 10l2 2M13 7l2 2'/>";
const char *REFERENCE = "<rect x='3.5' y='4.5' width='17' height='15' rx='2'/><circle cx='9' cy='10' r='1.8'/><path d='M20.5 16l-5-5-8 8.5'/>";
const char *INSERT_IMAGE = "<rect x='3.5' y='5.5' width='13' height='13' rx='2'/><path d='M3.5 15l4-4 5 5'/><path d='M19 3v6M16 6h6'/>";
const char *TIMELAPSE = "<rect x='3.5' y='5.5' width='17' height='13' rx='2'/><path d='M10 9.5v5l4.5-2.5z'/>";
const char *BALLOON = "<path d='M12 4c5 0 9 2.9 9 6.5S17 17 12 17c-.9 0-1.8-.1-2.6-.3L5 19.5l1.2-3.6C4.2 14.7 3 12.7 3 10.5 3 6.9 7 4 12 4z'/>";
const char *PANELS = "<rect x='3.5' y='3.5' width='17' height='17' rx='1.5'/><path d='M3.5 10h17M12 10v10.5'/>";
const char *MORE = "<circle cx='5' cy='12' r='1.8' fill='currentColor' stroke='none'/><circle cx='12' cy='12' r='1.8' fill='currentColor' stroke='none'/><circle cx='19' cy='12' r='1.8' fill='currentColor' stroke='none'/>";
const char *OPTIONS = "<path d='M4 7h9M17 7h3M4 17h3M11 17h9'/><circle cx='15' cy='7' r='2'/><circle cx='9' cy='17' r='2'/>";
const char *ERASER = "<path d='M9 20h11'/><path d='M4.6 14.6l8.8-8.8a2 2 0 0 1 2.8 0l2.6 2.6a2 2 0 0 1 0 2.8L11 19H8.9z'/>";
const char *MOVE = "<path d='M12 3v18M3 12h18'/><path d='M9 6l3-3 3 3M9 18l3 3 3-3M6 9l-3 3 3 3M18 9l3 3-3 3'/>";
const char *BUCKET = "<path d='M4.5 11.5L11 5l7 7-6.5 6.5a2 2 0 0 1-2.8 0l-4.2-4.2a2 2 0 0 1 0-2.8z'/><path d='M4.5 12h13.5'/><path d='M20 15.5c.8 1.2 1.3 2 1.3 2.7a1.3 1.3 0 0 1-2.6 0c0-.7.5-1.5 1.3-2.7z'/>";
const char *SELECT = "<rect x='4' y='4' width='16' height='16' rx='1' stroke-dasharray='3 2.5'/>";
const char *TRANSFORM = "<rect x='6' y='6' width='12' height='12' rx='1'/><rect x='3' y='3' width='4' height='4' rx='.8'/><rect x='17' y='3' width='4' height='4' rx='.8'/><rect x='3' y='17' width='4' height='4' rx='.8'/><rect x='17' y='17' width='4' height='4' rx='.8'/>";
const char *TEXT = "<path d='M12 4c5 0 9 2.9 9 6.5S17 17 12 17c-.9 0-1.8-.1-2.6-.3L5 19.5l1.2-3.6C4.2 14.7 3 12.7 3 10.5 3 6.9 7 4 12 4z'/><path d='M9 9h6M12 9v5'/>";
const char *PICKER = "<path d='M16.5 3.5a2.1 2.1 0 0 1 3 3l-2 2-3-3z'/><path d='M14.5 7.5L6 16v3h3l8.5-8.5'/>";
const char *EXPORT = "<path d='M12 15V4M7.5 8.5L12 4l4.5 4.5'/><path d='M5 13v5a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2v-5'/>";
const char *SETTINGS = "<path d='M18.86 10.61 L21.13 10.90 L21.13 13.10 L18.86 13.39 L17.83 15.87 L19.24 17.68 L17.68 19.24 L15.87 17.83 L13.39 18.86 L13.10 21.13 L10.90 21.13 L10.61 18.86 L8.13 17.83 L6.32 19.24 L4.76 17.68 L6.17 15.87 L5.14 13.39 L2.87 13.10 L2.87 10.90 L5.14 10.61 L6.17 8.13 L4.76 6.32 L6.32 4.76 L8.13 6.17 L10.61 5.14 L10.90 2.87 L13.10 2.87 L13.39 5.14 L15.87 6.17 L17.68 4.76 L19.24 6.32 L17.83 8.13z'/><circle cx='12' cy='12' r='3'/>";
const char *SEARCH = "<circle cx='11' cy='11' r='6.5'/><path d='M16 16l4 4'/>";
const char *FOLDER = "<path d='M3.5 7.5a2 2 0 0 1 2-2h4l2 2h7a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2h-13a2 2 0 0 1-2-2z'/>";
const char *BOOK = "<path d='M4 5.5A1.5 1.5 0 0 1 5.5 4H11v16H5.5A1.5 1.5 0 0 1 4 18.5z'/><path d='M20 5.5A1.5 1.5 0 0 0 18.5 4H13v16h5.5a1.5 1.5 0 0 0 1.5-1.5z'/>";
const char *RETURN = "<path d='M9 6l-5 6 5 6'/><path d='M4 12h11a5 5 0 0 1 5 5'/>";
const char *NIB = "<path d='M12 3l6 10-6 8-6-8z'/><path d='M12 3v9'/><circle cx='12' cy='13.5' r='1.4'/>";
const char *BRUSH = "<path d='M5 19c0-2.5 1.5-3.5 3.5-3.5l9-9 2 2-9 9c0 2-1.5 3-3.5 3-1 0-2-.5-2-1.5z'/>";
const char *STAR = "<path d='M12 3l2.6 6 6.4.5-4.9 4.3 1.5 6.2L12 16.6 6.4 20l1.5-6.2L3 9.5 9.4 9z'/>";
const char *LIST = "<path d='M5 7h14M5 12h14M5 17h14'/>";
const char *IMPORT = "<path d='M12 4v11M7.5 10.5L12 15l4.5-4.5'/><path d='M5 18v1a1 1 0 0 0 1 1h12a1 1 0 0 0 1-1v-1'/>";
const char *ALL_TOOLS = "<circle cx='6' cy='6' r='1.6'/><circle cx='12' cy='6' r='1.6'/><circle cx='18' cy='6' r='1.6'/><circle cx='6' cy='12' r='1.6'/><circle cx='12' cy='12' r='1.6'/><circle cx='18' cy='12' r='1.6'/><circle cx='6' cy='18' r='1.6'/><circle cx='12' cy='18' r='1.6'/><circle cx='18' cy='18' r='1.6'/>";
const char *MAGNET = "<path d='M6 4v7a6 6 0 0 0 12 0V4'/><path d='M6 8h3M15 8h3'/>";
const char *HUB = "<rect x='7.5' y='3.5' width='13' height='13' rx='2'/><path d='M4.5 8v10a2 2 0 0 0 2 2h10M14 3.5v13M7.5 10h13'/>";
const char *TONE = "<circle cx='6' cy='6' r='1.7'/><circle cx='12' cy='6' r='1.7'/><circle cx='18' cy='6' r='1.7'/><circle cx='9' cy='12' r='1.7'/><circle cx='15' cy='12' r='1.7'/><circle cx='6' cy='18' r='1.7'/><circle cx='12' cy='18' r='1.7'/><circle cx='18' cy='18' r='1.7'/>";
const char *SPEED = "<path d='M3 12h6M3 7l5 2.5M3 17l5-2.5M21 12h-6M21 7l-5 2.5M21 17l-5-2.5M12 3v4M12 17v4'/>";
const char *EXTRACT = "<path d='M5 19L14 10M14 4l1.2 2.8L18 8l-2.8 1.2L14 12l-1.2-2.8L10 8l2.8-1.2zM19 14l.7 1.6 1.6.7-1.6.7L19 18.6l-.7-1.6-1.6-.7 1.6-.7z'/>";
const char *OUTLINE = "<rect x='8' y='8' width='8' height='8' rx='1.5'/><rect x='3.5' y='3.5' width='17' height='17' rx='4' stroke-dasharray='2.4 2.4'/>";
const char *DRAFT = "<path d='M4 20l1-4 11-11 3 3-11 11z' stroke-dasharray='2.4 2'/><path d='M14 7l3 3'/>";
const char *PHONE = "<rect x='7' y='3' width='10' height='18' rx='2.5'/><path d='M10.5 18h3'/>";
const char *SLICE = "<rect x='5' y='3.5' width='14' height='17' rx='2'/><path d='M3 9h18M3 15h18' stroke-dasharray='2 2'/>";
const char *TRASH = "<path d='M4.5 7h15M9 7V5a1 1 0 0 1 1-1h4a1 1 0 0 1 1 1v2M7 7l1 12.5a1.5 1.5 0 0 0 1.5 1.5h5a1.5 1.5 0 0 0 1.5-1.5L17 7'/><path d='M10 11v6M14 11v6'/>";
const char *SAVE = "<path d='M5 3h11l3 3v15H5zM8 3v5h8V3M8 21v-7h8v7'/>";
const char *SIDEBAR = "<rect x='4' y='4' width='16' height='16' rx='2'/><path d='M9 4v16'/>";
const char *EXIT_FOCUS = "<path d='M9 4H4v5M15 4h5v5M9 20H4v-5M15 20h5v-5M9 9L4 4M15 9l5-5M9 15l-5 5M15 15l5 5'/>";
const char *PALETTE = "<path d='M12 3a9 9 0 1 0 0 18c1.5 0 2-1 2-2s-1-1.5-1-2.5 1-1.5 2-1.5h2a4 4 0 0 0 4-4c0-4.4-4-8-9-8z'/><circle cx='7.5' cy='11' r='1' fill='currentColor' stroke='none'/><circle cx='10' cy='7.5' r='1' fill='currentColor' stroke='none'/><circle cx='14.5' cy='7.5' r='1' fill='currentColor' stroke='none'/>";
const char *LASSO = "<path d='M5 13c-2-5 3-9 8-8.5S21 9 19 13s-8 4-10 3'/><path d='M9 16c-1 2 0 4 2 5'/>";
const char *CUBE_3D = "<path d='M12 3l8 4.5v9L12 21l-8-4.5v-9z'/><path d='M12 12l8-4.5M12 12v9M12 12L4 7.5'/>";
}

// telas do Nanquim (definidas mais adiante)
void showComicsSheet(KisMainWindow *mw, int tab);
void showExport(KisMainWindow *mw);
void showBrushSettings(KisMainWindow *mw);
void showSettings(KisMainWindow *mw);
void showCustomize(KisMainWindow *mw);
void applyNanquimTheme(KisMainWindow *mw);
void syncFocusPanelButtons(KisMainWindow *mw);
void showAbout(KisMainWindow *mw);
void showNewPage(KisMainWindow *mw);
void refreshStudioBrushes(KisMainWindow *mw);
void refreshFocusBarInfo(KisMainWindow *mw);
void placeFocusWidgets(KisMainWindow *mw);
void setKritaChromeHidden(KisMainWindow *mw, bool hidden);
void showFocusBarAnimated(KisMainWindow *mw, bool visible, bool animate);
void focusBarOpenPage(KisMainWindow *mw, const QString &path);
void placeStudio(KisMainWindow *mw);
void placeSelectionBar(KisMainWindow *mw);
void updateSelectionBar(KisMainWindow *mw, bool animate = true);
void buildSelectionBar(KisMainWindow *mw);
void markBrushPanelDirty(KisMainWindow *mw);
void warmUpPopups(KisMainWindow *mw);
void populateRulersMenu(KisMainWindow *mw, QMenu *menu, QWidget *anchor);
void showScreentoneSheet(KisMainWindow *mw);
void showExtractLineSheet(KisMainWindow *mw);
void showSpeedlinesSheet(KisMainWindow *mw);
void showScene3dSheet(KisMainWindow *mw);
void toggleSubView(KisMainWindow *mw);
void syncSubViewVisibility(KisMainWindow *mw);
void toggleActionRuler(KisMainWindow *mw);
void syncActionRulerVisibility(KisMainWindow *mw);
void showModel3dStudioSheet(KisMainWindow *mw);
void showLayerOutlineSheet(KisMainWindow *mw);
void applyBlueDraftLayer(KisMainWindow *mw);
void toggleComicBucketPreset(KisMainWindow *mw);
void showWebtoonToolsSheet(KisMainWindow *mw, int initialTab = 0);
void showCommunityCatalogSheet(KisMainWindow *mw);
void showComicHubSheet(KisMainWindow *mw);
void showGalleryAnimated(KisMainWindow *mw);
QWidget *buildCommunityPage(KisMainWindow *mw, QWidget *parent);
bool nqConfirm(KisMainWindow *mw, const QString &section, const QString &title, const QString &text, const QString &confirm);
void showToast(KisMainWindow *mw, const QString &text);

// ---------------------------------------------------------------------------
// Animações
// O Krita desliga as animações nativas de painéis no Android (eram lentas e
// davam crash). Aqui a animação é feita por cima: uma camada leve, que não
// recebe toques, desenha uma "foto" do painel deslizando e aparecendo. O painel
// de verdade já está no lugar, então nada é redimensionado a cada quadro.
// ---------------------------------------------------------------------------
class NanquimOverlay : public QWidget
{
public:
    using Painter = std::function<void(QPainter &, const QRect &, qreal)>;

    NanquimOverlay(QWidget *parent, const QRect &geometry, Painter painter)
        : QWidget(parent)
        , m_painter(std::move(painter))
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        setGeometry(geometry);
        raise();
        show();
    }

    void setProgress(qreal p)
    {
        m_progress = p;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        m_painter(g, rect(), m_progress);
    }

private:
    Painter m_painter;
    qreal m_progress = 0.0;
};

QPointer<NanquimOverlay> s_panelOverlay;
QPointer<NanquimOverlay> s_navOverlay;
QPointer<NanquimOverlay> s_screenOverlay;

void nqTrackAnimation(QVariantAnimation *a, const QString &name); // medidor (definido mais abaixo)

void runOverlay(QPointer<NanquimOverlay> &slot, NanquimOverlay *overlay, int durationMs,
                const QEasingCurve &easing, std::function<void()> onDone = {},
                const QString &meterName = QStringLiteral("Transição"))
{
    if (slot) {
        slot->deleteLater();
    }
    slot = overlay;
    QVariantAnimation *anim = new QVariantAnimation(overlay);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setDuration(durationMs);
    anim->setEasingCurve(easing);
    QObject::connect(anim, &QVariantAnimation::valueChanged, overlay, [overlay](const QVariant &v) {
        overlay->setProgress(v.toReal());
    });
    QObject::connect(anim, &QVariantAnimation::finished, overlay, [overlay, onDone]() {
        if (onDone) {
            onDone();
        }
        overlay->deleteLater();
    });
    nqTrackAnimation(anim, meterName);
    anim->start();
}

// filtro de eventos a partir de uma função (build 60.5)
class EventFn : public QObject
{
public:
    using Fn = std::function<bool(QObject *, QEvent *)>;
    EventFn(QObject *parent, Fn fn) : QObject(parent), m_fn(std::move(fn)) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override { return m_fn(o, e); }
private:
    Fn m_fn;
};

// foto para animação: em tela densa (DPR 2,5+), um grab() de página inteira
// passa de 50 MB de RAM por instantes. A foto vive em movimento: 1,5× de DPR
// é indistinguível e corta o pico pela metade ou mais.
QPixmap lightShot(const QPixmap &shot)
{
    const qreal dpr = shot.devicePixelRatio();
    if (shot.isNull() || dpr <= 1.5) return shot;
    QPixmap light = shot.scaled(shot.size() * (1.5 / dpr), Qt::IgnoreAspectRatio, Qt::FastTransformation);
    light.setDevicePixelRatio(1.5);
    return light;
}

// troca de página com a página antiga sumindo por cima (fade + leve subida):
// uma foto só, então não pesa no tablet
void fadeSwitch(QStackedWidget *stack, QWidget *to, int durationMs = 190)
{
    if (!stack || !to || stack->currentWidget() == to) return;
    if (!stack->isVisible() || !stack->currentWidget()) {
        stack->setCurrentWidget(to);
        return;
    }
    const QPixmap old = lightShot(stack->currentWidget()->grab());
    stack->setCurrentWidget(to);
    NanquimOverlay *o = new NanquimOverlay(stack, stack->rect(), [old](QPainter &g, const QRect &, qreal p) {
        g.setOpacity(1.0 - p);
        g.drawPixmap(QPointF(0, -10.0 * p), old);
    });
    QVariantAnimation *anim = new QVariantAnimation(o);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setDuration(durationMs);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(anim, &QVariantAnimation::valueChanged, o, [o](const QVariant &v) { o->setProgress(v.toReal()); });
    QObject::connect(anim, &QVariantAnimation::finished, o, [o]() { o->deleteLater(); });
    nqTrackAnimation(anim, QStringLiteral("Troca de página (esmaecer)"));
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

// curva de saída forte para UI — cubic-bezier(0.23, 1, 0.32, 1) (sem atraso inicial)
QEasingCurve uiEaseOut()
{
    QEasingCurve c(QEasingCurve::BezierSpline);
    c.addCubicBezierSegment(QPointF(0.23, 1.0), QPointF(0.32, 1.0), QPointF(1.0, 1.0));
    return c;
}

// curva de gaveta estilo iOS/tablet — cubic-bezier(0.32, 0.72, 0, 1)
QEasingCurve drawerEase()
{
    QEasingCurve c(QEasingCurve::BezierSpline);
    c.addCubicBezierSegment(QPointF(0.32, 0.72), QPointF(0.0, 1.0), QPointF(1.0, 1.0));
    return c;
}

// acessibilidade / leveza: troca deslizes por fades curtos ou transição direta
// (lido uma vez e guardado; a tela de Configurações atualiza pelo setReducedMotionEnabled)
int &reducedMotionCache()
{
    static int v = -1;
    return v;
}

bool reducedMotionEnabled()
{
    int &v = reducedMotionCache();
    if (v < 0) v = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim")).readEntry("reducedMotion", false) ? 1 : 0;
    return v == 1;
}

void setReducedMotionEnabled(bool on)
{
    KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
    cfg.writeEntry("reducedMotion", on);
    cfg.sync();
    reducedMotionCache() = on ? 1 : 0;
}

// curva de saída: começa devagar e acelera, para o que está indo embora — cubic-bezier(0.55, 0, 1, 0.45)
QEasingCurve uiEaseExit()
{
    QEasingCurve c(QEasingCurve::BezierSpline);
    c.addCubicBezierSegment(QPointF(0.55, 0.0), QPointF(1.0, 0.45), QPointF(1.0, 1.0));
    return c;
}

// ---------------------------------------------------------------------------
// Medidor de fluidez das animações (Configurações › Desempenho). Desligado, não
// faz nada. Ligado, mede o intervalo entre os quadros de cada animação: o Qt pede
// um quadro a cada ~16 ms; quando a tela demora para desenhar, o intervalo cresce.
// ---------------------------------------------------------------------------
struct NqAnimSample {
    QString name;
    int ms = 0;       // duração real
    int planned = 0;  // duração pedida
    int frames = 0;   // quadros entregues
    int maxGap = 0;   // maior intervalo entre quadros (ms)
    int slow = 0;     // intervalos acima de 25 ms (pelo menos um quadro perdido)
};

QVector<NqAnimSample> &nqAnimLog()
{
    static QVector<NqAnimSample> v;
    return v;
}

int &nqAnimMeterCache()
{
    static int v = -1;
    return v;
}

bool nqAnimMeterOn()
{
    int &v = nqAnimMeterCache();
    if (v < 0) v = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim")).readEntry("medirAnimacoes", false) ? 1 : 0;
    return v == 1;
}

void setNqAnimMeterOn(bool on)
{
    KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
    cfg.writeEntry("medirAnimacoes", on);
    cfg.sync();
    nqAnimMeterCache() = on ? 1 : 0;
}

// Liga o medidor numa animação. Chamar logo depois de criar, antes ou logo depois do start().
void nqTrackAnimation(QVariantAnimation *a, const QString &name)
{
    if (!a || !nqAnimMeterOn()) return;
    struct St {
        QElapsedTimer t;
        qint64 last = -1;
        int frames = 0, maxGap = 0, slow = 0;
        bool running = false;
    };
    auto st = std::make_shared<St>();
    auto begin = [st]() {
        st->t.start();
        st->last = 0;
        st->frames = 0;
        st->maxGap = 0;
        st->slow = 0;
        st->running = true;
    };
    if (a->state() == QAbstractAnimation::Running) begin();
    QObject::connect(a, &QAbstractAnimation::stateChanged, a,
                     [st, begin, a, name](QAbstractAnimation::State now, QAbstractAnimation::State) {
        if (now == QAbstractAnimation::Running) {
            begin();
        } else if (st->running) {
            // Parou (terminou ou foi interrompida): guarda a medição
            st->running = false;
            if (st->frames < 2) return;
            NqAnimSample s;
            s.name = name;
            s.ms = int(st->t.elapsed());
            s.planned = a->duration();
            s.frames = st->frames;
            s.maxGap = st->maxGap;
            s.slow = st->slow;
            QVector<NqAnimSample> &log = nqAnimLog();
            log.push_back(s);
            if (log.size() > 400) log.removeFirst();
        }
    });
    QObject::connect(a, &QVariantAnimation::valueChanged, a, [st]() {
        if (!st->running) return;
        const qint64 now = st->t.elapsed();
        if (st->frames > 0) {
            const int gap = int(now - st->last);
            st->maxGap = qMax(st->maxGap, gap);
            if (gap > 25) ++st->slow;
        }
        st->last = now;
        ++st->frames;
    });
}

// Relatório em texto (para colar numa conversa ou num issue)
QString nqAnimReport()
{
    struct Agg { int n = 0; qint64 ms = 0, frames = 0, gaps = 0, slow = 0; int worstGap = 0; int planned = 0; };
    QMap<QString, Agg> agg;
    for (const NqAnimSample &s : nqAnimLog()) {
        Agg &g = agg[s.name];
        ++g.n;
        g.ms += s.ms;
        g.frames += s.frames;
        g.gaps += qMax(0, s.frames - 1);
        g.slow += s.slow;
        g.worstGap = qMax(g.worstGap, s.maxGap);
        g.planned = s.planned;
    }
    QStringList names = agg.keys();
    // Pior primeiro: mais quadros perdidos em proporção
    std::sort(names.begin(), names.end(), [&agg](const QString &x, const QString &y) {
        const Agg &a = agg[x], &b = agg[y];
        const double ra = a.gaps ? double(a.slow) / a.gaps : 0.0;
        const double rb = b.gaps ? double(b.slow) / b.gaps : 0.0;
        return ra > rb;
    });
    QString out = QStringLiteral("Medidor de fluidez do Nanquim\n");
    out += QStringLiteral("animação | vezes | quadros/s | quadros perdidos | pior intervalo | duração pedida/real\n");
    for (const QString &n : names) {
        const Agg &g = agg[n];
        const double fps = g.ms > 0 ? 1000.0 * g.frames / g.ms : 0.0;
        const int pct = g.gaps ? qRound(100.0 * g.slow / g.gaps) : 0;
        out += QStringLiteral("%1 | %2 | %3 | %4% | %5 ms | %6/%7 ms\n")
                   .arg(n).arg(g.n).arg(fps, 0, 'f', 0).arg(pct).arg(g.worstGap)
                   .arg(g.planned).arg(g.n ? int(g.ms / g.n) : 0);
    }
    if (names.isEmpty()) out += QStringLiteral("(nenhuma animação medida ainda)\n");
    return out;
}

// curva de mola leve, reservada só para feedback raro (ex.: conclusão de salvamento)
QEasingCurve softSpring()
{
    QEasingCurve c(QEasingCurve::OutBack);
    c.setOvershoot(0.8);
    return c;
}

// aplica já o layout pendente, para saber a posição final antes de desenhar
void flushLayouts()
{
    QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
}

const int SLIDE = 56;

// direction: +1 entra/sai pela direita, -1 pela esquerda
void animateIn(QPointer<NanquimOverlay> &slot, QWidget *host, QWidget *w, int direction, const QColor &bg)
{
    flushLayouts();
    const QRect geom(w->mapTo(host, QPoint(0, 0)), w->size());
    if (geom.isEmpty()) {
        return;
    }
    const QPixmap shot = lightShot(w->grab());
    const bool reduced = reducedMotionEnabled();
    NanquimOverlay *o = new NanquimOverlay(host, geom, [shot, bg, direction, reduced](QPainter &g, const QRect &r, qreal p) {
        g.fillRect(r, bg);
        g.setOpacity(p);
        g.drawPixmap(reduced ? QPointF(0, 0) : QPointF(direction * (1.0 - p) * SLIDE, 0), shot);
    });
    runOverlay(slot, o, reduced ? 120 : 190, uiEaseOut(), {}, QStringLiteral("Painel entrando"));
}

void animateOut(QPointer<NanquimOverlay> &slot, QWidget *host, const QRect &geom, const QPixmap &shot, int direction)
{
    if (geom.isEmpty() || shot.isNull()) {
        return;
    }
    flushLayouts();
    const bool reduced = reducedMotionEnabled();
    NanquimOverlay *o = new NanquimOverlay(host, geom, [shot, direction, reduced](QPainter &g, const QRect &, qreal p) {
        g.setOpacity(1.0 - p);
        g.drawPixmap(reduced ? QPointF(0, 0) : QPointF(direction * p * SLIDE, 0), shot);
    });
    runOverlay(slot, o, reduced ? 105 : 150, uiEaseOut(), {}, QStringLiteral("Painel saindo"));
}

// troca de tela (inicial <-> desenho): a nova tela surge do fundo do tema atual
void animateScreenIn(KisMainWindow *mw)
{
    if (!mw) return;
    // quando há transição própria (abertura ou volta à galeria), não empilha outro véu por cima
    if (mw->findChild<QWidget*>(QStringLiteral("nanquimOpeningVeil"))
            || mw->findChild<QWidget*>(QStringLiteral("nanquimReturnFly"))) {
        return;
    }
    QWidget *central = mw->centralWidget();
    if (!central) {
        return;
    }
    const QRect geom(central->mapTo(mw, QPoint(0, 0)), central->size());
    const QColor bg = NanquimTheme::palette().bg;
    NanquimOverlay *o = new NanquimOverlay(mw, geom, [bg](QPainter &g, const QRect &r, qreal p) {
        QColor c(bg);
        c.setAlpha(int(255 * (1.0 - p)));
        g.fillRect(r, c);
    });
    runOverlay(s_screenOverlay, o, reducedMotionEnabled() ? 110 : 180, uiEaseOut(), {}, QStringLiteral("Troca de tela"));
}

// ---------------------------------------------------------------------------
// Peças
// ---------------------------------------------------------------------------
QToolButton *iconButton(QWidget *parent, const QString &tip, const QIcon &icon, bool checkable = false)
{
    QToolButton *b = new QToolButton(parent);
    b->setToolTip(tip);
    b->setIcon(icon);
    b->setIconSize(QSize(22, 22));
    b->setToolButtonStyle(Qt::ToolButtonIconOnly);
    b->setCheckable(checkable);
    b->setAutoRaise(true);
    b->setFocusPolicy(Qt::NoFocus);
    return b;
}

QDockWidget *findDock(KisMainWindow *mw, const QStringList &ids)
{
    Q_FOREACH (const QString &id, ids) {
        if (QDockWidget *dw = mw->dockWidget(id)) {
            return dw;
        }
    }
    return nullptr;
}

QAction *act(KisMainWindow *mw, const char *name)
{
    return mw->actionCollection()->action(QLatin1String(name));
}

// Lado da barra de ferramentas (escolha do artista: canhoto ou destro).
// Os painéis abrem sempre do lado oposto, para não cobrir a barra e o dock.
bool railOnRight()
{
    return KSharedConfig::openConfig()->group("Nanquim").readEntry("railSide", QStringLiteral("left"))
            == QLatin1String("right");
}

Qt::DockWidgetArea panelArea()
{
    return railOnRight() ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea;
}
