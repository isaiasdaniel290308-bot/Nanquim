/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// ---------------------------------------------------------------------------
// Ajustes do pincel: o essencial do editor do Krita, num toque
// ---------------------------------------------------------------------------
struct PressureCurve { const char *name; const char *curve; };
const PressureCurve PRESSURE_CURVES[] = {
    {"Leve", "0,0;0.25,0.55;1,1;"},
    {"Normal", "0,0;1,1;"},
    {"Firme", "0,0;0.6,0.3;1,1;"},
};

int currentPressureCurve()
{
    const QString cur = KisConfig(true).pressureTabletCurve().remove(QLatin1Char(' '));
    for (int i = 0; i < 3; i++) {
        if (cur == QLatin1String(PRESSURE_CURVES[i].curve)) return i;
    }
    return -1;
}

void setPressureCurve(int index)
{
    if (index < 0 || index > 2) return;
    KisConfig cfg(false);
    cfg.setPressureTabletCurve(QLatin1String(PRESSURE_CURVES[index].curve));
    KisConfigNotifier::instance()->notifyConfigChanged();
}

// curva de pressão desenhada (só para mostrar)
class CurvePreview : public QWidget
{
public:
    explicit CurvePreview(QWidget *parent) : QWidget(parent) { setFixedSize(220, 150); }
    void setCurve(const QString &curve) { m_curve = curve; update(); }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        g.setPen(QPen(NanquimTheme::palette().line, 1));
        g.setBrush(NanquimTheme::palette().surface);
        g.drawRoundedRect(r, 12, 12);
        for (int i = 1; i < 4; i++) {
            g.drawLine(QPointF(r.left() + r.width() * i / 4, r.top() + 6), QPointF(r.left() + r.width() * i / 4, r.bottom() - 6));
            g.drawLine(QPointF(r.left() + 6, r.top() + r.height() * i / 4), QPointF(r.right() - 6, r.top() + r.height() * i / 4));
        }
        const KisCubicCurve curve(m_curve.isEmpty() ? QStringLiteral("0,0;1,1;") : m_curve);
        const QRectF a = r.adjusted(14, 14, -14, -14);
        QPainterPath path;
        for (int i = 0; i <= 48; i++) {
            const qreal x = i / 48.0;
            const QPointF p(a.left() + x * a.width(), a.bottom() - qBound(0.0, curve.value(x), 1.0) * a.height());
            if (i == 0) path.moveTo(p); else path.lineTo(p);
        }
        g.setPen(QPen(NanquimTheme::palette().accentLight, 2.6, Qt::SolidLine, Qt::RoundCap));
        g.setBrush(Qt::NoBrush);
        g.drawPath(path);
    }
private:
    QString m_curve;
};

// Ajustes do pincel como painel (pendência 3): abre fixado, a página cede
// espaço e dá para testar o traço sem fechar nada. A prévia mostra a cor,
// o tamanho e a opacidade atuais com a curva de pressão escolhida.
const QString BRUSH_SETTINGS_DOCK_ID = QStringLiteral("NanquimBrushSettingsDock");

