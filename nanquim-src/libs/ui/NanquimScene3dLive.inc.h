/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Cenário 3D na página: a cena entra sólida e em cinza (ou em cores, ou só as linhas), numa camada
// embaixo do traço, e continua uma cena. A câmera e os blocos ficam numa anotação do .kra, como no
// modelo 3D (NanquimModel3dLive.inc.h). O desenho no tamanho da página sai fora da linha principal.
// ---------------------------------------------------------------------------
class NanquimScene3dLive;
QPointer<NanquimScene3dLive> s_scene3dLive;

QJsonObject scene3dState(const NanquimScene3d::Scene3dViewport *vp, const QRect &area, const QSize &page, const QString &gridId)
{
    QJsonObject o = vp->toJson();
    if (!gridId.isEmpty()) o[QStringLiteral("grade")] = gridId;
    o[QStringLiteral("area")] = QJsonArray{area.x(), area.y(), area.width(), area.height()};
    o[QStringLiteral("pagina")] = QJsonArray{page.width(), page.height()};
    return o;
}

// Desenha a cena e a grade em outra linha e, com as duas prontas, chama 'done' na principal
void paintScene3d(KisImageSP image, const NanquimScene3d::Scene3dViewport *vp, const QRect &area, bool withGrid,
                  std::function<void(KisPaintDeviceSP scene, KisPaintDeviceSP grid)> done)
{
    KisPaintDeviceSP scene = new KisPaintDevice(image->colorSpace());
    KisPaintDeviceSP grid = withGrid ? new KisPaintDevice(image->colorSpace()) : nullptr;
    const NanquimScene3d::PageShot body = vp->pageShot(false), guides = vp->pageShot(true);
    QFutureWatcher<void> *job = new QFutureWatcher<void>(qApp);
    QObject::connect(job, &QFutureWatcher<void>::finished, qApp, [job, scene, grid, done]() {
        job->deleteLater();
        done(scene, grid);
    });
    job->setFuture(QtConcurrent::run([scene, grid, body, guides, area]() {
        const auto onto = [&area](KisPaintDeviceSP dev, const NanquimScene3d::PageShot &shot) {
            shot.render(area.size(), area.top(), [&](const QPoint &at, const QImage &band) {
                writeModel3dPieces(dev, {{at, band}}, area.topLeft());
            });
        };
        onto(scene, body);
        if (grid) onto(grid, guides);
    }));
}

void scene3dRestored(KisImageSP image, const QString &id);

// Troca o que a camada mostra, num passo só do desfazer
void updateScene3dLayer(KisImageSP image, KisNodeSP node, KisPaintDeviceSP scene, KisPaintDeviceSP grid, const QJsonObject &after)
{
    const QJsonObject before = model3dState(image, node, SCENE3D_NOTE);
    KisProcessingApplicator ap(image, node, KisProcessingApplicator::NONE, KisImageSignalVector(), kundo2_i18n("Mexer no cenário 3D"));
    const auto rewrite = [&ap](KisNodeSP layer, KisPaintDeviceSP fresh) {
        KisPaintDeviceSP dev = layer ? layer->paintDevice() : KisPaintDeviceSP();
        if (!dev || !fresh) return;
        ap.applyCommand(new KisCommandUtils::LambdaCommand([dev, layer, fresh]() mutable -> KUndo2Command* {
            const QRect old = dev->extent(), now = fresh->extent();
            KisTransaction change(dev);
            dev->clear();
            KisPainter::copyAreaOptimized(now.topLeft(), fresh, dev, now);
            KUndo2Command *cmd = change.endAndTake();
            layer->setDirty(old | now);
            return cmd;
        }), KisStrokeJobData::SEQUENTIAL, KisStrokeJobData::EXCLUSIVE);
    };
    rewrite(node, scene);
    rewrite(model3dGridLayer(image, after), grid);
    ap.applyCommand(new NanquimModel3dStateCommand(image, node->uuid().toString(), before, after, SCENE3D_NOTE, scene3dRestored));
    ap.end();
}

