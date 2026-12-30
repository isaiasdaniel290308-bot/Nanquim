/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Camada 3D: o modelo do Estúdio 3D dentro da página, com a mesma cara que tem no
// estúdio, e que continua um modelo. A imagem fica numa camada comum; a pose, a câmera
// e a luz ficam numa anotação do arquivo .kra, ligadas à camada pelo identificador dela.
// Uma janelinha ao lado do desenho mexe no modelo, e a camada se refaz ao soltar.
// ---------------------------------------------------------------------------
using Model3dPieces = QVector<NanquimModel3d::Model3dViewport::Piece>;
const char MODEL3D_NOTE[] = "nanquim-modelo-3d";
const char SCENE3D_NOTE[] = "nanquim-cenario-3d";

// Meus modelos: os .glb que o usuário abriu ficam guardados aqui, para voltar com um toque
QString nanquimModelsDir()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/meus-modelos-3d");
    QDir().mkpath(dir);
    return dir;
}

QStringList nanquimSavedModels()
{
    QDir d(nanquimModelsDir());
    QStringList files = d.entryList({QStringLiteral("*.glb")}, QDir::Files, QDir::Name);
    for (QString &f : files) f = d.filePath(f);
    return files;
}

// Onde o modelo entra: a seleção, se houver uma de bom tamanho; senão a página toda
QRect nanquimStampRect(KisViewManager *vm, KisImageSP image, KisSelectionSP *selection = nullptr)
{
    KisSelectionSP sel = vm->selection();
    if (!sel) sel = image->globalSelection();
    if (sel) {
        const QRect sr = sel->selectedExactRect().intersected(image->bounds());
        if (sr.width() >= 16 && sr.height() >= 16) {
            if (selection) *selection = sel;
            return sr;
        }
    }
    return image->bounds();
}

// ---- o que a página guarda de cada camada 3D: uma anotação para os modelos, outra para os cenários
QJsonObject model3dNotes(KisImageSP image, const char *which = MODEL3D_NOTE)
{
    KisAnnotationSP note = image ? image->annotation(QLatin1String(which)) : KisAnnotationSP();
    return note ? QJsonDocument::fromJson(note->annotation()).object() : QJsonObject();
}

QJsonObject model3dState(KisImageSP image, KisNodeSP node, const char *which = MODEL3D_NOTE)
{
    return node ? model3dNotes(image, which).value(node->uuid().toString()).toObject() : QJsonObject();
}

void writeModel3dState(KisImageSP image, const QString &id, const QJsonObject &state, const char *which = MODEL3D_NOTE)
{
    QJsonObject all = model3dNotes(image, which);
    all[id] = state;
    image->addAnnotation(KisAnnotationSP(new KisAnnotation(QLatin1String(which), i18n("Modelos 3D desta página"),
                                                           QJsonDocument(all).toJson(QJsonDocument::Compact))));
}

bool isLayer3d(KisImageSP image, KisNodeSP node)
{
    return !model3dState(image, node).isEmpty() || !model3dState(image, node, SCENE3D_NOTE).isEmpty();
}

// A câmera, a pose e a luz de agora, mais o arquivo do modelo, o lugar na página e a camada da
// grade que anda junto com ele (gridId vazio: sem grade)
QJsonObject model3dScene(const NanquimModel3d::Model3dViewport *vp, const QRect &area, const QSize &page, const QString &gridId)
{
    QJsonObject o = vp->sceneToJson();
    const QFileInfo file(vp->modelPath);
    o[QStringLiteral("modelo")] = file.fileName();
    o[QStringLiteral("meu")] = NanquimModel3d::resolveBundledModelPath(file.fileName()) != vp->modelPath;
    o[QStringLiteral("titulo")] = vp->model.title;
    if (!gridId.isEmpty()) o[QStringLiteral("grade")] = gridId;
    o[QStringLiteral("area")] = QJsonArray{area.x(), area.y(), area.width(), area.height()};
    o[QStringLiteral("pagina")] = QJsonArray{page.width(), page.height()};
    return o;
}

QString model3dFile(const QJsonObject &state)
{
    const QString name = QFileInfo(state.value(QStringLiteral("modelo")).toString()).fileName();
    if (name.isEmpty()) return QString();
    const QString mine = QDir(nanquimModelsDir()).filePath(name);
    if (state.value(QStringLiteral("meu")).toBool() && QFile::exists(mine)) return mine;
    return NanquimModel3d::resolveBundledModelPath(name);
}