class StrokePreview : public QWidget
{
public:
    explicit StrokePreview(QWidget *parent) : QWidget(parent) { setFixedHeight(112); }
    void set(const QColor &c, qreal size, qreal opacity, const QString &curve)
    {
        m_color = c; m_size = size; m_opacity = opacity; m_curve = curve;
        update();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        g.setPen(Qt::NoPen);
        g.setBrush(QColor(0xfa, 0xfa, 0xf7));
        g.drawRoundedRect(r, 12, 12);
        const KisCubicCurve curve(m_curve.isEmpty() ? QStringLiteral("0,0;1,1;") : m_curve);
        // largura na prévia: proporcional, mas cabendo no quadro
        const qreal maxW = qBound(1.5, m_size * 0.5, 30.0);
        QColor c = m_color;
        c.setAlphaF(qBound(0.05, m_opacity, 1.0));
        const QRectF a = r.adjusted(22, 18, -22, -18);
        QPointF prev;
        const int n = 90;
        QImage layer(size() * devicePixelRatioF(), QImage::Format_ARGB32_Premultiplied);
        layer.setDevicePixelRatio(devicePixelRatioF());
        layer.fill(Qt::transparent);
        QPainter l(&layer);
        l.setRenderHint(QPainter::Antialiasing);
        QColor solid = m_color;
        solid.setAlpha(255);
        for (int i = 0; i <= n; i++) {
            const qreal t = qreal(i) / n;
            const QPointF p(a.left() + t * a.width(), a.center().y() + std::sin(t * M_PI * 2.0) * a.height() * 0.38);
            // pressão sobe e desce ao longo do traço, como uma mão de verdade
            const qreal pressure = std::sin(t * M_PI);
            const qreal w = qMax(0.8, maxW * qBound(0.0, curve.value(pressure), 1.0));
            if (i > 0) {
                l.setPen(QPen(solid, w, Qt::SolidLine, Qt::RoundCap));
                l.drawLine(prev, p);
            }
            prev = p;
        }
        l.end();
        g.setOpacity(c.alphaF());
        g.drawImage(QPointF(0, 0), layer);
    }
private:
    QColor m_color = Qt::black;
    qreal m_size = 10;
    qreal m_opacity = 1;
    QString m_curve;
};

// ---------------------------------------------------------------------------
// Estabilizador por pincel: liga o estabilizador do Krita na ferramenta Pincel
// e guarda a escolha com o nome do pincel (volta quando o pincel volta).
// ---------------------------------------------------------------------------
const QString STAB_GROUP = QStringLiteral("NanquimStabilizer");

qreal stabDistance(int strength) { return 10.0 + qBound(0, strength, 100) * 1.9; }

QString currentPresetName(KisMainWindow *mw)
{
    KisViewManager *vm = mw->viewManager();
    KisPaintOpPresetSP p = vm && vm->canvasResourceProvider() ? vm->canvasResourceProvider()->currentPreset() : KisPaintOpPresetSP();
    return p ? p->name() : QString();
}

// lê o estado: o guardado deste pincel ou, sem nada guardado, o da ferramenta
void readStabilizer(KisMainWindow *mw, bool *on, int *strength)
{
    KConfigGroup g = KSharedConfig::openConfig()->group(STAB_GROUP);
    const QString name = currentPresetName(mw);
    if (!name.isEmpty() && g.hasKey(name)) {
        const QStringList parts = g.readEntry(name, QString()).split(QLatin1Char(';'));
        *on = parts.value(0) == QLatin1String("1");
        *strength = qBound(0, parts.value(1, QStringLiteral("45")).toInt(), 100);
        return;
    }
    KisConfig cfg(true);
    *on = cfg.lineSmoothingType() == KisSmoothingOptions::STABILIZER;
    *strength = qBound(0, qRound((cfg.lineSmoothingDistanceMax() - 10.0) / 1.9), 100);
}

void applyStabilizer(KisMainWindow *mw, bool on, int strength)
{
    KisViewManager *vm = mw->viewManager();
    if (!vm || !vm->canvasBase()) return;
    KoToolBase *tool = KoToolManager::instance()->toolById(vm->canvasBase(), QStringLiteral("KritaShape/KisToolBrush"));
    if (!tool) return;
    tool->optionWidgets();   // o Pincel do Krita cria os controles sob demanda; os ajustes passam por eles
    tool->setProperty("smoothingType", on ? int(KisSmoothingOptions::STABILIZER) : int(KisSmoothingOptions::NO_SMOOTHING));
    if (on) tool->setProperty("smoothnessQualityMax", qRound(stabDistance(strength)));
}

void storeStabilizer(KisMainWindow *mw, bool on, int strength)
{
    const QString name = currentPresetName(mw);
    if (name.isEmpty()) return;
    KConfigGroup g = KSharedConfig::openConfig()->group(STAB_GROUP);
    g.writeEntry(name, QStringLiteral("%1;%2").arg(on ? 1 : 0).arg(strength));
}