class NanquimScene3dLive : public NanquimFloat
{
public:
    explicit NanquimScene3dLive(KisMainWindow *mw)
        : NanquimFloat(mw, QStringLiteral("nqScene3dLive"), i18n("Fechar; o cenário continua na página"))
    {
        m_resizable = true;
        m_title->setText(i18n("Cenário 3D"));
        vp = new NanquimScene3d::Scene3dViewport(m_body);
        vp->setMinimumSize(220, 150);
        vp->setFocusPolicy(Qt::NoFocus); // o teclado continua com o desenho
        vp->compact = true;
        vp->showGizmo = false;
        m_lay->addWidget(vp, 1);

        QHBoxLayout *tools = new QHBoxLayout();
        tools->setSpacing(6);
        QButtonGroup *tool = new QButtonGroup(this);
        const QStringList names = {i18n("Girar"), i18n("Mover"), i18n("Arrastar")};
        const QStringList tips = {i18n("Girar em volta da cena"), i18n("Deslizar a câmera"), i18n("Arrastar um bloco pelo chão")};
        for (int i = 0; i < names.size(); ++i) {
            QPushButton *b = nqChip(names[i], m_body, tool, i);
            b->setToolTip(tips[i]);
            b->setChecked(i == 0);
            tools->addWidget(b);
        }
        tools->addStretch(1);
        QPushButton *full = nqButton(i18n("Abrir no Cenário"), m_body);
        tools->addWidget(full);
        m_lay->addLayout(tools);

        QHBoxLayout *looks = new QHBoxLayout();
        looks->setSpacing(6);
        m_looks = new QButtonGroup(this);
        const QStringList kinds = {i18n("Cinza"), i18n("Cores"), i18n("Linhas")};
        for (int i = 0; i < kinds.size(); ++i) looks->addWidget(nqChip(kinds[i], m_body, m_looks, i), 1);
        m_lay->addLayout(looks);

        QHBoxLayout *lens = new QHBoxLayout();
        lens->setSpacing(8);
        lens->addWidget(nqLabel(i18n("Lente"), "nqSmall", m_body));
        m_lens = new QSlider(Qt::Horizontal, m_body);
        m_lens->setRange(16, 85);
        m_lens->setProperty("nanquimSliderUnit", QStringLiteral(" mm"));
        lens->addWidget(m_lens, 1);
        m_lensValue = nqLabel(QString(), "nqSmall", m_body);
        m_lensValue->setFixedWidth(44);
        m_lensValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        lens->addWidget(m_lensValue);
        lens->addSpacing(14); // o canto que muda o tamanho da janela
        m_lay->addLayout(lens);

        m_later.setSingleShot(true);
        QObject::connect(&m_later, &QTimer::timeout, this, [this]() { toPage(); });
        vp->onSettled = [this]() { m_later.start(120); };
        QObject::connect(tool, &QButtonGroup::idClicked, this, [this](int id) {
            vp->tool = static_cast<NanquimScene3d::Scene3dViewport::DragTool>(id);
            vp->showGizmo = id == 2; // as alças do bloco só quando é nele que se mexe
            vp->update();
        });
        QObject::connect(m_looks, &QButtonGroup::idClicked, this, [this](int id) {
            vp->look = id;
            vp->update();
            m_later.start(60);
        });
        QObject::connect(m_lens, &QSlider::valueChanged, this, [this](int v) {
            vp->camera.focalMm = v;
            m_lensValue->setText(QStringLiteral("%1 mm").arg(v));
            vp->update();
            m_later.start(220);
        });
        QPointer<KisMainWindow> guard(mw);
        QObject::connect(full, &QPushButton::clicked, this, [this, guard]() {
            if (m_later.isActive()) toPage();
            if (guard) showScene3dSheet(guard);
        });
    }

    NanquimScene3d::Scene3dViewport *vp = nullptr;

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
        const QJsonObject state = model3dState(img, layer, SCENE3D_NOTE);
        const QRect area = model3dArea(state, img->size());
        if (!vp->fromJson(state)) return false;
        m_later.stop();
        const bool first = m_id.isEmpty();
        m_image = img;
        m_id = layer->uuid().toString();
        vp->frameAspect = double(area.width()) / qMax(1, area.height());
        m_looks->button(vp->look)->setChecked(true);
        {
            const QSignalBlocker block(m_lens);
            m_lens->setValue(qRound(vp->camera.focalMm));
            m_lensValue->setText(QStringLiteral("%1 mm").arg(m_lens->value()));
        }
        m_shown = scene();
        if (first) {
            const int w = qBound(330, m_mw->width() / 4, 420);
            const int h = qBound(330, int(w / qBound(0.7, vp->frameAspect, 1.8)) + 170, qMax(330, m_mw->height() * 3 / 5));
            placeFirst(QSize(w, h));
        }
        settle();
        return true;
    }

    // o desfazer trouxe outra cena para esta camada
    void restored(KisImageSP img, const QString &layerId)
    {
        if (img != image() || layerId != m_id || vp->busy()) return;
        if (KisNodeSP layer = node()) open(img, layer);
    }

