/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

void showScene3dSheet(KisMainWindow *mw)
{
    if (!mw) return;
    KisView *view = mw->activeView();
    KisViewManager *vm = mw->viewManager();
    if (!view || !view->image() || !vm) {
        showToast(mw, i18n("Abra uma página primeiro para montar o cenário 3D"));
        return;
    }

    // Descobre se há um requadro selecionado para já enquadrar a câmera na proporção exata dele
    KisImageSP initImg = view->image();
    QRect initRect = initImg->bounds();
    // Aberto com um cenário da página em mãos, mostra a cena dele e atualiza a própria camada
    const KisNodeSP editing = currentScene3dLayer(mw);
    const QJsonObject editState = model3dState(initImg, editing, SCENE3D_NOTE);
    const QString editId = editing ? editing->uuid().toString() : QString();
    bool hasPanelSel = false;
    if (editing) {
        initRect = model3dArea(editState, initImg->size());
    } else {
        KisSelectionSP sel = vm->selection();
        if (!sel) sel = initImg->globalSelection();
        if (sel) {
            const QRect sr = sel->selectedExactRect().intersected(initImg->bounds());
            if (sr.width() >= 16 && sr.height() >= 16) {
                initRect = sr;
                hasPanelSel = true;
            }
        }
    }

    QDialog *d = makeSheet(mw, qMin(mw->width() - 32, 1120), qMin(mw->height() - 28, 720));
    QVBoxLayout *root = new QVBoxLayout(d);
    root->setContentsMargins(20, 16, 20, 16);
    root->setSpacing(10);
    root->addLayout(sheetHeader(d,
        editing ? i18n("O cenário que está na página")
                : hasPanelSel ? i18n("Enquadrado na seleção ativa") : i18n("Perspectiva, prédios e manequins"),
        i18n("Cenário 3D")));

    QHBoxLayout *body = new QHBoxLayout();
    body->setSpacing(14);
    root->addLayout(body, 1);

    // --- Coluna esquerda: visor 3D + barra de modo de toque, desfazer e ângulos rápidos ---
    QVBoxLayout *leftCol = new QVBoxLayout();
    leftCol->setSpacing(8);
    NanquimScene3d::Scene3dViewport *vp = new NanquimScene3d::Scene3dViewport(d);
    vp->frameAspect = double(initRect.width()) / qMax(1, initRect.height());
    if (editing) vp->fromJson(editState);
    else vp->look = qBound(0, rememberedSettings().readEntry("cenario.jeito", int(NanquimScene3d::LookGray)), 2);
    leftCol->addWidget(vp, 1);

    // Salva automaticamente a última cena ao fechar (aplicando ou cancelando)
    QObject::connect(d, &QDialog::finished, d, [vp](int) {
        NanquimScene3d::saveLastScene(vp->camera, vp->objects);
    });

    auto syncInspector = std::make_shared<std::function<void()>>();
    auto syncCameraUi = std::make_shared<std::function<void()>>();

    QHBoxLayout *dragBar = new QHBoxLayout();
    dragBar->setSpacing(6);
    QButtonGroup *dragGroup = new QButtonGroup(d);
    dragBar->addLayout(chipRow(d, dragGroup, {
        i18n("Girar"),
        i18n("Mover"),
        i18n("Arrastar")
    }, 0));

    QPushButton *undoBtn = nqButton(i18n("Desfazer"), d);
    undoBtn->setStyleSheet(QStringLiteral("padding: 0 10px; min-height: 36px; font-size: 12px;"));
    undoBtn->setEnabled(false);
    QObject::connect(undoBtn, &QPushButton::clicked, d, [vp]() { vp->undo(); });
    vp->onUndoChanged = [vp, undoBtn]() { undoBtn->setEnabled(vp->canUndo()); };
    dragBar->addWidget(undoBtn);

    dragBar->addStretch(1);

    auto addCamShot = [&](const QString &lbl, double yaw, bool keepYaw, double pitch, double eyeY, double fish, double roll) {
        QPushButton *b = nqButton(lbl, d);
        b->setStyleSheet(QStringLiteral("padding: 0 9px; min-height: 36px; font-size: 12px;"));
        QObject::connect(b, &QPushButton::clicked, d, [vp, syncCameraUi, yaw, keepYaw, pitch, eyeY, fish, roll]() {
            if (!keepYaw) vp->camera.yawDeg = yaw;
            vp->camera.pitchDeg = pitch;
            vp->camera.rollDeg = roll;
            vp->camera.fisheye = fish;
            // olhando para cima de longe, a câmera ficaria embaixo do chão: sobe a mira até ela ficar rente
            const double rise = vp->camera.firstPerson ? 0.0 : vp->camera.dist * std::sin(qDegreesToRadians(-pitch));
            vp->camera.target.y = qMax(eyeY, 0.35 + rise);
            vp->update();
            if (*syncCameraUi) (*syncCameraUi)();
            if (vp->onCameraChanged) vp->onCameraChanged();
        });
        dragBar->addWidget(b);
    };
    addCamShot(i18n("Olhos"),    32.0, true,   4.0, 1.55, 0.00,   0.0);
    addCamShot(i18n("De cima"),  36.0, true,  28.0, 1.00, 0.00,   0.0);
    addCamShot(i18n("De baixo"), 26.0, true, -20.0, 2.20, 0.00,   0.0);
    addCamShot(i18n("1 Ponto"),   0.0, false,  5.0, 1.50, 0.00,   0.0);
    addCamShot(i18n("Peixe"),    24.0, true, -14.0, 2.40, 0.80, -10.0);
    leftCol->addLayout(dragBar);
    body->addLayout(leftCol, 1);

    QObject::connect(dragGroup, &QButtonGroup::idClicked, d, [vp](int id) {
        vp->tool = static_cast<NanquimScene3d::Scene3dViewport::DragTool>(qBound(0, id, 2));
    });

    // --- Coluna direita: 3 abas limpas (Bloco | Cena | Câmera & Luz) ---
    QVBoxLayout *rightCol = new QVBoxLayout();
    rightCol->setSpacing(8);

    QButtonGroup *tabGroup = new QButtonGroup(d);
    rightCol->addLayout(chipRow(d, tabGroup, {
        i18n("Bloco"),
        i18n("Cena"),
        i18n("Câmera e Luz")
    }, 0));

    QStackedWidget *tabStack = new QStackedWidget(d);
    tabStack->setFixedWidth(388);
    rightCol->addWidget(tabStack, 1);
    body->addLayout(rightCol);

    QObject::connect(tabGroup, &QButtonGroup::idClicked, d, [tabStack](int id) {
        tabStack->setCurrentIndex(qBound(0, id, 2));
    });

    auto makeTabScroll = [&](QVBoxLayout *&outLayout, QWidget *&outHost) {
        QScrollArea *sa = new QScrollArea(tabStack);
        sa->setWidgetResizable(true);
        sa->setFrameShape(QFrame::NoFrame);
        sa->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        sa->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
        sa->viewport()->setAutoFillBackground(false);
        sa->setProperty("nanquimSmooth", true);
        tuneSmoothScroller(KisKineticScroller::createPreconfiguredScroller(sa));
        outHost = new QWidget(sa);
        // com o nome: sem ele o fundo transparente valia para os botões de dentro, e o escolhido sumia
        outHost->setObjectName(QStringLiteral("nqTabHost"));
        outHost->setStyleSheet(QStringLiteral("#nqTabHost { background: transparent; }"));
        outLayout = new QVBoxLayout(outHost);
        outLayout->setContentsMargins(2, 2, 8, 8);
        outLayout->setSpacing(9);
        sa->setWidget(outHost);
        tabStack->addWidget(sa);
    };

    auto makeSliderRow = [&](QWidget *parentHost, QVBoxLayout *parentLay, const QString &lbl,
                             int minVal, int maxVal, const QString &initText,
                             const QString &unit, double scale,
                             QSlider *&outSlider, QLabel *&outVal) {
        QHBoxLayout *r = new QHBoxLayout();
        r->setSpacing(8);
        QLabel *tl = nqLabel(lbl, "nqSmall", parentHost);
        tl->setFixedWidth(88);
        outSlider = new QSlider(Qt::Horizontal, parentHost);
        outSlider->setRange(minVal, maxVal);
        outSlider->setFocusPolicy(Qt::NoFocus);
        if (!unit.isEmpty()) outSlider->setProperty("nanquimSliderUnit", unit);
        if (scale > 0.0) outSlider->setProperty("nanquimSliderScale", scale);
        outVal = nqLabel(initText, "nqSmall", parentHost);
        outVal->setFixedWidth(54);
        outVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        r->addWidget(tl);
        r->addWidget(outSlider, 1);
        r->addWidget(outVal);
        parentLay->addLayout(r);
    };

    // =========================================================================
    // ABA 0: BLOCO (Adicionar, selecionar, controles de Prédio/Manequim/Parede/Veículo e dimensões)
    // =========================================================================
    QVBoxLayout *blkLay = nullptr;
    QWidget *blkHost = nullptr;
    makeTabScroll(blkLay, blkHost);

    blkLay->addWidget(nqLabel(i18n("Adicionar à cena"), "nqItem", blkHost));
    QGridLayout *addGrid = new QGridLayout();
    addGrid->setSpacing(5);
    struct SpawnDef {
        const char *label;
        NanquimScene3d::ObjectKind kind;
        double w, h, dep;
        const char *name;
        int variant, subParam, extraFlag;
    };
    // medida 0 = a de fábrica do tipo (vehicleSpec, treeSpec, furnitureSpec e propSpec)
    const SpawnDef spawns[] = {
        {"+ Prédio",      NanquimScene3d::KindBuilding,   7.6, 18.6,18.0, "Cortiço",       8, 6, 5},
        {"+ Manequim",    NanquimScene3d::KindHuman,      0.45, 1.70,0.28,"Manequim",      0, 0, 0},
        {"+ Veículo",     NanquimScene3d::KindVehicle,    0.0,  0.0, 0.0, "",              3, 0, 0},
        {"+ Peça de rua", NanquimScene3d::KindProp,       0.0,  0.0, 0.0, "",              0, 0, 0},
        {"+ Árvore",      NanquimScene3d::KindTree,       0.0,  0.0, 0.0, "",              0, 0, 0},
        {"+ Móvel",       NanquimScene3d::KindFurniture,  0.0,  0.0, 0.0, "",              0, 0, 0},
        {"+ Parede/Vão",  NanquimScene3d::KindWallOpen,   3.2,  2.7, 0.18,"Parede",        0, 0, 0},
        {"+ Escada",      NanquimScene3d::KindStairs,     1.4,  2.2, 3.0, "Escada",        0, 0, 0},
        {"+ Caixa/Piso",  NanquimScene3d::KindBox,        1.2,  1.0, 1.2, "Caixa",         0, 0, 0},
        {"+ Rua/Trilho",  NanquimScene3d::KindCrosswalk,  9.0,  0.04,24.0,"Rua",           0, 0, 0},
        {"+ Poste/Sinal", NanquimScene3d::KindStreetLamp, 4.2,  6.2, 0.24,"Semáforo",      3, 0, 0},
        {"+ Poste Fios",  NanquimScene3d::KindPowerPole,  2.0,  7.6, 0.28,"Poste Fios",    0, 0, 0},
        {"+ Viaduto",     NanquimScene3d::KindViaduct,    7.6,  6.2,20.0, "Viaduto",       0, 0, 0},
        {"+ Outdoor",     NanquimScene3d::KindBillboard,  4.6,  3.8, 0.25,"Outdoor",       0, 0, 0},
        {"+ Cx. d'Água",  NanquimScene3d::KindWaterTower, 2.7,  5.8, 2.7, "Caixa d'água",  0, 0, 0},
        {"+ Esc. Incênd.",NanquimScene3d::KindFireEscape, 3.0, 12.0, 1.0, "Esc. incêndio", 0, 0, 0},
        {"+ Coluna",      NanquimScene3d::KindCylinder,   0.60, 3.2, 0.60,"Coluna",        1, 0, 0},
        {"+ Telhado",     NanquimScene3d::KindRoof,       3.4,  1.4, 4.0, "Telhado",       0, 0, 0},
        {"+ Arco",        NanquimScene3d::KindArch,       2.8,  3.2, 0.70,"Arco",          0, 0, 0},
        {"+ Rampa",       NanquimScene3d::KindRamp,       2.2,  1.2, 3.0, "Rampa",         0, 0, 0},
        {"+ Esfera",      NanquimScene3d::KindDome,       1.4,  1.4, 1.4, "Esfera",        0, 0, 0},
    };
    constexpr int spawnCount = int(sizeof(spawns) / sizeof(spawns[0]));
    for (int i = 0; i < spawnCount; ++i) {
        const SpawnDef sp = spawns[i];
        QPushButton *b = nqButton(i18n(sp.label), blkHost);
        b->setStyleSheet(QStringLiteral("padding: 0 5px; min-height: 34px; font-size: 12px;"));
        QObject::connect(b, &QPushButton::clicked, d, [vp, sp, syncInspector]() {
            vp->pushUndo();
            NanquimScene3d::SceneObject obj;
            obj.kind = sp.kind;
            obj.name = i18n(sp.name);
            obj.x = vp->camera.target.x;
            obj.y = 0.0;
            obj.z = vp->camera.target.z;
            obj.w = sp.w;
            obj.h = sp.h;
            obj.d = sp.dep;
            obj.variant = sp.variant;
            if (const NanquimScene3d::ObjectSpec *spec = NanquimScene3d::specOf(sp.kind, sp.variant)) {
                obj.name = QString::fromUtf8(spec->name);
                obj.w = spec->w;
                obj.h = spec->h;
                obj.d = spec->d;
            }
            obj.subParam = sp.subParam;
            obj.extraFlag = sp.extraFlag;
            obj.look = vp->objects.size() * 5 + 1;
            vp->objects.push_back(obj);
            vp->selectedIndex = vp->objects.size() - 1;
            vp->update();
            if (*syncInspector) (*syncInspector)();
        });
        addGrid->addWidget(b, i / 3, i % 3);
    }
    blkLay->addLayout(addGrid);

    // Botões rápidos: um prédio de cada tipo por toque, ou um quarteirão inteiro
    QPushButton *variedBldBtn = nqButton(i18n("+ Prédio Variado (um tipo por toque)"), blkHost, "nqPrimary");
    variedBldBtn->setStyleSheet(QStringLiteral("min-height: 36px; font-size: 12px;"));
    auto variedIdx = std::make_shared<int>(0);
    QObject::connect(variedBldBtn, &QPushButton::clicked, d, [vp, variedIdx, syncInspector]() {
        // alterna baixo e alto, para o conjunto já sair com silhueta de cidade
        static const int order[NanquimScene3d::CITY_BUILDING_STYLES] = {8, 12, 3, 4, 10, 1, 2, 5, 6, 0, 15, 13, 9, 14, 11, 7};
        const int n = (*variedIdx)++, style = order[n % NanquimScene3d::CITY_BUILDING_STYLES];
        const NanquimScene3d::CitySpec &c = NanquimScene3d::citySpec(style);
        vp->pushUndo();
        const double x = qBound(-60.0, vp->camera.target.x + (n % 4 - 1.5) * 12.0, 60.0);
        vp->objects.push_back(NanquimScene3d::city(style, x, vp->camera.target.z - c.d * 0.5, 0.0, c.floors, c.roof, n * 5 + 3, c.w, c.d, 0.0));
        vp->selectedIndex = vp->objects.size() - 1;
        vp->update();
        if (*syncInspector) (*syncInspector)();
    });
    QPushButton *blockBtn = nqButton(i18n("+ Quarteirão de NY (6 prédios)"), blkHost);
    blockBtn->setStyleSheet(QStringLiteral("min-height: 36px; font-size: 12px;"));
    blockBtn->setToolTip(i18n("Seis prédios encostados, com a calçada. Cada toque traz outro bairro."));
    QObject::connect(blockBtn, &QPushButton::clicked, d, [vp, syncInspector]() {
        static int seed = 0;
        vp->pushUndo();
        const QVector<NanquimScene3d::SceneObject> block = NanquimScene3d::cityBlock(vp->camera.target.x, vp->camera.target.z - 4.0, seed++);
        for (const NanquimScene3d::SceneObject &o : block) vp->objects.push_back(o);
        vp->selectedIndex = vp->objects.size() - 1;
        vp->update();
        if (*syncInspector) (*syncInspector)();
    });
    blkLay->addWidget(variedBldBtn);
    blkLay->addWidget(blockBtn);
    blkLay->addWidget(nqDivider(blkHost));

    // Cabeçalho de seleção com navegação rápida ‹ ›
    QHBoxLayout *selBar = new QHBoxLayout();
    selBar->setSpacing(6);
    QPushButton *prevObjBtn = nqButton(QStringLiteral("‹"), blkHost);
    prevObjBtn->setFixedSize(34, 34);
    QLabel *selTitle = nqLabel(i18n("Bloco selecionado"), "nqItem", blkHost);
    QPushButton *nextObjBtn = nqButton(QStringLiteral("›"), blkHost);
    nextObjBtn->setFixedSize(34, 34);
    selBar->addWidget(prevObjBtn);
    selBar->addWidget(selTitle, 1);
    selBar->addWidget(nextObjBtn);
    blkLay->addLayout(selBar);

    QObject::connect(prevObjBtn, &QPushButton::clicked, d, [vp, syncInspector]() {
        if (vp->objects.isEmpty()) return;
        vp->selectedIndex = (vp->selectedIndex <= 0) ? (vp->objects.size() - 1) : (vp->selectedIndex - 1);
        vp->update();
        if (*syncInspector) (*syncInspector)();
    });
    QObject::connect(nextObjBtn, &QPushButton::clicked, d, [vp, syncInspector]() {
        if (vp->objects.isEmpty()) return;
        vp->selectedIndex = (vp->selectedIndex + 1) % vp->objects.size();
        vp->update();
        if (*syncInspector) (*syncInspector)();
    });

    // Ações rápidas do bloco: Duplicar, Repetir ×3 em fila, Girar 45°, Apagar
    QHBoxLayout *objActions = new QHBoxLayout();
    objActions->setSpacing(5);
    QPushButton *dupBtn = nqButton(i18n("Duplicar"), blkHost);
    dupBtn->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 6px; font-size: 12px;"));
    QPushButton *arrayBtn = nqButton(i18n("Fila ×3"), blkHost);
    arrayBtn->setToolTip(i18n("Repete o bloco 3 vezes em fila espaçada (ótimo para postes, árvores, prédios e carteiras)"));
    arrayBtn->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 6px; font-size: 12px;"));
    QPushButton *rotBtn = nqButton(i18n("Girar 45°"), blkHost);
    rotBtn->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 6px; font-size: 12px;"));
    QPushButton *delBtn = nqButton(i18n("Apagar"), blkHost, "nqDanger");
    delBtn->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 6px; font-size: 12px;"));
    objActions->addWidget(dupBtn, 1);
    objActions->addWidget(arrayBtn, 1);
    objActions->addWidget(rotBtn, 1);
    objActions->addWidget(delBtn, 1);
    blkLay->addLayout(objActions);

    // --- Painel contextual: PRÉDIO (1..35 andares, porte rápido, 16 tipos e 6 coberturas) ---
    QWidget *buildingBox = new QWidget(blkHost);
    QVBoxLayout *bldLay = new QVBoxLayout(buildingBox);
    bldLay->setContentsMargins(0, 4, 0, 4);
    bldLay->setSpacing(6);
    bldLay->addWidget(nqLabel(i18n("Controles do prédio (puxe a alça ↕ no topo para esticar)"), "nqItem", buildingBox, true));

    QSlider *slFloors = nullptr;
    QLabel *vlFloors = nullptr;
    makeSliderRow(buildingBox, bldLay, i18n("Andares"), 1, 35, QStringLiteral("5 and."), QStringLiteral(" and."), 0.0, slFloors, vlFloors);

    // Atalhos rápidos de porte / altura do prédio
    QHBoxLayout *bldScaleRow = new QHBoxLayout();
    bldScaleRow->setSpacing(5);
    struct BldHeightQuick { const char *lbl; int fl; };
    const BldHeightQuick bldQuicks[] = {{"Sobrado 2a", 2}, {"Médio 6a", 6}, {"Torre 16a", 16}, {"Arranha 28a", 28}};
    for (const BldHeightQuick &bq : bldQuicks) {
        QPushButton *qb = nqButton(QString::fromUtf8(bq.lbl), buildingBox);
        qb->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 4px; font-size: 12px;"));
        const int targetFl = bq.fl;
        QObject::connect(qb, &QPushButton::clicked, d, [vp, targetFl, syncInspector]() {
            if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
            vp->pushUndo();
            NanquimScene3d::SceneObject &o = vp->objects[vp->selectedIndex];
            o.subParam = targetFl;
            o.h = qBound(3.0, targetFl * NanquimScene3d::citySpec(o.variant).storey, 110.0);
            vp->update();
            if (*syncInspector) (*syncInspector)();
        });
        bldScaleRow->addWidget(qb, 1);
    }
    bldLay->addLayout(bldScaleRow);

    QButtonGroup *bldStyleGroup = new QButtonGroup(buildingBox);
    struct StyleChip { const char *label; int id; };
    auto styleGrid = [&](const QString &title, const QVector<StyleChip> &chips) {
        bldLay->addWidget(nqLabel(title, "nqSmall", buildingBox));
        QGridLayout *grid = new QGridLayout();
        grid->setSpacing(5);
        for (int i = 0; i < chips.size(); ++i) {
            QPushButton *sb = nqChip(i18n(chips[i].label), buildingBox, bldStyleGroup, chips[i].id);
            sb->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 4px; font-size: 12px;"));
            grid->addWidget(sb, i / 4, i % 4);
        }
        bldLay->addLayout(grid);
    };
    styleGrid(i18n("Tipo: baixos e médios"), {{"Casa", 9}, {"Lojas", 2}, {"Brownstone", 3}, {"Cortiço", 8},
                                              {"SoHo", 10}, {"Armazém", 6}, {"Teatro", 15}, {"Garagem", 11}});
    styleGrid(i18n("Tipo: altos"), {{"Pré-guerra", 12}, {"Pós-guerra", 0}, {"Conjunto", 14}, {"Cunha", 5},
                                    {"Art Déco", 4}, {"Escritório", 1}, {"Curva", 7}, {"Torre fina", 13}});
    bldLay->addWidget(nqLabel(i18n("Cobertura / topo"), "nqSmall", buildingBox));
    QButtonGroup *bldRoofGroup = new QButtonGroup(buildingBox);
    QGridLayout *bldRoofGrid = new QGridLayout();
    bldRoofGrid->setSpacing(5);
    const QStringList bldRoofLabels = {
        i18n("Laje"),     i18n("Platib."),  i18n("+ Máq."),
        i18n("Art Déco"), i18n("2 Águas"),  i18n("+ Cx.Água")
    };
    for (int i = 0; i < bldRoofLabels.size(); ++i) {
        QPushButton *rb = nqChip(bldRoofLabels[i], buildingBox, bldRoofGroup, i);
        rb->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 4px; font-size: 12px;"));
        bldRoofGrid->addWidget(rb, i / 3, i % 3);
    }
    bldLay->addLayout(bldRoofGrid);
    blkLay->addWidget(buildingBox);

    // --- Painel contextual: MANEQUIM HUMANO (pose, altura rápida, corpo, cabeça e braços) ---
    QWidget *humanBox = new QWidget(blkHost);
    QVBoxLayout *humLay = new QVBoxLayout(humanBox);
    humLay->setContentsMargins(0, 4, 0, 4);
    humLay->setSpacing(7);
    humLay->addWidget(nqLabel(i18n("Controles do manequim"), "nqItem", humanBox));

    QButtonGroup *poseGroup = new QButtonGroup(humanBox);
    QGridLayout *poseGrid = new QGridLayout();
    poseGrid->setSpacing(5);
    const QStringList poseLabels = {
        i18n("Em pé"), i18n("Andando"), i18n("Correndo"),
        i18n("Sentado"), i18n("Agachado"), i18n("Apontando")
    };
    for (int i = 0; i < poseLabels.size(); ++i) {
        QPushButton *pb = nqChip(poseLabels[i], humanBox, poseGroup, i);
        pb->setStyleSheet(QStringLiteral("min-height: 34px; padding: 0 6px; font-size: 12px;"));
        poseGrid->addWidget(pb, i / 3, i % 3);
    }
    humLay->addLayout(poseGrid);

    QHBoxLayout *hPresetRow = new QHBoxLayout();
    hPresetRow->setSpacing(5);
    struct HPreset { const char *lbl; double h; };
    const HPreset hPresets[] = {{"1,30 m", 1.30}, {"1,60 m", 1.60}, {"1,70 m", 1.70}, {"1,85 m", 1.85}};
    for (const HPreset &hp : hPresets) {
        QPushButton *hb = nqButton(QString::fromUtf8(hp.lbl), humanBox);
        hb->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 6px; font-size: 12px;"));
        const double targetH = hp.h;
        QObject::connect(hb, &QPushButton::clicked, d, [vp, targetH, syncInspector]() {
            if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
            vp->pushUndo();
            vp->objects[vp->selectedIndex].h = targetH;
            vp->update();
            if (*syncInspector) (*syncInspector)();
        });
        hPresetRow->addWidget(hb, 1);
    }
    humLay->addLayout(hPresetRow);

    QButtonGroup *buildGroup = new QButtonGroup(humanBox);
    humLay->addLayout(chipRow(humanBox, buildGroup, {
        i18n("Padrão"), i18n("Esguio"), i18n("Robusto")
    }, 0));

    QSlider *slHeadYaw = nullptr, *slHeadPitch = nullptr, *slArmRaise = nullptr;
    QLabel *vlHeadYaw = nullptr, *vlHeadPitch = nullptr, *vlArmRaise = nullptr;
    makeSliderRow(humanBox, humLay, i18n("Virar cabeça"), -60, 60,  QStringLiteral("0°"), QStringLiteral("°"), 0.0, slHeadYaw, vlHeadYaw);
    makeSliderRow(humanBox, humLay, i18n("Acenar cabeça"), -35, 35,  QStringLiteral("0°"), QStringLiteral("°"), 0.0, slHeadPitch, vlHeadPitch);
    makeSliderRow(humanBox, humLay, i18n("Braços"),     0, 140, QStringLiteral("0°"), QStringLiteral("°"), 0.0, slArmRaise, vlArmRaise);
    blkLay->addWidget(humanBox);

    // --- Painéis contextuais dos outros tipos: um título e fichas de 4 em 4. Ficha com id a partir de
    // 100 é um tamanho especial da variante (ver applyVariant) ---
    struct KindPanel {
        NanquimScene3d::ObjectKind kind;
        QWidget *box;
        QButtonGroup *group;
    };
    struct ChipSection {
        QString title;
        QVector<StyleChip> chips;
    };
    auto panels = std::make_shared<QVector<KindPanel>>();
    auto kindPanel = [&](NanquimScene3d::ObjectKind kind, const QVector<ChipSection> &sections) {
        QWidget *box = new QWidget(blkHost);
        QVBoxLayout *lay = new QVBoxLayout(box);
        lay->setContentsMargins(0, 4, 0, 4);
        lay->setSpacing(6);
        QButtonGroup *group = new QButtonGroup(box);
        for (int k = 0; k < sections.size(); ++k) {
            lay->addWidget(nqLabel(sections[k].title, k ? "nqSmall" : "nqItem", box));
            QGridLayout *grid = new QGridLayout();
            grid->setSpacing(5);
            for (int c = 0; c < 4; ++c) grid->setColumnStretch(c, 1);
            for (int i = 0; i < sections[k].chips.size(); ++i) {
                QPushButton *chip = nqChip(i18n(sections[k].chips[i].label), box, group, sections[k].chips[i].id);
                chip->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 4px; font-size: 12px;"));
                grid->addWidget(chip, i / 4, i % 4);
            }
            lay->addLayout(grid);
        }
        blkLay->addWidget(box);
        panels->push_back({kind, box, group});
        return box;
    };

    kindPanel(NanquimScene3d::KindVehicle, {{i18n("Tipo de veículo"), {
        {"Carro", 0}, {"SUV", 4}, {"Picape", 5}, {"Táxi NY", 3},
        {"Viatura", 9}, {"Van", 1}, {"Caminhão", 6}, {"Ônibus", 100},
        {"Moto", 2}, {"Bicicleta", 8}, {"Metrô", 7}}}});
    kindPanel(NanquimScene3d::KindProp, {
        {i18n("Peça de calçada"), {
            {"Hidrante", 0}, {"Lixeira", 1}, {"Correio", 2}, {"Banco", 3},
            {"Sacos lixo", 4}, {"Caçamba", 5}, {"Jornais", 10}, {"Parquím.", 9},
            {"Telefone", 14}, {"Bicicletário", 15}, {"Placa", 16}, {"Carrinho", 13},
            {"Entr. metrô", 11}, {"Ponto ônib.", 12}, {"Cone", 7}, {"Cavalete", 8},
            {"Caixote", 6}, {"Tambor", 24}}},
        {i18n("Peça de telhado"), {
            {"Ar-cond.", 17}, {"Exaustor", 18}, {"Guarita", 19}, {"Claraboia", 20},
            {"Antenas", 21}, {"Dutos", 22}, {"Varal", 23}}}});
    kindPanel(NanquimScene3d::KindFurniture, {
        {i18n("Móvel: sala e quarto"), {
            {"Sofá", 5}, {"Poltrona", 21}, {"Mesa", 0}, {"Cadeira", 1},
            {"Cama", 2}, {"Cômoda", 16}, {"Guarda-r.", 9}, {"Estante", 3},
            {"Abajur", 14}, {"Tapete", 17}, {"Quadro", 18}, {"TV", 19},
            {"Cortina", 25}}},
        {i18n("Móvel: cozinha e café"), {
            {"Pia/fogão", 12}, {"Geladeira", 11}, {"Balcão", 4}, {"Banqueta", 13},
            {"Mesa bar", 20}, {"Expresso", 22}, {"Prateleira", 23}, {"Luminária", 15}}},
        {i18n("Móvel: escola e escritório"), {
            {"Carteira", 7}, {"Lousa", 10}, {"Armários", 8}, {"Escrivan.", 6},
            {"Banco", 24}}}});
    kindPanel(NanquimScene3d::KindTree, {{i18n("Tipo de vegetação"), {
        {"Copa", 0}, {"Inverno", 3}, {"Pinheiro", 1}, {"Cerca viva", 4},
        {"Canteiro", 2}, {"Vaso", 5}}}});
    kindPanel(NanquimScene3d::KindStreetLamp, {{i18n("Tipo de poste"), {{"Luminária", 1}, {"Antigo", 2}, {"Semáforo", 3}}}});
    kindPanel(NanquimScene3d::KindCrosswalk, {{i18n("Tipo de piso"), {
        {"Rua", 100}, {"Faixa ped.", 0}, {"Asfalto liso", 3}, {"Trilho", 1},
        {"Linha amarela", 2}}}});
    kindPanel(NanquimScene3d::KindBox, {{i18n("Acabamento"), {
        {"Liso/calçada", 0}, {"Tijolo", 1}, {"Azulejo", 2}, {"Tábuas", 3},
        {"Concreto", 4}, {"Chapa", 5}, {"Xadrez", 6}, {"Mureta", 7}}}});
    kindPanel(NanquimScene3d::KindStairs, {{i18n("Tipo de escada"), {{"Concreto", 0}, {"Madeira", 1}, {"Metal", 2}}}});
    kindPanel(NanquimScene3d::KindCylinder, {{i18n("Tipo de coluna"), {{"Lisa", 0}, {"Clássica", 1}, {"Aço", 2}}}});
    QWidget *wallBox = kindPanel(NanquimScene3d::KindWallOpen, {{i18n("Abertura da parede"), {
        {"Porta+Jan", 0}, {"Só porta", 1}, {"Só jan.", 2}, {"Vitrine", 3},
        {"Lisa", 4}}}});
    QButtonGroup *wallFinGroup = new QButtonGroup(wallBox);
    static_cast<QVBoxLayout *>(wallBox->layout())->addWidget(nqLabel(i18n("Acabamento"), "nqSmall", wallBox));
    QGridLayout *wallFinGrid = new QGridLayout();
    wallFinGrid->setSpacing(5);
    const QStringList wallFinLabels = {i18n("Reboco"), i18n("Tijolo"), i18n("Azulejo"), i18n("Lambri")};
    for (int i = 0; i < wallFinLabels.size(); ++i) {
        QPushButton *chip = nqChip(wallFinLabels[i], wallBox, wallFinGroup, i);
        chip->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 4px; font-size: 12px;"));
        wallFinGrid->addWidget(chip, 0, i);
        wallFinGrid->setColumnStretch(i, 1);
    }
    static_cast<QVBoxLayout *>(wallBox->layout())->addLayout(wallFinGrid);

    QPushButton *lookBtn = nqButton(i18n("Sortear detalhes"), blkHost);
    lookBtn->setStyleSheet(QStringLiteral("min-height: 34px; font-size: 12px;"));
    lookBtn->setToolTip(i18n("Troca cor e detalhes. Tamanho e tipo continuam os mesmos."));
    QObject::connect(lookBtn, &QPushButton::clicked, d, [vp]() {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->pushUndo();
        vp->objects[vp->selectedIndex].look += 1;
        vp->update();
    });
    blkLay->addWidget(lookBtn);

    blkLay->addWidget(nqDivider(blkHost));

    // --- Dimensões, Elevação, Rotação livre e Inclinação ---
    QSlider *slW = nullptr, *slH = nullptr, *slD = nullptr, *slY = nullptr, *slRot = nullptr, *slTilt = nullptr;
    QLabel *vlW = nullptr, *vlH = nullptr, *vlD = nullptr, *vlY = nullptr, *vlRot = nullptr, *vlTilt = nullptr;
    makeSliderRow(blkHost, blkLay, i18n("Largura"),    3,  4000, QStringLiteral("1,0 m"), QStringLiteral(" m"), 0.01, slW, vlW);
    makeSliderRow(blkHost, blkLay, i18n("Altura"),     1, 11000, QStringLiteral("1,0 m"), QStringLiteral(" m"), 0.01, slH, vlH);
    makeSliderRow(blkHost, blkLay, i18n("Profund."),   3,  4000, QStringLiteral("1,0 m"), QStringLiteral(" m"), 0.01, slD, vlD);
    makeSliderRow(blkHost, blkLay, i18n("Elevação"),-2000, 8000, QStringLiteral("0,0 m"), QStringLiteral(" m"), 0.01, slY, vlY);
    makeSliderRow(blkHost, blkLay, i18n("Rotação"),    0,   360, QStringLiteral("0°"),    QStringLiteral("°"),  0.0,  slRot, vlRot);
    makeSliderRow(blkHost, blkLay, i18n("Inclinar"), -45,    45, QStringLiteral("0°"),    QStringLiteral("°"),  0.0,  slTilt, vlTilt);
    blkLay->addStretch(1);

    // =========================================================================
    // ABA 1: CENA (Cenários de Nova York + Urbanos + Cotidianas & Treino, imã na grade, salvar/carregar)
    // =========================================================================
    QVBoxLayout *scnLay = nullptr;
    QWidget *scnHost = nullptr;
    makeTabScroll(scnLay, scnHost);

    auto addPresetButtons = [&](const QString &title, const char *styleCls, const QList<QPair<int, QString>> &items) {
        scnLay->addWidget(nqLabel(title, styleCls, scnHost));
        QGridLayout *pg = new QGridLayout();
        pg->setSpacing(6);
        for (int i = 0; i < items.size(); ++i) {
            const int pid = items[i].first;
            QPushButton *pb = nqButton(items[i].second, scnHost);
            pb->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 6px; font-size: 12px;"));
            QObject::connect(pb, &QPushButton::clicked, d, [vp, pid, syncInspector, syncCameraUi]() {
                vp->pushUndo();
                vp->camera.firstPerson = false;
                NanquimScene3d::loadPreset(pid, vp->objects, vp->camera);
                vp->selectedIndex = vp->objects.isEmpty() ? -1 : 0;
                vp->update();
                if (*syncInspector) (*syncInspector)();
                if (*syncCameraUi) (*syncCameraUi)();
            });
            pg->addWidget(pb, i / 3, i % 3);
        }
        scnLay->addLayout(pg);
    };

    addPresetButtons(i18n("Cenários de Cidade & Metrópole"), "nqItem", {
        {9,  i18n("Avenida NY")},   {10, i18n("Beco NY")},     {11, i18n("Rooftop NY")},
        {12, i18n("Esquina NY")},   {18, i18n("Brownstones")}, {19, i18n("SoHo")},
        {13, i18n("Voo / Queda")},  {17, i18n("Viaduto")},     {16, i18n("Rua Fiação")},
        {15, i18n("Metrô")},        {14, i18n("Mostruário")}
    });

    addPresetButtons(i18n("Cenas cotidianas e treino"), "nqSmall", {
        {0, i18n("Quarto")},     {1, i18n("Rua")},        {2, i18n("Corredor")},
        {3, i18n("Escada")},     {4, i18n("Treino Base")},{5, i18n("Sala aula")},
        {6, i18n("Terraço")},    {7, i18n("Cruzamento")}, {8, i18n("Café")}
    });

    // Nível de detalhe da cidade: Normal (rápido) ou Detalhado (molduras, cornijas, escadas
    // de incêndio, ar-condicionado e tralha de telhado, para usar direto como line art)
    scnLay->addWidget(nqDivider(scnHost));
    scnLay->addWidget(nqLabel(i18n("Detalhe dos prédios"), "nqItem", scnHost));
    {
        const int savedLevel = qBound(0, KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"))
                                             .readEntry("cena3dDetalhe", 0), 1);
        NanquimScene3d::sceneDetailLevel() = savedLevel;
        QButtonGroup *detailGroup = new QButtonGroup(scnHost);
        scnLay->addLayout(chipRow(scnHost, detailGroup, {i18n("Normal"), i18n("Detalhado")}, savedLevel));
        scnLay->addWidget(nqLabel(i18n("Detalhado deixa a cena mais pesada de mexer. Bom para a hora de passar para a página."),
                                  "nqSmall", scnHost, true));
        QObject::connect(detailGroup, &QButtonGroup::idClicked, d, [vp](int id) {
            NanquimScene3d::sceneDetailLevel() = qBound(0, id, 1);
            KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
            cfg.writeEntry("cena3dDetalhe", NanquimScene3d::sceneDetailLevel());
            cfg.sync();
            vp->update();
        });
    }

    scnLay->addWidget(nqDivider(scnHost));
    scnLay->addWidget(nqLabel(i18n("Imã na grade ao arrastar"), "nqItem", scnHost));
    QButtonGroup *snapGroup = new QButtonGroup(scnHost);
    scnLay->addLayout(chipRow(scnHost, snapGroup, {
        i18n("Livre"), i18n("0,25 m"), i18n("0,50 m")
    }, 0));
    QObject::connect(snapGroup, &QButtonGroup::idClicked, d, [vp](int id) {
        const double steps[] = {0.0, 0.25, 0.50};
        vp->snapStep = steps[qBound(0, id, 2)];
    });

    scnLay->addWidget(nqDivider(scnHost));
    scnLay->addWidget(nqLabel(i18n("Minhas cenas salvas"), "nqItem", scnHost));

    QHBoxLayout *saveRow = new QHBoxLayout();
    saveRow->setSpacing(6);
    QLineEdit *sceneNameEdit = new QLineEdit(scnHost);
    sceneNameEdit->setPlaceholderText(i18n("Nome da cena (ex.: Rua cap. 2)"));
    sceneNameEdit->setMinimumHeight(36);
    QPushButton *saveSceneBtn = nqButton(i18n("Salvar"), scnHost, "nqPrimary");
    saveSceneBtn->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 12px; font-size: 12px;"));
    saveRow->addWidget(sceneNameEdit, 1);
    saveRow->addWidget(saveSceneBtn);
    scnLay->addLayout(saveRow);

    QComboBox *savedCombo = new QComboBox(scnHost);
    savedCombo->setMinimumHeight(36);
    auto refreshSavedList = [savedCombo](const QString &selectName = QString()) {
        savedCombo->clear();
        const QStringList names = NanquimScene3d::savedSceneNames();
        if (names.isEmpty()) {
            savedCombo->addItem(i18n("(Nenhuma cena salva ainda)"));
            savedCombo->setEnabled(false);
        } else {
            savedCombo->addItems(names);
            savedCombo->setEnabled(true);
            if (!selectName.isEmpty()) {
                const int idx = savedCombo->findText(selectName);
                if (idx >= 0) savedCombo->setCurrentIndex(idx);
            }
        }
    };
    refreshSavedList();
    scnLay->addWidget(savedCombo);

    QHBoxLayout *loadDelRow = new QHBoxLayout();
    loadDelRow->setSpacing(6);
    QPushButton *loadSavedBtn = nqButton(i18n("Carregar cena"), scnHost);
    loadSavedBtn->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 10px; font-size: 12px;"));
    QPushButton *delSavedBtn = nqButton(i18n("Excluir"), scnHost, "nqDanger");
    delSavedBtn->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 10px; font-size: 12px;"));
    loadDelRow->addWidget(loadSavedBtn, 2);
    loadDelRow->addWidget(delSavedBtn, 1);
    scnLay->addLayout(loadDelRow);

    QPointer<KisMainWindow> mwToastGuard(mw);
    QObject::connect(saveSceneBtn, &QPushButton::clicked, d, [vp, sceneNameEdit, refreshSavedList, mwToastGuard]() {
        const QString nm = sceneNameEdit->text().trimmed();
        if (nm.isEmpty()) {
            if (mwToastGuard) showToast(mwToastGuard, i18n("Digite um nome para salvar a cena"));
            return;
        }
        NanquimScene3d::saveNamedScene(nm, vp->camera, vp->objects);
        refreshSavedList(nm);
        sceneNameEdit->clear();
        if (mwToastGuard) showToast(mwToastGuard, i18n("Cena \"%1\" salva", nm));
    });
    QObject::connect(loadSavedBtn, &QPushButton::clicked, d, [vp, savedCombo, syncInspector, syncCameraUi]() {
        if (!savedCombo->isEnabled()) return;
        const QString nm = savedCombo->currentText();
        vp->pushUndo();
        if (NanquimScene3d::loadNamedScene(nm, vp->camera, vp->objects)) {
            vp->selectedIndex = vp->objects.isEmpty() ? -1 : 0;
            vp->update();
            if (*syncInspector) (*syncInspector)();
            if (*syncCameraUi) (*syncCameraUi)();
        }
    });
    QObject::connect(delSavedBtn, &QPushButton::clicked, d, [savedCombo, refreshSavedList]() {
        if (!savedCombo->isEnabled()) return;
        NanquimScene3d::deleteNamedScene(savedCombo->currentText());
        refreshSavedList();
    });

    scnLay->addWidget(nqDivider(scnHost));
    QPushButton *clearAllBtn = nqButton(i18n("Limpar todos os blocos"), scnHost, "nqDanger");
    clearAllBtn->setStyleSheet(QStringLiteral("min-height: 36px; font-size: 12px;"));
    QObject::connect(clearAllBtn, &QPushButton::clicked, d, [vp, syncInspector]() {
        if (vp->objects.isEmpty()) return;
        vp->pushUndo();
        vp->objects.clear();
        vp->selectedIndex = -1;
        vp->update();
        if (*syncInspector) (*syncInspector)();
    });
    scnLay->addWidget(clearAllBtn);
    scnLay->addStretch(1);

    // =========================================================================
    // ABA 2: CÂMERA & LUZ (1ª Pessoa, Lente, Olho de Peixe 5 PF, Roll, Sol/Sombras, Guias, Régua 3D e Camadas)
    // =========================================================================
    QVBoxLayout *camLay = nullptr;
    QWidget *camHost = nullptr;
    makeTabScroll(camLay, camHost);

    camLay->addWidget(nqLabel(i18n("Modo de câmera"), "nqItem", camHost));
    QHBoxLayout *fpRow = new QHBoxLayout();
    fpRow->setSpacing(6);
    QPushButton *fpToggleBtn = nqChip(i18n("1ª Pessoa (1,65 m)"), camHost, nullptr, -1);
    fpToggleBtn->setStyleSheet(QStringLiteral("min-height: 34px; padding: 0 8px; font-size: 12px;"));
    QPushButton *eyeHumanBtn = nqButton(i18n("Olho do Manequim"), camHost);
    eyeHumanBtn->setToolTip(i18n("Posiciona a câmera na altura dos olhos do manequim selecionado"));
    eyeHumanBtn->setStyleSheet(QStringLiteral("min-height: 34px; padding: 0 8px; font-size: 12px;"));
    fpRow->addWidget(fpToggleBtn, 1);
    fpRow->addWidget(eyeHumanBtn, 1);
    camLay->addLayout(fpRow);

    camLay->addWidget(nqLabel(i18n("Lente e perspectiva"), "nqItem", camHost));
    QHBoxLayout *lensQuickRow = new QHBoxLayout();
    lensQuickRow->setSpacing(5);
    const int quickLenses[] = {18, 24, 35, 50, 75};
    QSlider *slFocal = nullptr, *slFish = nullptr, *slRoll = nullptr;
    QLabel *vlFocal = nullptr, *vlFish = nullptr, *vlRoll = nullptr;
    for (int mm : quickLenses) {
        QPushButton *lb = nqButton(QStringLiteral("%1mm").arg(mm), camHost);
        lb->setStyleSheet(QStringLiteral("min-height: 36px; padding: 0 4px; font-size: 12px;"));
        QObject::connect(lb, &QPushButton::clicked, d, [vp, mm, syncCameraUi]() {
            vp->camera.focalMm = mm;
            vp->update();
            if (*syncCameraUi) (*syncCameraUi)();
        });
        lensQuickRow->addWidget(lb, 1);
    }
    camLay->addLayout(lensQuickRow);
    makeSliderRow(camHost, camLay, i18n("Lente"),         16,  85, QStringLiteral("28 mm"), QStringLiteral(" mm"), 0.0, slFocal, vlFocal);
    makeSliderRow(camHost, camLay, i18n("Olho de Peixe"),  0, 100, QStringLiteral("0%"),    QStringLiteral("%"),   0.0, slFish,  vlFish);
    makeSliderRow(camHost, camLay, i18n("Holandês"),     -45,  45, QStringLiteral("0°"),    QStringLiteral("°"),   0.0, slRoll,  vlRoll);

    QPushButton *resetRollBtn = nqButton(i18n("Nivelar horizonte (0° e sem olho de peixe)"), camHost);
    resetRollBtn->setStyleSheet(QStringLiteral("min-height: 36px; font-size: 12px;"));
    QObject::connect(resetRollBtn, &QPushButton::clicked, d, [vp, syncCameraUi]() {
        vp->camera.rollDeg = 0.0;
        vp->camera.fisheye = 0.0;
        vp->update();
        if (*syncCameraUi) (*syncCameraUi)();
    });
    camLay->addWidget(resetRollBtn);

    camLay->addWidget(nqDivider(camHost));
    camLay->addWidget(nqLabel(i18n("Iluminação e sombras"), "nqItem", camHost));
    QSlider *slSunAz = nullptr, *slSunEl = nullptr;
    QLabel *vlSunAz = nullptr, *vlSunEl = nullptr;
    makeSliderRow(camHost, camLay, i18n("Sol giro"),    0, 360, QStringLiteral("38°"), QStringLiteral("°"), 0.0, slSunAz, vlSunAz);
    makeSliderRow(camHost, camLay, i18n("Sol altura"), 12,  85, QStringLiteral("52°"), QStringLiteral("°"), 0.0, slSunEl, vlSunEl);

    QCheckBox *chkShadows = new QCheckBox(i18n("Sombras projetadas no chão e calçadas"), camHost);
    chkShadows->setChecked(vp->showShadows);
    camLay->addWidget(chkShadows);

    camLay->addWidget(nqDivider(camHost));
    camLay->addWidget(nqLabel(i18n("Visor e guias de composição"), "nqItem", camHost));
    QCheckBox *chkGizmo = new QCheckBox(i18n("Alças 3D para mover, esticar e girar"), camHost);
    chkGizmo->setChecked(true);
    QCheckBox *chkCutWalls = new QCheckBox(i18n("Cortar paredes na frente da câmera"), camHost);
    chkCutWalls->setChecked(vp->autoCutWalls);
    QCheckBox *chkComp = new QCheckBox(i18n("Regra dos terços e diagonais no visor"), camHost);
    chkComp->setChecked(false);
    QCheckBox *chkHoriz = new QCheckBox(i18n("Linha do horizonte e pontos de fuga"), camHost);
    chkHoriz->setChecked(vp->showHorizon);
    QCheckBox *chkGrid = new QCheckBox(i18n("Grade métrica no chão"), camHost);
    chkGrid->setChecked(vp->showGrid);
    QCheckBox *chkSolid = new QCheckBox(i18n("Ocultar linhas de trás (sólido)"), camHost);
    chkSolid->setChecked(vp->occludeHidden);
    camLay->addWidget(chkGizmo);
    camLay->addWidget(chkCutWalls);
    camLay->addWidget(chkComp);
    camLay->addWidget(chkHoriz);
    camLay->addWidget(chkGrid);
    camLay->addWidget(chkSolid);

    camLay->addWidget(nqDivider(camHost));
    camLay->addWidget(nqLabel(i18n("Quando entra só em linhas"), "nqItem", camHost));
    QButtonGroup *draftColGroup = new QButtonGroup(camHost);
    camLay->addLayout(chipRow(camHost, draftColGroup, {
        i18n("Azul"), i18n("Vermelho"), i18n("Cinza")
    }, vp->draftColorMode));
    QButtonGroup *draftStrokeGroup = new QButtonGroup(camHost);
    camLay->addLayout(chipRow(camHost, draftStrokeGroup, {
        i18n("Traço fino"), i18n("Médio"), i18n("Forte")
    }, vp->strokeWeightMode));
    QCheckBox *chkDraftShade = new QCheckBox(i18n("Incluir luz e sombras nas linhas"), camHost);
    chkDraftShade->setChecked(vp->draftShading);
    QCheckBox *chkSplitLayers = new QCheckBox(i18n("Camadas separadas (linhas, sombras e grade)"), camHost);
    chkSplitLayers->setToolTip(i18n("Três camadas de rascunho comuns. A cena não volta a abrir por elas."));
    chkSplitLayers->setChecked(false);
    QCheckBox *chkAutoRuler = new QCheckBox(i18n("Criar Régua de Perspectiva do Krita sincronizada"), camHost);
    chkAutoRuler->setToolTip(i18n("Adiciona pontos de fuga (ou olho de peixe) na página alinhados à câmera 3D para desenhar com seus pincéis"));
    chkAutoRuler->setChecked(false);
    camLay->addWidget(chkDraftShade);
    camLay->addWidget(chkSplitLayers);
    camLay->addWidget(nqDivider(camHost));
    camLay->addWidget(chkAutoRuler);
    camLay->addStretch(1);

    // =========================================================================
    // SINCRONIZAÇÃO E CONEXÕES
    // =========================================================================
    *syncInspector = [vp, selTitle, prevObjBtn, nextObjBtn, dupBtn, arrayBtn, rotBtn, delBtn,
                      buildingBox, humanBox, panels, wallFinGroup, lookBtn,
                      slFloors, vlFloors, bldStyleGroup, bldRoofGroup,
                      poseGroup, buildGroup, slHeadYaw, vlHeadYaw, slHeadPitch, vlHeadPitch, slArmRaise, vlArmRaise,
                      slW, slH, slD, slY, slRot, slTilt,
                      vlW, vlH, vlD, vlY, vlRot, vlTilt]() {
        const bool has = (vp->selectedIndex >= 0 && vp->selectedIndex < vp->objects.size());
        const bool multi = vp->objects.size() > 1;
        prevObjBtn->setEnabled(multi);
        nextObjBtn->setEnabled(multi);
        dupBtn->setEnabled(has);
        arrayBtn->setEnabled(has);
        rotBtn->setEnabled(has);
        delBtn->setEnabled(has);
        slW->setEnabled(has); slH->setEnabled(has); slD->setEnabled(has);
        slY->setEnabled(has); slRot->setEnabled(has); slTilt->setEnabled(has);

        if (!has) {
            selTitle->setText(i18n("Toque num bloco para editar"));
            buildingBox->setVisible(false);
            humanBox->setVisible(false);
            for (const KindPanel &p : qAsConst(*panels)) p.box->setVisible(false);
            lookBtn->setVisible(false);
            return;
        }

        const NanquimScene3d::SceneObject &o = vp->objects[vp->selectedIndex];
        selTitle->setText(QStringLiteral("%1 (%2/%3)")
            .arg(o.name)
            .arg(vp->selectedIndex + 1)
            .arg(vp->objects.size()));

        buildingBox->setVisible(o.kind == NanquimScene3d::KindBuilding);
        humanBox->setVisible(o.kind == NanquimScene3d::KindHuman);
        for (const KindPanel &p : qAsConst(*panels)) {
            p.box->setVisible(p.kind == o.kind);
            if (p.kind != o.kind) continue;
            QSignalBlocker bg(p.group);
            if (QAbstractButton *b = p.group->button(NanquimScene3d::variantChip(o))) b->setChecked(true);
        }
        lookBtn->setVisible(NanquimScene3d::hasRandomLook(o.kind));

        {
            QSignalBlocker bw(slW), bh(slH), bd(slD), by(slY), br(slRot), bt(slTilt);
            slW->setValue(qRound(o.w * 100.0));
            slH->setValue(qRound(o.h * 100.0));
            slD->setValue(qRound(o.d * 100.0));
            slY->setValue(qRound(o.y * 100.0));
            int normRot = qRound(std::fmod(o.rotY, 360.0));
            if (normRot < 0) normRot += 360;
            slRot->setValue(normRot);
            slTilt->setValue(qRound(o.tiltX));
            vlW->setText(QStringLiteral("%1 m").arg(o.w, 0, 'f', 1));
            vlH->setText(QStringLiteral("%1 m").arg(o.h, 0, 'f', 1));
            vlD->setText(QStringLiteral("%1 m").arg(o.d, 0, 'f', 1));
            vlY->setText(QStringLiteral("%1 m").arg(o.y, 0, 'f', 1));
            vlRot->setText(QStringLiteral("%1°").arg(normRot));
            vlTilt->setText(QStringLiteral("%1°").arg(qRound(o.tiltX)));
        }

        if (o.kind == NanquimScene3d::KindBuilding) {
            const int fl = (o.subParam > 0) ? qBound(1, o.subParam, 35) : qBound(1, qRound(o.h / NanquimScene3d::citySpec(o.variant).storey), 35);
            QSignalBlocker bf(slFloors), bs(bldStyleGroup), brf(bldRoofGroup);
            slFloors->setValue(fl);
            vlFloors->setText(QStringLiteral("%1 and.").arg(fl));
            if (QAbstractButton *b = bldStyleGroup->button(qBound(0, o.variant, NanquimScene3d::CITY_BUILDING_STYLES - 1))) b->setChecked(true);
            if (QAbstractButton *b = bldRoofGroup->button(qBound(0, o.extraFlag, 5))) b->setChecked(true);
        } else if (o.kind == NanquimScene3d::KindHuman) {
            QSignalBlocker bp(poseGroup), bb(buildGroup), bhy(slHeadYaw), bhp(slHeadPitch), bar(slArmRaise);
            if (QAbstractButton *b = poseGroup->button(qBound(0, o.variant, 5))) b->setChecked(true);
            if (QAbstractButton *b = buildGroup->button(qBound(0, o.subParam, 2))) b->setChecked(true);
            slHeadYaw->setValue(qRound(o.headYaw));
            slHeadPitch->setValue(qRound(o.headPitch));
            slArmRaise->setValue(qRound(o.armRaise));
            vlHeadYaw->setText(QStringLiteral("%1°").arg(qRound(o.headYaw)));
            vlHeadPitch->setText(QStringLiteral("%1°").arg(qRound(o.headPitch)));
            vlArmRaise->setText(QStringLiteral("%1°").arg(qRound(o.armRaise)));
        } else if (o.kind == NanquimScene3d::KindWallOpen) {
            QSignalBlocker bwg(wallFinGroup);
            if (QAbstractButton *b = wallFinGroup->button(qBound(0, o.subParam, 3))) b->setChecked(true);
        }
    };

    *syncCameraUi = [vp, fpToggleBtn, slFocal, vlFocal, slFish, vlFish, slRoll, vlRoll, slSunAz, vlSunAz, slSunEl, vlSunEl]() {
        QSignalBlocker bfp(fpToggleBtn), bf(slFocal), bfi(slFish), br(slRoll), ba(slSunAz), be(slSunEl);
        fpToggleBtn->setChecked(vp->camera.firstPerson);
        slFocal->setValue(qRound(vp->camera.focalMm));
        vlFocal->setText(QStringLiteral("%1 mm").arg(qRound(vp->camera.focalMm)));
        const int fPct = qRound(vp->camera.fisheye * 100.0);
        slFish->setValue(fPct);
        vlFish->setText(QStringLiteral("%1%").arg(fPct));
        slRoll->setValue(qRound(vp->camera.rollDeg));
        vlRoll->setText(QStringLiteral("%1°").arg(qRound(vp->camera.rollDeg)));
        slSunAz->setValue(qRound(vp->sunAzimuthDeg));
        vlSunAz->setText(QStringLiteral("%1°").arg(qRound(vp->sunAzimuthDeg)));
        slSunEl->setValue(qRound(vp->sunElevationDeg));
        vlSunEl->setText(QStringLiteral("%1°").arg(qRound(vp->sunElevationDeg)));
    };

    vp->onSelectionChanged = [syncInspector]() { if (*syncInspector) (*syncInspector)(); };
    vp->onObjectEdited = [syncInspector]() { if (*syncInspector) (*syncInspector)(); };
    vp->onCameraChanged = [syncCameraUi]() { if (*syncCameraUi) (*syncCameraUi)(); };

    // Conexões de 1ª Pessoa e Olho do Manequim
    QObject::connect(fpToggleBtn, &QPushButton::toggled, d, [vp, syncCameraUi](bool on) {
        vp->camera.setFirstPerson(on, on ? 1.65 : -1.0);
        if (on) vp->camera.pitchDeg = qBound(-65.0, vp->camera.pitchDeg, 65.0);
        vp->update();
        if (*syncCameraUi) (*syncCameraUi)();
    });
    QObject::connect(eyeHumanBtn, &QPushButton::clicked, d, [vp, mwToastGuard, syncCameraUi]() {
        int hi = -1;
        if (vp->selectedIndex >= 0 && vp->selectedIndex < vp->objects.size()
                && vp->objects[vp->selectedIndex].kind == NanquimScene3d::KindHuman) {
            hi = vp->selectedIndex;
        } else {
            for (int i = 0; i < vp->objects.size(); ++i) {
                if (vp->objects[i].kind == NanquimScene3d::KindHuman) { hi = i; break; }
            }
        }
        if (hi < 0) {
            if (mwToastGuard) showToast(mwToastGuard, i18n("Adicione ou selecione um Manequim para usar a visão dele"));
            return;
        }
        const NanquimScene3d::SceneObject &hm = vp->objects[hi];
        vp->camera.firstPerson = true;
        vp->camera.target = {hm.x, hm.y + hm.h * 0.92, hm.z};
        vp->camera.yawDeg = hm.rotY + 180.0;
        vp->camera.pitchDeg = 0.0;
        vp->update();
        if (*syncCameraUi) (*syncCameraUi)();
    });

    // Registra ponto de Desfazer no início do arraste de qualquer slider de edição de bloco
    for (QSlider *edSl : {slW, slH, slD, slY, slRot, slTilt, slFloors, slHeadYaw, slHeadPitch, slArmRaise}) {
        QObject::connect(edSl, &QSlider::sliderPressed, d, [vp]() {
            if (vp->selectedIndex >= 0 && vp->selectedIndex < vp->objects.size()) {
                vp->pushUndo();
            }
        });
    }

    // Conexões de dimensões
    QObject::connect(slW, &QSlider::valueChanged, d, [vp, vlW](int v) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->objects[vp->selectedIndex].w = v / 100.0;
        vlW->setText(QStringLiteral("%1 m").arg(v / 100.0, 0, 'f', 1));
        vp->update();
    });
    QObject::connect(slH, &QSlider::valueChanged, d, [vp, vlH, slFloors, vlFloors](int v) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        NanquimScene3d::SceneObject &o = vp->objects[vp->selectedIndex];
        o.h = v / 100.0;
        vlH->setText(QStringLiteral("%1 m").arg(o.h, 0, 'f', 1));
        if (o.kind == NanquimScene3d::KindBuilding) {
            const int fl = qBound(1, qRound(o.h / NanquimScene3d::citySpec(o.variant).storey), 35);
            o.subParam = fl;
            QSignalBlocker bf(slFloors);
            slFloors->setValue(fl);
            vlFloors->setText(QStringLiteral("%1 and.").arg(fl));
        }
        vp->update();
    });
    QObject::connect(slD, &QSlider::valueChanged, d, [vp, vlD](int v) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->objects[vp->selectedIndex].d = v / 100.0;
        vlD->setText(QStringLiteral("%1 m").arg(v / 100.0, 0, 'f', 1));
        vp->update();
    });
    QObject::connect(slY, &QSlider::valueChanged, d, [vp, vlY](int v) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->objects[vp->selectedIndex].y = v / 100.0;
        vlY->setText(QStringLiteral("%1 m").arg(v / 100.0, 0, 'f', 1));
        vp->update();
    });
    QObject::connect(slRot, &QSlider::valueChanged, d, [vp, vlRot](int v) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->objects[vp->selectedIndex].rotY = double(v);
        vlRot->setText(QStringLiteral("%1°").arg(v));
        vp->update();
    });
    QObject::connect(slTilt, &QSlider::valueChanged, d, [vp, vlTilt](int v) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->objects[vp->selectedIndex].tiltX = double(v);
        vlTilt->setText(QStringLiteral("%1°").arg(v));
        vp->update();
    });

    // Conexões contextuais de Prédio (1..35 andares, 16 tipos, 6 coberturas)
    QObject::connect(slFloors, &QSlider::valueChanged, d, [vp, vlFloors, slH, vlH](int fl) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        NanquimScene3d::SceneObject &o = vp->objects[vp->selectedIndex];
        o.subParam = fl;
        o.h = qBound(2.8, fl * NanquimScene3d::citySpec(o.variant).storey, 110.0);
        vlFloors->setText(QStringLiteral("%1 and.").arg(fl));
        QSignalBlocker bh(slH);
        slH->setValue(qRound(o.h * 100.0));
        vlH->setText(QStringLiteral("%1 m").arg(o.h, 0, 'f', 1));
        vp->update();
    });
    QObject::connect(bldStyleGroup, &QButtonGroup::idClicked, d, [vp, syncInspector](int id) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->pushUndo();
        NanquimScene3d::SceneObject &o = vp->objects[vp->selectedIndex];
        const NanquimScene3d::CitySpec &was = NanquimScene3d::citySpec(o.variant), &now = NanquimScene3d::citySpec(id);
        // quem ainda está no tamanho de fábrica muda para o do tipo novo; tamanho mexido à mão fica
        const bool factory = std::abs(o.w - was.w) < 0.05 && std::abs(o.d - was.d) < 0.05;
        if (o.name == QString::fromUtf8(was.name)) o.name = QString::fromUtf8(now.name);
        const int floors = o.subParam > 0 ? o.subParam : qRound(o.h / was.storey);
        o.variant = id;
        o.subParam = factory ? now.floors : qBound(1, floors, 35);
        if (factory) {
            o.w = now.w;
            o.d = now.d;
            o.extraFlag = now.roof;
        }
        o.h = qBound(3.0, o.subParam * now.storey, 110.0);
        vp->update();
        if (*syncInspector) (*syncInspector)();
    });
    QObject::connect(bldRoofGroup, &QButtonGroup::idClicked, d, [vp](int id) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->pushUndo();
        vp->objects[vp->selectedIndex].extraFlag = qBound(0, id, 5);
        vp->update();
    });

    // Conexões contextuais de Manequim
    QObject::connect(poseGroup, &QButtonGroup::idClicked, d, [vp](int id) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->pushUndo();
        vp->objects[vp->selectedIndex].variant = qBound(0, id, 5);
        vp->update();
    });
    QObject::connect(buildGroup, &QButtonGroup::idClicked, d, [vp](int id) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->pushUndo();
        vp->objects[vp->selectedIndex].subParam = qBound(0, id, 2);
        vp->update();
    });
    QObject::connect(slHeadYaw, &QSlider::valueChanged, d, [vp, vlHeadYaw](int v) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->objects[vp->selectedIndex].headYaw = double(v);
        vlHeadYaw->setText(QStringLiteral("%1°").arg(v));
        vp->update();
    });
    QObject::connect(slHeadPitch, &QSlider::valueChanged, d, [vp, vlHeadPitch](int v) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->objects[vp->selectedIndex].headPitch = double(v);
        vlHeadPitch->setText(QStringLiteral("%1°").arg(v));
        vp->update();
    });
    QObject::connect(slArmRaise, &QSlider::valueChanged, d, [vp, vlArmRaise](int v) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->objects[vp->selectedIndex].armRaise = double(v);
        vlArmRaise->setText(QStringLiteral("%1°").arg(v));
        vp->update();
    });

    // Troca de tipo nos painéis contextuais (veículo, peça de rua, móvel, árvore, parede, piso...)
    for (const KindPanel &p : qAsConst(*panels)) {
        QObject::connect(p.group, &QButtonGroup::idClicked, d, [vp, syncInspector](int id) {
            if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
            vp->pushUndo();
            NanquimScene3d::applyVariant(vp->objects[vp->selectedIndex], id);
            vp->update();
            if (*syncInspector) (*syncInspector)();
        });
    }
    QObject::connect(wallFinGroup, &QButtonGroup::idClicked, d, [vp](int id) {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->pushUndo();
        vp->objects[vp->selectedIndex].subParam = qBound(0, id, 3);
        vp->update();
    });

    // Ações: Duplicar, Fila ×3 (Array), Girar 45°, Apagar
    QObject::connect(dupBtn, &QPushButton::clicked, d, [vp, syncInspector]() {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->pushUndo();
        NanquimScene3d::SceneObject copy = vp->objects[vp->selectedIndex];
        copy.x = qBound(-120.0, copy.x + qMax(0.6, copy.w * (copy.kind == NanquimScene3d::KindBuilding ? 1.0 : 0.65)), 120.0);
        vp->objects.push_back(copy);
        vp->selectedIndex = vp->objects.size() - 1;
        vp->update();
        if (*syncInspector) (*syncInspector)();
    });
    QObject::connect(arrayBtn, &QPushButton::clicked, d, [vp, syncInspector]() {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->pushUndo();
        const NanquimScene3d::SceneObject src = vp->objects[vp->selectedIndex];
        const double rad = qDegreesToRadians(src.rotY);
        const double step = (src.kind == NanquimScene3d::KindPowerPole || src.kind == NanquimScene3d::KindStreetLamp)
            ? 8.0 : qMax(1.4, src.d * 1.25);
        for (int k = 1; k <= 3; ++k) {
            NanquimScene3d::SceneObject c = src;
            if (src.kind == NanquimScene3d::KindBuilding) {
                // prédios em fila ficam encostados ao longo da rua, cada um com os seus detalhes
                c.x = src.x + std::cos(rad) * src.w * k;
                c.z = src.z - std::sin(rad) * src.w * k;
                c.look = src.look + k;
                vp->objects.push_back(c);
                continue;
            }
            c.x = qBound(-34.0, src.x - std::sin(rad) * step * k, 34.0);
            c.z = qBound(-34.0, src.z - std::cos(rad) * step * k, 34.0);
            vp->objects.push_back(c);
        }
        vp->selectedIndex = vp->objects.size() - 1;
        vp->update();
        if (*syncInspector) (*syncInspector)();
    });
    QObject::connect(rotBtn, &QPushButton::clicked, d, [vp, syncInspector]() {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->pushUndo();
        double &ry = vp->objects[vp->selectedIndex].rotY;
        ry = std::fmod(ry + 45.0, 360.0);
        if (ry < 0.0) ry += 360.0;
        vp->update();
        if (*syncInspector) (*syncInspector)();
    });
    QObject::connect(delBtn, &QPushButton::clicked, d, [vp, syncInspector]() {
        if (vp->selectedIndex < 0 || vp->selectedIndex >= vp->objects.size()) return;
        vp->pushUndo();
        vp->objects.removeAt(vp->selectedIndex);
        vp->selectedIndex = vp->objects.isEmpty() ? -1 : qMin(vp->selectedIndex, vp->objects.size() - 1);
        vp->update();
        if (*syncInspector) (*syncInspector)();
    });

    // Conexões de Câmera, Olho de Peixe, Sol, Guias e Rascunho
    QObject::connect(slFocal, &QSlider::valueChanged, d, [vp, vlFocal](int v) {
        vp->camera.focalMm = double(v);
        vlFocal->setText(QStringLiteral("%1 mm").arg(v));
        vp->update();
    });
    QObject::connect(slFish, &QSlider::valueChanged, d, [vp, vlFish](int v) {
        vp->camera.fisheye = v / 100.0;
        vlFish->setText(QStringLiteral("%1%").arg(v));
        vp->update();
    });
    QObject::connect(slRoll, &QSlider::valueChanged, d, [vp, vlRoll](int v) {
        vp->camera.rollDeg = double(v);
        vlRoll->setText(QStringLiteral("%1°").arg(v));
        vp->update();
    });
    QObject::connect(slSunAz, &QSlider::valueChanged, d, [vp, vlSunAz](int v) {
        vp->sunAzimuthDeg = double(v);
        vlSunAz->setText(QStringLiteral("%1°").arg(v));
        vp->update();
    });
    QObject::connect(slSunEl, &QSlider::valueChanged, d, [vp, vlSunEl](int v) {
        vp->sunElevationDeg = double(v);
        vlSunEl->setText(QStringLiteral("%1°").arg(v));
        vp->update();
    });
    QObject::connect(chkShadows,  &QCheckBox::toggled, d, [vp](bool on) { vp->showShadows = on; vp->update(); });
    QObject::connect(chkGizmo,    &QCheckBox::toggled, d, [vp](bool on) { vp->showGizmo = on; vp->update(); });
    QObject::connect(chkCutWalls, &QCheckBox::toggled, d, [vp](bool on) { vp->autoCutWalls = on; vp->update(); });
    QObject::connect(chkComp,     &QCheckBox::toggled, d, [vp](bool on) { vp->showComposition = on; vp->update(); });
    QObject::connect(chkHoriz,    &QCheckBox::toggled, d, [vp](bool on) { vp->showHorizon = on; vp->update(); });
    QObject::connect(chkGrid,     &QCheckBox::toggled, d, [vp](bool on) { vp->showGrid = on; vp->update(); });
    QObject::connect(chkSolid,    &QCheckBox::toggled, d, [vp](bool on) { vp->occludeHidden = on; vp->update(); });
    QObject::connect(draftColGroup, &QButtonGroup::idClicked, d, [vp](int id) { vp->draftColorMode = qBound(0, id, 2); });
    QObject::connect(draftStrokeGroup, &QButtonGroup::idClicked, d, [vp](int id) { vp->strokeWeightMode = qBound(0, id, 2); });
    QObject::connect(chkDraftShade, &QCheckBox::toggled, d, [vp](bool on) { vp->draftShading = on; });

    (*syncInspector)();
    (*syncCameraUi)();

    // --- Rodapé: Só régua/guias ou Rascunho completo ---
    QHBoxLayout *foot = new QHBoxLayout();
    foot->setSpacing(10);
    QPushButton *cancelBtn = nqButton(i18n("Cancelar"), d, "nqGhost");
    QButtonGroup *lookGroup = new QButtonGroup(d);
    QHBoxLayout *looks = chipRow(d, lookGroup, {i18n("Cinza"), i18n("Cores"), i18n("Linhas")}, vp->look);
    lookGroup->button(0)->setToolTip(i18n("A cena sólida em tons de cinza"));
    lookGroup->button(1)->setToolTip(i18n("A cena com as cores do visor"));
    lookGroup->button(2)->setToolTip(i18n("Só os contornos. A cor e a espessura ficam em Câmera e Luz"));
    QPushButton *guidesBtn = nqButton(i18n("Só guias / régua"), d);
    QPushButton *updateBtn = editing ? nqButton(i18n("Atualizar no desenho"), d, "nqPrimary") : nullptr;
    QPushButton *applyBtn = editing ? nqButton(i18n("Colocar outro"), d) : nqButton(i18n("Colocar no desenho"), d, "nqPrimary");
    foot->addWidget(cancelBtn);
    foot->addStretch(1);
    foot->addLayout(looks);
    foot->addSpacing(14);
    foot->addWidget(guidesBtn);
    foot->addWidget(applyBtn);
    if (updateBtn) foot->addWidget(updateBtn);
    // as opções de linha só valem quando ele entra em linhas
    const auto lineOptions = [=]() {
        const bool on = vp->look == NanquimScene3d::LookLines;
        for (QAbstractButton *b : draftColGroup->buttons() + draftStrokeGroup->buttons()) b->setEnabled(on);
        chkDraftShade->setEnabled(on);
        chkSplitLayers->setEnabled(on && !editing);
    };
    lineOptions();
    QObject::connect(lookGroup, &QButtonGroup::idClicked, d, [vp, lineOptions](int id) {
        vp->look = id;
        vp->update();
        lineOptions();
    });
    root->addLayout(foot);

    QObject::connect(cancelBtn, &QPushButton::clicked, d, &QDialog::reject);

    QPointer<KisMainWindow> mwGuard(mw);
    auto stampScene = [mwGuard, d, vp, chkSplitLayers, chkAutoRuler](bool guidesOnly) {
        if (!mwGuard) return;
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

        const bool wantSplit = !guidesOnly && vp->look == NanquimScene3d::LookLines && chkSplitLayers->isChecked();
        const bool living = !guidesOnly && !wantSplit; // entra como cenário vivo
        const bool wantRuler = chkAutoRuler->isChecked();
        const NanquimScene3d::Camera camSnap = vp->camera;

        auto makeLayerFromImage = [&](const QString &name, const QImage &srcImg, KisNodeSP parent, KisNodeSP &above) {
            if (srcImg.isNull()) return;
            KisPaintLayerSP layer = new KisPaintLayer(imgSp, name, OPACITY_OPAQUE_U8);
            if (clipped) {
                KisPaintDeviceSP tmp = new KisPaintDevice(imgSp->colorSpace());
                tmp->convertFromQImage(srcImg, nullptr, target.x(), target.y());
                KisPainter painter(layer->paintDevice(), activeSel);
                painter.bitBlt(target.x(), target.y(), tmp, target.x(), target.y(), target.width(), target.height());
                painter.end();
            } else {
                layer->paintDevice()->convertFromQImage(srcImg, nullptr, target.x(), target.y());
            }
            KisNodeCommandsAdapter adapter(m);
            adapter.addNode(layer, parent, above);
            above = layer;
        };

        QImage imgGuides, imgShadows, imgLines, imgCombined;
        if (wantSplit) {
            imgGuides  = vp->renderStampLayer(target.size(), NanquimScene3d::PassGuidesOnly);
            imgShadows = vp->renderStampLayer(target.size(), NanquimScene3d::PassShadowsOnly);
            imgLines   = vp->renderStampLayer(target.size(), NanquimScene3d::PassLinesOnly);
        } else if (living) {
            rememberSetting(QStringLiteral("cenario.jeito"), vp->look);
            placeScene3d(mwGuard, vp);
        } else {
            imgCombined = vp->renderStamp(target.size(), true);
        }
        d->accept();

        KisNodeSP active = m->activeNode();
        KisNodeSP parent = (active && active->parent()) ? active->parent() : KisNodeSP(imgSp->root());
        KisNodeSP above = (active && active->parent()) ? active : parent->lastChild();

        if (wantSplit) {
            makeLayerFromImage(i18n("Rascunho — Grade 3D"),   imgGuides,  parent, above);
            makeLayerFromImage(i18n("Rascunho — Sombras 3D"), imgShadows, parent, above);
            makeLayerFromImage(i18n("Rascunho — Linhas 3D"),  imgLines,   parent, above);
        } else if (!imgCombined.isNull()) {
            makeLayerFromImage(i18n("Rascunho — Guia 3D"), imgCombined, parent, above);
        }

        // Ponte 3D -> Régua de Perspectiva Nativa do Krita (1/2/3 Pontos de Fuga ou Olho de Peixe 5 PF)
        int createdRulers = 0;
        if (wantRuler) {
            if (KisCanvas2 *canvas = v->canvasBase()) {
                if (KisPaintingAssistantsDecorationSP deco = canvas->paintingAssistantsDecoration()) {
                    const qreal xRes = qMax<qreal>(0.01, imgSp->xRes());
                    const qreal yRes = qMax<qreal>(0.01, imgSp->yRes());
                    const QRectF localStage(0.0, 0.0, target.width(), target.height());
                    const NanquimScene3d::ProjectedFrame pf = NanquimScene3d::makeFrame(camSnap, localStage);
                    auto toDoc = [&](const QPointF &pLocal) -> QPointF {
                        return QPointF((target.x() + pLocal.x()) / xRes, (target.y() + pLocal.y()) / yRes);
                    };

                    if (camSnap.fisheye > 0.15) {
                        if (KisPaintingAssistantFactory *ff = KisPaintingAssistantFactoryRegistry::instance()->get(QStringLiteral("fisheye-point"))) {
                            const double rPx = (M_PI * 0.5 * 1.12 * pf.fisheye + 1.8 * (1.0 - pf.fisheye)) * pf.pxPerUnit * 0.58;
                            const QPointF c = localStage.center();
                            // Arco horizontal (esquerda <-> direita) + Arco vertical (topo <-> base)
                            for (int pass = 0; pass < 2; ++pass) {
                                KisPaintingAssistantSP asst(ff->createPaintingAssistant());
                                if (!asst) continue;
                                if (pass == 0) {
                                    asst->addHandle(new KisPaintingAssistantHandle(toDoc(c + QPointF(-rPx, 0.0))), HandleType::NORMAL);
                                    asst->addHandle(new KisPaintingAssistantHandle(toDoc(c + QPointF( rPx, 0.0))), HandleType::NORMAL);
                                    asst->addHandle(new KisPaintingAssistantHandle(toDoc(c + QPointF(0.0, -rPx * 0.55))), HandleType::NORMAL);
                                } else {
                                    asst->addHandle(new KisPaintingAssistantHandle(toDoc(c + QPointF(0.0, -rPx))), HandleType::NORMAL);
                                    asst->addHandle(new KisPaintingAssistantHandle(toDoc(c + QPointF(0.0,  rPx))), HandleType::NORMAL);
                                    asst->addHandle(new KisPaintingAssistantHandle(toDoc(c + QPointF(rPx * 0.55, 0.0))), HandleType::NORMAL);
                                }
                                deco->addAssistant(asst);
                                ++createdRulers;
                            }
                        }
                    } else {
                        KisPaintingAssistantFactory *vpFac = KisPaintingAssistantFactoryRegistry::instance()->get(QStringLiteral("vanishing point"));
                        KisPaintingAssistantFactory *parFac = KisPaintingAssistantFactoryRegistry::instance()->get(QStringLiteral("parallel ruler"));
                        const double maxDist = qMax(target.width(), target.height()) * 14.0;
                        const NanquimScene3d::Vec3 axes[3] = {{1.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, {0.0, 1.0, 0.0}};
                        bool verticalAdded = false;
                        for (int k = 0; k < 3; ++k) {
                            QPointF vpPt;
                            if (!pf.vanishingPoint(axes[k], vpPt)) continue;
                            if (QLineF(localStage.center(), vpPt).length() > maxDist) continue;
                            if (vpFac) {
                                KisPaintingAssistantSP asst(vpFac->createPaintingAssistant());
                                if (asst) {
                                    asst->addHandle(new KisPaintingAssistantHandle(toDoc(vpPt)), HandleType::NORMAL);
                                    deco->addAssistant(asst);
                                    ++createdRulers;
                                    if (k == 2) verticalAdded = true;
                                }
                            }
                        }
                        if (!verticalAdded && parFac) {
                            const QPointF c = localStage.center();
                            const double half = qMin(target.width(), target.height()) * 0.25;
                            const double rr = qDegreesToRadians(camSnap.rollDeg);
                            const QPointF dv(-std::sin(rr) * half, std::cos(rr) * half);
                            KisPaintingAssistantSP asst(parFac->createPaintingAssistant());
                            if (asst) {
                                asst->addHandle(new KisPaintingAssistantHandle(toDoc(c - dv)), HandleType::NORMAL);
                                asst->addHandle(new KisPaintingAssistantHandle(toDoc(c + dv)), HandleType::NORMAL);
                                deco->addAssistant(asst);
                                ++createdRulers;
                            }
                        }
                    }

                    if (createdRulers > 0) {
                        deco->setAssistantVisible(true);
                        deco->setOutlineVisible(true);
                        deco->setOnlyOneAssistantSnap(true);
                        deco->setVisible(true);
                        deco->uncache();
                        KConfigGroup brushCfg = KSharedConfig::openConfig()->group(QStringLiteral("KritaShape/KisToolBrush"));
                        brushCfg.writeEntry("magnetism", 1000);
                        if (QAction *snapAct = act(mwGuard, "toggle_assistant")) {
                            if (!snapAct->isChecked()) snapAct->trigger();
                        }
                        canvas->updateCanvas();
                    }
                }
            }
        }

        if (createdRulers > 0) {
            showToast(mwGuard, wantSplit
                ? i18n("Camadas 3D + %1 réguas de perspectiva criadas!", createdRulers)
                : i18n("Cenário 3D + %1 réguas de perspectiva sincronizadas na página!", createdRulers));
        } else if (wantSplit) {
            showToast(mwGuard, i18n("3 camadas de rascunho criadas (Linhas, Sombras e Grade)"));
        } else if (guidesOnly) {
            showToast(mwGuard, i18n("Guia de perspectiva criado em rascunho"));
        }
    };

    QObject::connect(guidesBtn, &QPushButton::clicked, d, [stampScene]() { stampScene(true); });
    QObject::connect(applyBtn,  &QPushButton::clicked, d, [stampScene]() { stampScene(false); });
    if (updateBtn) {
        KisImageWSP editImage = initImg;
        QObject::connect(updateBtn, &QPushButton::clicked, d, [mwGuard, d, vp, editImage, editId]() {
            KisImageSP image = editImage.isValid() ? editImage.toStrongRef() : KisImageSP();
            if (mwGuard && image) replaceScene3d(mwGuard, image, editId, vp);
            d->accept();
        });
    }
    d->open();
}