// Abre o modelo guardado na camada. Falso quando o .glb não está neste aparelho.
bool loadModel3dState(KisMainWindow *mw, NanquimModel3d::Model3dViewport *vp, const QJsonObject &state)
{
    const QString file = model3dFile(state);
    if (file.isEmpty() || (vp->modelPath != file && !vp->loadModel(file, state.value(QStringLiteral("titulo")).toString()))) {
        showToast(mw, i18n("O modelo “%1” não está neste aparelho. Abra o arquivo .glb dele no Estúdio 3D e tente de novo.",
                           QFileInfo(state.value(QStringLiteral("modelo")).toString()).completeBaseName()));
        return false;
    }
    vp->sceneFromJson(state);
    return true;
}

// Lugar da camada na página de agora, sem o quanto ela foi movida depois
QRect model3dArea(const QJsonObject &state, const QSize &page)
{
    const QJsonArray a = state.value(QStringLiteral("area")).toArray(), p = state.value(QStringLiteral("pagina")).toArray();
    if (a.size() < 4 || p.size() < 2 || p[0].toInt() < 1 || p[1].toInt() < 1) return QRect(QPoint(0, 0), page);
    QRectF r(a[0].toInt(), a[1].toInt(), qMax(1, a[2].toInt()), qMax(1, a[3].toInt()));
    // a página foi ampliada ou reduzida (mesma proporção): o modelo vai junto; cortada, não
    const qreal kx = page.width() / p[0].toDouble(), ky = page.height() / p[1].toDouble();
    if (qAbs(kx / ky - 1.0) < 0.005) r = QRectF(r.x() * kx, r.y() * ky, r.width() * kx, r.height() * ky);
    return r.toRect();
}

// Escreve só os blocos de 64 px que têm alguma coisa: a camada pesa o corpo, não a página
QRect writeModel3dPieces(KisPaintDeviceSP dev, const Model3dPieces &pieces, const QPoint &corner)
{
    const int side = 64;
    const auto within = [side](int v) { return ((v % side) + side) % side; };
    QRect touched;
    for (const auto &piece : pieces) {
        const QPoint at = corner + piece.at;
        const QImage &img = piece.image;
        for (int y = 0; y < img.height();) {
            const int h = qMin(side - within(at.y() + y - dev->y()), img.height() - y);
            for (int x = 0; x < img.width();) {
                const int w = qMin(side - within(at.x() + x - dev->x()), img.width() - x);
                bool any = false;
                for (int j = 0; j < h && !any; ++j) {
                    const QRgb *row = reinterpret_cast<const QRgb*>(img.constScanLine(y + j)) + x;
                    any = std::any_of(row, row + w, [](QRgb c) { return qAlpha(c) != 0; });
                }
                if (any) {
                    const QRect block(at + QPoint(x, y), QSize(w, h));
                    dev->convertFromQImage(img.copy(x, y, w, h), nullptr, block.x(), block.y());
                    touched |= block;
                }
                x += w;
            }
            y += h;
        }
    }
    return touched;
}

// ---- a janelinha
class NanquimModel3dLive;
QPointer<NanquimModel3dLive> s_model3dLive;
void model3dStateRestored(KisImageSP image, const QString &id);
using Layer3dRestored = void (*)(KisImageSP, const QString &);

// Guarda o estado da camada no mesmo passo do desfazer que trocou a imagem dela. A anotação
// só é mexida na linha principal; o desfazer do Krita corre nas outras.
class NanquimModel3dStateCommand : public KUndo2Command
{
public:
    NanquimModel3dStateCommand(KisImageSP image, const QString &id, const QJsonObject &before, const QJsonObject &after,
                               const char *note = MODEL3D_NOTE, Layer3dRestored tell = model3dStateRestored)
        : m_image(image), m_id(id), m_before(before), m_after(after), m_note(note), m_tell(tell)
    {
    }
    void redo() override { put(m_after, m_again); m_again = true; }
    void undo() override { put(m_before, true); }

private:
    void put(const QJsonObject &state, bool restored) const
    {
        KisImageWSP weak = m_image;
        const QString id = m_id;
        const char *note = m_note;
        const Layer3dRestored tell = m_tell;
        QMetaObject::invokeMethod(qApp, [weak, id, state, restored, note, tell]() {
            KisImageSP image = weak.toStrongRef();
            if (!image) return;
            writeModel3dState(image, id, state, note);
            if (restored) tell(image, id);
        }, Qt::QueuedConnection);
    }
    KisImageWSP m_image;
    QString m_id;
    QJsonObject m_before, m_after;
    const char *m_note;
    Layer3dRestored m_tell;
    bool m_again = false;
};

