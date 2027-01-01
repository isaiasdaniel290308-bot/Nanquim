/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "NanquimTabletUi.h"
#include "NanquimWheel.h"
#include "NanquimTheme.h"
#include "NanquimScene3d.h"
#include "NanquimSlider.h"
#include "NanquimSubView.h"
#include "NanquimActionRuler.h"
#include "NanquimModel3d.h"
#include "NanquimAnimMeter.h"
#include "NanquimWindowFit.h"
#include "NanquimPageLight.h"
#include "NanquimTextPanel.h"
#include "NanquimBalloon.h"
#include "NanquimFrameTool.h"
#include "NanquimLineTool.h"
#include "NanquimLines.h"
#include "NanquimTimelapseFile.h"

#include <QAction>
#include <QApplication>
#include <QBuffer>
#include <QDockWidget>
#include <QEasingCurve>
#include <QEvent>
#include <QHBoxLayout>
#include <QIconEngine>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QMap>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QInputDialog>
#include "KisRecentFileIconCache.h"
#include <KisRecentFilesManager.h>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QSharedPointer>
#include <QSpinBox>
#include <cmath>
#include <flake/kis_shape_layer.h>
#include "kis_node_commands_adapter.h"
#include "kis_node_manager.h"
#include <KoShapeControllerBase.h>
#include <kis_group_layer.h>
#include <QCryptographicHash>
#include <QDir>
#include <QDateTime>
#include <QFileInfo>
#include <QElapsedTimer>
#include <QStandardPaths>
#include <QUuid>
#include <QtConcurrent>
#include <atomic>
#include <algorithm>
#include <memory>
#ifdef Q_OS_ANDROID
#include <QAndroidJniEnvironment>
#include <QAndroidJniObject>
#include <QtAndroid>
#endif
#include <ksharedconfig.h>
#include <kconfiggroup.h>
#if __has_include(<kacceleratormanager.h>)
#include <kacceleratormanager.h>
#define NANQUIM_HAS_KACCEL 1
#else
#define NANQUIM_HAS_KACCEL 0
#endif
#include <kis_paint_device.h>
#include <kis_painter.h>
#include <kis_selection.h>
#include <kis_spontaneous_job.h>
#include <kis_annotation.h>
#include <kis_command_utils.h>
#include <commands/KisNodeRenameCommand.h>
#include <commands/kis_change_filter_command.h>
#include <commands_new/kis_set_layer_style_command.h>
#include <kis_psd_layer_style.h>
#include <kis_image_signal_router.h>
#include <kis_post_execution_undo_adapter.h>
#include <generator/kis_generator.h>
#include <generator/kis_generator_layer.h>
#include <generator/kis_generator_registry.h>
#include <kis_fill_painter.h>
#include <kis_filter_mask.h>
#include <kis_processing_information.h>
#include <kis_transaction.h>
#include <kis_transparency_mask.h>
#include "animation/KisFFMpegWrapper.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QMouseEvent>
#include <QTabletEvent>
#include <QTouchEvent>
#include <QGridLayout>
#include <QPropertyAnimation>
#include <QScrollArea>
#include <QScrollBar>
#include <QComboBox>
#include <QPointer>
#include <QButtonGroup>
#include <QCheckBox>
#include <QClipboard>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QAbstractItemView>
#include <QScroller>
#include <QScrollerProperties>
#include <QScrollBar>
#include <QProgressBar>
#include <QProgressDialog>
#include <QPdfWriter>
#include <QPageSize>
#include <QDesktopServices>
#include <QRegularExpression>
#include <KisVisualColorSelector.h>
#include <KisColorSelectorConfiguration.h>
#include <KoColorSpace.h>
#include "kis_display_color_converter.h"
#include <kis_config_notifier.h>
#include <kis_cubic_curve.h>
#include <kis_image_config.h>
#include <kis_memory_statistics_server.h>
#include <kundo2stack.h>
#include <kis_adjustment_layer.h>
#include <kis_clone_layer.h>
#include <KisRegion.h>
#include <QStorageInfo>
#include <KoResourcePaths.h>
#include <KisResourceLocator.h>
#include <KoColorBackground.h>
#include <KoPathShape.h>
#include <KoShapeController.h>
#include <KoShapeGroup.h>
#include <KoFontRegistry.h>
#include <KoSelectedShapesProxy.h>
#include <KoSelection.h>
#include <KoSvgTextPropertyData.h>
#include <KoSvgTextShape.h>
#include <QSaveFile>
#include <KisMimeDatabase.h>
#include <kis_layer_utils.h>
#include <kis_processing_applicator.h>
#include <kis_sequential_iterator.h>
#include <processing/kis_crop_processing_visitor.h>
#include <processing/kis_convert_color_space_processing_visitor.h>
#include <KoColorConversionTransformation.h>
#include <KoColorModelStandardIds.h>
#include <QFutureWatcher>
#include <filter/kis_filter.h>
#include <filter/kis_filter_registry.h>
#include <filter/kis_filter_category_ids.h>
#include <kis_lod_transform.h>
#include <filter/kis_filter_configuration.h>
#include <KisGlobalResourcesInterface.h>
#include "kis_guides_config.h"
#include <kis_paint_layer.h>
#include <QThreadPool>
#include <kis_datamanager.h>
#include <kis_image_animation_interface.h>
#include <kis_raster_keyframe_channel.h>
#include <kis_paint_device_frames_interface.h>
#include <canvas/KisCanvasAnimationState.h>
#include <kis_animation_frame_cache.h>
#include <tiles3/kis_tile_data_store.h>
#include <QPalette>
#include <QToolTip>
#include <QKeyEvent>
#include <QAbstractButton>
#include <QHash>
#include <QLocale>
#include <QStyle>
#include <QFile>
#include <QPainterPath>
#include <QRawFont>
#include <QTextLayout>
#include <QFontDatabase>
#include <QRandomGenerator>
#include <QUrl>
#include <KisResourceModel.h>
#include <KisTagResourceModel.h>
#include <KisStorageModel.h>
#include "NanquimSutImport.h"
#include <KisResourceUserOperations.h>
#include <KoFileDialog.h>
#include <brushengine/kis_paintop_settings.h>
#include "kis_paintop_box.h"
#include "kis_favorite_resource_manager.h"
#include <QSet>
#include <QUrlQuery>
#include <QPixmapCache>
#include <QScreen>
#include <QSlider>
#include <QTimer>
#include <QSettings>
#include <QToolBar>
#include <QToolButton>
#include <QStatusBar>
#include <QTabBar>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QWidgetAction>
#include <functional>
#include <cmath>