protected:
    void closeMe() override
    {
        if (m_later.isActive()) toPage();
        hide();
        deleteLater();
        QPointer<KisMainWindow> guard(m_mw);
        s_scene3dLive.clear();
        QTimer::singleShot(0, guard.data(), [guard]() { syncLiveLayers(guard); });
    }

private:
    QJsonObject scene() const
    {
        KisImageSP img = image();
        if (!img) return QJsonObject();
        const QJsonObject before = model3dNotes(img, SCENE3D_NOTE).value(m_id).toObject();
        return scene3dState(vp, model3dArea(before, img->size()), img->size(), before.value(QStringLiteral("grade")).toString());
    }

    void toPage()
    {
        if (vp->busy()) return; // o próximo soltar chama de novo
        if (m_drawing) { // a anterior ainda está saindo: leva a de agora quando ela terminar
            m_later.start(80);
            return;
        }
        KisImageSP img = image();
        KisNodeSP layer = node();
        if (!img || !layer) { // a camada foi apagada
            hide();
            return;
        }
        const QJsonObject before = model3dState(img, layer, SCENE3D_NOTE), now = scene();
        if (now == m_shown) return;
        m_shown = now;
        m_drawing = true;
        const QString camera = QStringLiteral("camera");
        const bool grid = model3dGridLayer(img, now) && before.value(camera) != now.value(camera);
        KisImageWSP weak = img;
        const QString id = m_id;
        QPointer<NanquimScene3dLive> self(this);
        paintScene3d(img, vp, model3dArea(before, img->size()), grid, [self, weak, id, now](KisPaintDeviceSP body, KisPaintDeviceSP lines) {
            if (self) self->m_drawing = false;
            KisImageSP image = weak.isValid() ? weak.toStrongRef() : KisImageSP();
            KisNodeSP there = image ? KisLayerUtils::findNodeByUuid(image->root(), QUuid(id)) : KisNodeSP();
            if (there) updateScene3dLayer(image, there, body, lines, now);
        });
    }

    KisImageWSP m_image;
    QString m_id;
    QJsonObject m_shown; // o que a camada mostra agora
    QTimer m_later;
    bool m_drawing = false;
    QButtonGroup *m_looks = nullptr;
    QSlider *m_lens = nullptr;
    QLabel *m_lensValue = nullptr;
};

void scene3dRestored(KisImageSP image, const QString &id)
{
    if (s_scene3dLive) s_scene3dLive->restored(image, id);
}

void openScene3dLive(KisMainWindow *mw, KisImageSP image, KisNodeSP layer)
{
    if (!s_scene3dLive) s_scene3dLive = new NanquimScene3dLive(mw);
    if (!s_scene3dLive->open(image, layer)) {
        s_scene3dLive->hide();
        s_scene3dLive->deleteLater();
        s_scene3dLive.clear();
    }
    syncLiveLayers(mw);
}

// O cenário que está em mãos: o da janelinha aberta ou o da camada escolhida
KisNodeSP currentScene3dLayer(KisMainWindow *mw)
{
    KisView *view = mw ? mw->activeView() : nullptr;
    if (!view || !view->image()) return KisNodeSP();
    if (s_scene3dLive && s_scene3dLive->shows(view->image())) {
        if (KisNodeSP open = s_scene3dLive->node()) return open;
    }
    KisNodeSP active = mw->viewManager() ? mw->viewManager()->activeNode() : KisNodeSP();
    return model3dState(view->image(), active, SCENE3D_NOTE).isEmpty() ? KisNodeSP() : active;
}

