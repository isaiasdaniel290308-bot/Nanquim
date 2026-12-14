/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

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
        i18n("Puxe as alças para posar · arraste fora para girar · pinça para zoom"),
        i18n("Estúdio 3D (Corpo e Rosto)")));

    QHBoxLayout *body = new QHBoxLayout();
    body->setSpacing(14);
    root->addLayout(body, 1);

    // --- Coluna esquerda: Visor OpenGL ES + ângulos rápidos ---
    QVBoxLayout *leftCol = new QVBoxLayout();
    leftCol->setSpacing(8);
    NanquimModel3d::Model3dViewport *vp = new NanquimModel3d::Model3dViewport(d);
    leftCol->addWidget(vp, 1);

    QHBoxLayout *camBar = new QHBoxLayout();
    camBar->setSpacing(6);
    auto addViewBtn = [&](const QString &lbl, float yaw, float pitch, float focal, float distMult) {
        QPushButton *b = nqButton(lbl, d);
        b->setStyleSheet(QStringLiteral("padding: 0 11px; min-height: 36px; font-size: 12px;"));
        QObject::connect(b, &QPushButton::clicked, d, [vp, yaw, pitch, focal, distMult]() {
            const float h = qMax(0.2f, vp->model.bboxMax.y() - vp->model.bboxMin.y());
            vp->yawDeg = yaw;
            vp->pitchDeg = pitch;
            vp->focalMm = focal;
            vp->dist = h * distMult;
            vp->target = (vp->model.bboxMin + vp->model.bboxMax) * 0.5f;
            vp->update();
        });
        camBar->addWidget(b);
    };
    addViewBtn(i18n("Frente"),     0.0f,   4.0f, 40.0f, 1.95f);
    addViewBtn(i18n("3/4"),       28.0f,   8.0f, 40.0f, 1.95f);
    addViewBtn(i18n("De cima"),   24.0f,  38.0f, 30.0f, 1.85f);
    addViewBtn(i18n("Herói 24mm"), 20.0f, -22.0f, 24.0f, 1.55f);
    camBar->addStretch(1);

    QCheckBox *chkHandles = new QCheckBox(i18n("Mostrar alças"), d);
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
        sa->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        sa->setProperty("nanquimSmooth", true);
        tuneSmoothScroller(KisKineticScroller::createPreconfiguredScroller(sa));
        QWidget *host = new QWidget(sa);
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
    QWidget *poseTabWidget = nullptr;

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
            if (id == 0) loadBundled(QStringLiteral("Male_Base_Rigged.glb"), QStringLiteral("Masculino"));
            else if (id == 1) loadBundled(QStringLiteral("Female_Base_Rigged.glb"), QStringLiteral("Feminino"));
            else loadBundled(QStringLiteral("Face_Bust_Study.glb"), QStringLiteral("Busto / Rosto"));
        });

        QPushButton *openGlbBtn = nqButton(i18n("Abrir arquivo .glb do aparelho…"), host);
        openGlbBtn->setStyleSheet(QStringLiteral("min-height: 38px; font-size: 12px;"));
        QObject::connect(openGlbBtn, &QPushButton::clicked, d, [mwGuard, vp, syncRigFn]() {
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
                showToast(mwGuard, i18n("Modelo 3D carregado"));
            } else {
                showToast(mwGuard, i18n("Não foi possível ler este .glb"));
            }
        });
        l->addWidget(openGlbBtn);

        l->addWidget(nqDivider(host));
        l->addWidget(nqLabel(i18n("Proporções rápidas (corpos)"), "nqItem", host));

        auto addPropSlider = [&](const QString &lbl, int mn, int mx, int defVal, QSlider *&outS, QLabel *&outV) {
            QHBoxLayout *r = new QHBoxLayout();
            r->setSpacing(8);
            QLabel *tl = nqLabel(lbl, "nqSmall", host);
            tl->setFixedWidth(74);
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
        addPropSlider(i18n("Cabeça"),  80, 125, 100, slHead, vlHead);
        addPropSlider(i18n("Ombros"),  82, 122, 100, slShoulder, vlShoulder);
        addPropSlider(i18n("Pernas"),  85, 118, 100, slLeg, vlLeg);

        QObject::connect(slHead, &QSlider::valueChanged, d, [vp, vlHead](int v) {
            vp->pose.headScale = v / 100.0f;
            vlHead->setText(QStringLiteral("%1%").arg(v));
            vp->applyPoseAndUpload();
        });
        QObject::connect(slShoulder, &QSlider::valueChanged, d, [vp, vlShoulder](int v) {
            vp->pose.shoulderScale = v / 100.0f;
            vlShoulder->setText(QStringLiteral("%1%").arg(v));
            vp->applyPoseAndUpload();
        });
        QObject::connect(slLeg, &QSlider::valueChanged, d, [vp, vlLeg](int v) {
            vp->pose.legScale = v / 100.0f;
            vlLeg->setText(QStringLiteral("%1%").arg(v));
            vp->applyPoseAndUpload();
        });

        l->addStretch(1);
    }

    // ==================== ABA 2: POSE E MÃOS ====================
    {
        QVBoxLayout *l = nullptr;
        poseTabWidget = makeTabScroll(l);
        l->addWidget(nqLabel(i18n("Poses prontas"), "nqItem", poseTabWidget));

        QGridLayout *pg = new QGridLayout();
        pg->setSpacing(6);
        const char *poseNames[6] = {"Neutro", "Em pé", "Corrida", "Soco (escorço)", "Luta", "Sentado"};
        for (int i = 0; i < 6; ++i) {
            QPushButton *pb = nqButton(i18n(poseNames[i]), poseTabWidget);
            pb->setStyleSheet(QStringLiteral("padding: 0 8px; min-height: 38px; font-size: 12px;"));
            QObject::connect(pb, &QPushButton::clicked, d, [vp, i, syncHandUiFn]() {
                const float hs = vp->pose.headScale;
                const float ss = vp->pose.shoulderScale;
                const float ls = vp->pose.legScale;
                vp->pose = NanquimModel3d::posePreset(i);
                vp->pose.headScale = hs;
                vp->pose.shoulderScale = ss;
                vp->pose.legScale = ls;
                if (i == 3) {
                    vp->yawDeg = -14.0f;
                    vp->pitchDeg = 4.0f;
                    vp->focalMm = 24.0f;
                }
                if (*syncHandUiFn) (*syncHandUiFn)();
                vp->applyPoseAndUpload();
            });
            pg->addWidget(pb, i / 3, i % 3);
        }
        l->addLayout(pg);

        QHBoxLayout *poseActs = new QHBoxLayout();
        poseActs->setSpacing(6);
        QPushButton *mirBtn = nqButton(i18n("Espelhar pose ⇄"), poseTabWidget);
        QPushButton *rstBtn = nqButton(i18n("Zerar pose"), poseTabWidget);
        mirBtn->setStyleSheet(QStringLiteral("min-height: 36px; font-size: 12px;"));
        rstBtn->setStyleSheet(QStringLiteral("min-height: 36px; font-size: 12px;"));
        QObject::connect(mirBtn, &QPushButton::clicked, d, [vp, syncHandUiFn]() {
            vp->pose.mirrorPose();
            if (*syncHandUiFn) (*syncHandUiFn)();
            vp->applyPoseAndUpload();
        });
        QObject::connect(rstBtn, &QPushButton::clicked, d, [vp, syncHandUiFn]() {
            vp->pose.resetPoseOnly();
            if (*syncHandUiFn) (*syncHandUiFn)();
            vp->applyPoseAndUpload();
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
        QPushButton *copyHandBtn = nqButton(i18n("Copiar p/ outra ⇄"), poseTabWidget);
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
        };

        QSlider *slFingers = nullptr, *slSpread = nullptr, *slThumbOpp = nullptr, *slThumbCurl = nullptr, *slWrist = nullptr;
        QLabel  *vlFingers = nullptr, *vlSpread = nullptr, *vlThumbOpp = nullptr, *vlThumbCurl = nullptr, *vlWrist = nullptr;
        addHandSlider(i18n("Fechar dedos"),   0, 100, 28, QStringLiteral("%"), slFingers,   vlFingers);
        addHandSlider(i18n("Abrir leque"),  -20, 100,  8, QStringLiteral("%"), slSpread,    vlSpread);
        addHandSlider(i18n("Polegar (base)"), 0, 100, 28, QStringLiteral("%"), slThumbOpp,  vlThumbOpp);
        addHandSlider(i18n("Polegar (dobra)"),0, 100, 20, QStringLiteral("%"), slThumbCurl, vlThumbCurl);
        addHandSlider(i18n("Giro punho"),   -90,  90,  0, QStringLiteral("°"), slWrist,     vlWrist);

        QPointer<QButtonGroup> hpGroupGuard(handPresetGroup);
        QPointer<QSlider> sFin(slFingers), sSpr(slSpread), sTOpp(slThumbOpp), sTCurl(slThumbCurl), sWri(slWrist);
        QPointer<QLabel>  vFin(vlFingers), vSpr(vlSpread), vTOpp(vlThumbOpp), vTCurl(vlThumbCurl), vWri(vlWrist);

        *syncHandUiFn = [vp, activeHand, hpGroupGuard, sFin, sSpr, sTOpp, sTCurl, sWri,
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
            setSl(sFin,   vFin,   qRound(h.averageFingerCurl() * 100.0f), QStringLiteral("%"));
            setSl(sSpr,   vSpr,   qRound(h.spread * 100.0f),              QStringLiteral("%"));
            setSl(sTOpp,  vTOpp,  qRound(h.thumbOppose * 100.0f),         QStringLiteral("%"));
            setSl(sTCurl, vTCurl, qRound(h.thumbCurl * 100.0f),           QStringLiteral("%"));
            setSl(sWri,   vWri,   qRound(h.wristTwistDeg),                QStringLiteral("°"));
        };

        QObject::connect(handSideGroup, &QButtonGroup::idClicked, d, [activeHand, syncHandUiFn](int id) {
            *activeHand = (id == 1) ? 1 : 0;
            if (*syncHandUiFn) (*syncHandUiFn)();
        });

        QObject::connect(copyHandBtn, &QPushButton::clicked, d, [vp, activeHand, mwGuard]() {
            if (!vp) return;
            if (*activeHand == 0) vp->pose.handR = vp->pose.handL;
            else vp->pose.handL = vp->pose.handR;
            vp->applyPoseAndUpload();
            if (mwGuard) showToast(mwGuard, i18n("Pose da mão copiada para o outro lado"));
        });

        QObject::connect(handPresetGroup, &QButtonGroup::idClicked, d, [vp, activeHand, syncHandUiFn](int id) {
            if (!vp) return;
            NanquimModel3d::HandState &h = (*activeHand == 0) ? vp->pose.handL : vp->pose.handR;
            const float keepWrist = h.wristTwistDeg;
            h = NanquimModel3d::handPreset(static_cast<NanquimModel3d::HandPose>(qBound(0, id, 5)));
            h.wristTwistDeg = keepWrist;
            if (*syncHandUiFn) (*syncHandUiFn)();
            vp->applyPoseAndUpload();
        });

        QObject::connect(slFingers, &QSlider::valueChanged, d, [vp, activeHand, vFin](int val) {
            if (!vp) return;
            NanquimModel3d::HandState &h = (*activeHand == 0) ? vp->pose.handL : vp->pose.handR;
            const float c = val / 100.0f;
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

    *syncRigFn = [vp, slHead, slShoulder, slLeg, poseTabWidget]() {
        const bool hasRig = vp->model.valid && vp->model.skinned && vp->model.rig.hasBodyRig();
        if (slHead) slHead->setEnabled(hasRig);
        if (slShoulder) slShoulder->setEnabled(hasRig);
        if (slLeg) slLeg->setEnabled(hasRig);
        if (poseTabWidget) poseTabWidget->setEnabled(hasRig);
    };

    // ==================== ABA 3: LUZ E ESTILO ====================
    {
        QVBoxLayout *l = nullptr;
        QWidget *host = makeTabScroll(l);
        l->addWidget(nqLabel(i18n("Estilo visual"), "nqItem", host));

        QButtonGroup *styleGroup = new QButtonGroup(host);
        l->addLayout(chipRow(host, styleGroup, {
            i18n("Argila suave"), i18n("3 Tons Mangá"), i18n("Linha azul")
        }, 0));
        QObject::connect(styleGroup, &QButtonGroup::idClicked, d, [vp](int id) {
            vp->renderStyle = static_cast<NanquimModel3d::RenderStyle>(qBound(0, id, 2));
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
        QLabel *ltip = nqLabel(i18n("Arraste dentro do círculo para luz frontal ou na borda para contraluz."), "nqSmall", host);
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
        QHBoxLayout *lensRow = new QHBoxLayout();
        lensRow->setSpacing(8);
        QLabel *ll = nqLabel(i18n("Lente"), "nqSmall", host);
        ll->setFixedWidth(52);
        QSlider *slLens = new QSlider(Qt::Horizontal, host);
        slLens->setRange(18, 85);
        slLens->setValue(40);
        slLens->setProperty("nanquimSliderUnit", QStringLiteral(" mm"));
        QLabel *vlLens = nqLabel(QStringLiteral("40 mm"), "nqSmall", host);
        vlLens->setFixedWidth(50);
        vlLens->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QObject::connect(slLens, &QSlider::valueChanged, d, [vp, vlLens](int v) {
            vp->focalMm = float(v);
            vlLens->setText(QStringLiteral("%1 mm").arg(v));
            vp->update();
        });
        lensRow->addWidget(ll);
        lensRow->addWidget(slLens, 1);
        lensRow->addWidget(vlLens);
        l->addLayout(lensRow);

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

        KisSelectionSP activeSel = m->selection();
        if (!activeSel) activeSel = imgSp->globalSelection();
        QRect target = imgSp->bounds();
        bool clipped = false;
        if (activeSel) {
            const QRect sr = activeSel->selectedExactRect().intersected(imgSp->bounds());
            if (sr.width() >= 16 && sr.height() >= 16) {
                target = sr;
                clipped = true;
            }
        }
        if (target.isEmpty()) return;

        const QImage stampImg = vp->captureBlueDraft(target.size());
        d->accept();
        if (stampImg.isNull()) return;

        KisPaintLayerSP layer = new KisPaintLayer(imgSp, i18n("Rascunho azul — Modelo 3D"), OPACITY_OPAQUE_U8);
        if (clipped) {
            KisPaintDeviceSP tmp = new KisPaintDevice(imgSp->colorSpace());
            tmp->convertFromQImage(stampImg, nullptr, target.x(), target.y());
            KisPainter painter(layer->paintDevice(), activeSel);
            painter.bitBlt(target.x(), target.y(), tmp, target.x(), target.y(), target.width(), target.height());
            painter.end();
        } else {
            layer->paintDevice()->convertFromQImage(stampImg, nullptr, target.x(), target.y());
        }

        KisNodeSP active = m->activeNode();
        KisNodeSP parent = (active && active->parent()) ? active->parent() : KisNodeSP(imgSp->root());
        KisNodeSP above = (active && active->parent()) ? active : parent->lastChild();
        KisNodeCommandsAdapter adapter(m);
        adapter.addNode(layer, parent, above);
        showToast(mwGuard, i18n("Modelo 3D aplicado em rascunho azul (ignorado ao exportar)"));
    });

    // Carrega o modelo Masculino assim que o diálogo abrir
    QTimer::singleShot(0, d, [loadBundled]() {
        loadBundled(QStringLiteral("Male_Base_Rigged.glb"), QStringLiteral("Masculino"));
    });
    d->open();
}