// teste ao vivo: risque aqui; a linha cinza é a mão, a clara é com o estabilizador
class StabilizerPad : public QWidget
{
public:
    explicit StabilizerPad(QWidget *parent) : QWidget(parent)
    {
        setFixedHeight(120);
        setAttribute(Qt::WA_TabletTracking, false);
        setToolTip(i18n("Risque aqui para testar o traço"));
        // risco de exemplo até o primeiro teste
        for (int i = 0; i < 64; i++) {
            const qreal t = i / 63.0;
            const qreal r = std::sin((i + 1) * 12.9898) * 43758.5453;
            m_points << Pt{QPointF(t, 0.5 + 0.2 * std::sin(t * M_PI * 2.2 + 0.4) + (r - std::floor(r) - 0.5) * 0.13),
                           std::sin(t * M_PI) * 0.7 + 0.3};
        }
    }
    void set(bool on, int strength, qreal size, qreal opacity, const QColor &c)
    {
        m_on = on; m_strength = strength; m_size = size; m_opacity = opacity; m_color = c;
        update();
    }
protected:
    struct Pt { QPointF p; qreal pressure; };   // p em fração do quadro (0..1)

    void add(const QPointF &local, qreal pressure, bool start)
    {
        const QPointF f(qBound(0.0, local.x() / qMax(1, width()), 1.0), qBound(0.0, local.y() / qMax(1, height()), 1.0));
        if (start) m_points.clear();
        if (!m_points.isEmpty() && QLineF(m_points.last().p, f).length() < 0.003) return;
        m_points << Pt{f, pressure};
        update();
    }
    void tabletEvent(QTabletEvent *e) override
    {
        if (e->type() == QEvent::TabletPress) { m_down = true; add(e->posF(), e->pressure(), true); }
        else if (e->type() == QEvent::TabletMove && m_down) add(e->posF(), e->pressure(), false);
        else if (e->type() == QEvent::TabletRelease) m_down = false;
        e->accept();
    }
    void mousePressEvent(QMouseEvent *e) override { m_down = true; add(e->localPos(), 0.7, true); }
    void mouseMoveEvent(QMouseEvent *e) override { if (m_down) add(e->localPos(), 0.7, false); }
    void mouseReleaseEvent(QMouseEvent *) override { m_down = false; }
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        g.setPen(QPen(NanquimTheme::palette().line, 1));
        g.setBrush(NanquimTheme::palette().bg);
        g.drawRoundedRect(r, 12, 12);
        if (m_points.size() < 2) {
            g.setPen(NanquimTheme::palette().textFaint);
            g.drawText(r, Qt::AlignCenter, i18n("Risque aqui"));
            return;
        }
        auto toWidget = [this](const QPointF &f) { return QPointF(f.x() * width(), f.y() * height()); };
        // mão
        QPainterPath raw;
        raw.moveTo(toWidget(m_points.first().p));
        for (int i = 1; i < m_points.size(); i++) raw.lineTo(toWidget(m_points[i].p));
        g.setPen(QPen(NanquimTheme::palette().textFaint, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        g.drawPath(raw);
        // com estabilizador: média dos pontos vizinhos, mais larga quanto mais força
        const int w = m_on ? 1 + qRound(m_strength / 100.0 * 18) : 0;
        QVector<QPointF> smooth;
        for (int i = 0; i < m_points.size(); i++) {
            if (!w) { smooth << toWidget(m_points[i].p); continue; }
            QPointF acc; int n = 0;
            for (int k = i - w; k <= i + w; k++) {
                if (k >= 0 && k < m_points.size()) { acc += m_points[k].p; n++; }
            }
            smooth << toWidget(acc / n);
        }
        QColor ink = m_color.lightnessF() < 0.25 ? NanquimTheme::palette().text : m_color;
        ink.setAlphaF(qBound(0.15, m_opacity, 1.0));
        const qreal maxW = qBound(1.5, 2.0 + m_size * 0.15, 12.0);
        for (int i = 1; i < smooth.size(); i++) {
            g.setPen(QPen(ink, qMax(1.0, maxW * m_points[i].pressure), Qt::SolidLine, Qt::RoundCap));
            g.drawLine(smooth[i - 1], smooth[i]);
        }
    }
private:
    QVector<Pt> m_points;
    bool m_down = false;
    bool m_on = true;
    int m_strength = 45;
    qreal m_size = 10;
    qreal m_opacity = 1;
    QColor m_color = Qt::white;
};

// interruptor (liga/desliga) desenhado como no design
class NqSwitch : public QAbstractButton
{
public:
    explicit NqSwitch(QWidget *parent) : QAbstractButton(parent)
    {
        setCheckable(true);
        setFixedSize(52, 32);
        setFocusPolicy(Qt::NoFocus);
    }
    QSize sizeHint() const override { return QSize(52, 32); }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        g.setPen(Qt::NoPen);
        if (isChecked()) {
            QLinearGradient grad(0, 0, width(), 0);
            grad.setColorAt(0, NanquimTheme::palette().accent);
            grad.setColorAt(1, NanquimTheme::palette().accentLight);
            g.setBrush(grad);
        } else {
            g.setBrush(NanquimTheme::palette().border3);
        }
        g.drawRoundedRect(rect(), 16, 16);
        g.setBrush(isChecked() ? QColor(0x13, 0x23, 0x20) : NanquimTheme::palette().text);
        g.drawEllipse(QRectF(isChecked() ? 24 : 4, 4, 24, 24));
    }
};