#include <kactioncollection.h>
#include <ktoolbar.h>
#include <klocalizedstring.h>

#include <KoCanvasController.h>
#include <KoCanvasResourceProvider.h>
#include <KoCanvasResourcesIds.h>
#include <KoColor.h>
#include <KoToolManager.h>
#include <kis_image.h>
#include <kis_layer.h>

#include "KisDocument.h"
#include "KisImportExportErrorCode.h"
#include "KisImportExportUtils.h"
#include "KisPart.h"
#include "KisResourceServerProvider.h"
#include <KisTagModel.h>
#include <KisResourceTypes.h>
#include <kis_paintop_preset.h>
#include <QDialog>
#include <QDialogButtonBox>
#include <QRadioButton>
#include "KisRecentDocumentsModelWrapper.h"
#include "KisAutoSaveRecoveryDialog.h"
#include <KisBackup.h>
#include <KoStore.h>
#include <QDomDocument>
#include <QTemporaryDir>
#include <KisKineticScroller.h>
#include <KoColorSpaceRegistry.h>
#include "kis_config.h"
#include "opengl/kis_opengl.h"
#include "NanquimVideoInfo.h"
#include "NanquimCores.h"
#include <KisImageConfigNotifier.h>
#include <QThread>
#include "tool/kis_smoothing_options.h"
#include "canvas/kis_canvas2.h"
#include <KoToolBase.h>
#include "KisMainWindow.h"
#include "KisView.h"
#include "KisViewManager.h"
#include "kis_canvas_resource_provider.h"
#include "canvas/kis_canvas2.h"
#include "canvas/kis_coordinates_converter.h"
#include "canvas/kis_canvas_decoration.h"
#include "KisUsageLogger.h"
#include "kis_resources_snapshot.h"
#include "KisAsynchronousStrokeUpdateHelper.h"
#include <strokes/freehand_stroke.h>
#include <strokes/KisFreehandStrokeInfo.h>
#include <kis_paint_information.h>
#include "input/wintab/drawpile_tablettester/tablettester.h"

// KisApplication.cpp: instala .kpp, .bundle e .sut
bool nanquimImportResourcePublic(QWidget *parent, const QString &url);

namespace
{

#include "NanquimUiBase.inc.h"

#include "NanquimPanels.inc.h"

#include "NanquimHoverScroll.inc.h"

#include "NanquimTopBar.inc.h"


#include "NanquimTimelapse.inc.h"


#include "NanquimFrameShapes.inc.h"

#include "NanquimBrushes.inc.h"

#include "NanquimBrushPanel.inc.h"

#include "NanquimChapterFilmstrip.inc.h"

#include "NanquimTools.inc.h"

#include "NanquimThumbDock.inc.h"

#include "NanquimFocusMode.inc.h"

#include "NanquimSelectionBar.inc.h"
#include "NanquimBalloonBar.inc.h"
#include "NanquimFloat.inc.h"
#include "NanquimLineBar.inc.h"
#include "NanquimFrameBar.inc.h"


#include "NanquimGallery.inc.h"


#include "NanquimChapters.inc.h"

#include "NanquimHomeScreen.inc.h"


#include "NanquimWelcome.inc.h"


#include "NanquimMenuIdentity.inc.h"

#include "NanquimNotices.inc.h"

#include "NanquimColorWheel.inc.h"

#include "NanquimBrushSettings.inc.h"

#include "NanquimNewPageExport.inc.h"
#include "NanquimTimelapseSheet.inc.h"
// juntar o original e a cópia recuperada
#include "NanquimJoinVersions.inc.h"

#include "NanquimSettings.inc.h"

#include "NanquimComicsHelpers.inc.h"
// quadros de animação distantes fora da RAM
#include "NanquimFrameSleep.inc.h"

#include "NanquimComicsSheets.inc.h"


#include "NanquimSubViewRuler.inc.h"

#include "NanquimModel3dLive.inc.h"
#include "NanquimScene3dLive.inc.h"
#include "NanquimScene3dSheet.inc.h"
#include "NanquimLayerFloat.inc.h"
#include "NanquimToneLive.inc.h"
#include "NanquimLinesLive.inc.h"
#include "NanquimOutlineLive.inc.h"
#include "NanquimExtractLive.inc.h"
#include "NanquimBlueDraft.inc.h"
#include "NanquimSfx.inc.h"
#include "NanquimModel3dSheet.inc.h"

#include "NanquimWebtoonSheets.inc.h"

#include "NanquimCommunitySheet.inc.h"

#include "NanquimPageLightSheet.inc.h"

#include "NanquimTextPanel.inc.h"

#include "NanquimStudio.inc.h"

} // namespace

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

