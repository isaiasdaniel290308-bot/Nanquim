/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Requadros e balões: formas vetoriais (editáveis com a ferramenta de seleção
// de formas), criadas numa camada vetorial própria, com desfazer.
// As medidas do SVG ficam em pontos (1/72 pol), como no .kra do Krita.
// ---------------------------------------------------------------------------
struct PanelRow { qreal height; QList<qreal> columns; };
struct PanelLayout { const char *name; QList<PanelRow> rows; };

QList<PanelLayout> panelLayouts()
{
    return {
        {"1 quadro", {{1, {1}}}},
        {"2 faixas", {{1, {1}}, {1, {1}}}},
        {"3 faixas", {{1, {1}}, {1, {1}}, {1, {1}}}},
        {"4 quadros (2×2)", {{1, {1, 1}}, {1, {1, 1}}}},
        {"6 quadros (2×3)", {{1, {1, 1}}, {1, {1, 1}}, {1, {1, 1}}}},
        {"Mangá, 5 quadros", {{1.25, {1}}, {1, {0.42, 0.58}}, {1.1, {0.6, 0.4}}}},
        {"Mangá, 6 quadros", {{1, {0.55, 0.45}}, {1.2, {1}}, {1, {0.35, 0.3, 0.35}}}},
        {"Destaque embaixo", {{1, {1, 1}}, {1.6, {1}}}},
        {"Tirinha, 4 quadros", {{1, {1, 1, 1, 1}}}},
    };
}

QList<QRectF> layoutRects(const PanelLayout &layout, const QRectF &area, qreal gutterX, qreal gutterY)
{
    QList<QRectF> rects;
    qreal totalH = 0;
    for (const PanelRow &r : layout.rows) totalH += r.height;
    const qreal usableH = area.height() - gutterY * (layout.rows.size() - 1);
    qreal y = area.top();
    for (const PanelRow &r : layout.rows) {
        const qreal h = usableH * r.height / totalH;
        qreal totalW = 0;
        for (qreal c : r.columns) totalW += c;
        const qreal usableW = area.width() - gutterX * (r.columns.size() - 1);
        qreal x = area.left();
        for (qreal c : r.columns) {
            const qreal w = usableW * c / totalW;
            rects << QRectF(x, y, w, h);
            x += w + gutterX;
        }
        y += h + gutterY;
    }
    return rects;
}

QIcon layoutIcon(const PanelLayout &layout)
{
    const qreal dpr = qApp->devicePixelRatio();
    QPixmap pm(QSize(64, 90) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter g(&pm);
    g.setRenderHint(QPainter::Antialiasing);
    g.fillRect(QRectF(0, 0, 64, 90), QColor(0xfa, 0xfa, 0xf7));
    g.setPen(QPen(QColor(0x15, 0x15, 0x15), 2));
    g.setBrush(Qt::NoBrush);
    for (const QRectF &r : layoutRects(layout, QRectF(6, 7, 52, 76), 3, 4)) {
        g.drawRect(r);
    }
    return QIcon(pm);
}

// A camada nova só pode virar a ativa depois que o Krita cria a forma dela
// (o acréscimo passa pela fila de comandos). Ativar antes dava o aviso
// "shape" do gerenciador de camadas e deixava a seleção num estado errado.
void activateWhenReady(QPointer<KisViewManager> vm, QPointer<KisDocument> doc, KisNodeSP node, int tries)
{
    if (!vm || !doc || !node) return;
    if (doc->shapeForNode(node)) {
        vm->nodeManager()->slotNonUiActivatedNode(node);
        return;
    }
    if (tries <= 0) {
        KisUsageLogger::log(QStringLiteral("[Nanquim] camada nova sem forma; não foi ativada"));
        return;
    }
    QTimer::singleShot(50, vm.data(), [vm, doc, node, tries]() { activateWhenReady(vm, doc, node, tries - 1); });
}

// adiciona formas vindas de um SVG (em pontos) numa camada vetorial
bool addVectorShapes(KisMainWindow *mw, const QString &layerName, const QString &svgBody, bool reuseLayer)
{
    KisView *view = mw->activeView();
    KisViewManager *vm = mw->viewManager();
    if (!view || !view->document() || !view->image() || !vm) return false;
    KisImageSP image = view->image();
    KisDocument *doc = view->document();

    const qreal ptW = image->width() / image->xRes();
    const qreal ptH = image->height() / image->yRes();
    const QString svg = QStringLiteral(
        "<?xml version=\"1.0\" standalone=\"no\"?>"
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%1pt\" height=\"%2pt\" viewBox=\"0 0 %1 %2\">%3</svg>")
            .arg(ptW).arg(ptH).arg(svgBody);
    QByteArray data = svg.toUtf8();
    QBuffer buffer(&data);
    buffer.open(QIODevice::ReadOnly);
    const QList<KoShape*> shapes = KisShapeLayer::createShapesFromSvg(
                &buffer, QString(), image->bounds(), 72.0 * image->xRes(),
                doc->shapeController()->resourceManager(), false, nullptr);
    if (shapes.isEmpty()) {
        KisUsageLogger::log(QStringLiteral("[Nanquim] formas vetoriais: SVG não gerou formas"));
        return false;
    }

    KisShapeLayer *existing = nullptr;
    if (reuseLayer) {
        for (KisNodeSP child = image->root()->firstChild(); child; child = child->nextSibling()) {
            if (child->name() == layerName) {
                existing = dynamic_cast<KisShapeLayer*>(child.data());
                if (existing) break;
            }
        }
    }
    if (existing) {
        Q_FOREACH (KoShape *shape, shapes) {
            existing->addShape(shape);
        }
        vm->nodeManager()->slotNonUiActivatedNode(existing);
        return true;
    }
    KisShapeLayerSP layer = new KisShapeLayer(doc->shapeController(), image, layerName, OPACITY_OPAQUE_U8);
    Q_FOREACH (KoShape *shape, shapes) {
        layer->addShape(shape);
    }
    KisNodeCommandsAdapter adapter(vm);
    adapter.addNode(layer, image->root(), image->root()->lastChild());
    activateWhenReady(QPointer<KisViewManager>(vm), QPointer<KisDocument>(doc), KisNodeSP(layer.data()), 40);
    return true;
}


// balões: forma com contorno preto e fundo branco, no centro da página
QString balloonPath(int kind, const QRectF &r, qreal unit)
{
    const QPointF c = r.center();
    const qreal rx = r.width() / 2, ry = r.height() / 2;
    QString d;
    auto pt = [](const QPointF &p) { return QStringLiteral("%1 %2").arg(p.x()).arg(p.y()); };
    if (kind == 0) {
        // fala: elipse com rabicho para baixo à esquerda
        const qreal a1 = qDegreesToRadians(110.0), a2 = qDegreesToRadians(128.0);
        const QPointF p1(c.x() + rx * std::cos(a1), c.y() + ry * std::sin(a1));
        const QPointF p2(c.x() + rx * std::cos(a2), c.y() + ry * std::sin(a2));
        const QPointF tip(c.x() - rx * 0.75, c.y() + ry * 1.75);
        d = QStringLiteral("M %1 L %2 L %3 A %4 %5 0 1 1 %1 Z")
                .arg(pt(p1), pt(tip), pt(p2)).arg(rx).arg(ry);
        return QStringLiteral("<path d=\"%1\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%2\" stroke-linejoin=\"round\"/>")
                .arg(d).arg(unit);
    }
    if (kind == 1) {
        // pensamento: nuvem e bolinhas
        const int bumps = 11;
        for (int i = 0; i <= bumps; i++) {
            const qreal a = 2 * M_PI * i / bumps;
            const QPointF p(c.x() + rx * std::cos(a), c.y() + ry * std::sin(a));
            if (i == 0) {
                d += QStringLiteral("M %1 ").arg(pt(p));
            } else {
                const qreal am = 2 * M_PI * (i - 0.5) / bumps;
                const QPointF ctrl(c.x() + rx * 1.32 * std::cos(am), c.y() + ry * 1.32 * std::sin(am));
                d += QStringLiteral("Q %1 %2 ").arg(pt(ctrl), pt(p));
            }
        }
        d += QLatin1String("Z");
        QString out = QStringLiteral("<path d=\"%1\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%2\" stroke-linejoin=\"round\"/>")
                .arg(d).arg(unit);
        const qreal sizes[] = {0.16, 0.1};
        for (int i = 0; i < 2; i++) {
            const qreal s = rx * sizes[i];
            const QPointF bc(c.x() - rx * (0.65 + 0.3 * i), c.y() + ry * (1.45 + 0.45 * i));
            out += QStringLiteral("<ellipse cx=\"%1\" cy=\"%2\" rx=\"%3\" ry=\"%4\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%5\"/>")
                    .arg(bc.x()).arg(bc.y()).arg(s).arg(s * 0.8).arg(unit);
        }
        return out;
    }
    if (kind == 2) {
        // grito: estrela irregular
        const int points = 18;
        for (int i = 0; i < points * 2; i++) {
            const qreal a = M_PI * i / points;
            const qreal k = (i % 2 == 0) ? (1.18 + 0.12 * ((i * 7) % 3)) : 0.86;
            const QPointF p(c.x() + rx * k * std::cos(a), c.y() + ry * k * std::sin(a));
            d += (i == 0 ? QStringLiteral("M ") : QStringLiteral("L ")) + pt(p) + QLatin1Char(' ');
        }
        d += QLatin1String("Z");
        return QStringLiteral("<path d=\"%1\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%2\" stroke-linejoin=\"miter\"/>")
                .arg(d).arg(unit);
    }
    // narração: caixa
    return QStringLiteral("<rect x=\"%1\" y=\"%2\" width=\"%3\" height=\"%4\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%5\"/>")
            .arg(r.x()).arg(r.y() + r.height() * 0.2).arg(r.width()).arg(r.height() * 0.6).arg(unit);
}


// Requadro e Balão no topo ligam a ferramenta; os prontos ficam na barra dela
void addToolButton(KisMainWindow *mw, QToolBar *top, const char *toolId, const QString &name, const char *svg)
{
    QToolButton *b = iconButton(top, name, designIcon(svg), true);
    b->setProperty(NEEDS_CANVAS, true);
    KoToolManager *tm = KoToolManager::instance();
    auto sync = [b, tm, toolId]() { b->setChecked(tm->activeToolId() == QLatin1String(toolId)); };
    QObject::connect(b, &QToolButton::clicked, mw, [mw, b, sync, toolId]() {
        if (QAction *a = act(mw, toolId)) a->trigger();
        // o toque marca o botão na hora; depois a marca volta a seguir a ferramenta de verdade
        QTimer::singleShot(150, b, sync);
    });
    QObject::connect(tm, &KoToolManager::changedTool, b, [sync](KoCanvasController *) { sync(); });
    top->addWidget(b);
}