QDockWidget *buildBrushSettingsDock(KisMainWindow *mw)
{
    QDockWidget *dock = new QDockWidget(i18n("Ajustes do pincel"), mw);
    dock->setObjectName(BRUSH_SETTINGS_DOCK_ID);
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetClosable);
    QScrollArea *scroll = new QScrollArea(dock);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QWidget *body = new QWidget(scroll);
    body->setObjectName(QStringLiteral("nanquimBrushSettingsBody"));
    body->setAttribute(Qt::WA_StyledBackground);
    body->setStyleSheet(NanquimTheme::recolorStyle(QLatin1String(SHEET_STYLE) + QStringLiteral(
        "QWidget#nanquimBrushSettingsBody { background: #2e2d29; }"
        "QWidget#nanquimBrushSettingsBody QLabel { background: transparent; }"
        "QPushButton#nqRow { border: none; border-top: 1px solid #4a4842; border-radius: 0; background: transparent;"
        "  text-align: left; padding: 0; font-size: 16px; min-height: 52px; }"))
        + NanquimTheme::panelTextureRule(QStringLiteral("QWidget#nanquimBrushSettingsBody")));
    scroll->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("QScrollArea { background: #2e2d29; border: none; }")));
    KisKineticScroller::createPreconfiguredScroller(scroll);
    QVBoxLayout *root = new QVBoxLayout(body);
    root->setContentsMargins(20, 6, 20, 16);
    root->setSpacing(10);
    body->setMinimumWidth(340);

    // teste ao vivo
    StabilizerPad *pad = new StabilizerPad(body);
    root->addWidget(pad);
    QLabel *legend = nqLabel(i18n("Cinza: sua mão · Claro: com o estabilizador"), "nqSmall", body, true);
    root->addWidget(legend);

    auto addSlider = [body, root](const QString &title, int min, int max, std::function<QString(int)> fmt) {
        QHBoxLayout *t = new QHBoxLayout();
        t->addWidget(nqLabel(title, "nqItem", body), 1);
        QLabel *v = nqLabel(QString(), "nqSmall", body);
        v->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("font-size: 14px; color: #a8a398;")));
        t->addWidget(v);
        QSlider *s = new QSlider(Qt::Horizontal, body);
        s->setRange(min, max);
        QObject::connect(s, &QSlider::valueChanged, v, [v, fmt](int x) { v->setText(fmt(x)); });
        QVBoxLayout *box = new QVBoxLayout();
        box->setSpacing(2);
        box->addLayout(t);
        box->addWidget(s);
        root->addLayout(box);
        return s;
    };
    QSlider *sizeS = addSlider(i18n("Tamanho"), 0, 1000, [](int v) { return QStringLiteral("%1 px").arg(qRound(sliderToSize(v))); });
    sizeS->setProperty("nanquimSliderMode", QStringLiteral("brushSize"));
    QSlider *opacityS = addSlider(i18n("Opacidade"), 1, 100, [](int v) { return QStringLiteral("%1%").arg(v); });
    QSlider *flowS = addSlider(i18n("Fluxo"), 1, 100, [](int v) { return QStringLiteral("%1%").arg(v); });

    // estabilizador
    root->addWidget(nqDivider(body));
    QHBoxLayout *stabHead = new QHBoxLayout();
    QVBoxLayout *stabText = new QVBoxLayout();
    stabText->setSpacing(1);
    QLabel *stabTitle = nqLabel(i18n("Estabilizador"), "nqItem", body);
    stabTitle->setStyleSheet(QStringLiteral("font-size: 16px;"));
    stabText->addWidget(stabTitle);
    stabText->addWidget(nqLabel(i18n("Alisa as tremidas da mão"), "nqSmall", body));
    stabHead->addLayout(stabText, 1);
    NqSwitch *stabOn = new NqSwitch(body);
    stabHead->addWidget(stabOn, 0, Qt::AlignVCenter);
    root->addLayout(stabHead);
    QWidget *stabBlock = new QWidget(body);
    QVBoxLayout *sb = new QVBoxLayout(stabBlock);
    sb->setContentsMargins(0, 0, 0, 0);
    sb->setSpacing(6);
    QButtonGroup *stabPresets = new QButtonGroup(stabBlock);
    QHBoxLayout *presetRow = new QHBoxLayout();
    presetRow->setSpacing(8);
    const int presetValues[] = {20, 45, 75};
    const char *presetNames[] = {"Leve", "Médio", "Forte"};
    for (int i = 0; i < 3; i++) {
        QPushButton *chip = nqChip(i18n(presetNames[i]), stabBlock, stabPresets, presetValues[i]);
        presetRow->addWidget(chip, 1);
    }
    stabPresets->setExclusive(false);
    sb->addLayout(presetRow);
    QHBoxLayout *strHead = new QHBoxLayout();
    strHead->addWidget(nqLabel(i18n("Força"), "nqItem", stabBlock), 1);
    QLabel *strVal = nqLabel(QString(), "nqSmall", stabBlock);
    strVal->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("font-size: 14px; color: #a8a398;")));
    strHead->addWidget(strVal);
    sb->addLayout(strHead);
    QSlider *strength = new QSlider(Qt::Horizontal, stabBlock);
    strength->setRange(0, 100);
    sb->addWidget(strength);
    sb->addWidget(nqLabel(i18n("Mais força deixa a linha mais lisa, mas o traço demora um pouco a alcançar a caneta. "
                               "Vale para este pincel."), "nqSmall", stabBlock, true));
    root->addWidget(stabBlock);

    // curva de pressão (recolhida)
    QPushButton *curveRow = new QPushButton(i18n("Curva de pressão"), body);
    curveRow->setObjectName(QStringLiteral("nqRow"));
    curveRow->setCheckable(true);
    curveRow->setIcon(designIcon(Svg::FORWARD, 20));
    curveRow->setLayoutDirection(Qt::RightToLeft);
    root->addWidget(curveRow);
    QWidget *curveBlock = new QWidget(body);
    QVBoxLayout *cb = new QVBoxLayout(curveBlock);
    cb->setContentsMargins(0, 0, 0, 0);
    QButtonGroup *handGroup = new QButtonGroup(curveBlock);
    cb->addLayout(chipRow(curveBlock, handGroup, {i18n("Leve"), i18n("Normal"), i18n("Firme")}, currentPressureCurve()));
    cb->addWidget(nqLabel(i18n("Força da caneta. Vale para todos os pincéis."), "nqSmall", curveBlock, true));
    curveBlock->hide();
    root->addWidget(curveBlock);
    QObject::connect(curveRow, &QPushButton::toggled, curveBlock, [curveBlock, curveRow](bool on) {
        curveBlock->setVisible(on);
        curveRow->setIcon(designIcon(on ? "<path d='M6 9l6 6 6-6'/>" : Svg::FORWARD, 20));
    });

    // rodapé
    root->addWidget(nqDivider(body));
    QPushButton *restore = nqButton(i18n("Restaurar"), body);
    QPushButton *save = nqButton(i18n("Salvar pincel"), body, "nqPrimary");
    QHBoxLayout *row = new QHBoxLayout();
    row->setSpacing(12);
    row->addStretch(1);
    row->addWidget(restore);
    row->addWidget(save);
    root->addLayout(row);
    QPushButton *saveNew = nqButton(i18n("Salvar como novo"), body, "nqGhost");
    QPushButton *full = nqButton(i18n("Editor completo do Krita"), body, "nqGhost");
    QHBoxLayout *row2 = new QHBoxLayout();
    row2->addWidget(saveNew);
    row2->addStretch(1);
    row2->addWidget(full);
    root->addLayout(row2);
    root->addStretch(1);
    scroll->setWidget(body);
    dock->setWidget(scroll);

    QPointer<KisMainWindow> guard(mw);
    QSharedPointer<bool> pulling(new bool(false));
    auto refreshPad = [guard, pad, sizeS, opacityS, stabOn, strength]() {
        if (!guard) return;
        KisViewManager *vm = guard->viewManager();
        const QColor c = vm && vm->canvasResourceProvider() ? vm->canvasResourceProvider()->fgColor().toQColor() : QColor(Qt::white);
        pad->set(stabOn->isChecked(), strength->value(), sliderToSize(sizeS->value()), opacityS->value() / 100.0, c);
    };
    auto syncPresets = [stabPresets, strength, stabOn]() {
        Q_FOREACH (QAbstractButton *b, stabPresets->buttons()) {
            QSignalBlocker block(b);
            b->setChecked(stabOn->isChecked() && stabPresets->id(b) == strength->value());
        }
    };
    auto pull = [guard, dock, sizeS, opacityS, flowS, stabOn, strength, stabBlock, strVal, pulling, refreshPad, syncPresets]() {
        if (!guard) return;
        KisViewManager *vm = guard->viewManager();
        if (!vm || !vm->canvasResourceProvider()) return;
        KoCanvasResourceProvider *res = resources(guard);
        QString n = currentPresetName(guard);
        n.replace(QLatin1Char('_'), QLatin1Char(' '));
        dock->setWindowTitle(n.isEmpty() ? i18n("Ajustes do pincel") : n);
        const qreal size = res ? res->resource(KoCanvasResource::Size).toReal() : 10.0;
        const qreal opacity = res ? res->resource(KoCanvasResource::Opacity).toReal() : 1.0;
        const qreal flow = res ? res->resource(KoCanvasResource::Flow).toReal() : 1.0;
        bool on = false;
        int str = 45;
        readStabilizer(guard, &on, &str);
        // os rótulos acompanham; o pincel não é tocado enquanto lê
        *pulling = true;
        sizeS->setValue(sizeToSlider(size));
        opacityS->setValue(qRound(opacity * 100));
        flowS->setValue(qRound(flow * 100));
        stabOn->setChecked(on);
        strength->setValue(str);
        *pulling = false;
        strVal->setText(QStringLiteral("%1%").arg(str));
        stabBlock->setVisible(on);
        syncPresets();
        refreshPad();
    };
    auto stabChanged = [guard, stabOn, strength, stabBlock, strVal, pulling, refreshPad, syncPresets]() {
        strVal->setText(QStringLiteral("%1%").arg(strength->value()));
        stabBlock->setVisible(stabOn->isChecked());
        syncPresets();
        refreshPad();
        if (*pulling || !guard) return;
        storeStabilizer(guard, stabOn->isChecked(), strength->value());
        applyStabilizer(guard, stabOn->isChecked(), strength->value());
    };
    QObject::connect(stabOn, &QAbstractButton::toggled, dock, [stabChanged](bool) { stabChanged(); });
    QObject::connect(strength, &QSlider::valueChanged, dock, [stabChanged](int) { stabChanged(); });
    QObject::connect(stabPresets, &QButtonGroup::idClicked, dock, [strength, stabOn](int v) {
        stabOn->setChecked(true);
        strength->setValue(v);
    });
    QObject::connect(sizeS, &QSlider::valueChanged, mw, [mw, pulling, refreshPad](int v) {
        refreshPad();
        if (*pulling) return;
        if (KisViewManager *m = mw->viewManager()) m->canvasResourceProvider()->setSize(sliderToSize(v));
    });
    QObject::connect(opacityS, &QSlider::valueChanged, mw, [mw, pulling, refreshPad](int v) {
        refreshPad();
        if (*pulling) return;
        if (KisViewManager *m = mw->viewManager()) m->canvasResourceProvider()->setOpacity(v / 100.0);
    });
    QObject::connect(flowS, &QSlider::valueChanged, mw, [mw, pulling](int v) {
        if (*pulling) return;
        if (KisViewManager *m = mw->viewManager()) m->canvasResourceProvider()->setFlow(v / 100.0);
    });
    if (KoCanvasResourceProvider *r = resources(mw)) {
        QObject::connect(r, &KoCanvasResourceProvider::canvasResourceChanged, dock, [pull](int key, const QVariant &) {
            if (key == KoCanvasResource::Size || key == KoCanvasResource::Opacity || key == KoCanvasResource::Flow
                    || key == KoCanvasResource::CurrentPaintOpPreset || key == KoCanvasResource::ForegroundColor) {
                pull();
            }
        });
    }
    QObject::connect(handGroup, &QButtonGroup::idClicked, dock, [pull](int id) {
        setPressureCurve(id);
        pull();
    });
    QObject::connect(dock, &QDockWidget::visibilityChanged, dock, [pull](bool on) { if (on) pull(); });

    QObject::connect(full, &QPushButton::clicked, mw, [mw, dock]() {
        closePanel(mw, dock, false);
        QTimer::singleShot(150, mw, [mw]() { openBrushEditor(mw); });
    });
    QObject::connect(restore, &QPushButton::clicked, mw, [mw, pull]() {
        if (QAction *a = act(mw, "reload_preset_action")) a->trigger();
        QTimer::singleShot(50, mw, pull);
    });
    QObject::connect(saveNew, &QPushButton::clicked, mw, [mw]() {
        if (saveCurrentAsNewBrush(mw)) showToast(mw, i18n("Pincel novo guardado nos Importados"));
    });
    QObject::connect(save, &QPushButton::clicked, mw, [mw]() {
        KisViewManager *m = mw->viewManager();
        KisPaintOpPresetSP p = m && m->canvasResourceProvider() ? m->canvasResourceProvider()->currentPreset() : KisPaintOpPresetSP();
        if (p && KisResourceUserOperations::updateResourceWithUserInput(mw, p)) {
            showToast(mw, i18n("Pincel salvo"));
        }
    });
    dock->hide();
    mw->addDockWidget(panelArea(), dock);
    dock->hide();
    pull();
    return dock;
}