// Há quanto tempo o processo do app começou (ms), lido do sistema. -1 se não der.
static qint64 nanquimProcessAgeMs()
{
#ifdef Q_OS_UNIX
    QFile stat(QStringLiteral("/proc/self/stat"));
    QFile up(QStringLiteral("/proc/uptime"));
    if (!stat.open(QIODevice::ReadOnly) || !up.open(QIODevice::ReadOnly)) return -1;
    const QByteArray st = stat.readAll();
    const int close = st.lastIndexOf(')');
    if (close < 0) return -1;
    // depois do nome entre parênteses, o campo 22 (starttime) é o 20º
    const QList<QByteArray> f = st.mid(close + 2).split(' ');
    if (f.size() < 20) return -1;
    const double ticks = double(sysconf(_SC_CLK_TCK));
    const double startS = f.at(19).toDouble() / (ticks > 0 ? ticks : 100.0);
    const double uptimeS = up.readAll().split(' ').value(0).toDouble();
    return uptimeS > startS ? qint64((uptimeS - startS) * 1000.0) : -1;
#else
    return -1;
#endif
}

void NanquimTabletUi::install(KisMainWindow *mw)
{
    // tempo de abertura do app, para o medidor (Configurações > Desempenho)
    {
        const qint64 age = nanquimProcessAgeMs();
        if (age >= 0) nqLogTiming(QStringLiteral("Abrir o app: até montar a interface"), age);
        QTimer::singleShot(0, mw, []() {
            const qint64 a = nanquimProcessAgeMs();
            if (a >= 0) nqLogTiming(QStringLiteral("Abrir o app: até a primeira tela"), a);
        });
    }
    s_classic = isClassicMode();
    s_recorder = new NanquimTimelapseRecorder(mw);
    KisGeneratorRegistry::instance()->add(KisGeneratorSP(new NanquimGrainGenerator())); // antes de abrir qualquer desenho
    installLinesGenerator();
    KisFilterRegistry::instance()->add(KisFilterSP(new NanquimExtractFilter()));
    KisFilterRegistry::instance()->add(KisFilterSP(new NanquimBlueFilter()));
    {
        QPointer<KisMainWindow> areaGuard(mw);
        QObject::connect(KisPart::instance(), &KisPart::sigViewAdded, mw, [areaGuard](KisView *) {
            QTimer::singleShot(600, areaGuard.data(), [areaGuard]() { rememberCanvasArea(areaGuard); });
        });
    }
    // blocos de textura de 512 px (patch 0075) pesavam no traço fino com estabilizador;
    // quem ficou com 512 guardado volta para o padrão (256), uma vez só
    {
        KConfigGroup nq = KSharedConfig::openConfig()->group("Nanquim");
        if (!nq.readEntry("textureSize256", false)) {
            KConfigGroup general = KSharedConfig::openConfig()->group("");
            if (general.readEntry("textureSize", 0) == 512) general.deleteEntry("textureSize");
            nq.writeEntry("textureSize256", true);
            KSharedConfig::openConfig()->sync();
        }
    }
    // 256 px travou a abertura do canvas OpenGL no Android desde a build 95;
    // garante volta ao padrão 512 px para quem ficou com 256 gravado no kritarc
    {
        KConfigGroup nq = KSharedConfig::openConfig()->group("Nanquim");
        if (!nq.readEntry("textureSize512Restore", false)) {
            KConfigGroup general = KSharedConfig::openConfig()->group("");
            if (general.readEntry("textureSize", 0) == 256) general.deleteEntry("textureSize");
            nq.writeEntry("textureSize512Restore", true);
            KSharedConfig::openConfig()->sync();
        }
    }
    // tela como no Krita estável: blocos de 256 px e escala em alta qualidade. Os vídeos de
    // 27/11 mostraram o traço com estabilizador chegando aos trancos com 512 px + trilinear.
    // Uma vez só; depois vale o que a pessoa escolher em Configurações > Desempenho.
    {
        KConfigGroup nq = KSharedConfig::openConfig()->group("Nanquim");
        if (!nq.readEntry("displayLikeStable", false)) {
            KConfigGroup general = KSharedConfig::openConfig()->group("");
            general.writeEntry("textureSize", 256);
            general.writeEntry("OpenGLFilterMode", 3);
            nq.writeEntry("displayLikeStable", true);
            KSharedConfig::openConfig()->sync();
        }
    }
#ifdef Q_OS_ANDROID
    // proteção contra encerramento por falta de RAM no Android (LMKD):
    // aciona o swap em disco do Krita mais cedo (32% hard / 25% soft, até 4 GiB em disco)
    // e limita o histórico de Desfazer padrão para 60 passos em páginas gigantes. Uma vez só.
    {
        KConfigGroup nq = KSharedConfig::openConfig()->group("Nanquim");
        if (!nq.readEntry("ramProtectionV1", false)) {
            KisImageConfig icfg(false);
            icfg.setMemoryHardLimitPercent(32.0);
            icfg.setMemorySoftLimitPercent(25.0);
            icfg.setMemoryPoolLimitPercent(0.0);
            if (icfg.maxSwapSize() < 4096) icfg.setMaxSwapSize(4096);
            KisConfig kcfg(true);
            if (kcfg.undoStackLimit() > 60) {
                KConfigGroup general = KSharedConfig::openConfig()->group("");
                general.writeEntry("undoStackLimit", 60);
            }
            nq.writeEntry("ramProtectionV1", true);
            KSharedConfig::openConfig()->sync();
        }
    }
#elif defined(Q_OS_WIN)
    // perfil inicial otimizado para PC Windows (páginas grandes de HQ em 300-600 DPI):
    // 65% RAM / 50% soft / 8 GiB swap, aceleração por GPU e Prévia instantânea (LOD).
    // A entrada da caneta fica no padrão do Krita: WinTab, ou Windows Ink se não houver WinTab
    // (alternável em Configurações > Desempenho).
    {
        KConfigGroup nq = KSharedConfig::openConfig()->group("Nanquim");
        if (!nq.readEntry("winPerfDefaultsV2", false)) {
            KisImageConfig icfg(false);
            icfg.setMemoryHardLimitPercent(65.0);
            icfg.setMemorySoftLimitPercent(50.0);
            icfg.setMemoryPoolLimitPercent(0.0);
            if (icfg.maxSwapSize() < 8192) icfg.setMaxSwapSize(8192);
            KConfigGroup general = KSharedConfig::openConfig()->group("");
            general.writeEntry("useOpenGL", true);
            nq.writeEntry("winPerfDefaultsV2", true);
            KSharedConfig::openConfig()->sync();
        }
        // 65% num PC de 8 GB (5,1 GiB só de imagem) não deixava RAM para o Windows: ele
        // passava a usar o disco para tudo e o PC inteiro travava. O Krita guarda no próprio
        // arquivo de troca o que passar do teto, e só a parte da página que não está em uso.
        // Troca apenas quem ainda está no valor automático antigo.
        if (!nq.readEntry("winMemoryV3", false)) {
            KisImageConfig icfg(false);
            if (qAbs(icfg.memoryHardLimitPercent() - 65.0) < 0.5) {
                const int ram = KisImageConfig::totalRAM();   // MiB
                const qreal hard = ram <= 9000 ? 40.0 : (ram <= 17000 ? 55.0 : 65.0);
                icfg.setMemoryHardLimitPercent(hard);
                icfg.setMemorySoftLimitPercent(hard * 0.78);
                // com menos RAM, a troca precisa caber a página inteira
                const QStorageInfo disk(icfg.swapDir());
                if (disk.isValid() && disk.bytesAvailable() > qint64(40) << 30 && icfg.maxSwapSize() < 16384) {
                    icfg.setMaxSwapSize(16384);
                }
            }
            nq.writeEntry("winMemoryV3", true);
            KSharedConfig::openConfig()->sync();
        }
        // O perfil acima gravava a pré-visualização instantânea com um nome que o Krita não lê
        // ("useLodMode"), e ela ficava desligada no PC. Liga uma vez; depois vale a escolha
        // da pessoa em Configurações > Desempenho.
        if (!nq.readEntry("winInstantPreviewV1", false)) {
            KisConfig(false).setLevelOfDetailEnabled(true);
            KSharedConfig::openConfig()->group("").deleteEntry("useLodMode");
            nq.writeEntry("winInstantPreviewV1", true);
            KSharedConfig::openConfig()->sync();
        }
    }
#endif
    // Um ajuste nosso antigo reservava 10% do limite de memória para cópias adiantadas dos blocos.
    // Medido: 441 MiB a mais numa animação de 570 MiB, sem deixar o traço mais rápido. Volta ao
    // padrão do Krita (nenhuma); vale na próxima abertura.
    {
        KConfigGroup nq = KSharedConfig::openConfig()->group("Nanquim");
        if (!nq.readEntry("tilePoolOffV1", false)) {
            if (qAbs(KisImageConfig(true).memoryPoolLimitPercent() - 10.0) < 0.5) {
                KisImageConfig(false).setMemoryPoolLimitPercent(0.0);
            }
            nq.writeEntry("tilePoolOffV1", true);
            KSharedConfig::openConfig()->sync();
        }
    }
    NanquimFrameSleep::install(mw);
    if (NQ_PC) guardVideoEngine(mw);
    NanquimTheme::registerBundledFonts();
    NanquimTheme::applyAppFont();
    // ferramentas nossas: não há arquivo .action do Krita com o nome delas
    if (QAction *balloon = act(mw, NanquimBalloon::TOOL_ID)) {
        balloon->setText(i18n("Balão"));
        balloon->setToolTip(i18n("Balão: desenha o contorno e preenche o fundo"));
    }
    if (QAction *frame = act(mw, NanquimFrame::TOOL_ID)) {
        frame->setText(i18n("Requadro"));
        frame->setToolTip(i18n("Requadro: corta e desenha os quadros da página"));
    }
    if (QAction *line = act(mw, NanquimLine::TOOL_ID)) {
        line->setText(i18n("Corrigir linha"));
        line->setToolTip(i18n("Corrigir linha: puxa, empurra, engrossa e liga as linhas de uma camada de traço"));
    }
    if (!s_classic) {
        buildColorDock(mw);   // antes da barra: o botão de cor abre este painel
        buildTopBar(mw);
        buildToolNav(mw);
        buildToolsFlyout(mw);
        // redesenho: o estúdio (coluna, cápsulas, camadas e páginas) substitui o
        // dock do polegar, as 3 cores e a cápsula da tela cheia
        if (NANQUIM_ESTUDIO) buildStudio(mw);
        buildFocusWidgets(mw);
        buildSelectionBar(mw);
        buildBalloonBar(mw);
        buildFrameBar(mw);
        if (QAction *canvasOnly = act(mw, "view_show_canvas_only")) {
            QPointer<KisMainWindow> guard(mw);
            // quatro dedos ou botão de foco: guarda as barras atuais e traz a barra
            // unificada do modo foco deslizando pela borda (ou devolve ao sair)
            QObject::connect(canvasOnly, &QAction::toggled, mw, [guard](bool on) {
                if (!guard || !guard->property("nanquimOnCanvas").toBool()) return;
                setCanvasDim(guard, on);
                if (!NANQUIM_ESTUDIO) {
                    if (on) {
                        if (QDockWidget *dw = hostedDock(guard)) closePanel(guard, dw, false);
                        setBrushPanelVisible(guard, false);
                        if (QFrame *flyout = guard->findChild<QFrame*>(FLYOUT_ID)) flyout->hide();
                        if (QFrame *strip = guard->findChild<QFrame*>(FILMSTRIP_ID)) strip->hide();
                    }
                    setKritaChromeHidden(guard, on);
                    animateChrome(guard, on);
                    showFocusBarAnimated(guard, on, true);
                    for (int ms : {120, 400}) {   // acompanha os ajustes de janela do Krita
                        QTimer::singleShot(ms, guard, [guard, on]() {
                            if (!guard || !guard->property("nanquimOnCanvas").toBool()) return;
                            if (canvasOnlyActive(guard) == on) {
                                setKritaChromeHidden(guard, on);
                                placeFocusWidgets(guard);
                                if (on) {
                                    refreshFocusBarInfo(guard);
                                    if (QFrame *host = guard->findChild<QFrame*>(PANEL_HOST_ID)) {
                                        if (host->isVisible()) placePanelHost(guard);
                                    }
                                }
                            }
                        });
                    }
                    return;
                }
                for (int ms : {0, 120, 400}) {   // o Krita reorganiza a janela em etapas
                    QTimer::singleShot(ms, guard, [guard, on]() {
                        if (!guard || !guard->property("nanquimOnCanvas").toBool()) return;
                        if (!NANQUIM_ESTUDIO) return;
                        hideKritaChrome(guard);
                        setStudioVisible(guard, !on);
                    });
                }
                // No estúdio, "só a página" não deixa botão nenhum na tela: sem este aviso,
                // quem entra sem querer (um toque a mais, um gesto no meio de um travamento)
                // fica sem saber como voltar.
                if (on && NANQUIM_ESTUDIO) {
                    showToast(guard, i18n("Só a página. Toque com quatro dedos para mostrar a interface de novo."));
                }
            });
        }
        // pílula de salvamento: "Salvando…" ao pedir para salvar
        for (const char *name : {"file_save", "file_save_as"}) {
            if (QAction *save = act(mw, name)) {
                QPointer<KisMainWindow> guard(mw);
                QObject::connect(save, &QAction::triggered, mw, [guard]() {
                    if (!guard || !guard->activeView() || !guard->activeView()->document()) return;
                    const QString path = guard->activeView()->document()->path();
                    // medidor: quanto tempo leva salvar a página (ver "Ver medições")
                    guard->activeView()->document()->setProperty("nqSaveStartMs", QDateTime::currentMSecsSinceEpoch());
                    showSaveState(guard, 0, i18n("Salvando…"),
                                  path.isEmpty() ? i18n("Página nova") : QFileInfo(path).completeBaseName());
                });
            }
        }
        installPanelBehavior(mw);
        installStabilizerPerBrush(mw);
        qApp->installEventFilter(new WheelCloser(mw));
        trackRecentBrushes(mw);
    } else {
        buildBrushDock(mw);
    }
    // a janela de pincéis existe nos dois modos (no Clássico, abre pelo "+ Pincéis" da coluna)
    buildBrushPanel(mw);
    buildTextPanel(mw);
    buildLineBar(mw);
    buildLineEraserBar(mw);
    buildLiveLayers(mw, {
        lineLayerKind(),
        model3dKind(),
        scene3dKind(),
        liveKind<NanquimToneLive>(i18n("Mexer na retícula"), i18n("Mudar o padrão, a densidade, a LPI, o ângulo e a cor destes pontos")),
        liveKind<NanquimLinesLive>(i18n("Mexer nas linhas"), i18n("Mudar o tipo, a quantidade, a espessura, o centro e a cor destas linhas")),
        liveKind<NanquimOutlineLive>(i18n("Mexer no contorno"), i18n("Mudar a espessura, o lado e a cor do contorno desta camada")),
        liveKind<NanquimExtractLive>(i18n("Mexer na linha extraída"), i18n("Mudar a grossura, o detalhe, as sombras e a cor do traço")),
        sfxKind(),
        blueDraftKind(),
    });
    if (s_classic) { // no Tablet, installPanelBehavior cuida
        qApp->installEventFilter(new BrushPanelCloser(mw));
        qApp->installEventFilter(new NanquimSlider::SliderTouchFilter(mw)); // o controle vai para onde a caneta tocou
    }
    installGallery(mw);
    buildNanquimMenu(mw);
    qApp->installEventFilter(new PopupAnimator(mw));
    // antes do MessageStyler: o último filtro instalado roda primeiro, e o encaixe na
    // tela tem de medir a janela já com o estilo aplicado
    qApp->installEventFilter(new NanquimWindowFit::Fitter(mw));
    qApp->installEventFilter(new MessageStyler(mw));
    // os menus das barras ficaram prontos antes do filtro e não passariam mais por ele
    for (QMenu *menu : mw->findChildren<QMenu*>()) {
        if (menu->testAttribute(Qt::WA_WState_Polished)) MessageStyler::dressMenu(menu);
    }
#ifdef Q_OS_ANDROID
    // perguntas e avisos desenhados pelo Qt, com o estilo do Nanquim; os seletores
    // de arquivo continuam os do Android (o KoFileDialog libera só para eles)
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
    // o carregador Java do Qt liga QT_USE_ANDROID_NATIVE_DIALOGS=1, e é essa
    // variável que o tema do Android consulta antes de cada QMessageBox
    qputenv("QT_USE_ANDROID_NATIVE_DIALOGS", "0");
#endif
    applyNanquimTheme(mw);

    // a cada desenho aberto: aviso de memória (páginas enormes) e "página salva"
    QPointer<KisMainWindow> mwGuard(mw);
    QObject::connect(KisPart::instance(), &KisPart::sigViewAdded, mw, [mwGuard](KisView *view) {
        if (!mwGuard || !view) return;
        QPointer<KisView> viewGuard(view);
        QTimer::singleShot(1500, mwGuard, [mwGuard, viewGuard]() {
            if (mwGuard && viewGuard && mwGuard->activeView() == viewGuard) showMemoryWarning(mwGuard, viewGuard);
        });
        KisDocument *doc = view->document();
        if (!doc || doc->property("nanquimToast").toBool()) return;
        doc->setProperty("nanquimToast", true);
        QObject::connect(doc, &KisDocument::sigSavingFinished, mwGuard, [mwGuard](const QString &path) {
            if (!mwGuard || path.contains(QLatin1String("autosave")) || path.contains(QLatin1String("krita-backup"))) return;
            if (path.contains(QLatin1String("/export/"))) return;   // cópia da exportação, não a página
            const QString name = QFileInfo(path).completeBaseName();
            if (mwGuard->activeView() && mwGuard->activeView()->document()) {
                KisDocument *d = mwGuard->activeView()->document();
                const qint64 start = d->property("nqSaveStartMs").toLongLong();
                if (start > 0) {
                    d->setProperty("nqSaveStartMs", QVariant());
                    nqLogTiming(QStringLiteral("Salvar: %1").arg(name), QDateTime::currentMSecsSinceEpoch() - start);
                }
            }
            showSaveState(mwGuard, 1, i18n("Salvo"), name);
        });
        // falha no salvamento em segundo plano (o salvar normal do Krita)
        QObject::connect(doc, &KisDocument::sigCompleteBackgroundSaving, mwGuard,
                         [mwGuard](const KritaUtils::ExportFileJob &job, KisImportExportErrorCode status,
                                   const QString &errorMessage, const QString &) {
            if (!mwGuard || (job.flags & KritaUtils::SaveInAutosaveMode)) return;
            if (status.isOk() || status.isCancelled()) return;
            QString why = errorMessage.isEmpty() ? status.errorMessage() : errorMessage;
            why = why.section(QLatin1Char('\n'), 0, 0).trimmed();
            if (why.isEmpty()) why = i18n("veja se há espaço livre no tablet");
            showSaveState(mwGuard, 2, i18n("Não salvou"), why);
        });
    });

#ifdef Q_OS_ANDROID
    // pendência 4: o dedo não desenha por padrão (só move, gira e dá zoom).
    // Vale uma vez; quem ligar o dedo depois em Configurações continua com ele.
    {
        KConfigGroup c = KSharedConfig::openConfig()->group("Nanquim");
        if (!c.readEntry("penOnlyDefaultV1", false)) {
            KisConfig cfg(false);
            if (cfg.touchPainting() == KisConfig::TOUCH_PAINTING_AUTO) {
                cfg.setTouchPainting(KisConfig::TOUCH_PAINTING_DISABLED);
            }
            c.writeEntry("penOnlyDefaultV1", true);
        }
    }
#endif

    // paleta do redesenho: quem tinha o cinza-azulado antigo em volta da página
    // (gravado pela tela cheia) passa para o grafite novo. Uma vez só.
    {
        KConfigGroup c = KSharedConfig::openConfig()->group("Nanquim");
        if (!c.readEntry("paletteVerdeteV1", false)) {
            KisConfig cfg(false);
            if (cfg.canvasBorderColor() == QColor(43, 43, 49)) cfg.setCanvasBorderColor(QColor(36, 35, 31));
            c.writeEntry("paletteVerdeteV1", true);
        }
    }
#ifdef Q_OS_ANDROID
    // Menus do Krita em português do Brasil: com o tablet em pt-BR o Krita às
    // vezes cai no pt (Portugal). Grava a escolha de idioma do próprio Krita
    // (o mesmo arquivo do "Mudar idioma do aplicativo"); vale a partir da
    // próxima abertura. Uma vez só, e não mexe se a pessoa já escolheu outro.
    {
        KConfigGroup c = KSharedConfig::openConfig()->group("Nanquim");
        if (!c.readEntry("idiomaPtBrV1", false)) {
            c.writeEntry("idiomaPtBrV1", true);
            QString tag;
            QAndroidJniObject loc = QAndroidJniObject::callStaticObjectMethod(
                "java/util/Locale", "getDefault", "()Ljava/util/Locale;");
            if (loc.isValid()) {
                QAndroidJniObject t = loc.callObjectMethod("toLanguageTag", "()Ljava/lang/String;");
                if (t.isValid()) tag = t.toString();
            }
            if (tag.startsWith(QLatin1String("pt-BR")) || tag == QLatin1String("pt")) {
                const QDir cfgDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation));
                QSettings lang(cfgDir.absoluteFilePath(QStringLiteral("klanguageoverridesrc")), QSettings::IniFormat);
                lang.beginGroup(QStringLiteral("Language"));
                if (lang.value(qAppName()).toString().isEmpty()) {
                    lang.setValue(qAppName(), QStringLiteral("pt_BR"));
                }
                lang.endGroup();
                lang.sync();
            }
        }
    }