KisNodeSP model3dGridLayer(KisImageSP image, const QJsonObject &state)
{
    const QUuid id(state.value(QStringLiteral("grade")).toString());
    KisNodeSP grid = id.isNull() ? KisNodeSP() : KisLayerUtils::findNodeByUuid(image->root(), id);
    return grid && grid->paintDevice() ? grid : KisNodeSP();
}

// Refaz a camada com o que está em vp, num passo só do desfazer e sem travar a tela. A grade de
// perspectiva vai junto quando a câmera mudou.
void updateModel3dLayer(KisImageSP image, KisNodeSP node, NanquimModel3d::Model3dViewport *vp, const QRect &area, const QJsonObject &after)
{
    const QJsonObject before = model3dState(image, node);
    KisProcessingApplicator ap(image, node, KisProcessingApplicator::NONE, KisImageSignalVector(), kundo2_i18n("Mexer no modelo 3D"));
    const auto rewrite = [&ap, area](KisNodeSP layer, const Model3dPieces &pieces) {
        KisPaintDeviceSP dev = layer ? layer->paintDevice() : KisPaintDeviceSP();
        if (!dev) return;
        ap.applyCommand(new KisCommandUtils::LambdaCommand([dev, layer, pieces, area]() mutable -> KUndo2Command* {
            const QRect old = dev->extent();
            KisTransaction change(dev);
            dev->clear();
            const QRect fresh = writeModel3dPieces(dev, pieces, area.topLeft() + QPoint(dev->x(), dev->y()));
            KUndo2Command *cmd = change.endAndTake();
            layer->setDirty(old | fresh);
            return cmd;
        }), KisStrokeJobData::SEQUENTIAL, KisStrokeJobData::EXCLUSIVE);
    };
    rewrite(node, vp->captureModel(area.size()));
    const QString camera = QStringLiteral("camera");
    KisNodeSP grid = model3dGridLayer(image, after);
    if (grid && before.value(camera) != after.value(camera)) rewrite(grid, vp->captureGrid(area.size()));
    ap.applyCommand(new NanquimModel3dStateCommand(image, node->uuid().toString(), before, after));
    ap.end();
}

// Papel ou pintura cheia: o modelo por baixo sumiria
bool coversModel3d(KisNodeSP node, const QRect &area)
{
    KisPaintDeviceSP dev = node && node->visible() && node->opacity() > 200 ? node->projection() : KisPaintDeviceSP();
    if (!dev) return false;
    int solid = 0;
    for (int i = 0; i < 25; ++i) {
        QColor c(Qt::transparent);
        dev->pixel(area.x() + area.width() * (2 * (i % 5) + 1) / 10, area.y() + area.height() * (2 * (i / 5) + 1) / 10, &c);
        if (c.alpha() > 240) ++solid;
    }
    return solid >= 20;
}

// Só o que foi desenhado por cima do modelo, para ver no estúdio enquanto mexe nele
QImage inkAboveModel3d(KisNodeSP layer, const QRect &area)
{
    QImage out;
    for (KisNodeSP n = layer->nextSibling(); n; n = n->nextSibling()) {
        if (!n->visible() || !n->inherits("KisLayer") || !n->projection()) continue;
        const QImage part = n->projection()->createThumbnailUncached(1400, 1400, area, 3);
        if (out.isNull()) {
            out = QImage(part.size(), QImage::Format_ARGB32_Premultiplied);
            out.fill(Qt::transparent);
        }
        QPainter g(&out);
        g.setOpacity(n->opacity() / 255.0);
        g.drawImage(0, 0, part);
    }
    return out;
}

// A grade fica embaixo do corpo, numa camada só dela, para poder ser escondida
KisPaintLayerSP newModel3dGrid(KisImageSP image)
{
    return new KisPaintLayer(image, i18n("Rascunho — Grade de perspectiva"), OPACITY_OPAQUE_U8);
}

KisNodeSP addModel3dGrid(KisNodeCommandsAdapter &adapter, KisImageSP image, KisNodeSP parent, KisNodeSP below,
                         const NanquimModel3d::Model3dViewport *vp, const QRect &area)
{
    KisPaintLayerSP grid = newModel3dGrid(image);
    writeModel3dPieces(grid->paintDevice(), vp->captureGrid(area.size()), area.topLeft());
    adapter.addNode(grid, parent, below, QUIET_ADD);
    return grid;
}

