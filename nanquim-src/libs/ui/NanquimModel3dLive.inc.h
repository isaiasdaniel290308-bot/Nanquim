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

// ---- o que a página guarda de cada camada 3D
QJsonObject model3dNotes(KisImageSP image)
{
    KisAnnotationSP note = image ? image->annotation(QLatin1String(MODEL3D_NOTE)) : KisAnnotationSP();
    return note ? QJsonDocument::fromJson(note->annotation()).object() : QJsonObject();
}

QJsonObject model3dState(KisImageSP image, KisNodeSP node)
{
    return node ? model3dNotes(image).value(node->uuid().toString()).toObject() : QJsonObject();
}

void writeModel3dState(KisImageSP image, const QString &id, const QJsonObject &state)
{
    QJsonObject all = model3dNotes(image);
    all[id] = state;
    image->addAnnotation(KisAnnotationSP(new KisAnnotation(QLatin1String(MODEL3D_NOTE), i18n("Modelos 3D desta página"),
                                                           QJsonDocument(all).toJson(QJsonDocument::Compact))));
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

// Guarda o estado da camada no mesmo passo do desfazer que trocou a imagem dela. A anotação
// só é mexida na linha principal; o desfazer do Krita corre nas outras.
class NanquimModel3dStateCommand : public KUndo2Command
{
public:
    NanquimModel3dStateCommand(KisImageSP image, const QString &id, const QJsonObject &before, const QJsonObject &after)
        : m_image(image), m_id(id), m_before(before), m_after(after)
    {
    }
    void redo() override { put(m_after, m_again); m_again = true; }
    void undo() override { put(m_before, true); }

private:
    void put(const QJsonObject &state, bool restored) const
    {
        KisImageWSP weak = m_image;
        const QString id = m_id;
        QMetaObject::invokeMethod(qApp, [weak, id, state, restored]() {
            KisImageSP image = weak.toStrongRef();
            if (!image) return;
            writeModel3dState(image, id, state);
            if (restored) model3dStateRestored(image, id);
        }, Qt::QueuedConnection);
    }
    KisImageWSP m_image;
    QString m_id;
    QJsonObject m_before, m_after;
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

const KisImageLayerAddCommand::Flags MODEL3D_ADD = KisImageLayerAddCommand::Flags(KisImageLayerAddCommand::DoRedoUpdates)
    | KisImageLayerAddCommand::DoUndoUpdates | KisImageLayerAddCommand::DontActivateOnAddition;

// A grade fica embaixo do corpo, numa camada só dela, para poder ser escondida
KisNodeSP addModel3dGrid(KisNodeCommandsAdapter &adapter, KisImageSP image, KisNodeSP parent, KisNodeSP below,
                         const NanquimModel3d::Model3dViewport *vp, const QRect &area)
{
    KisPaintLayerSP grid = new KisPaintLayer(image, i18n("Rascunho — Grade de perspectiva"), OPACITY_OPAQUE_U8);
    writeModel3dPieces(grid->paintDevice(), vp->captureGrid(area.size()), area.topLeft());
    adapter.addNode(grid, parent, below, MODEL3D_ADD);
    return grid;
}

// Põe o modelo na página como está no estúdio. Fica por baixo do traço em que a pessoa está, para
// desenhar em cima dele; sobre o papel, ganha uma camada de traço nova. Devolve a camada 3D.
KisNodeSP placeModel3d(KisMainWindow *mw, NanquimModel3d::Model3dViewport *vp)
{
    KisView *view = mw->activeView();
    KisViewManager *vm = mw->viewManager();
    if (!view || !view->image() || !vm) return KisNodeSP();
    KisImageSP image = view->image();
    KisSelectionSP sel;
    const QRect area = nanquimStampRect(vm, image, &sel);
    const Model3dPieces pieces = vp->captureModel(area.size());
    if (pieces.isEmpty()) {
        showToast(mw, i18n("O modelo está fora da página, ou faltou memória de vídeo. Enquadre o corpo e tente de novo."));
        return KisNodeSP();
    }
    const auto inkable = [&](KisNodeSP n) {
        return n && n->inherits("KisPaintLayer") && !n->userLocked() && n->visible() && !coversModel3d(n, area)
            && model3dState(image, n).isEmpty();
    };

    KisNodeSP active = vm->activeNode();
    while (active && !active->inherits("KisLayer")) active = active->parent(); // máscara: a camada dela
    if (active && !active->parent()) active = KisNodeSP();
    const KisNodeSP parent = active ? active->parent() : KisNodeSP(image->root());
    const bool drawing = inkable(active);
    KisNodeSP below = drawing ? active->prevSibling() : (active ? active : parent->lastChild());
    // com o fundo escolhido e o papel por cima dele, o modelo entra acima do papel
    for (KisNodeSP n = below && !drawing ? below->nextSibling() : KisNodeSP(); n; n = n->nextSibling()) {
        if (n->inherits("KisLayer") && coversModel3d(n, area)) below = n;
    }

    KisNodeCommandsAdapter adapter(vm);
    adapter.beginMacro(kundo2_i18n("Modelo 3D na página"));
    KisNodeSP grid = vp->showGrid ? addModel3dGrid(adapter, image, parent, below, vp, area) : KisNodeSP();
    if (grid) below = grid;
    KisPaintLayerSP layer = new KisPaintLayer(image, i18n("Modelo 3D — %1", vp->model.title), OPACITY_OPAQUE_U8);
    writeModel3dPieces(layer->paintDevice(), pieces, area.topLeft());
    layer->setUserLocked(true); // o traço vai na camada de cima; daqui só a janelinha mexe
    writeModel3dState(image, layer->uuid().toString(), 
                      model3dScene(vp, area, image->size(), grid ? grid->uuid().toString() : QString()));
    adapter.addNode(layer, parent, below, MODEL3D_ADD);
    if (sel) {
        bool whole = true; // seleção retangular já é a moldura; as outras viram máscara
        KisSequentialConstIterator it(sel->pixelSelection(), area);
        while (whole && it.nextPixel()) whole = *it.rawDataConst() > 250;
        if (!whole) {
            KisTransparencyMaskSP mask = new KisTransparencyMask(image, i18n("Recorte da seleção"));
            mask->initSelection(sel, layer);
            adapter.addNode(mask, layer, KisNodeSP(), MODEL3D_ADD);
        }
    }
    KisNodeSP ink = drawing ? active : layer->nextSibling();
    if (!drawing && !inkable(ink)) {
        ink = new KisPaintLayer(image, i18n("Traço"), OPACITY_OPAQUE_U8);
        adapter.addNode(ink, parent, KisNodeSP(layer), MODEL3D_ADD);
    }
    adapter.endMacro();
    if (vm->nodeManager()) vm->nodeManager()->slotNonUiActivatedNode(ink);
    return layer;
}

class NanquimModel3dLive : public QFrame
{
public:
    explicit NanquimModel3dLive(KisMainWindow *mw)
        : QFrame(mw)
        , m_mw(mw)
    {
        setObjectName(QStringLiteral("nqModel3dLive"));
        setAttribute(Qt::WA_StyledBackground, true);
        setFocusPolicy(Qt::NoFocus);
        QVBoxLayout *root = new QVBoxLayout(this);
        root->setContentsMargins(10, 6, 10, 12);
        root->setSpacing(8);

        QHBoxLayout *head = new QHBoxLayout();
        head->setSpacing(4);
        m_title = new QLabel(i18n("Modelo 3D"), this);
        m_title->setObjectName(QStringLiteral("nqLiveTitle"));
        m_title->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        head->addWidget(m_title, 1);
        const auto mini = [&](const QString &text, const QString &tip) {
            QToolButton *b = new QToolButton(this);
            b->setText(text);
            b->setToolTip(tip);
            b->setFocusPolicy(Qt::NoFocus);
            head->addWidget(b);
            return b;
        };
        m_fold = mini(QStringLiteral("—"), i18n("Recolher ou abrir a janela"));
        QToolButton *close = mini(QStringLiteral("×"), i18n("Fechar; o modelo continua na página"));
        root->addLayout(head);

        m_body = new QWidget(this);
        QVBoxLayout *bl = new QVBoxLayout(m_body);
        bl->setContentsMargins(0, 0, 0, 0);
        bl->setSpacing(8);
        NanquimModel3d::accentColor() = NanquimTheme::palette().accent;
        vp = new NanquimModel3d::Model3dViewport(m_body);
        vp->setMinimumSize(200, 150);
        vp->setFocusPolicy(Qt::NoFocus); // o teclado continua com o desenho
        vp->compact = true;
        bl->addWidget(vp, 1);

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
        bl->addLayout(modes);

        QHBoxLayout *lens = new QHBoxLayout();
        lens->setSpacing(8);
        lens->addWidget(nqLabel(i18n("Perspectiva"), "nqSmall", m_body));
        m_perspective = new QSlider(Qt::Horizontal, m_body);
        m_perspective->setRange(0, 100);
        m_perspective->setProperty("nanquimSliderUnit", QStringLiteral("%"));
        lens->addWidget(m_perspective, 1);
        lens->addSpacing(14); // o canto que muda o tamanho da janela
        bl->addLayout(lens);
        root->addWidget(m_body, 1);

        m_later.setSingleShot(true);
        QObject::connect(&m_later, &QTimer::timeout, this, [this]() { toPage(); });
        vp->onSettled = [this]() { syncSlider(); m_later.start(120); };
        QObject::connect(m_modes, &QButtonGroup::idClicked, this, [this](int id) { vp->poseMode = id; vp->update(); });
        QObject::connect(m_perspective, &QSlider::valueChanged, this, [this](int v) {
            vp->setPerspective(v / 100.0f);
            m_later.start(220);
        });
        QObject::connect(m_fold, &QToolButton::clicked, this, [this]() { fold(!m_folded); });
        QObject::connect(close, &QToolButton::clicked, this, [this]() {
            if (m_later.isActive()) toPage();
            hide();
            deleteLater(); // o modelo sai da memória; volta pelo botão da camada
            QPointer<KisMainWindow> guard(m_mw);
            s_model3dLive.clear();
            QTimer::singleShot(0, guard.data(), [guard]() { syncModel3dLive(guard); });
        });
        QPointer<KisMainWindow> guard(mw);
        QObject::connect(studio, &QPushButton::clicked, this, [this, guard]() {
            if (m_later.isActive()) toPage();
            if (guard) showModel3dStudioSheet(guard);
        });
        restyle();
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
            m_open = QSize(w, h);
            resize(m_open);
            // no canto da página, sem cobrir os painéis do lado
            const QWidget *page = m_mw->centralWidget();
            const int right = page ? page->mapTo(m_mw, QPoint(page->width(), 0)).x() : m_mw->width();
            move(right - w - (s_classic ? 24 : 90), 104);
        }
        syncSlider();
        vp->lookCloser();
        keepInside();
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

    void restyle()
    {
        setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
            "QFrame#nqModel3dLive { background: #2e2d29; border: 1px solid #524f48; border-radius: 14px; }"
            "QLabel { color: #eeeae0; background: transparent; font-size: 12px; }"
            "QLabel#nqLiveTitle { font-size: 14px; font-weight: 700; }"
            "QToolButton { background: transparent; border: none; border-radius: 10px; color: #eeeae0;"
            "  min-width: 36px; max-width: 36px; min-height: 36px; max-height: 36px; font-size: 16px; font-weight: 700; }"
            "QToolButton:pressed { background: #4a4842; }"
            "QPushButton { background: #34332e; border: 1px solid #4a4842; border-radius: 10px; color: #eeeae0;"
            "  min-height: 36px; max-height: 36px; padding: 0 10px; font-size: 12px; font-weight: 600; }"
            "QPushButton:checked { background: #2f7568; border-color: #6fbfad; color: #ffffff; }"
            "QPushButton:pressed { background: #4a4842; }"
            "QSlider { min-height: 30px; background: transparent; }"
            "QSlider::groove:horizontal { height: 6px; border-radius: 3px; background: #4a4842; }"
            "QSlider::sub-page:horizontal { height: 6px; border-radius: 3px; background: #6fbfad; }"
            "QSlider::handle:horizontal { width: 20px; height: 20px; margin: -7px 0; border-radius: 10px; background: #f1ede4; }"))
            + NanquimTheme::panelTextureRule(QStringLiteral("QFrame#nqModel3dLive")));
    }

    void keepInside()
    {
        const QRect room = m_mw->rect().adjusted(10, 60, -10, -10);
        move(qBound(room.left(), x(), qMax(room.left(), room.right() - width() + 1)),
             qBound(room.top(), y(), qMax(room.top(), room.bottom() - height() + 1)));
    }

protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) return;
        m_grab = e->globalPos();
        m_sizing = !m_folded && e->pos().x() > width() - 28 && e->pos().y() > height() - 28;
        m_moving = !m_sizing && (m_folded || e->pos().y() < 48);
        m_from = m_sizing ? QPoint(width(), height()) : pos();
        e->accept();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const QPoint d = e->globalPos() - m_grab;
        if (m_sizing) {
            m_open = QSize(qBound(260, m_from.x() + d.x(), 760), qBound(280, m_from.y() + d.y(), 860));
            resize(m_open);
            vp->lookCloser();
        } else if (m_moving) {
            move(m_from + d);
        }
        keepInside();
        e->accept();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        m_sizing = m_moving = false;
        e->accept();
    }
    void paintEvent(QPaintEvent *e) override
    {
        QFrame::paintEvent(e);
        if (m_folded) return;
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);
        g.setPen(QPen(QColor(0xa8, 0xa3, 0x98, 150), 1.5, Qt::SolidLine, Qt::RoundCap));
        g.drawLine(width() - 16, height() - 7, width() - 7, height() - 16);
        g.drawLine(width() - 11, height() - 7, width() - 7, height() - 11);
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

    void fold(bool on)
    {
        m_folded = on;
        m_body->setVisible(!on);
        m_fold->setText(on ? QStringLiteral("+") : QStringLiteral("—"));
        resize(on ? QSize(220, 50) : m_open);
        keepInside();
        update();
    }

    KisMainWindow *m_mw;
    KisImageWSP m_image;
    QString m_id;
    QJsonObject m_shown; // o que a camada mostra agora
    QTimer m_later;
    QLabel *m_title = nullptr;
    QToolButton *m_fold = nullptr;
    QWidget *m_body = nullptr;
    QButtonGroup *m_modes = nullptr;
    QSlider *m_perspective = nullptr;
    QSize m_open = QSize(320, 460);
    QPoint m_grab, m_from;
    bool m_moving = false, m_sizing = false, m_folded = false;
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
    syncModel3dLive(mw);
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