// Põe a cena do visor na página e abre a janelinha dela
void placeScene3d(KisMainWindow *mw, const NanquimScene3d::Scene3dViewport *vp)
{
    KisView *view = mw->activeView();
    KisViewManager *vm = mw->viewManager();
    if (!view || !view->image() || !vm) return;
    KisImageSP image = view->image();
    KisSelectionSP sel;
    const QRect area = nanquimStampRect(vm, image, &sel);
    const QSize page = image->size();
    const QJsonObject state = scene3dState(vp, area, page, QString());
    KisImageWSP weak = image;
    QPointer<KisMainWindow> guard(mw);
    showToast(mw, i18n("Desenhando o cenário na página"));
    paintScene3d(image, vp, area, vp->showGrid || vp->showHorizon, [guard, weak, area, sel, state](KisPaintDeviceSP scene, KisPaintDeviceSP grid) {
        KisImageSP image = weak.isValid() ? weak.toStrongRef() : KisImageSP();
        KisView *view = guard ? guard->activeView() : nullptr;
        if (!image || !view || KisImageSP(view->image()) != image) return; // a página foi fechada ou trocada
        if (scene->extent().isEmpty()) {
            showToast(guard, i18n("A cena está fora do quadro. Enquadre os blocos e tente de novo."));
            return;
        }
        Layer3d what;
        what.note = SCENE3D_NOTE;
        what.step = kundo2_i18n("Cenário 3D na página");
        what.area = area;
        what.selection = sel;
        what.layer = new KisPaintLayer(image, i18n("Cenário 3D"), OPACITY_OPAQUE_U8);
        const auto put = [](KisPaintLayerSP layer, KisPaintDeviceSP from) {
            const QRect r = from->extent();
            KisPainter::copyAreaOptimized(r.topLeft(), from, layer->paintDevice(), r);
        };
        put(what.layer, scene);
        if (grid && !grid->extent().isEmpty()) {
            what.grid = newModel3dGrid(image);
            put(what.grid, grid);
        }
        what.state = [state](const QString &gridId) {
            QJsonObject o = state;
            if (!gridId.isEmpty()) o[QStringLiteral("grade")] = gridId;
            return o;
        };
        placeLayer3d(guard->viewManager(), image, what);
        openScene3dLive(guard, image, what.layer);
        showToast(guard, i18n("Cenário na página. Desenhe por cima e mexa nele pela janelinha."));
    });
}

// A tela cheia mexeu no cenário desta camada: leva para a página e para a janelinha
void replaceScene3d(KisMainWindow *mw, KisImageSP image, const QString &id, const NanquimScene3d::Scene3dViewport *vp)
{
    KisNodeSP layer = KisLayerUtils::findNodeByUuid(image->root(), QUuid(id));
    if (!layer) return;
    const QJsonObject before = model3dState(image, layer, SCENE3D_NOTE);
    const QRect area = model3dArea(before, image->size());
    const QJsonObject now = scene3dState(vp, area, image->size(), before.value(QStringLiteral("grade")).toString());
    if (now == before) return;
    KisImageWSP weak = image;
    QPointer<KisMainWindow> guard(mw);
    paintScene3d(image, vp, area, bool(model3dGridLayer(image, before)), [guard, weak, id, now](KisPaintDeviceSP scene, KisPaintDeviceSP grid) {
        KisImageSP image = weak.isValid() ? weak.toStrongRef() : KisImageSP();
        KisNodeSP there = image ? KisLayerUtils::findNodeByUuid(image->root(), QUuid(id)) : KisNodeSP();
        if (!there) return;
        updateScene3dLayer(image, there, scene, grid, now);
        writeModel3dState(image, id, now, SCENE3D_NOTE); // o passo do desfazer já guardou o estado de antes
        if (guard) openScene3dLive(guard, image, there);
    });
}

LiveLayerKind scene3dKind()
{
    return LiveLayerKind{
        i18n("Mexer no cenário 3D"), i18n("Mudar a câmera, a lente, os blocos e o jeito deste cenário"),
        [](KisMainWindow *mw, KisNodeSP node) {
            return !model3dState(mw->activeView()->image(), node, SCENE3D_NOTE).isEmpty()
                && !(s_scene3dLive && s_scene3dLive->isVisible() && s_scene3dLive->id() == node->uuid().toString());
        },
        [](KisMainWindow *mw, KisNodeSP node) { openScene3dLive(mw, mw->activeView()->image(), node); },
        [](KisMainWindow *mw) {
            if (!s_scene3dLive) return;
            const bool here = drawingOnScreen(mw) && s_scene3dLive->shows(mw->activeView()->image()) && s_scene3dLive->node();
            s_scene3dLive->setVisible(here);
            if (!here) return;
            s_scene3dLive->keepInside();
            s_scene3dLive->raise();
        }};
}