#endif
    // em volta da página: a cor da mesa do tema (preto por padrão) e a
    // textura de pontos, posta em cada página que abre
    applyDeskColor(nullptr);
    {
        QPointer<KisMainWindow> deskGuard(mw);
        QObject::connect(mw, &KisMainWindow::activeViewChanged, mw, [deskGuard]() {
            QTimer::singleShot(0, deskGuard, [deskGuard]() { syncDeskDecoration(deskGuard); });
        });
    }

    // camadas com miniaturas maiores (uma vez; o tamanho vale ao abrir de novo)
    {
        KConfigGroup c = KSharedConfig::openConfig()->group("Nanquim");
        if (!c.readEntry("layerThumbsV1", false)) {
            KisConfig cfg(false);
            if (cfg.layerThumbnailSize() <= 20) cfg.setLayerThumbnailSize(36);
            c.writeEntry("layerThumbsV1", true);
        }
    }

    // depois que tudo carregou: etiqueta de pincéis (uma vez) e boas-vindas (primeira abertura)
    // monitor silencioso de RAM (a cada 25 s enquanto desenha): avisa antes de
    // encostar no limite que faz o Android fechar o aplicativo
    {
        QPointer<KisMainWindow> ramGuard(mw);
        QTimer *ramTimer = new QTimer(mw);
        ramTimer->setInterval(25000);
        auto lastWarn = std::make_shared<QElapsedTimer>();
        QObject::connect(ramTimer, &QTimer::timeout, mw, [ramGuard, lastWarn]() {
            if (!ramGuard || !ramGuard->property("nanquimOnCanvas").toBool()) return;
            KisView *v = ramGuard->activeView();
            if (!v || !v->image() || !v->document() || v->document()->isSaving()) return;
            const KisMemoryStatisticsServer::Statistics st =
                KisMemoryStatisticsServer::instance()->fetchMemoryStatistics(v->image());
            const qint64 warnThreshold = qMin(
                qint64(1850) * 1024 * 1024,
                st.tilesHardLimit > 0 ? qint64(st.tilesHardLimit * 0.90) : qint64(1850) * 1024 * 1024);
            if (st.realMemorySize >= warnThreshold) {
                if (!lastWarn->isValid() || lastWarn->elapsed() >= 300000) {
                    lastWarn->restart();
                    const double gb = st.realMemorySize / (1024.0 * 1024.0 * 1024.0);
                    showToast(ramGuard, i18n("Memória alta (%1 GiB) · abra … → Memória (RAM) para liberar",
                                             QString::number(gb, 'f', 1)));
                }
            }
        });
        ramTimer->start();
    }

    QPointer<KisMainWindow> guard(mw);
    QTimer::singleShot(2500, mw, [guard]() {
        if (!guard) return;
        setupNanquimBrushes(guard);
        seedNanquimFavorites(guard);
        if (!KSharedConfig::openConfig()->group("Nanquim").readEntry("welcomeShownV1", false)) {
            showWelcome(guard, false);
        }
    });
    KisUsageLogger::log(QStringLiteral("[Nanquim] interface instalada (modo %1)")
                        .arg(s_classic ? QStringLiteral("Clássico") : QStringLiteral("Tablet")));
}