// Mostra a janelinha na página dela e o botão que a chama de volta quando a camada 3D é escolhida
const QString MODEL3D_CHIP_ID = QStringLiteral("nanquimModel3dChip");
void syncModel3dLive(KisMainWindow *mw)
{
    if (!mw) return;
    KisView *view = mw->activeView();
    const bool drawing = view && view->image() && (s_classic || mw->property("nanquimOnCanvas").toBool());
    if (s_model3dLive) {
        const bool here = drawing && s_model3dLive->shows(view->image()) && s_model3dLive->node();
        s_model3dLive->setVisible(here);
        if (here) {
            s_model3dLive->keepInside();
            s_model3dLive->raise();
        }
    }
    QFrame *chip = mw->findChild<QFrame*>(MODEL3D_CHIP_ID);
    QWidget *central = mw->centralWidget();
    if (!chip || !central) return;
    KisNodeSP active = drawing && mw->viewManager() ? mw->viewManager()->activeNode() : KisNodeSP();
    const bool editable = active && !model3dState(view->image(), active).isEmpty();
    const bool already = editable && s_model3dLive && s_model3dLive->isVisible() && s_model3dLive->id() == active->uuid().toString();
    chip->setVisible(editable && !already);
    if (!chip->isVisible()) return;
    chip->adjustSize();
    const QRect area(central->mapTo(mw, QPoint(0, 0)), central->size());
    chip->move(area.center().x() - chip->width() / 2, area.bottom() - chip->height() - 84); // acima da barra da ferramenta
    chip->raise();
}

