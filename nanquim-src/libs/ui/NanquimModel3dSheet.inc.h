/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// Mapa do corpo: boneco de palitos com as 21 articulações, para escolher juntas
// que ficam escondidas atrás do corpo na tela 3D. Com 'hand', mostra uma das mãos
// (vista pelas costas), com as três juntas de cada dedo.
class NanquimBodyMap : public QWidget
{
public:
    explicit NanquimBodyMap(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedSize(128, 200);
        setAttribute(Qt::WA_AcceptTouchEvents, false);
    }
    int selected = NanquimModel3d::JShoulderR;
    int hand = -1;   // -1 = corpo, 0 = mão esquerda, 1 = mão direita
    std::function<void(int)> onPick;

    bool shows(int j) const
    {
        if (hand < 0) return j < NanquimModel3d::JBodyCount;
        if (j == (hand == 0 ? NanquimModel3d::JWristL : NanquimModel3d::JWristR)) return true;
        return NanquimModel3d::isFingerJoint(j) && NanquimModel3d::jointOnLeft(j) == (hand == 0);
    }

    QPointF spot(int j) const
    {
        // Visto de frente: o lado esquerdo do modelo fica à direita do desenho
        static const QPointF body[NanquimModel3d::JBodyCount] = {
            {64, 98}, {64, 82}, {64, 64}, {64, 46}, {64, 28},
            {80, 60}, {94, 64}, {102, 94}, {106, 120}, {76, 106}, {78, 142}, {80, 176}, {82, 190},
            {48, 60}, {34, 64}, {26, 94}, {22, 120}, {52, 106}, {50, 142}, {48, 176}, {46, 190},
        };
        static const QPointF fingers[15] = {
            {86, 152}, {101, 130}, {111, 110},
            {82, 106}, {86, 74}, {88, 50}, {64, 100}, {64, 64}, {64, 36},
            {47, 105}, {43, 72}, {41, 46}, {32, 116}, {24, 90}, {19, 69},
        };
        if (hand < 0) return body[qBound(0, j, NanquimModel3d::JBodyCount - 1)];
        QPointF p = NanquimModel3d::isFingerJoint(j) ? fingers[(j - NanquimModel3d::JFingerL) % 15] : QPointF(64, 182);
        if (hand == 1) p.setX(width() - p.x());
        return p;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);
        const NanquimTheme::Palette &pal = NanquimTheme::palette();
        g.setPen(Qt::NoPen);
        g.setBrush(pal.bg);
        g.drawRoundedRect(rect(), 12, 12);
        if (hand >= 0) {
            // a mão por baixo dos pontos: palma e cinco dedos
            const auto at = [this](int finger, int k) { return spot(NanquimModel3d::fingerJoint(hand == 0, finger, k)); };
            const QPointF wrist = spot(NanquimModel3d::JWristL);
            g.setPen(QPen(pal.surface2, 20.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            g.setBrush(pal.surface2);
            g.drawPolygon(QPolygonF({wrist + QPointF(-12, 0), wrist + QPointF(12, 0), at(1, 0), at(2, 0), at(3, 0), at(4, 0)}));
            g.setBrush(Qt::NoBrush);
            for (int f = 0; f < 5; ++f) {
                const QPointF tip = at(f, 2) + (at(f, 2) - at(f, 1)) * 0.6;
                g.drawPolyline(QPolygonF({f == 0 ? wrist : at(f, 0), at(f, 0), at(f, 1), at(f, 2), tip}));
            }
        }
        g.setPen(QPen(QColor(0x6b, 0x66, 0x5c), 2.0));
        for (int j = 0; j < NanquimModel3d::JCount; ++j) {
            const int pj = NanquimModel3d::jointParent(j);
            if (pj >= 0 && shows(j) && shows(pj)) g.drawLine(spot(pj), spot(j));
        }
        if (hand < 0) {
            g.setBrush(Qt::NoBrush);
            g.drawEllipse(QPointF(64, 18), 10.0, 10.0);
        }
        for (int j = 0; j < NanquimModel3d::JCount; ++j) {
            if (!shows(j)) continue;
            const QColor c = NanquimModel3d::jointOnCenter(j) ? QColor(0xf1, 0xed, 0xe4)
                : (NanquimModel3d::jointOnLeft(j) ? NanquimModel3d::leftSideColor() : QColor(0xe6, 0xb4, 0x5a));
            g.setPen(Qt::NoPen);
            g.setBrush(c);
            const bool sel = (j == selected);
            g.drawEllipse(spot(j), sel ? 6.5 : 4.3, sel ? 6.5 : 4.3);
            if (sel) {
                g.setBrush(Qt::NoBrush);
                g.setPen(QPen(Qt::white, 1.6));
                g.drawEllipse(spot(j), 10.0, 10.0);
            }
        }
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        int best = -1;
        double bestD = 16.0;
        for (int j = 0; j < NanquimModel3d::JCount; ++j) {
            if (!shows(j)) continue;
            const double dd = QLineF(e->pos(), spot(j)).length();
            if (dd < bestD) { bestD = dd; best = j; }
        }
        if (best >= 0) {
            selected = best;
            update();
            if (onPick) onPick(best);
        }
        e->accept();
    }
};

// Minhas poses: cada pose é um .json com a miniatura .png ao lado, na pasta do app
inline QString nanquimPosesDir()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/poses-3d");
    QDir().mkpath(dir);
    return dir;
}

inline QStringList nanquimSavedPoses()
{
    QDir d(nanquimPosesDir());
    QStringList files = d.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Time);
    for (QString &f : files) f = d.filePath(f);
    return files;
}

// Meus modelos: os .glb que o usuário abriu ficam guardados aqui, para voltar com um toque
inline QString nanquimModelsDir()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/meus-modelos-3d");
    QDir().mkpath(dir);
    return dir;
}

inline QStringList nanquimSavedModels()
{
    QDir d(nanquimModelsDir());
    QStringList files = d.entryList({QStringLiteral("*.glb")}, QDir::Files, QDir::Name);
    for (QString &f : files) f = d.filePath(f);
    return files;
}

// Onde o rascunho 3D entra: a seleção, se houver uma de bom tamanho; senão a página toda
static QRect nanquimStampRect(KisViewManager *vm, KisImageSP image, KisSelectionSP *selection = nullptr)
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