// Uma camada 3D pronta para entrar na página, com a grade dela (ou sem)
struct Layer3d {
    KisPaintLayerSP layer, grid;
    const char *note = MODEL3D_NOTE;
    KUndo2MagicString step;
    QRect area;
    KisSelectionSP selection;
    std::function<QJsonObject(const QString &gridId)> state;
};

// Fica por baixo do traço em que a pessoa está, para desenhar em cima; sobre o papel, ganha uma
// camada de traço nova.
void placeLayer3d(KisViewManager *vm, KisImageSP image, const Layer3d &what)
{
    const QRect area = what.area;
    const auto inkable = [&](KisNodeSP n) {
        return n && n->inherits("KisPaintLayer") && !n->userLocked() && n->visible() && !coversModel3d(n, area) && !isLayer3d(image, n);
    };
    KisNodeSP active = vm->activeNode();
    while (active && !active->inherits("KisLayer")) active = active->parent(); // máscara: a camada dela
    if (active && !active->parent()) active = KisNodeSP();
    const KisNodeSP parent = active ? active->parent() : KisNodeSP(image->root());
    const bool drawing = inkable(active);
    KisNodeSP below = drawing ? active->prevSibling() : (active ? active : parent->lastChild());
    // com o fundo escolhido e o papel por cima dele, entra acima do papel
    for (KisNodeSP n = below && !drawing ? below->nextSibling() : KisNodeSP(); n; n = n->nextSibling()) {
        if (n->inherits("KisLayer") && coversModel3d(n, area)) below = n;
    }

    KisNodeCommandsAdapter adapter(vm);
    adapter.beginMacro(what.step);
    if (what.grid) {
        adapter.addNode(what.grid, parent, below, QUIET_ADD);
        below = what.grid;
    }
    KisPaintLayerSP layer = what.layer;
    layer->setUserLocked(true); // o traço vai na camada de cima; daqui só a janelinha mexe
    writeModel3dState(image, layer->uuid().toString(), what.state(what.grid ? what.grid->uuid().toString() : QString()), what.note);
    adapter.addNode(layer, parent, below, QUIET_ADD);
    if (KisSelectionSP sel = what.selection) {
        bool whole = true; // seleção retangular já é a moldura; as outras viram máscara
        KisSequentialConstIterator it(sel->pixelSelection(), area);
        while (whole && it.nextPixel()) whole = *it.rawDataConst() > 250;
        if (!whole) {
            KisTransparencyMaskSP mask = new KisTransparencyMask(image, i18n("Recorte da seleção"));
            mask->initSelection(sel, layer);
            adapter.addNode(mask, layer, KisNodeSP(), QUIET_ADD);
        }
    }
    KisNodeSP ink = drawing ? active : layer->nextSibling();
    if (!drawing && !inkable(ink)) {
        ink = new KisPaintLayer(image, i18n("Traço"), OPACITY_OPAQUE_U8);
        adapter.addNode(ink, parent, KisNodeSP(layer)); // camada nova já entra escolhida
    } else if (vm->nodeManager()) {
        vm->nodeManager()->slotNonUiActivatedNode(ink);
    }
    adapter.endMacro();
}

// Põe o modelo na página como está no estúdio. Devolve a camada 3D.
KisNodeSP placeModel3d(KisMainWindow *mw, NanquimModel3d::Model3dViewport *vp)
{
    KisView *view = mw->activeView();
    KisViewManager *vm = mw->viewManager();
    if (!view || !view->image() || !vm) return KisNodeSP();
    KisImageSP image = view->image();
    Layer3d what;
    what.area = nanquimStampRect(vm, image, &what.selection);
    const Model3dPieces pieces = vp->captureModel(what.area.size());
    if (pieces.isEmpty()) {
        showToast(mw, i18n("O modelo está fora da página, ou faltou memória de vídeo. Enquadre o corpo e tente de novo."));
        return KisNodeSP();
    }
    what.step = kundo2_i18n("Modelo 3D na página");
    what.layer = new KisPaintLayer(image, i18n("Modelo 3D — %1", vp->model.title), OPACITY_OPAQUE_U8);
    writeModel3dPieces(what.layer->paintDevice(), pieces, what.area.topLeft());
    if (vp->showGrid) {
        what.grid = newModel3dGrid(image);
        writeModel3dPieces(what.grid->paintDevice(), vp->captureGrid(what.area.size()), what.area.topLeft());
    }
    const QRect area = what.area;
    what.state = [vp, area, image](const QString &gridId) { return model3dScene(vp, area, image->size(), gridId); };
    placeLayer3d(vm, image, what);
    return what.layer;
}