bool NanquimTabletUi::toggleWheel(QWidget *canvasWidget, const QPoint &pos)
{
    if (!canvasWidget) return false;
    KisMainWindow *mw = qobject_cast<KisMainWindow*>(canvasWidget->window());
    if (!mw) return false;
    return openWheel(mw, canvasWidget->mapTo(mw, pos));
}

void NanquimTabletUi::applyLayout(KisMainWindow *mw, bool canvasMode)
{
    const bool hasGallery = mw->findChild<QWidget*>(GALLERY_ID) != nullptr;
    QToolBar *top = mw->findChild<QToolBar*>(TOP_ID);
    QToolBar *nav = mw->findChild<QToolBar*>(NAV_ID);
    if (!hasGallery && !top) {
        return;   // install() não rodou: deixa o Krita como está
    }

    static int s_lastMode = -1;
    const int mode = canvasMode ? 1 : 0;
    const bool screenChanged = s_lastMode != -1 && s_lastMode != mode;
    s_lastMode = mode;

    const bool hasDrawing = mw->activeView() != nullptr;
    updateSafeTop(mw);
    if (QWidget *back = mw->findChild<QWidget*>(QStringLiteral("nanquimBackToDrawing"))) {
        back->setVisible(hasDrawing);
    }

    if (s_classic) {
        // sem a barra de menus não haveria como voltar ao modo Tablet
        mw->menuBar()->setVisible(true);
        if (!canvasMode) {
            if (QFrame *brushPanel = mw->findChild<QFrame*>(BRUSH_PANEL_ID)) brushPanel->hide();
        }
        KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
        if (canvasMode) {
            // O Krita restaura por cima o estado salvo no modo Tablet (tudo escondido).
            // Por isso o arranjo é aplicado depois que a troca de tela termina, e de
            // novo sempre que a tela de desenho aparece sem nenhum painel principal.
            QPointer<KisMainWindow> guard(mw);
            QTimer::singleShot(150, mw, [guard]() {
                if (!guard) return;
                KConfigGroup c = KSharedConfig::openConfig()->group("Nanquim");
                bool anyVisible = false;
                for (const QString &id : {TOOLBOX_ID, QStringLiteral("KisLayerBox"),
                                          QStringLiteral("ColorSelectorNg"), QStringLiteral("sharedtooldocker")}) {
                    if (QDockWidget *dw = guard->dockWidget(id)) anyVisible |= dw->isVisible();
                }
                bool anyBar = false;
                Q_FOREACH (KisToolBar *tb, guard->toolBars()) anyBar |= tb->isVisible();
                if (!c.readEntry("classicArrangedV4", false) || !anyVisible || !anyBar) {
                    arrangeClassic(guard);
                    c.writeEntry("classicArrangedV4", true);
                } else {
                    styleClassicDocks(guard);
                }
            });
        }
        if (screenChanged) {
            flushLayouts();
            animateScreenIn(mw);
        }
        return;
    }
    if (!top || !nav) {
        return;
    }

    // menus e barras padrão do Krita somem; o Nanquim tem as suas
    mw->menuBar()->setVisible(false);
    Q_FOREACH (KisToolBar *tb, mw->toolBars()) {
        tb->setVisible(false);
    }

    // na galeria, o cabeçalho dela faz o papel da barra do topo; na tela de
    // desenho, o estúdio (as peças flutuantes) substitui a barra
    top->setVisible(canvasMode ? !NANQUIM_ESTUDIO : !hasGallery);
    mw->setProperty("nanquimOnCanvas", canvasMode);
    syncSubViewVisibility(mw);
    syncLiveLayers(mw);
    syncActionRulerVisibility(mw);
    Q_FOREACH (QWidget *w, top->findChildren<QWidget*>()) {
        if (w->property(WELCOME_ONLY).toBool()) {
            // o botão fica dentro de uma QWidgetAction da barra: mostra a ação
            Q_FOREACH (QAction *a, top->actions()) {
                if (top->widgetForAction(a) == w) {
                    a->setVisible(!canvasMode && hasDrawing);
                }
            }
        } else if (w->property(NEEDS_CANVAS).toBool()) {
            Q_FOREACH (QAction *a, top->actions()) {
                if (top->widgetForAction(a) == w) {
                    a->setVisible(canvasMode);
                }
            }
        }
    }
    if (QAction *paintops = mw->actionCollection()->action(QStringLiteral("paintops"))) {
        paintops->setVisible(canvasMode);
    }
    if (!canvasMode) {
        if (QLabel *title = top->findChild<QLabel*>(QStringLiteral("nanquimTitle"))) {
            title->setText(i18n("Galeria"));
        }
        if (QLabel *info = top->findChild<QLabel*>(QStringLiteral("nanquimInfo"))) {
            info->setText(hasDrawing ? i18n("Seu desenho continua aberto") : QString());
        }
    }
    if (QWidget *dot = top->findChild<QWidget*>(QStringLiteral("nanquimSaveDot"))) {
        dot->setVisible(canvasMode);
    }

    if (!canvasMode) {
        if (QWidget *wheel = mw->findChild<QWidget*>(QStringLiteral("nanquimWheel"))) wheel->hide();
        // painel solto volta para a janela antes de o Krita salvar o arranjo
        if (QDockWidget *hosted = hostedDock(mw)) {
            closePanel(mw, hosted, false);
        }
        if (QFrame *flyout = mw->findChild<QFrame*>(FLYOUT_ID)) {
            flyout->hide();
        }
        if (QFrame *brushPanel = mw->findChild<QFrame*>(BRUSH_PANEL_ID)) {
            brushPanel->hide();
        }
        if (QWidget *hud = mw->findChild<QWidget*>(QStringLiteral("nanquimBrushHud"))) {
            hud->hide();
        }
        if (QWidget *strip = mw->findChild<QWidget*>(FILMSTRIP_ID)) {
            strip->hide();
        }
    }
    if (!canvasMode) {
        s_focusMode = false;
        setKritaChromeHidden(mw, NANQUIM_ESTUDIO);
        showFocusBarAnimated(mw, false, false);
    }
    updateContextBars(mw, false);
    updateTextPanel(mw, false);
    setThumbDockVisible(mw, canvasMode);
    // a barra lateral antiga fica guardada (o estúdio tem a coluna dele)
    nav->setVisible(canvasMode && !NANQUIM_ESTUDIO);
    if (QToolButton *tab = mw->findChild<QToolButton*>(QStringLiteral("nanquimExpandTab"))) tab->hide();
    if (canvasMode) {
        hideKritaChrome(mw);
        QPointer<KisMainWindow> chromeGuard(mw);
        QTimer::singleShot(150, mw, [chromeGuard]() {
            if (chromeGuard && chromeGuard->property("nanquimOnCanvas").toBool()) {
                hideKritaChrome(chromeGuard);
            }
        });
    }
    if (canvasMode && screenChanged && canvasOnlyActive(mw)) {
        // "só a página" ficou ligado de outra vez: ao voltar para o desenho, as
        // peças voltam também (senão não haveria botão nenhum na tela)
        if (QAction *a = act(mw, "view_show_canvas_only")) a->setChecked(false);
    }
    // build 79: esta chamada vem de dentro do carregamento da página, quando a
    // vista ainda não está pronta (a build 78 caía aqui). As peças esperam o
    // Krita terminar, e o estado é lido na hora de mostrar.
    if (NANQUIM_ESTUDIO) {
        QPointer<KisMainWindow> guard(mw);
        QTimer::singleShot(250, mw, [guard, canvasMode]() {
            if (!guard) return;
            if (guard->property("nanquimOnCanvas").toBool() != canvasMode) return;   // a tela já mudou
            setStudioVisible(guard, canvasMode && !canvasOnlyActive(guard));
        });
    }

    if (canvasMode && s_focusMode) applyFocusVisibility(mw);

    // A primeira tela de desenho da sessão começa limpa (a barra da esquerda
    // substitui a caixa de ferramentas do Krita). Painel fechado não se redesenha.
    if (canvasMode && !s_canvasCleaned) {
        styleClassicDocks(mw);   // painéis do Krita com a cara do Nanquim também no modo Tablet
        s_canvasCleaned = true;
        Q_FOREACH (QDockWidget *dw, mw->dockWidgets()) {
            dw->hide();
        }
        QPointer<KisMainWindow> warmGuard(mw);
        QTimer::singleShot(450, mw, [warmGuard]() {
            if (warmGuard && warmGuard->property("nanquimOnCanvas").toBool()) {
                warmUpPopups(warmGuard);
            }
        });
    }

    if (screenChanged) {
        flushLayouts();
        animateScreenIn(mw);
    }
}