// cada pincel volta com o próprio estabilizador (se ele tiver um guardado)
void installStabilizerPerBrush(KisMainWindow *mw)
{
    KoCanvasResourceProvider *r = resources(mw);
    if (!r) return;
    QPointer<KisMainWindow> guard(mw);
    QObject::connect(r, &KoCanvasResourceProvider::canvasResourceChanged, mw, [guard](int key, const QVariant &) {
        if (key != KoCanvasResource::CurrentPaintOpPreset || !guard) return;
        const QString name = currentPresetName(guard);
        if (name.isEmpty() || !KSharedConfig::openConfig()->group(STAB_GROUP).hasKey(name)) return;
        bool on = false;
        int str = 45;
        readStabilizer(guard, &on, &str);
        applyStabilizer(guard, on, str);
    });
}

void showBrushSettings(KisMainWindow *mw)
{
    QDockWidget *dock = mw->findChild<QDockWidget*>(BRUSH_SETTINGS_DOCK_ID);
    if (!dock) {
        // primeira vez: abre fixado (o artista testa o traço com ele aberto)
        KConfigGroup cfg = KSharedConfig::openConfig()->group("Nanquim");
        const QByteArray key = QStringLiteral("pinned_%1").arg(BRUSH_SETTINGS_DOCK_ID).toUtf8();
        if (!cfg.hasKey(key.constData())) cfg.writeEntry(key.constData(), true);
        dock = buildBrushSettingsDock(mw);
    }
    if (!panelOpen(mw, dock)) togglePanelFrom(mw, dock, mw->findChild<QToolButton*>(QStringLiteral("nanquimBrushButton")));
}