class NanquimModel3dLive : public NanquimFloat
{
public:
    explicit NanquimModel3dLive(KisMainWindow *mw)
        : NanquimFloat(mw, QStringLiteral("nqModel3dLive"), i18n("Fechar; o modelo continua na página"))
    {
        m_resizable = true;
        NanquimModel3d::accentColor() = NanquimTheme::palette().accent;
        vp = new NanquimModel3d::Model3dViewport(m_body);
        vp->setMinimumSize(200, 150);
        vp->setFocusPolicy(Qt::NoFocus); // o teclado continua com o desenho
        vp->compact = true;
        m_lay->addWidget(vp, 1);

        QHBoxLayout *modes = new QHBoxLayout();
        modes->setSpacing(6);
        m_modes = new QButtonGroup(this);
        QPushButton *pull = nqChip(i18n("Puxar"), m_body, m_modes, 0);
        pull->setToolTip(i18n("Puxar mãos, pés, quadril, peito e cabeça"));
        QPushButton *turn = nqChip(i18n("Girar"), m_body, m_modes, 1);
        turn->setToolTip(i18n("Girar uma articulação de cada vez"));
        pull->setChecked(true);
        modes->addWidget(pull);
        modes->addWidget(turn);
        modes->addStretch(1);
        QPushButton *studio = nqButton(i18n("Abrir no Estúdio"), m_body);
        modes->addWidget(studio);
        m_lay->addLayout(modes);

        QHBoxLayout *lens = new QHBoxLayout();
        lens->setSpacing(8);
        lens->addWidget(nqLabel(i18n("Perspectiva"), "nqSmall", m_body));
        m_perspective = new QSlider(Qt::Horizontal, m_body);
        m_perspective->setRange(0, 100);
        m_perspective->setProperty("nanquimSliderUnit", QStringLiteral("%"));
        lens->addWidget(m_perspective, 1);
        lens->addSpacing(14); // o canto que muda o tamanho da janela
        m_lay->addLayout(lens);

        m_later.setSingleShot(true);
        QObject::connect(&m_later, &QTimer::timeout, this, [this]() { toPage(); });
        vp->onSettled = [this]() { syncSlider(); m_later.start(120); };
        QObject::connect(m_modes, &QButtonGroup::idClicked, this, [this](int id) { vp->poseMode = id; vp->update(); });
        QObject::connect(m_perspective, &QSlider::valueChanged, this, [this](int v) {
            vp->setPerspective(v / 100.0f);
            m_later.start(220);
        });
        QPointer<KisMainWindow> guard(mw);
        QObject::connect(studio, &QPushButton::clicked, this, [this, guard]() {
            if (m_later.isActive()) toPage();
            if (guard) showModel3dStudioSheet(guard);
        });
    }

    NanquimModel3d::Model3dViewport *vp = nullptr;

    KisImageSP image() const { return m_image.isValid() ? m_image.toStrongRef() : KisImageSP(); }
    bool shows(KisImageSP img) const { return img && image() == img; }
    QString id() const { return m_id; }
    KisNodeSP node() const
    {
        KisImageSP img = image();
        return img ? KisLayerUtils::findNodeByUuid(img->root(), QUuid(m_id)) : KisNodeSP();
    }

    bool open(KisImageSP img, KisNodeSP layer)
    {
        const QJsonObject state = model3dState(img, layer);
        if (state.isEmpty()) return false;
        m_later.stop();
        const bool first = m_id.isEmpty();
        m_image = img;
        m_id = layer->uuid().toString();
        const QRect area = model3dArea(state, img->size());
        vp->pageAspect = float(area.width()) / qMax(1, area.height());
        if (!loadModel3dState(m_mw, vp, state)) return false;
        m_title->setText(state.value(QStringLiteral("titulo")).toString());
        const bool jointed = vp->model.skinned && !vp->model.jointGroup.isEmpty();
        for (QAbstractButton *b : m_modes->buttons()) b->setVisible(jointed);
        if (!jointed) vp->poseMode = 0;
        m_shown = scene();
        if (first) {
            const int w = qBound(280, m_mw->width() / 5, 360);
            const int h = qBound(340, w * 4 / 3, qMax(340, m_mw->height() * 3 / 5));
            placeFirst(QSize(w, h));
        }
        syncSlider();
        vp->lookCloser();
        settle();
        return true;
    }