void showModel3dStudioSheet(KisMainWindow *mw)
{
    if (!mw) return;
    KisView *view = mw->activeView();
    KisViewManager *vm = mw->viewManager();
    if (!view || !view->image() || !vm) {
        showToast(mw, i18n("Abra uma página primeiro para usar o Estúdio 3D"));
        return;
    }

    QDialog *d = makeSheet(mw, qMin(mw->width() - 28, 1120), qMin(mw->height() - 24, 720));
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(18, 14, 18, 14);
    root->setSpacing(10);
    root->addLayout(sheetHeader(d,
        i18n("Puxe as alças para posar · arraste fora para girar · pinça para zoom · dois dedos (ou botão direito) para mover"),
        i18n("Estúdio 3D (Corpo e Rosto)")));

    QHBoxLayout *body = new QHBoxLayout();
    body->setSpacing(14);
    root->addLayout(body, 1);

    // --- Coluna esquerda: Visor OpenGL ES + ângulos rápidos ---
    QVBoxLayout *leftCol = new QVBoxLayout();
    leftCol->setSpacing(8);
    NanquimModel3d::accentColor() = NanquimTheme::palette().accent;
    NanquimModel3d::Model3dViewport *vp = new NanquimModel3d::Model3dViewport(d);
    // Botões flutuando sobre a tela 3D (irmãos do visor na mesma célula da grade)
    QWidget *vpStack = new QWidget(d);
    QGridLayout *vpGrid = new QGridLayout(vpStack);
    vpGrid->setContentsMargins(0, 0, 0, 0);
    vpGrid->addWidget(vp, 0, 0);
    const QRect pageRect = nanquimStampRect(vm, view->image());
    vp->pageAspect = float(pageRect.width()) / qMax(1, pageRect.height());
    auto syncLensFn = std::make_shared<std::function<void()>>();

    QWidget *modeBar = new QWidget(vpStack);
    modeBar->setObjectName(QStringLiteral("nqModeBar"));
    modeBar->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("#nqModeBar { background: rgba(46,45,41,235); border-radius: 22px; }")));
    QHBoxLayout *mbl = new QHBoxLayout(modeBar);
    mbl->setContentsMargins(6, 5, 6, 5);
    mbl->setSpacing(6);
    QButtonGroup *modeGroup = new QButtonGroup(modeBar);
    QPushButton *modePull = nqChip(i18n("Puxar mãos e pés"), modeBar, modeGroup, 0);
    QPushButton *modeTurn = nqChip(i18n("Girar articulações"), modeBar, modeGroup, 1);
    modePull->setChecked(true);
    mbl->addWidget(modePull);
    mbl->addWidget(modeTurn);
    QWidget *modeWrap = new QWidget(vpStack);
    QHBoxLayout *mwl = new QHBoxLayout(modeWrap);
    mwl->setContentsMargins(12, 12, 0, 0);
    mwl->addWidget(modeBar);
    modeBar->setParent(modeWrap);
    vpGrid->addWidget(modeWrap, 0, 0, Qt::AlignTop | Qt::AlignLeft);

    QWidget *undoBar = new QWidget(vpStack);
    QHBoxLayout *ubl = new QHBoxLayout(undoBar);
    ubl->setContentsMargins(0, 0, 12, 12);
    ubl->setSpacing(8);
    QPushButton *undoBtn = nqButton(i18n("Desfazer"), undoBar);
    QPushButton *redoBtn = nqButton(i18n("Refazer"), undoBar);
    for (QPushButton *b : {undoBtn, redoBtn}) {
        b->setStyleSheet(QStringLiteral("min-height: 40px; min-width: 104px; font-size: 13px;"));
        ubl->addWidget(b);
    }
    vpGrid->addWidget(undoBar, 0, 0, Qt::AlignBottom | Qt::AlignRight);
    leftCol->addWidget(vpStack, 1);

    QHBoxLayout *camBar = new QHBoxLayout();
    camBar->setSpacing(6);
    auto addViewBtn = [&](const QString &lbl, float yaw, float pitch, float focal, float distMult) {
        QPushButton *b = nqButton(lbl, d);
        b->setStyleSheet(QStringLiteral("padding: 0 11px; min-height: 36px; font-size: 12px;"));
        QObject::connect(b, &QPushButton::clicked, d, [vp, yaw, pitch, focal, distMult, syncLensFn]() {
            const float h = qMax(0.2f, vp->model.bboxMax.y() - vp->model.bboxMin.y());
            vp->showBody(); // sai de perto da mão
            vp->yawDeg = yaw;
            vp->pitchDeg = pitch;
            vp->focalMm = focal;
            vp->fisheye = 0.0f;
            vp->dist = h * distMult;
            vp->target = (vp->model.bboxMin + vp->model.bboxMax) * 0.5f;
            vp->update();
            if (*syncLensFn) (*syncLensFn)();
        });
        camBar->addWidget(b);
    };
    addViewBtn(i18n("Frente"),     0.0f,   4.0f, 40.0f, 1.95f);
    addViewBtn(i18n("3/4"),       28.0f,   8.0f, 40.0f, 1.95f);
    addViewBtn(i18n("De cima"),   24.0f,  38.0f, 30.0f, 1.85f);
    addViewBtn(i18n("Herói 24mm"), 20.0f, -22.0f, 24.0f, 1.55f);
    // Olho de peixe com a grade curva; o resto dos enquadramentos fica na aba Luz e Estilo
    QPushButton *fishBtn = nqButton(i18n("Peixe"), d);
    fishBtn->setStyleSheet(QStringLiteral("padding: 0 11px; min-height: 36px; font-size: 12px;"));
    camBar->addWidget(fishBtn);
    camBar->addStretch(1);

    QCheckBox *chkHandles = new QCheckBox(i18n("Alças"), d);
    chkHandles->setChecked(true);
    QObject::connect(chkHandles, &QCheckBox::toggled, d, [vp](bool on) {
        vp->showHandles = on;
        vp->update();
    });
    camBar->addWidget(chkHandles);
    QCheckBox *chkGuides = new QCheckBox(i18n("Guias"), d);
    chkGuides->setChecked(false);
    QObject::connect(chkGuides, &QCheckBox::toggled, d, [vp](bool on) {
        vp->showGuides = on;
        vp->update();
    });
    camBar->addWidget(chkGuides);
    // O desenho da página por cima do modelo, para acertar pose e lente por ele
    QCheckBox *chkDrawing = new QCheckBox(i18n("Meu desenho"), d);
    QPointer<KisView> pageView(view);
    QObject::connect(chkDrawing, &QCheckBox::toggled, d, [vp, pageView, pageRect](bool on) {
        if (on && vp->drawingInk.isNull() && pageView && pageView->image()) {
            vp->setDrawing(pageView->image()->projection()->createThumbnailUncached(1400, 1400, pageRect, 3));
        }
        vp->showDrawing = on;
        vp->update();
    });
    camBar->addWidget(chkDrawing);
    leftCol->addLayout(camBar);
    body->addLayout(leftCol, 1);

    // --- Coluna direita: 3 abas simples (Modelo | Pose | Luz e Estilo) ---
    QWidget *sideWrap = new QWidget(d);
    sideWrap->setFixedWidth(366);
    QVBoxLayout *swl = new QVBoxLayout(sideWrap);
    swl->setContentsMargins(0, 0, 0, 0);
    swl->setSpacing(8);

    QButtonGroup *tabGroup = new QButtonGroup(sideWrap);
    swl->addLayout(chipRow(sideWrap, tabGroup, {
        i18n("Modelo"), i18n("Pose"), i18n("Luz e Estilo")
    }, 0));

    QStackedWidget *tabs = new QStackedWidget(sideWrap);
    swl->addWidget(tabs, 1);
    body->addWidget(sideWrap);

    auto makeTabScroll = [&](QVBoxLayout *&outLay) -> QWidget* {
        QScrollArea *sa = new QScrollArea(tabs);
        sa->setWidgetResizable(true);
        sa->setFrameShape(QFrame::NoFrame);
        sa->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
        sa->viewport()->setAutoFillBackground(false);
        sa->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        sa->setProperty("nanquimSmooth", true);
        tuneSmoothScroller(KisKineticScroller::createPreconfiguredScroller(sa));
        QWidget *host = new QWidget(sa);
        host->setAutoFillBackground(false);
        outLay = new QVBoxLayout(host);
        outLay->setContentsMargins(2, 4, 8, 6);
        outLay->setSpacing(10);
        sa->setWidget(host);
        tabs->addWidget(sa);
        return host;
    };

    QPointer<KisMainWindow> mwGuard(mw);
    auto syncRigFn = std::make_shared<std::function<void()>>();
    auto syncHandUiFn = std::make_shared<std::function<void()>>();

    auto loadBundled = [vp, mwGuard, syncRigFn](const QString &fileName, const QString &title) {
        const QString p = NanquimModel3d::resolveBundledModelPath(fileName);
        if (p.isEmpty() || !vp->loadModel(p, title)) {
            if (mwGuard) showToast(mwGuard, i18n("Modelo não encontrado: %1", fileName));
            return;
        }
        if (*syncRigFn) (*syncRigFn)();
    };

    QSlider *slHead = nullptr, *slShoulder = nullptr, *slLeg = nullptr;
    QLabel *vlHead = nullptr, *vlShoulder = nullptr, *vlLeg = nullptr;
    QSlider *slMuscle = nullptr, *slChest = nullptr, *slWaist = nullptr, *slHip = nullptr;
    QLabel *vlMuscle = nullptr, *vlChest = nullptr, *vlWaist = nullptr, *vlHip = nullptr;
    QWidget *physiqueBox = nullptr;
    QWidget *poseTabWidget = nullptr;
    QWidget *jointBox = nullptr;
    auto syncJointUiFn = std::make_shared<std::function<void()>>();
    auto syncUndoFn = std::make_shared<std::function<void()>>();

    // ==================== ABA 1: MODELO ====================
    {
        QVBoxLayout *l = nullptr;
        QWidget *host = makeTabScroll(l);
        l->addWidget(nqLabel(i18n("Escolher modelo"), "nqItem", host));

        QButtonGroup *modelGroup = new QButtonGroup(host);
        l->addLayout(chipRow(host, modelGroup, {
            i18n("Masculino"), i18n("Feminino"), i18n("Busto / Rosto")
        }, 0));
        QObject::connect(modelGroup, &QButtonGroup::idClicked, d, [loadBundled](int id) {
            if (id >= 100) return; // Meus modelos: cada botão carrega o seu
            if (id == 0) loadBundled(QStringLiteral("Male_Base_Rigged.glb"), QStringLiteral("Masculino"));
            else if (id == 1) loadBundled(QStringLiteral("Female_Base_Rigged.glb"), QStringLiteral("Feminino"));
            else loadBundled(QStringLiteral("Face_Bust_Study.glb"), QStringLiteral("Busto / Rosto"));
        });

        // Meus modelos: uma linha para cada .glb aberto, com o × para tirar da lista
        QWidget *mineHost = new QWidget(host);
        QVBoxLayout *mineLay = new QVBoxLayout(mineHost);
        mineLay->setContentsMargins(0, 0, 0, 0);
        mineLay->setSpacing(6);
        l->addWidget(mineHost);
        auto rebuildMine = std::make_shared<std::function<void(const QString &)>>();
        const std::weak_ptr<std::function<void(const QString &)>> rebuildWeak = rebuildMine;
        *rebuildMine = [vp, mineHost, mineLay, modelGroup, mwGuard, syncRigFn, rebuildWeak](const QString &current) {
            const QList<QWidget*> old = mineHost->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
            for (QWidget *w : old) {
                for (QPushButton *b : w->findChildren<QPushButton*>()) modelGroup->removeButton(b);
                mineLay->removeWidget(w);
                w->hide();
                w->deleteLater();
            }
            const QStringList files = nanquimSavedModels();
            mineHost->setVisible(!files.isEmpty());
            for (int i = 0; i < files.size(); ++i) {
                const QString path = files[i];
                const QString name = QFileInfo(path).completeBaseName();
                QWidget *line = new QWidget(mineHost);
                QHBoxLayout *ll = new QHBoxLayout(line);
                ll->setContentsMargins(0, 0, 0, 0);
                ll->setSpacing(6);
                QPushButton *b = nqChip(line->fontMetrics().elidedText(name, Qt::ElideMiddle, 230), line, modelGroup, 100 + i);
                b->setToolTip(name);
                QPushButton *x = nqButton(QStringLiteral("×"), line);
                x->setFixedWidth(38);
                x->setStyleSheet(QStringLiteral("padding: 0; min-height: 34px; font-size: 16px;"));
                x->setToolTip(i18n("Tirar da lista (o seu arquivo original fica onde está)"));
                ll->addWidget(b, 1);
                ll->addWidget(x);
                mineLay->addWidget(line);
                line->show();
                if (path == current) b->setChecked(true);
                QObject::connect(b, &QPushButton::clicked, line, [vp, path, name, mwGuard, syncRigFn]() {
                    if (vp->loadModel(path, name)) { if (*syncRigFn) (*syncRigFn)(); }
                    else if (mwGuard) showToast(mwGuard, i18n("Não foi possível ler este .glb"));
                });
                QObject::connect(x, &QPushButton::clicked, line, [path, name, mineHost, mwGuard, modelGroup, b, rebuildWeak]() {
                    const bool wasOpen = b->isChecked();
                    QFile::remove(path);
                    if (mwGuard) showToast(mwGuard, i18n("“%1” saiu da lista", name));
                    QTimer::singleShot(0, mineHost, [rebuildWeak, modelGroup, wasOpen]() {
                        if (const auto again = rebuildWeak.lock()) (*again)(QString());
                        if (wasOpen && modelGroup->button(0)) modelGroup->button(0)->click(); // volta ao Masculino
                    });
                });
            }
        };
        QObject::connect(d, &QDialog::finished, d, [rebuildMine]() { Q_UNUSED(rebuildMine); }); // vive com a janela
        (*rebuildMine)(QString());

        QPushButton *openGlbBtn = nqButton(i18n("Abrir arquivo .glb do aparelho…"), host);
        openGlbBtn->setStyleSheet(QStringLiteral("min-height: 38px; font-size: 12px;"));
        QObject::connect(openGlbBtn, &QPushButton::clicked, d, [mwGuard, vp, syncRigFn, rebuildMine]() {
            if (!mwGuard) return;
            KoFileDialog dlg(mwGuard, KoFileDialog::OpenFile, QStringLiteral("NanquimModel3dFile"));
            dlg.setCaption(i18n("Abrir modelo 3D (.glb)"));
#ifndef Q_OS_ANDROID
            dlg.setNameFilter(i18n("Modelos glTF Binário (*.glb)"));
#endif
            const QString u = dlg.filename();
            if (u.isEmpty()) return;
            const QString loc = localCopyOf(u);
            if (!loc.isEmpty() && vp->loadModel(loc, QFileInfo(loc).completeBaseName())) {
                if (*syncRigFn) (*syncRigFn)();
                const QString keep = QDir(nanquimModelsDir()).filePath(QFileInfo(loc).completeBaseName() + QStringLiteral(".glb"));
                if (QFileInfo(loc).absoluteFilePath() != QFileInfo(keep).absoluteFilePath()) {
                    QFile::remove(keep);
                    QFile::copy(loc, keep);
                }
                (*rebuildMine)(keep);
                showToast(mwGuard, i18n("Modelo 3D carregado"));
            } else {
                showToast(mwGuard, i18n("Não foi possível ler este .glb"));
            }
        });
        l->addWidget(openGlbBtn);

        l->addWidget(nqDivider(host));
        l->addWidget(nqLabel(i18n("Físico e proporções (corpos)"), "nqItem", host));

        // Tipos de corpo prontos: ajustam os 7 controles de uma vez
        physiqueBox = new QWidget(host);
        QGridLayout *phg = new QGridLayout(physiqueBox);
        phg->setContentsMargins(0, 0, 0, 0);
        phg->setSpacing(6);
        QVector<QPushButton*> physBtns;
        for (int i = 0; i < NanquimModel3d::kPhysiquePresetCount; ++i) {
            QPushButton *pb = nqButton(i18n(NanquimModel3d::kPhysiquePresets[i].name), physiqueBox);
            pb->setStyleSheet(QStringLiteral("padding: 0 6px; min-height: 36px; font-size: 12px;"));
            phg->addWidget(pb, i / 4, i % 4);
            physBtns.push_back(pb);
        }
        l->addWidget(physiqueBox);

        auto addPropSlider = [&](const QString &lbl, int mn, int mx, int defVal, QSlider *&outS, QLabel *&outV) {
            QHBoxLayout *r = new QHBoxLayout();
            r->setSpacing(8);
            QLabel *tl = nqLabel(lbl, "nqSmall", host);
            tl->setFixedWidth(84);
            outS = new QSlider(Qt::Horizontal, host);
            outS->setRange(mn, mx);
            outS->setValue(defVal);
            outS->setProperty("nanquimSliderUnit", QStringLiteral("%"));
            outV = nqLabel(QStringLiteral("%1%").arg(defVal), "nqSmall", host);
            outV->setFixedWidth(42);
            outV->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            r->addWidget(tl);
            r->addWidget(outS, 1);
            r->addWidget(outV);
            l->addLayout(r);
        };
        addPropSlider(i18n("Musculatura"), 65, 130, 100, slMuscle, vlMuscle);
        addPropSlider(i18n("Peito"),       75, 120, 100, slChest, vlChest);
        addPropSlider(i18n("Cintura"),     75, 135, 100, slWaist, vlWaist);
        addPropSlider(i18n("Quadril"),     85, 120, 100, slHip, vlHip);
        addPropSlider(i18n("Ombros"),      82, 122, 100, slShoulder, vlShoulder);
        addPropSlider(i18n("Cabeça"),      80, 125, 100, slHead, vlHead);
        addPropSlider(i18n("Pernas"),      85, 118, 100, slLeg, vlLeg);

        // Cada controle escreve num campo da pose e refaz o corpo
        auto bindSlider = [d, vp](QSlider *sl, QLabel *vl, float NanquimModel3d::PoseParams::*field) {
            QObject::connect(sl, &QSlider::valueChanged, d, [vp, vl, field](int v) {
                vp->pose.*field = v / 100.0f;
                vl->setText(QStringLiteral("%1%").arg(v));
                vp->applyPoseAndUpload();
            });
        };
        bindSlider(slMuscle, vlMuscle, &NanquimModel3d::PoseParams::muscle);
        bindSlider(slChest, vlChest, &NanquimModel3d::PoseParams::chest);
        bindSlider(slWaist, vlWaist, &NanquimModel3d::PoseParams::waist);
        bindSlider(slHip, vlHip, &NanquimModel3d::PoseParams::hip);
        bindSlider(slShoulder, vlShoulder, &NanquimModel3d::PoseParams::shoulderScale);
        bindSlider(slHead, vlHead, &NanquimModel3d::PoseParams::headScale);
        bindSlider(slLeg, vlLeg, &NanquimModel3d::PoseParams::legScale);

        // Preset: move os controles sem disparar 7 recálculos e refaz o corpo uma vez só
        struct SlPair { QPointer<QSlider> s; QPointer<QLabel> v; float NanquimModel3d::PoseParams::*field; };
        const QVector<SlPair> pairs = {
            {slMuscle, vlMuscle, &NanquimModel3d::PoseParams::muscle},
            {slChest, vlChest, &NanquimModel3d::PoseParams::chest},
            {slWaist, vlWaist, &NanquimModel3d::PoseParams::waist},
            {slHip, vlHip, &NanquimModel3d::PoseParams::hip},
            {slShoulder, vlShoulder, &NanquimModel3d::PoseParams::shoulderScale},
            {slHead, vlHead, &NanquimModel3d::PoseParams::headScale},
            {slLeg, vlLeg, &NanquimModel3d::PoseParams::legScale},
        };
        for (int i = 0; i < physBtns.size(); ++i) {
            QObject::connect(physBtns[i], &QPushButton::clicked, d, [vp, i, pairs]() {
                NanquimModel3d::applyPhysiquePreset(vp->pose, i);
                for (const SlPair &p : pairs) {
                    if (!p.s || !p.v) continue;
                    const int val = qRound(vp->pose.*(p.field) * 100.0f);
                    const QSignalBlocker block(p.s.data());
                    p.s->setValue(val);
                    p.v->setText(QStringLiteral("%1%").arg(val));
                }
                vp->applyPoseAndUpload();
            });
        }

        l->addStretch(1);
    }

    // ==================== ABA 2: POSE E MÃOS ====================
    {
        QVBoxLayout *l = nullptr;
        poseTabWidget = makeTabScroll(l);
        // ---- Articulações (estilo Revoltech) ----
        jointBox = new QWidget(poseTabWidget);
        QVBoxLayout *jl = new QVBoxLayout(jointBox);
        jl->setContentsMargins(0, 0, 0, 0);
        jl->setSpacing(8);
        jl->addWidget(nqLabel(i18n("Articulação"), "nqSmall", jointBox));
        QHBoxLayout *jnav = new QHBoxLayout();
        jnav->setSpacing(6);
        QPushButton *jPrev = nqButton(QStringLiteral("‹"), jointBox);
        QPushButton *jNext = nqButton(QStringLiteral("›"), jointBox);
        for (QPushButton *b : {jPrev, jNext}) {
            b->setFixedWidth(46);
            b->setStyleSheet(QStringLiteral("min-height: 44px; font-size: 22px;"));
        }
        QLabel *jName = nqLabel(QString(), "nqItem", jointBox);
        jName->setAlignment(Qt::AlignCenter);
        jnav->addWidget(jPrev);
        jnav->addWidget(jName, 1);
        jnav->addWidget(jNext);
        jl->addLayout(jnav);
        QLabel *jHint = nqLabel(QString(), "nqSmall", jointBox);
        jHint->setAlignment(Qt::AlignCenter);
        jHint->setWordWrap(true);
        jl->addWidget(jHint);

        // Corpo ou uma das mãos: a câmera chega perto da mão escolhida e volta depois
        QButtonGroup *mapGroup = new QButtonGroup(jointBox);
        jl->addLayout(chipRow(jointBox, mapGroup, {i18n("Corpo"), i18n("Mão esq."), i18n("Mão dir.")}, 0));

        QHBoxLayout *jrow = new QHBoxLayout();
        jrow->setSpacing(10);
        NanquimBodyMap *bodyMap = new NanquimBodyMap(jointBox);
        jrow->addWidget(bodyMap, 0, Qt::AlignTop);
        QVBoxLayout *axCol = new QVBoxLayout();
        axCol->setSpacing(4);
        static const char *kAxisHex[3] = {"#e3705f", "#86c66f", "#5e9fe3"};
        QVector<QPointer<QWidget>> axBox(3);
        QVector<QPointer<QLabel>> axName(3), axVal(3);
        QVector<QPointer<QSlider>> axSl(3);
        for (int k = 0; k < 3; ++k) {
            QWidget *box = new QWidget(jointBox);
            QVBoxLayout *bl = new QVBoxLayout(box);
            bl->setContentsMargins(0, 2, 0, 6);
            bl->setSpacing(2);
            QHBoxLayout *hr = new QHBoxLayout();
            QLabel *nm = nqLabel(QString(), "nqSmall", box);
            nm->setTextFormat(Qt::RichText);
            QLabel *vl = nqLabel(QString(), "nqSmall", box);
            vl->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(QLatin1String(kAxisHex[k])));
            vl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            hr->addWidget(nm, 1);
            hr->addWidget(vl);
            bl->addLayout(hr);
            QSlider *sl = new QSlider(Qt::Horizontal, box);
            sl->setProperty("nanquimSliderUnit", QStringLiteral("°"));
            bl->addWidget(sl);
            axCol->addWidget(box);
            axBox[k] = box;
            axName[k] = nm;
            axVal[k] = vl;
            axSl[k] = sl;
        }
        axCol->addStretch(1);
        jrow->addLayout(axCol, 1);
        jl->addLayout(jrow);

        QHBoxLayout *jActs = new QHBoxLayout();
        jActs->setSpacing(6);
        QPushButton *jZero = nqButton(i18n("Zerar articulação"), jointBox);
        QPushButton *jCopy = nqButton(i18n("Copiar p/ o outro lado"), jointBox);
        for (QPushButton *b : {jZero, jCopy}) {
            b->setStyleSheet(QStringLiteral("min-height: 38px; font-size: 12px;"));
            jActs->addWidget(b, 1);
        }
        jl->addLayout(jActs);

        QCheckBox *chkLimits = new QCheckBox(i18n("Limites anatômicos"), jointBox);
        chkLimits->setChecked(true);
        jl->addWidget(chkLimits);
        jl->addWidget(nqLabel(i18n("Desligue para girar livre, como um boneco"), "nqSmall", jointBox));
        QCheckBox *chkGround = new QCheckBox(i18n("Encostar no chão"), jointBox);
        chkGround->setChecked(true);
        jl->addWidget(chkGround);
        jl->addWidget(nqLabel(i18n("O ponto mais baixo do corpo fica no chão"), "nqSmall", jointBox));
        l->addWidget(jointBox);

        *syncJointUiFn = [vp, jName, jHint, jPrev, jNext, bodyMap, mapGroup, axBox, axName, axVal, axSl, jCopy]() {
            const int j = qBound(0, vp->selectedJoint, NanquimModel3d::JCount - 1);
            const NanquimModel3d::PoseJointInfo &ji = NanquimModel3d::kPoseJoints[j];
            jName->setText(i18n(ji.name));
            const int pj = NanquimModel3d::jointParent(j);
            const int cj = NanquimModel3d::jointChild(j);
            QStringList hint;
            if (pj >= 0) hint << i18n("‹ sobe para %1", i18n(NanquimModel3d::kPoseJoints[pj].name));
            if (cj >= 0) hint << i18n("desce para %1 ›", i18n(NanquimModel3d::kPoseJoints[cj].name));
            jHint->setText(hint.join(QStringLiteral(" · ")));
            jPrev->setEnabled(pj >= 0);
            jNext->setEnabled(cj >= 0);
            bodyMap->selected = j;
            // escolher um dedo na tela 3D abre o mapa da mão dele; outra junta volta ao corpo
            if (NanquimModel3d::isFingerJoint(j)) bodyMap->hand = NanquimModel3d::jointOnLeft(j) ? 0 : 1;
            else if (!bodyMap->shows(j)) bodyMap->hand = -1;
            if (QAbstractButton *b = mapGroup->button(bodyMap->hand + 1)) {
                const QSignalBlocker block(mapGroup);
                b->setChecked(true);
            }
            bodyMap->update();
            jCopy->setEnabled(!NanquimModel3d::jointOnCenter(j));
            for (int k = 0; k < 3; ++k) {
                if (!axBox[k] || !axSl[k]) continue;
                const bool locked = (ji.lim[k][0] == 0.0f && ji.lim[k][1] == 0.0f);
                axBox[k]->setVisible(!locked);
                if (locked) continue;
                float lo, hi;
                NanquimModel3d::jointRange(vp->pose, j, k, lo, hi);
                const int v = qRound(vp->pose.joint[j][k]);
                // quadradinho na cor do eixo (o ● não existe na fonte do app no Android)
                axName[k]->setText(QStringLiteral("<span style='background-color:%1'>&nbsp;&nbsp;</span>&nbsp; %2")
                                   .arg(QLatin1String(kAxisHex[k]), i18n(ji.axis[k]).toHtmlEscaped()));
                axVal[k]->setText(QStringLiteral("%1°").arg(v));
                const QSignalBlocker block(axSl[k].data());
                if (vp->jointLimits) axSl[k]->setRange(qRound(lo), qRound(hi));
                else axSl[k]->setRange(-180, 180);
                axSl[k]->setValue(v);
            }
        };

        for (int k = 0; k < 3; ++k) {
            QSlider *sl = axSl[k];
            QObject::connect(sl, &QSlider::sliderPressed, d, [vp, syncUndoFn]() {
                vp->pushUndo();
                if (*syncUndoFn) (*syncUndoFn)();
            });
            QObject::connect(sl, &QSlider::valueChanged, d, [vp, k, sl, axVal, syncUndoFn](int v) {
                if (!sl->isSliderDown()) { // toque no trilho: um passo de desfazer por toque
                    vp->pushUndo();
                    if (*syncUndoFn) (*syncUndoFn)();
                }
                const int j = vp->selectedJoint;
                QVector3D r = vp->pose.joint[j];
                r[k] = float(v);
                vp->pose.joint[j] = NanquimModel3d::clampJoint(vp->pose, j, r, vp->jointLimits);
                if (axVal[k]) axVal[k]->setText(QStringLiteral("%1°").arg(v));
                vp->applyPoseAndUpload();
            });
        }
        auto goJoint = [vp, modeTurn](int j) {
            if (j < 0) return;
            if (vp->poseMode != 1) {
                vp->poseMode = 1;
                modeTurn->setChecked(true);
            }
            vp->selectJoint(j);
        };
        bodyMap->onPick = goJoint;
        QObject::connect(mapGroup, &QButtonGroup::idClicked, d, [vp, bodyMap, goJoint](int id) {
            const int j = vp->selectedJoint;
            if (id == 0) {
                bodyMap->hand = -1;
                vp->showBody();
                goJoint(NanquimModel3d::isFingerJoint(j) ? (NanquimModel3d::jointOnLeft(j) ? NanquimModel3d::JWristL : NanquimModel3d::JWristR) : j);
                return;
            }
            const bool left = (id == 1);
            bodyMap->hand = left ? 0 : 1;
            vp->showHand(left);
            // troca de mão mantendo o mesmo dedo; vindo do corpo, começa pelo indicador
            goJoint(NanquimModel3d::isFingerJoint(j) ? (NanquimModel3d::jointOnLeft(j) == left ? j : NanquimModel3d::jointMirror(j))
                                                     : NanquimModel3d::fingerJoint(left, 1, 0));
        });
        QObject::connect(jPrev, &QPushButton::clicked, d, [vp, goJoint]() { goJoint(NanquimModel3d::jointParent(vp->selectedJoint)); });
        QObject::connect(jNext, &QPushButton::clicked, d, [vp, goJoint]() { goJoint(NanquimModel3d::jointChild(vp->selectedJoint)); });
        QObject::connect(jZero, &QPushButton::clicked, d, [vp]() {
            vp->pushUndo();
            vp->pose.joint[vp->selectedJoint] = QVector3D();
            vp->applyPoseAndUpload();
            vp->notifyPose();
        });
        QObject::connect(jCopy, &QPushButton::clicked, d, [vp, mwGuard]() {
            const int j = vp->selectedJoint;
            if (NanquimModel3d::jointOnCenter(j)) return;
            const int o = NanquimModel3d::jointMirror(j);
            vp->pushUndo();
            vp->pose.joint[o] = vp->pose.joint[j]; // Abrir e Girar já são espelhados por lado
            vp->applyPoseAndUpload();
            vp->notifyPose();
            if (mwGuard) showToast(mwGuard, i18n("Copiado para %1", i18n(NanquimModel3d::kPoseJoints[o].name)));
        });
        QObject::connect(chkLimits, &QCheckBox::toggled, d, [vp, syncJointUiFn](bool on) {
            vp->jointLimits = on;
            if (on) {
                // Ao religar, traz as juntas de volta para dentro dos limites
                for (int j = 0; j < NanquimModel3d::JCount; ++j)
                    vp->pose.joint[j] = NanquimModel3d::clampJoint(vp->pose, j, vp->pose.joint[j], true);
                vp->applyPoseAndUpload();
            }
            if (*syncJointUiFn) (*syncJointUiFn)();
        });
        QObject::connect(chkGround, &QCheckBox::toggled, d, [vp](bool on) {
            vp->model.groundByMesh = on;
            vp->applyPoseAndUpload();
        });

        l->addWidget(nqDivider(poseTabWidget));

        // ---- Minhas poses ----
        QHBoxLayout *myHdr = new QHBoxLayout();
        myHdr->addWidget(nqLabel(i18n("Minhas poses"), "nqItem", poseTabWidget));
        myHdr->addStretch(1);
        QPushButton *saveBtn = nqButton(i18n("+ Salvar pose atual"), poseTabWidget, "nqPrimary");
        saveBtn->setStyleSheet(QStringLiteral("padding: 0 10px; min-height: 34px; font-size: 12px;"));
        myHdr->addWidget(saveBtn);
        l->addLayout(myHdr);
        QWidget *savedHost = new QWidget(poseTabWidget);
        QGridLayout *savedGrid = new QGridLayout(savedHost);
        savedGrid->setContentsMargins(0, 0, 0, 0);
        savedGrid->setSpacing(6);
        savedGrid->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        l->addWidget(savedHost);
        QHBoxLayout *myFoot = new QHBoxLayout();
        QLabel *myNote = nqLabel(i18n("Tocar aplica a pose e mantém o físico escolhido."), "nqSmall", poseTabWidget, true);
        myNote->setWordWrap(true);
        myFoot->addWidget(myNote, 1);
        QPushButton *delMode = nqButton(i18n("Apagar…"), poseTabWidget);
        delMode->setCheckable(true);
        delMode->setProperty("class", QStringLiteral("nqChip"));
        delMode->setStyleSheet(QStringLiteral("padding: 0 10px; min-height: 30px; font-size: 11px;"));
        myFoot->addWidget(delMode);
        l->addLayout(myFoot);

        auto rebuildSaved = std::make_shared<std::function<void()>>();
        *rebuildSaved = [vp, savedHost, savedGrid, delMode, myNote, mwGuard, rebuildSaved, syncHandUiFn]() {
            while (QLayoutItem *it = savedGrid->takeAt(0)) {
                if (it->widget()) it->widget()->deleteLater();
                delete it;
            }
            const QStringList files = nanquimSavedPoses();
            myNote->setText(files.isEmpty()
                ? i18n("Monte uma pose e toque em Salvar. Ela fica guardada no aparelho.")
                : (delMode->isChecked() ? i18n("Toque numa pose para apagar.")
                                        : i18n("Tocar aplica a pose e mantém o físico escolhido.")));
            delMode->setVisible(!files.isEmpty());
            for (int i = 0; i < files.size(); ++i) {
                const QString jsonPath = files[i];
                QFile f(jsonPath);
                QString name = QFileInfo(jsonPath).baseName();
                if (f.open(QIODevice::ReadOnly)) {
                    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
                    name = o.value(QStringLiteral("nome")).toString(name);
                }
                QToolButton *tb = new QToolButton(savedHost);
                tb->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
                tb->setText(name);
                const QString png = jsonPath.left(jsonPath.size() - 5) + QStringLiteral(".png");
                QPixmap pm(png);
                if (!pm.isNull()) tb->setIcon(QIcon(pm));
                tb->setIconSize(QSize(92, 112));
                tb->setFixedSize(104, 140);
                tb->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral(
                                                 "QToolButton { background: #24231f; border: 1px solid #4a4842; border-radius: 10px;"
                                                 " color: #d8d3c8; font-size: 11px; padding: 4px; }"
                                                 "QToolButton:pressed { background: #2f4a43; }")));
                QObject::connect(tb, &QToolButton::clicked, savedHost, [vp, jsonPath, png, name, delMode, mwGuard, rebuildSaved, syncHandUiFn]() {
                    if (delMode->isChecked()) {
                        QFile::remove(jsonPath);
                        QFile::remove(png);
                        if (mwGuard) showToast(mwGuard, i18n("Pose “%1” apagada", name));
                        if (nanquimSavedPoses().isEmpty()) delMode->setChecked(false);
                        QTimer::singleShot(0, delMode, [rebuildSaved]() { if (*rebuildSaved) (*rebuildSaved)(); });
                        return;
                    }
                    QFile f(jsonPath);
                    if (!f.open(QIODevice::ReadOnly)) return;
                    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
                    vp->pushUndo();
                    NanquimModel3d::poseFromJson(o.value(QStringLiteral("pose")).toObject(), vp->pose);
                    if (vp->jointLimits) {
                        for (int j = 0; j < NanquimModel3d::JCount; ++j)
                            vp->pose.joint[j] = NanquimModel3d::clampJoint(vp->pose, j, vp->pose.joint[j], true);
                    }
                    if (*syncHandUiFn) (*syncHandUiFn)();
                    vp->applyPoseAndUpload();
                    vp->notifyPose();
                });
                savedGrid->addWidget(tb, i / 3, i % 3);
            }
        };
        QObject::connect(delMode, &QPushButton::toggled, d, [rebuildSaved]() { if (*rebuildSaved) (*rebuildSaved)(); });
        QObject::connect(saveBtn, &QPushButton::clicked, d, [vp, mwGuard, rebuildSaved]() {
            if (!vp->model.valid || !vp->model.skinned) return;
            // Nome: "Pose N", com N depois da maior já usada
            int maxN = 0;
            for (const QString &fp : nanquimSavedPoses()) {
                QFile f(fp);
                if (!f.open(QIODevice::ReadOnly)) continue;
                const QString nm = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("nome")).toString();
                if (nm.startsWith(QStringLiteral("Pose "))) maxN = qMax(maxN, nm.mid(5).toInt());
            }
            const QString name = QStringLiteral("Pose %1").arg(maxN + 1);
            const QString base = nanquimPosesDir() + QStringLiteral("/pose-%1").arg(QDateTime::currentMSecsSinceEpoch());
            QJsonObject o;
            o[QStringLiteral("nome")] = name;
            o[QStringLiteral("pose")] = NanquimModel3d::poseToJson(vp->pose);
            QFile f(base + QStringLiteral(".json"));
            if (!f.open(QIODevice::WriteOnly)) {
                if (mwGuard) showToast(mwGuard, i18n("Não foi possível salvar a pose"));
                return;
            }
            f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
            f.close();
            // Miniatura: recorte do meio da tela, sem as alças
            const QImage shot = vp->captureCleanReference();
            if (!shot.isNull()) {
                const int h = shot.height();
                const int w = qMin(shot.width(), int(h * 0.82));
                const QImage crop = shot.copy((shot.width() - w) / 2, 0, w, h)
                    .scaled(184, 224, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                crop.save(base + QStringLiteral(".png"), "PNG");
            }
            if (mwGuard) showToast(mwGuard, i18n("“%1” salva em Minhas poses", name));
            if (*rebuildSaved) (*rebuildSaved)();
        });
        (*rebuildSaved)();

        l->addWidget(nqDivider(poseTabWidget));
        l->addWidget(nqLabel(i18n("Poses prontas"), "nqItem", poseTabWidget));

        QGridLayout *pg = new QGridLayout();
        pg->setSpacing(6);
        const char *poseNames[6] = {"Neutro", "Em pé", "Corrida", "Soco (escorço)", "Luta", "Sentado"};
        for (int i = 0; i < 6; ++i) {
            QPushButton *pb = nqButton(i18n(poseNames[i]), poseTabWidget);
            pb->setStyleSheet(QStringLiteral("padding: 0 8px; min-height: 38px; font-size: 12px;"));
            QObject::connect(pb, &QPushButton::clicked, d, [vp, i, syncHandUiFn, syncLensFn]() {
                vp->pushUndo();
                const NanquimModel3d::PoseParams body = vp->pose;
                vp->pose = NanquimModel3d::posePreset(i);
                vp->pose.copyBodyFrom(body); // trocar de pose mantém o físico
                if (i == 3) {
                    vp->yawDeg = -14.0f;
                    vp->pitchDeg = 4.0f;
                    vp->focalMm = 24.0f;
                    if (*syncLensFn) (*syncLensFn)();
                }
                if (*syncHandUiFn) (*syncHandUiFn)();
                vp->applyPoseAndUpload();
                vp->notifyPose();
            });
            pg->addWidget(pb, i / 3, i % 3);
        }
        l->addLayout(pg);

        QHBoxLayout *poseActs = new QHBoxLayout();
        poseActs->setSpacing(6);
        QPushButton *mirBtn = nqButton(i18n("Espelhar pose"), poseTabWidget);
        QPushButton *rstBtn = nqButton(i18n("Zerar pose"), poseTabWidget);
        mirBtn->setStyleSheet(QStringLiteral("min-height: 36px; font-size: 12px;"));
        rstBtn->setStyleSheet(QStringLiteral("min-height: 36px; font-size: 12px;"));
        QObject::connect(mirBtn, &QPushButton::clicked, d, [vp, syncHandUiFn]() {
            vp->pushUndo();
            vp->pose.mirrorPose();
            if (*syncHandUiFn) (*syncHandUiFn)();
            vp->applyPoseAndUpload();
            vp->notifyPose();
        });
        QObject::connect(rstBtn, &QPushButton::clicked, d, [vp, syncHandUiFn]() {
            vp->pushUndo();
            vp->pose.resetPoseOnly();
            if (*syncHandUiFn) (*syncHandUiFn)();
            vp->applyPoseAndUpload();
            vp->notifyPose();
        });
        poseActs->addWidget(mirBtn, 1);
        poseActs->addWidget(rstBtn, 1);
        l->addLayout(poseActs);

        l->addWidget(nqDivider(poseTabWidget));

        // ---- Sistema intrínseco das mãos ----
        QHBoxLayout *handHdr = new QHBoxLayout();
        handHdr->setSpacing(6);
        handHdr->addWidget(nqLabel(i18n("Controle das mãos"), "nqItem", poseTabWidget));
        handHdr->addStretch(1);
        QPushButton *copyHandBtn = nqButton(i18n("Copiar p/ outra mão"), poseTabWidget);
        copyHandBtn->setStyleSheet(QStringLiteral("padding: 0 8px; min-height: 30px; font-size: 11px;"));
        handHdr->addWidget(copyHandBtn);
        l->addLayout(handHdr);

        auto activeHand = std::make_shared<int>(0); // 0 = Esquerda, 1 = Direita
        QButtonGroup *handSideGroup = new QButtonGroup(poseTabWidget);
        l->addLayout(chipRow(poseTabWidget, handSideGroup, {
            i18n("Mão esquerda"), i18n("Mão direita")
        }, 0));

        // 6 presets anatômicos de mão em grade 3x2
        QButtonGroup *handPresetGroup = new QButtonGroup(poseTabWidget);
        handPresetGroup->setExclusive(true);
        QGridLayout *hpGrid = new QGridLayout();
        hpGrid->setSpacing(6);
        const QStringList hpLabels = {
            i18n("Relaxada"), i18n("Punho"), i18n("Apontar"),
            i18n("Segurar"),  i18n("Aberta"), i18n("Paz (V)")
        };
        for (int i = 0; i < hpLabels.size(); ++i) {
            QPushButton *b = new QPushButton(hpLabels[i], poseTabWidget);
            b->setCheckable(true);
            b->setObjectName(QStringLiteral("nqChip"));
            b->setStyleSheet(QStringLiteral("padding: 0 6px; min-height: 34px; font-size: 12px;"));
            if (i == 0) b->setChecked(true);
            handPresetGroup->addButton(b, i);
            hpGrid->addWidget(b, i / 3, i % 3);
        }
        l->addLayout(hpGrid);

        // 5 sliders finos da mão selecionada
        auto addHandSlider = [&](const QString &lbl, int mn, int mx, int defVal, const QString &unit,
                                 QSlider *&outS, QLabel *&outV) {
            QHBoxLayout *r = new QHBoxLayout();
            r->setSpacing(6);
            QLabel *tl = nqLabel(lbl, "nqSmall", poseTabWidget);
            tl->setFixedWidth(92);
            outS = new QSlider(Qt::Horizontal, poseTabWidget);
            outS->setRange(mn, mx);
            outS->setValue(defVal);
            outS->setProperty("nanquimSliderUnit", unit);
            outV = nqLabel(QStringLiteral("%1%2").arg(defVal).arg(unit), "nqSmall", poseTabWidget);
            outV->setFixedWidth(42);
            outV->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            r->addWidget(tl);
            r->addWidget(outS, 1);
            r->addWidget(outV);
            l->addLayout(r);
            // Desfazer volta também os ajustes da mão: um passo por arrasto ou por toque na barra
            const auto keep = [vp, syncUndoFn]() {
                vp->pushUndo();
                if (*syncUndoFn) (*syncUndoFn)();
            };
            QObject::connect(outS, &QSlider::sliderPressed, d, keep);
            QSlider *bar = outS;
            QObject::connect(outS, &QSlider::valueChanged, d, [bar, keep]() { if (!bar->isSliderDown()) keep(); });
        };

        QSlider *slFingers = nullptr, *slSpread = nullptr, *slThumbOpp = nullptr, *slThumbCurl = nullptr, *slWrist = nullptr;
        QLabel  *vlFingers = nullptr, *vlSpread = nullptr, *vlThumbOpp = nullptr, *vlThumbCurl = nullptr, *vlWrist = nullptr;
        // Fechar todos juntos ou um dedo só
        auto activeFinger = std::make_shared<int>(0); // 0 = todos, 1 = indicador .. 4 = mínimo
        QButtonGroup *fingerGroup = new QButtonGroup(poseTabWidget);
        QGridLayout *fgGrid = new QGridLayout();
        fgGrid->setSpacing(6);
        const QStringList fgLabels = {i18n("Todos"), i18n("Indicador"), i18n("Médio"), i18n("Anelar"), i18n("Mínimo")};
        for (int i = 0; i < fgLabels.size(); ++i) {
            QPushButton *b = nqChip(fgLabels[i], poseTabWidget, fingerGroup, i);
            b->setStyleSheet(QStringLiteral("padding: 0 6px; min-height: 34px; font-size: 12px;"));
            b->setChecked(i == 0);
            fgGrid->addWidget(b, i / 3, i % 3);
        }
        l->addWidget(nqLabel(i18n("Fechar qual dedo"), "nqSmall", poseTabWidget));
        l->addLayout(fgGrid);
        addHandSlider(i18n("Fechar"),         0, 100, 28, QStringLiteral("%"), slFingers,   vlFingers);
        addHandSlider(i18n("Abrir leque"),  -20, 100,  8, QStringLiteral("%"), slSpread,    vlSpread);
        addHandSlider(i18n("Polegar (base)"), 0, 100, 28, QStringLiteral("%"), slThumbOpp,  vlThumbOpp);
        addHandSlider(i18n("Polegar (dobra)"),0, 100, 20, QStringLiteral("%"), slThumbCurl, vlThumbCurl);
        addHandSlider(i18n("Giro punho"),   -90,  90,  0, QStringLiteral("°"), slWrist,     vlWrist);

        QPointer<QButtonGroup> hpGroupGuard(handPresetGroup);
        QPointer<QSlider> sFin(slFingers), sSpr(slSpread), sTOpp(slThumbOpp), sTCurl(slThumbCurl), sWri(slWrist);
        QPointer<QLabel>  vFin(vlFingers), vSpr(vlSpread), vTOpp(vlThumbOpp), vTCurl(vlThumbCurl), vWri(vlWrist);

        *syncHandUiFn = [vp, activeHand, activeFinger, hpGroupGuard, sFin, sSpr, sTOpp, sTCurl, sWri,
                         vFin, vSpr, vTOpp, vTCurl, vWri]() {
            if (!vp) return;
            const NanquimModel3d::HandState &h = (*activeHand == 0) ? vp->pose.handL : vp->pose.handR;
            if (hpGroupGuard) {
                if (QAbstractButton *b = hpGroupGuard->button(qBound(0, h.preset, 5))) {
                    const QSignalBlocker blk(hpGroupGuard);
                    b->setChecked(true);
                }
            }
            auto setSl = [](const QPointer<QSlider> &s, const QPointer<QLabel> &v, int val, const QString &u) {
                if (s) {
                    const QSignalBlocker blk(s);
                    s->setValue(val);
                }
                if (v) v->setText(QStringLiteral("%1%2").arg(val).arg(u));
            };
            const float curl = *activeFinger == 0 ? h.averageFingerCurl() : h.fingerCurl[*activeFinger - 1];
            setSl(sFin,   vFin,   qRound(curl * 100.0f),                  QStringLiteral("%"));
            setSl(sSpr,   vSpr,   qRound(h.spread * 100.0f),              QStringLiteral("%"));
            setSl(sTOpp,  vTOpp,  qRound(h.thumbOppose * 100.0f),         QStringLiteral("%"));
            setSl(sTCurl, vTCurl, qRound(h.thumbCurl * 100.0f),           QStringLiteral("%"));
            setSl(sWri,   vWri,   qRound(h.wristTwistDeg),                QStringLiteral("°"));
        };

        QObject::connect(handSideGroup, &QButtonGroup::idClicked, d, [vp, mapGroup, activeHand, syncHandUiFn](int id) {
            *activeHand = (id == 1) ? 1 : 0;
            if (*syncHandUiFn) (*syncHandUiFn)();
            // de perto, a câmera e o mapa acompanham a mão escolhida aqui
            if (vp->closeOnHand() && vp->handView() != *activeHand) mapGroup->button(*activeHand + 1)->click();
        });
        QObject::connect(mapGroup, &QButtonGroup::idClicked, d, [handSideGroup](int id) {
            QAbstractButton *b = id > 0 ? handSideGroup->button(id - 1) : nullptr;
            if (b && !b->isChecked()) b->click();
        });

        QObject::connect(fingerGroup, &QButtonGroup::idClicked, d, [activeFinger, syncHandUiFn](int id) {
            *activeFinger = qBound(0, id, 4);
            if (*syncHandUiFn) (*syncHandUiFn)();
        });

        QObject::connect(copyHandBtn, &QPushButton::clicked, d, [vp, activeHand, mwGuard]() {
            if (!vp) return;
            vp->pushUndo();
            const bool fromLeft = (*activeHand == 0);
            if (fromLeft) vp->pose.handR = vp->pose.handL;
            else vp->pose.handL = vp->pose.handR;
            for (int k = 0; k < 15; ++k) {
                const int j = NanquimModel3d::fingerJoint(fromLeft, 0, 0) + k;
                vp->pose.joint[NanquimModel3d::jointMirror(j)] = vp->pose.joint[j];
            }
            vp->notifyPose();
            vp->applyPoseAndUpload();
            if (mwGuard) showToast(mwGuard, i18n("Pose da mão copiada para o outro lado"));
        });

        QObject::connect(handPresetGroup, &QButtonGroup::idClicked, d, [vp, activeHand, syncHandUiFn](int id) {
            if (!vp) return;
            vp->pushUndo();
            NanquimModel3d::HandState &h = (*activeHand == 0) ? vp->pose.handL : vp->pose.handR;
            const float keepWrist = h.wristTwistDeg;
            h = NanquimModel3d::handPreset(static_cast<NanquimModel3d::HandPose>(qBound(0, id, 5)));
            h.wristTwistDeg = keepWrist;
            NanquimModel3d::resetFingers(vp->pose, *activeHand == 0); // a pose pronta sai como no botão
            vp->notifyPose();
            if (*syncHandUiFn) (*syncHandUiFn)();
            vp->applyPoseAndUpload();
        });

        QObject::connect(slFingers, &QSlider::valueChanged, d, [vp, activeHand, activeFinger, vFin, syncJointUiFn](int val) {
            if (!vp) return;
            NanquimModel3d::HandState &h = (*activeHand == 0) ? vp->pose.handL : vp->pose.handR;
            const float c = val / 100.0f;
            if (*activeFinger > 0) {
                h.fingerCurl[*activeFinger - 1] = c;
                if (vFin) vFin->setText(QStringLiteral("%1%").arg(val));
                vp->applyPoseAndUpload();
                if (*syncJointUiFn) (*syncJointUiFn)();
                return;
            }
            // Cascata natural: indicador levemente menos fechado que mínimo, salvo em 0% ou 100%
            const float edge = 1.0f - std::abs(2.0f * c - 1.0f);
            h.fingerCurl[0] = qBound(0.0f, c - 0.05f * edge, 1.0f);
            h.fingerCurl[1] = qBound(0.0f, c,                1.0f);
            h.fingerCurl[2] = qBound(0.0f, c + 0.03f * edge, 1.0f);
            h.fingerCurl[3] = qBound(0.0f, c + 0.06f * edge, 1.0f);
            if (vFin) vFin->setText(QStringLiteral("%1%").arg(val));
            vp->applyPoseAndUpload();
        });
        QObject::connect(slSpread, &QSlider::valueChanged, d, [vp, activeHand, vSpr](int val) {
            if (!vp) return;
            NanquimModel3d::HandState &h = (*activeHand == 0) ? vp->pose.handL : vp->pose.handR;
            h.spread = val / 100.0f;
            if (vSpr) vSpr->setText(QStringLiteral("%1%").arg(val));
            vp->applyPoseAndUpload();
        });
        QObject::connect(slThumbOpp, &QSlider::valueChanged, d, [vp, activeHand, vTOpp](int val) {
            if (!vp) return;
            NanquimModel3d::HandState &h = (*activeHand == 0) ? vp->pose.handL : vp->pose.handR;
            h.thumbOppose = val / 100.0f;
            if (vTOpp) vTOpp->setText(QStringLiteral("%1%").arg(val));
            vp->applyPoseAndUpload();
        });
        QObject::connect(slThumbCurl, &QSlider::valueChanged, d, [vp, activeHand, vTCurl](int val) {
            if (!vp) return;
            NanquimModel3d::HandState &h = (*activeHand == 0) ? vp->pose.handL : vp->pose.handR;
            h.thumbCurl = val / 100.0f;
            if (vTCurl) vTCurl->setText(QStringLiteral("%1%").arg(val));
            vp->applyPoseAndUpload();
        });
        QObject::connect(slWrist, &QSlider::valueChanged, d, [vp, activeHand, vWri](int val) {
            if (!vp) return;
            NanquimModel3d::HandState &h = (*activeHand == 0) ? vp->pose.handL : vp->pose.handR;
            h.wristTwistDeg = float(val);
            if (vWri) vWri->setText(QStringLiteral("%1°").arg(val));
            vp->applyPoseAndUpload();
        });

        l->addStretch(1);
    }

    *syncRigFn = [vp, slHead, slShoulder, slLeg, slMuscle, slChest, slWaist, slHip, physiqueBox, poseTabWidget,
                  jointBox, modeBar, modePull, syncJointUiFn, syncLensFn]() {
        const bool hasRig = vp->model.valid && vp->model.skinned && vp->model.rig.hasBodyRig();
        const bool hasBody = hasRig && !vp->model.jointGroup.isEmpty(); // físico precisa do rig completo
        if (*syncLensFn) (*syncLensFn)(); // trocar para o busto volta à lente de fábrica
        if (slHead) slHead->setEnabled(hasRig);
        if (slShoulder) slShoulder->setEnabled(hasRig);
        if (slLeg) slLeg->setEnabled(hasRig);
        for (QSlider *sl : {slMuscle, slChest, slWaist, slHip}) {
            if (sl) sl->setEnabled(hasBody);
        }
        if (physiqueBox) physiqueBox->setEnabled(hasBody);
        if (poseTabWidget) poseTabWidget->setEnabled(hasRig);
        // Articulações precisam do esqueleto completo (o Busto não tem)
        if (jointBox) jointBox->setVisible(hasBody);
        if (modeBar) modeBar->setVisible(hasBody);
        if (!hasBody && vp->poseMode == 1) {
            vp->poseMode = 0;
            if (modePull) modePull->setChecked(true);
        }
        if (*syncJointUiFn) (*syncJointUiFn)();
    };

    // ---- Ligações entre a tela 3D e o painel ----
    *syncUndoFn = [vp, undoBtn, redoBtn]() {
        undoBtn->setEnabled(vp->canUndo());
        redoBtn->setEnabled(vp->canRedo());
    };
    QObject::connect(undoBtn, &QPushButton::clicked, d, [vp, syncUndoFn]() { vp->undo(); if (*syncUndoFn) (*syncUndoFn)(); });
    QObject::connect(redoBtn, &QPushButton::clicked, d, [vp, syncUndoFn]() { vp->redo(); if (*syncUndoFn) (*syncUndoFn)(); });
    vp->onJointChanged = [syncJointUiFn, syncUndoFn]() {
        if (*syncJointUiFn) (*syncJointUiFn)();
        if (*syncUndoFn) (*syncUndoFn)();
    };
    vp->onPoseChanged = [syncHandUiFn, syncUndoFn]() {
        if (*syncHandUiFn) (*syncHandUiFn)();
        if (*syncUndoFn) (*syncUndoFn)();
    };
    QObject::connect(modeGroup, &QButtonGroup::idClicked, d, [vp, tabGroup, syncJointUiFn](int id) {
        vp->poseMode = id;
        vp->update();
        // Girar articulações abre a aba Pose, onde ficam os controles finos
        if (id == 1 && tabGroup->button(1)) tabGroup->button(1)->click();
        if (*syncJointUiFn) (*syncJointUiFn)();
    });
    (*syncUndoFn)();

    // ==================== ABA 3: LUZ E ESTILO ====================
    {
        QVBoxLayout *l = nullptr;
        QWidget *host = makeTabScroll(l);
        l->addWidget(nqLabel(i18n("Estilo visual"), "nqItem", host));

        QButtonGroup *styleGroup = new QButtonGroup(host);
        {
            // 2 x 2: quatro chips numa linha não cabem na coluna lateral
            QGridLayout *sg = new QGridLayout();
            sg->setSpacing(8);
            const QStringList styleNames = {
                i18n("Argila suave"), i18n("3 Tons Mangá"), i18n("Linha azul"), i18n("Boneco articulado")
            };
            for (int i = 0; i < styleNames.size(); ++i) {
                QPushButton *c = nqChip(styleNames[i], host, styleGroup, i);
                c->setChecked(i == 0);
                sg->addWidget(c, i / 2, i % 2);
            }
            l->addLayout(sg);
        }
        QObject::connect(styleGroup, &QButtonGroup::idClicked, d, [vp](int id) {
            vp->renderStyle = static_cast<NanquimModel3d::RenderStyle>(qBound(0, id, 3));
            vp->update();
        });

        l->addWidget(nqDivider(host));
        l->addWidget(nqLabel(i18n("Direção da luz (arraste na esfera)"), "nqItem", host));

        QHBoxLayout *lightRow = new QHBoxLayout();
        lightRow->setSpacing(12);
        NanquimModel3d::LightSphereWidget *sphere = new NanquimModel3d::LightSphereWidget(host);
        sphere->onLightChanged = [vp](const QVector3D &dir) {
            vp->lightDir = dir;
            vp->update();
        };
        QVBoxLayout *lightInfo = new QVBoxLayout();
        lightInfo->setSpacing(8);
        QLabel *ltip = nqLabel(i18n("Arraste dentro do círculo para luz frontal ou na borda para contraluz."), "nqSmall", host, true);
        ltip->setWordWrap(true);
        QCheckBox *chkRim = new QCheckBox(i18n("Luz de recorte (contraluz)"), host);
        chkRim->setChecked(true);
        QObject::connect(chkRim, &QCheckBox::toggled, d, [vp](bool on) {
            vp->rimLight = on;
            vp->update();
        });
        lightInfo->addWidget(ltip);
        lightInfo->addWidget(chkRim);
        lightInfo->addStretch(1);
        lightRow->addWidget(sphere);
        lightRow->addLayout(lightInfo, 1);
        l->addLayout(lightRow);

        l->addWidget(nqDivider(host));
        QLabel *lensTitle = nqLabel(i18n("Lente e perspectiva"), "nqItem", host);
        l->addWidget(lensTitle);
        auto addLensSlider = [&](const QString &lbl, int mn, int mx, const QString &unit, QSlider *&outS, QLabel *&outV) {
            QHBoxLayout *r = new QHBoxLayout();
            r->setSpacing(8);
            QLabel *tl = nqLabel(lbl, "nqSmall", host);
            tl->setFixedWidth(88);
            outS = new QSlider(Qt::Horizontal, host);
            outS->setRange(mn, mx);
            outS->setProperty("nanquimSliderUnit", unit);
            outV = nqLabel(QString(), "nqSmall", host);
            outV->setFixedWidth(50);
            outV->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            r->addWidget(tl);
            r->addWidget(outS, 1);
            r->addWidget(outV);
            l->addLayout(r);
        };
        QSlider *slLens = nullptr, *slFish = nullptr;
        QLabel *vlLens = nullptr, *vlFish = nullptr;
        addLensSlider(i18n("Lente"), 8, 85, QStringLiteral(" mm"), slLens, vlLens);
        addLensSlider(i18n("Olho de Peixe"), 0, 100, QStringLiteral("%"), slFish, vlFish);
        *syncLensFn = [vp, slLens, slFish, vlLens, vlFish]() {
            const QSignalBlocker b1(slLens), b2(slFish);
            slLens->setValue(qRound(vp->focalMm));
            slFish->setValue(qRound(vp->fisheye * 100.0f));
            vlLens->setText(QStringLiteral("%1 mm").arg(qRound(vp->focalMm)));
            vlFish->setText(QStringLiteral("%1%").arg(qRound(vp->fisheye * 100.0f)));
        };
        (*syncLensFn)();
        QObject::connect(slLens, &QSlider::valueChanged, d, [vp, vlLens](int v) {
            vp->focalMm = float(v);
            vlLens->setText(QStringLiteral("%1 mm").arg(v));
            vp->update();
        });
        QObject::connect(slFish, &QSlider::valueChanged, d, [vp, vlFish](int v) {
            vp->fisheye = v / 100.0f;
            vlFish->setText(QStringLiteral("%1%").arg(v));
            vp->update();
        });

        QCheckBox *chkGrid = new QCheckBox(i18n("Grade de perspectiva"), host);
        QObject::connect(chkGrid, &QCheckBox::toggled, d, [vp](bool on) {
            vp->showGrid = on;
            vp->update();
        });
        l->addWidget(chkGrid);

        // A lente só exagera o corpo com a câmera bem perto: estes já chegam na distância certa
        l->addWidget(nqLabel(i18n("Olho de peixe de perto"), "nqSmall", host));
        QGridLayout *fishGrid = new QGridLayout();
        fishGrid->setSpacing(6);
        auto fishShot = [vp, chkGrid, syncLensFn, syncHandUiFn](NanquimModel3d::Model3dViewport::FishShot shot) {
            if (shot == NanquimModel3d::Model3dViewport::FishFist && vp->model.skinned) {
                vp->pushUndo();
                const NanquimModel3d::PoseParams body = vp->pose;
                vp->pose = NanquimModel3d::posePreset(3);
                vp->pose.copyBodyFrom(body);
                if (*syncHandUiFn) (*syncHandUiFn)();
                vp->applyPoseAndUpload();
                vp->notifyPose();
            }
            vp->fishShot(shot);
            chkGrid->setChecked(true);
            if (*syncLensFn) (*syncLensFn)();
        };
        const QStringList shotNames = {i18n("De cima"), i18n("De baixo"), i18n("Soco na lente"), i18n("Rosto")};
        for (int i = 0; i < shotNames.size(); ++i) {
            QPushButton *sb = nqButton(shotNames[i], host);
            sb->setStyleSheet(QStringLiteral("padding: 0 8px; min-height: 38px; font-size: 12px;"));
            QObject::connect(sb, &QPushButton::clicked, d, [fishShot, i]() {
                fishShot(static_cast<NanquimModel3d::Model3dViewport::FishShot>(i));
            });
            fishGrid->addWidget(sb, i / 2, i % 2);
        }
        l->addLayout(fishGrid);
        QObject::connect(fishBtn, &QPushButton::clicked, d, [fishShot, tabGroup, tabs, lensTitle]() {
            fishShot(NanquimModel3d::Model3dViewport::FishBelow);
            if (tabGroup->button(2)) tabGroup->button(2)->click();
            // depois que a aba aparece, a parte da lente sobe para o alto da coluna
            QTimer::singleShot(0, lensTitle, [tabs, lensTitle]() {
                if (auto *sa = qobject_cast<QScrollArea*>(tabs->currentWidget())) {
                    sa->verticalScrollBar()->setValue(lensTitle->y() - 4);
                }
            });
        });

        // Guias de anatomia: liga/desliga por grupo (o botão "Guias" embaixo do visor mostra ou esconde todas)
        l->addWidget(nqDivider(host));
        l->addWidget(nqLabel(i18n("Guias de anatomia"), "nqItem", host));
        QLabel *gtip = nqLabel(i18n("Ligue \"Guias\" embaixo do visor. Elas acompanham a pose, os sliders de proporção e a câmera."), "nqSmall", host);
        gtip->setWordWrap(true);
        l->addWidget(gtip);
        const struct { const char *label; int flag; } guideItems[] = {
            {"Linha de ação", NanquimModel3d::GuideAction},
            {"Volumes: crânio, caixa torácica e pelve", NanquimModel3d::GuideVolumes},
            {"Inclinação de ombros e quadril", NanquimModel3d::GuideTilt},
            {"Eixos dos membros e articulações", NanquimModel3d::GuideSkeleton},
            {"Régua de proporção em cabeças", NanquimModel3d::GuideRuler},
            {"Rosto (Loomis) no busto", NanquimModel3d::GuideFace},
        };
        for (const auto &gi : guideItems) {
            QCheckBox *cb = new QCheckBox(i18n(gi.label), host);
            cb->setChecked(vp->guideFlags & gi.flag);
            const int flag = gi.flag;
            QObject::connect(cb, &QCheckBox::toggled, d, [vp, flag, chkGuides](bool on) {
                vp->guideFlags = on ? (vp->guideFlags | flag) : (vp->guideFlags & ~flag);
                if (on && !chkGuides->isChecked()) chkGuides->setChecked(true);
                vp->update();
            });
            l->addWidget(cb);
        }
        QCheckBox *chkGuideDraft = new QCheckBox(i18n("Incluir as guias no rascunho azul"), host);
        chkGuideDraft->setChecked(false);
        QObject::connect(chkGuideDraft, &QCheckBox::toggled, d, [vp](bool on) { vp->guidesInDraft = on; });
        l->addWidget(chkGuideDraft);
        l->addStretch(1);
    }

    QObject::connect(tabGroup, &QButtonGroup::idClicked, tabs, &QStackedWidget::setCurrentIndex);

    // --- Rodapé: Cancelar | Mandar p/ Referência | Aplicar rascunho azul ---
    QHBoxLayout *foot = new QHBoxLayout();
    foot->setSpacing(10);
    QPushButton *cancelBtn = nqButton(i18n("Cancelar"), d, "nqGhost");
    QPushButton *refBtn    = nqButton(i18n("Mandar p/ Referência"), d);
    QPushButton *stampBtn  = nqButton(i18n("Aplicar rascunho azul"), d, "nqPrimary");
    foot->addWidget(cancelBtn);
    foot->addStretch(1);
    foot->addWidget(refBtn);
    foot->addWidget(stampBtn);
    root->addLayout(foot);

    QObject::connect(cancelBtn, &QPushButton::clicked, d, &QDialog::reject);

    QObject::connect(refBtn, &QPushButton::clicked, d, [mwGuard, d, vp]() {
        if (!mwGuard || !vp->model.valid) return;
        const QImage snap = vp->captureCleanReference();
        if (snap.isNull()) return;
        const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/subview-3d");
        QDir().mkpath(dirPath);
        const QString filePath = dirPath + QStringLiteral("/ref3d_%1.png").arg(QDateTime::currentMSecsSinceEpoch());
        if (snap.save(filePath, "PNG")) {
            d->accept();
            if (auto *sv = ensureSubView(mwGuard)) {
                sv->addImages({filePath});
                sv->setUserOpen(true);
                sv->clampInsideParent();
                sv->show();
                sv->raise();
                syncFocusPanelButtons(mwGuard);
            }
            showToast(mwGuard, i18n("Ângulo 3D enviado para a Janela de Referência"));
        }
    });

    QObject::connect(stampBtn, &QPushButton::clicked, d, [mwGuard, d, vp]() {
        if (!mwGuard || !vp->model.valid) return;
        KisView *v = mwGuard->activeView();
        KisViewManager *m = mwGuard->viewManager();
        if (!v || !v->image() || !m) return;
        KisImageSP imgSp = v->image();

        KisSelectionSP activeSel;
        const QRect target = nanquimStampRect(m, imgSp, &activeSel);
        if (target.isEmpty()) return;

        const bool withGrid = vp->showGrid;
        QImage gridImg;
        const QImage stampImg = vp->captureBlueDraft(target.size(), withGrid ? &gridImg : nullptr);
        d->accept();
        if (stampImg.isNull()) return;

        KisNodeSP active = m->activeNode();
        KisNodeSP parent = (active && active->parent()) ? active->parent() : KisNodeSP(imgSp->root());
        KisNodeSP above = (active && active->parent()) ? active : parent->lastChild();
        KisNodeCommandsAdapter adapter(m);
        auto addDraft = [&](const QString &name, const QImage &img) {
            KisPaintLayerSP layer = new KisPaintLayer(imgSp, name, OPACITY_OPAQUE_U8);
            if (activeSel) {
                KisPaintDeviceSP tmp = new KisPaintDevice(imgSp->colorSpace());
                tmp->convertFromQImage(img, nullptr, target.x(), target.y());
                KisPainter painter(layer->paintDevice(), activeSel);
                painter.bitBlt(target.x(), target.y(), tmp, target.x(), target.y(), target.width(), target.height());
                painter.end();
            } else {
                layer->paintDevice()->convertFromQImage(img, nullptr, target.x(), target.y());
            }
            adapter.addNode(layer, parent, above);
            above = layer;
        };
        // A grade vai numa camada só dela, embaixo do corpo, para poder ser escondida
        if (withGrid) addDraft(i18n("Rascunho — Grade de perspectiva"), gridImg);
        addDraft(i18n("Rascunho azul — Modelo 3D"), stampImg);
        showToast(mwGuard, withGrid
            ? i18n("Modelo 3D e grade aplicados em rascunho azul (ignorados ao exportar)")
            : i18n("Modelo 3D aplicado em rascunho azul (ignorado ao exportar)"));
    });

    // Carrega o modelo Masculino assim que o diálogo abrir
    QTimer::singleShot(0, d, [loadBundled]() {
        loadBundled(QStringLiteral("Male_Base_Rigged.glb"), QStringLiteral("Masculino"));
    });
    d->open();
}