void buildModel3dLive(KisMainWindow *mw)
{
    QFrame *chip = newContextBar(mw, MODEL3D_CHIP_ID);
    QToolButton *b = contextBarButton(chip, i18n("Mexer no modelo 3D"), i18n("Mudar a pose, a câmera e a perspectiva deste modelo"));
    QPointer<KisMainWindow> guard(mw);
    QObject::connect(b, &QToolButton::clicked, chip, [guard]() {
        KisView *view = guard ? guard->activeView() : nullptr;
        if (view && view->image() && guard->viewManager()) openModel3dLive(guard, view->image(), guard->viewManager()->activeNode());
    });
    auto watched = std::make_shared<QPointer<KisNodeManager>>();
    const auto attach = [guard, chip, watched]() {
        KisNodeManager *nm = guard && guard->viewManager() ? guard->viewManager()->nodeManager() : nullptr;
        if (nm && watched->data() != nm) {
            *watched = nm;
            QObject::connect(nm, &KisNodeManager::sigNodeActivated, chip, [guard](KisNodeSP) {
                QTimer::singleShot(0, guard.data(), [guard]() { syncModel3dLive(guard); });
            });
        }
        syncModel3dLive(guard);
    };
    QObject::connect(mw, &KisMainWindow::activeViewChanged, chip, attach);
    QTimer::singleShot(0, chip, attach);
}