    // o desfazer trouxe outro estado para esta camada
    void restored(KisImageSP img, const QString &layerId)
    {
        if (img != image() || layerId != m_id || vp->busy()) return;
        m_later.stop();
        KisNodeSP layer = node();
        if (layer) open(img, layer);
    }

protected:
    void resized() override { vp->lookCloser(); }
    void closeMe() override
    {
        if (m_later.isActive()) toPage();
        hide();
        deleteLater(); // o modelo sai da memória; volta pelo botão da camada
        QPointer<KisMainWindow> guard(m_mw);
        s_model3dLive.clear();
        QTimer::singleShot(0, guard.data(), [guard]() { syncLiveLayers(guard); });
    }

private:
    QJsonObject scene() const
    {
        KisImageSP img = image();
        if (!img) return QJsonObject();
        const QJsonObject before = model3dNotes(img).value(m_id).toObject();
        return model3dScene(vp, model3dArea(before, img->size()), img->size(), before.value(QStringLiteral("grade")).toString());
    }

    // leva o que está na janelinha para a camada, se algo mudou
    void toPage()
    {
        if (vp->busy()) return; // o próximo soltar chama de novo
        KisImageSP img = image();
        KisNodeSP layer = node();
        if (!img || !layer) { // a camada foi apagada
            hide();
            return;
        }
        const QJsonObject now = scene();
        if (now == m_shown) return;
        vp->lookCloser();
        const QRect area = model3dArea(model3dState(img, layer), img->size());
        updateModel3dLayer(img, layer, vp, area, now);
        m_shown = now;
    }

    void syncSlider()
    {
        const QSignalBlocker block(m_perspective);
        m_perspective->setValue(qRound(vp->perspective() * 100.0f));
    }

    KisImageWSP m_image;
    QString m_id;
    QJsonObject m_shown; // o que a camada mostra agora
    QTimer m_later;
    QButtonGroup *m_modes = nullptr;
    QSlider *m_perspective = nullptr;
};

void model3dStateRestored(KisImageSP image, const QString &id)
{
    if (s_model3dLive) s_model3dLive->restored(image, id);
}

// Abre a janelinha do modelo desta camada (uma só por vez)
void openModel3dLive(KisMainWindow *mw, KisImageSP image, KisNodeSP layer)
{
    if (!s_model3dLive) s_model3dLive = new NanquimModel3dLive(mw);
    if (!s_model3dLive->open(image, layer)) {
        s_model3dLive->hide();
        s_model3dLive->deleteLater();
        s_model3dLive.clear();
    }
    syncLiveLayers(mw);
}

// A camada 3D que está em mãos: a da janelinha aberta ou a escolhida na lista de camadas
KisNodeSP currentModel3dLayer(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    if (!view || !view->image()) return KisNodeSP();
    if (s_model3dLive && s_model3dLive->shows(view->image())) {
        if (KisNodeSP open = s_model3dLive->node()) return open;
    }
    KisNodeSP active = mw->viewManager() ? mw->viewManager()->activeNode() : KisNodeSP();
    return model3dState(view->image(), active).isEmpty() ? KisNodeSP() : active;
}

// Para o botão embaixo da página e para mostrar a janelinha só na página dela
LiveLayerKind model3dKind()
{
    return LiveLayerKind{
        i18n("Mexer no modelo 3D"), i18n("Mudar a pose, a câmera e a perspectiva deste modelo"),
        [](KisMainWindow *mw, KisNodeSP node) {
            return !model3dState(mw->activeView()->image(), node).isEmpty()
                && !(s_model3dLive && s_model3dLive->isVisible() && s_model3dLive->id() == node->uuid().toString());
        },
        [](KisMainWindow *mw, KisNodeSP node) { openModel3dLive(mw, mw->activeView()->image(), node); },
        [](KisMainWindow *mw) {
            if (!s_model3dLive) return;
            const bool here = drawingOnScreen(mw) && s_model3dLive->shows(mw->activeView()->image()) && s_model3dLive->node();
            s_model3dLive->setVisible(here);
            if (!here) return;
            s_model3dLive->keepInside();
            s_model3dLive->raise();
        }};
}
