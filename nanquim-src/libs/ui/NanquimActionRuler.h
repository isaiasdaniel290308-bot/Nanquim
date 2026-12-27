/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_ACTION_RULER_H
#define NANQUIM_ACTION_RULER_H

#include <QFrame>
#include <QWidget>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPushButton>
#include <QToolButton>
#include <QLabel>
#include <QSlider>
#include <QMouseEvent>
#include <QPointer>
#include <QtMath>
#include <cmath>
#include <functional>

#include "KisMainWindow.h"
#include "KisView.h"
#include "canvas/kis_canvas2.h"
#include "canvas/kis_coordinates_converter.h"
#include "kis_painting_assistant.h"
#include "kis_painting_assistants_decoration.h"
#include "NanquimTheme.h"

/**
 * Nanquim: Régua de Ação e Formas (estilo PENUP / Clip Studio).
 *
 * Barra flutuante compacta que cria e ajusta em 1 toque os assistentes nativos do
 * Krita travados em 100% (Paralela, Foco Radial, Círculo e Elipse), obrigando o
 * traço a ficar matematicamente reto/geométrico enquanto preserva 100% da pressão,
 * inclinação e textura do pincel próprio do artista.
 */
namespace NanquimActionRuler
{

enum Mode {
    ModeNone = 0,
    ModeParallel = 1,
    ModeRadial = 2,
    ModeCircle = 3,
    ModeEllipse = 4
};

class ActionRulerBar : public QFrame
{
public:
    explicit ActionRulerBar(KisMainWindow *mw)
        : QFrame(mw), m_mw(mw)
    {
        setObjectName(QStringLiteral("nanquimActionRuler"));
        setAttribute(Qt::WA_StyledBackground, true);
        setFocusPolicy(Qt::NoFocus);

        QVBoxLayout *root = new QVBoxLayout(this);
        root->setContentsMargins(12, 8, 12, 10);
        root->setSpacing(6);

        // --- Linha 1: Cabeçalho arrastável + 4 modos + Limpar + Fechar ---
        QHBoxLayout *row1 = new QHBoxLayout();
        row1->setSpacing(5);

        m_title = new QLabel(QStringLiteral("Régua"), this);
        m_title->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("font-size: 14px; font-weight: 700; color: #eeeae0; padding-right: 4px; background: transparent;")));
        m_title->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        row1->addWidget(m_title);

        m_btnParallel = makeModeBtn(QStringLiteral("Paralela"), QStringLiteral("Linhas de ação retas e paralelas (mantém pressão da S Pen)"));
        m_btnRadial   = makeModeBtn(QStringLiteral("Foco"),     QStringLiteral("Linhas de ação radiais convergindo para o ponto de foco"));
        m_btnCircle   = makeModeBtn(QStringLiteral("Círculo"),  QStringLiteral("Arcos e círculos perfeitos com a pressão do seu pincel"));
        m_btnEllipse  = makeModeBtn(QStringLiteral("Elipse"),   QStringLiteral("Elipses e arcos em perspectiva com a pressão do seu pincel"));

        row1->addWidget(m_btnParallel);
        row1->addWidget(m_btnRadial);
        row1->addWidget(m_btnCircle);
        row1->addWidget(m_btnEllipse);
        row1->addSpacing(4);

        m_btnMove = makeActionBtn(QStringLiteral("Mover"), QStringLiteral("Arrastar a posição da régua na página"), true);
        m_btnClear = makeActionBtn(QStringLiteral("Limpar"), QStringLiteral("Remove a régua da página"), false);
        m_btnClose = new QToolButton(this);
        m_btnClose->setText(QStringLiteral("×"));
        m_btnClose->setToolTip(QStringLiteral("Fechar barra da régua"));
        m_btnClose->setFocusPolicy(Qt::NoFocus);

        row1->addWidget(m_btnMove);
        row1->addWidget(m_btnClear);
        row1->addWidget(m_btnClose);
        root->addLayout(row1);

        // --- Linha 2: Controles rápidos de ângulo / achatamento / centralizar ---
        m_controls = new QWidget(this);
        QHBoxLayout *row2 = new QHBoxLayout(m_controls);
        row2->setContentsMargins(0, 0, 0, 0);
        row2->setSpacing(6);

        m_anglePresets = new QWidget(m_controls);
        QHBoxLayout *ap = new QHBoxLayout(m_anglePresets);
        ap->setContentsMargins(0, 0, 0, 0);
        ap->setSpacing(4);
        auto addAnglePreset = [&](const QString &txt, int deg) {
            QPushButton *b = makeMiniBtn(txt);
            QObject::connect(b, &QPushButton::clicked, this, [this, deg]() {
                m_angleSlider->setValue(deg);
            });
            ap->addWidget(b);
        };
        addAnglePreset(QStringLiteral("0°"), 0);
        addAnglePreset(QStringLiteral("45°"), 45);
        addAnglePreset(QStringLiteral("90°"), 90);
        addAnglePreset(QStringLiteral("-45°"), -45);
        row2->addWidget(m_anglePresets);

        m_angleBox = new QWidget(m_controls);
        QHBoxLayout *ab = new QHBoxLayout(m_angleBox);
        ab->setContentsMargins(0, 0, 0, 0);
        ab->setSpacing(6);
        QLabel *al = new QLabel(QStringLiteral("Ângulo"), m_angleBox);
        al->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("font-size: 12px; color: #a8a398; background: transparent;")));
        m_angleSlider = new QSlider(Qt::Horizontal, m_angleBox);
        m_angleSlider->setRange(-90, 90);
        m_angleSlider->setValue(0);
        m_angleSlider->setMinimumWidth(140);
        m_angleSlider->setProperty("nanquimSliderUnit", QStringLiteral("°"));
        m_angleVal = new QLabel(QStringLiteral("0°"), m_angleBox);
        m_angleVal->setFixedWidth(36);
        m_angleVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_angleVal->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("font-size: 12px; font-weight: 700; color: #eeeae0; background: transparent;")));
        ab->addWidget(al);
        ab->addWidget(m_angleSlider, 1);
        ab->addWidget(m_angleVal);
        row2->addWidget(m_angleBox, 1);

        m_ratioBox = new QWidget(m_controls);
        QHBoxLayout *rb = new QHBoxLayout(m_ratioBox);
        rb->setContentsMargins(0, 0, 0, 0);
        rb->setSpacing(6);
        QLabel *rl = new QLabel(QStringLiteral("Forma"), m_ratioBox);
        rl->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("font-size: 12px; color: #a8a398; background: transparent;")));
        m_ratioSlider = new QSlider(Qt::Horizontal, m_ratioBox);
        m_ratioSlider->setRange(20, 100);
        m_ratioSlider->setValue(55);
        m_ratioSlider->setMinimumWidth(100);
        m_ratioSlider->setProperty("nanquimSliderUnit", QStringLiteral("%"));
        m_ratioVal = new QLabel(QStringLiteral("55%"), m_ratioBox);
        m_ratioVal->setFixedWidth(36);
        m_ratioVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_ratioVal->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("font-size: 12px; font-weight: 700; color: #eeeae0; background: transparent;")));
        rb->addWidget(rl);
        rb->addWidget(m_ratioSlider, 1);
        rb->addWidget(m_ratioVal);
        row2->addWidget(m_ratioBox, 1);

        m_btnCenter = makeMiniBtn(QStringLiteral("Centralizar"));
        m_btnCenter->setToolTip(QStringLiteral("Traz o centro da régua para o meio da tela atual"));
        row2->addWidget(m_btnCenter);

        root->addWidget(m_controls);

        // --- Ligações ---
        QObject::connect(m_btnParallel, &QPushButton::clicked, this, [this]() { activateMode(ModeParallel); });
        QObject::connect(m_btnRadial,   &QPushButton::clicked, this, [this]() { activateMode(ModeRadial); });
        QObject::connect(m_btnCircle,   &QPushButton::clicked, this, [this]() { activateMode(ModeCircle); });
        QObject::connect(m_btnEllipse,  &QPushButton::clicked, this, [this]() { activateMode(ModeEllipse); });

        QObject::connect(m_angleSlider, &QSlider::valueChanged, this, [this](int deg) {
            m_angleDeg = deg;
            m_angleVal->setText(QStringLiteral("%1°").arg(deg));
            if (m_mode == ModeParallel || m_mode == ModeEllipse) {
                updateActiveAssistantGeometry();
            }
        });
        QObject::connect(m_ratioSlider, &QSlider::valueChanged, this, [this](int pct) {
            m_ellipseRatio = qBound(0.20, pct / 100.0, 1.0);
            m_ratioVal->setText(QStringLiteral("%1%").arg(pct));
            if (m_mode == ModeEllipse) {
                updateActiveAssistantGeometry();
            }
        });
        QObject::connect(m_btnCenter, &QPushButton::clicked, this, [this]() {
            if (m_mode != ModeNone) {
                m_hasCustomCenter = false;
                activateMode(m_mode);
            }
        });
        QObject::connect(m_btnMove, &QPushButton::toggled, this, [this](bool on) {
            if (on) {
                if (onToggleEditTool) onToggleEditTool(true);
            } else {
                if (onToggleEditTool) onToggleEditTool(false);
            }
        });
        QObject::connect(m_btnClear, &QPushButton::clicked, this, [this]() {
            clearRuler();
        });
        QObject::connect(m_btnClose, &QToolButton::clicked, this, [this]() {
            hide();
            if (onVisibilityChanged) onVisibilityChanged();
        });

        refreshTheme();
        syncUiState();
        adjustSize();
    }

    std::function<void()> onEnsureBrushAndSnap;
    std::function<void(bool)> onToggleEditTool;
    std::function<void()> onCleared;
    std::function<void()> onVisibilityChanged;

    Mode activeMode() const { return m_mode; }

    void refreshTheme()
    {
        const QString qss = NanquimTheme::recolorStyle(QStringLiteral(
            "QFrame#nanquimActionRuler { background: #2e2d29; border: 1px solid #524f48; border-radius: 14px; }"
            "QToolButton { background: transparent; border: none; border-radius: 10px; color: #eeeae0;"
            "  min-width: 36px; max-width: 36px; min-height: 36px; max-height: 36px; font-size: 16px; font-weight: 700; }"
            "QToolButton:pressed { background: #4a4842; }"
            "QPushButton { background: #34332e; border: 1px solid #4a4842; border-radius: 10px; color: #eeeae0;"
            "  min-height: 34px; max-height: 34px; padding: 0 11px; font-size: 12px; font-weight: 600; }"
            "QPushButton:checked { background: #2f7568; border-color: #6fbfad; color: #ffffff; }"
            "QPushButton:pressed { background: #4a4842; }"
            "QSlider { min-height: 36px; background: transparent; }"
            "QSlider::groove:horizontal { height: 6px; border-radius: 3px; background: #4a4842; }"
            "QSlider::sub-page:horizontal { height: 6px; border-radius: 3px; background: #6fbfad; }"
            "QSlider::handle:horizontal { width: 22px; height: 22px; margin: -8px 0; border-radius: 12px;"
            "  background: #f4f1e8; border: 2px solid #2f7568; }"))
            + NanquimTheme::panelTextureRule(QStringLiteral("QFrame#nanquimActionRuler"));
        setStyleSheet(qss);
        update();
    }

    void placeDefaultInParent()
    {
        if (!parentWidget()) return;
        adjustSize();
        const int px = (parentWidget()->width() - width()) / 2;
        const int py = parentWidget()->height() - height() - 18;
        move(px, py);
        clampInsideParent();
    }

    void clampInsideParent()
    {
        if (!parentWidget()) return;
        const QRect bounds = parentWidget()->rect().adjusted(10, 66, -10, -10);
        if (bounds.width() < 120 || bounds.height() < 60) return;
        const int nx = qBound(bounds.left(), x(), qMax(bounds.left(), bounds.right() - width() + 1));
        const int ny = qBound(bounds.top(),  y(), qMax(bounds.top(),  bounds.bottom() - height() + 1));
        move(nx, ny);
    }

    void activateMode(Mode mode)
    {
        KisCanvas2 *canvas = activeCanvas();
        if (!canvas) return;
        KisPaintingAssistantsDecorationSP deco = canvas->paintingAssistantsDecoration();
        if (!deco) return;

        // Remove apenas o assistente criado anteriormente por esta barra
        removeOwnedAssistant(deco);

        m_mode = mode;
        if (mode == ModeNone) {
            syncUiState();
            canvas->updateCanvas();
            return;
        }

        const QString factoryId = (mode == ModeParallel) ? QStringLiteral("parallel ruler")
            : (mode == ModeRadial) ? QStringLiteral("vanishing point")
            : QStringLiteral("concentric ellipse");

        KisPaintingAssistantFactory *factory = KisPaintingAssistantFactoryRegistry::instance()->get(factoryId);
        if (!factory) return;

        KisPaintingAssistantSP assistant(factory->createPaintingAssistant());
        if (!assistant) return;

        const QPointF centerDoc = m_hasCustomCenter ? m_centerDoc : visibleCenterDoc(canvas);
        m_centerDoc = centerDoc;
        m_radiusDoc = visibleRadiusDoc(canvas);

        if (mode == ModeParallel) {
            const double rad = qDegreesToRadians(double(m_angleDeg));
            const QPointF delta(std::cos(rad) * m_radiusDoc, std::sin(rad) * m_radiusDoc);
            assistant->addHandle(new KisPaintingAssistantHandle(centerDoc - delta), HandleType::NORMAL);
            assistant->addHandle(new KisPaintingAssistantHandle(centerDoc + delta), HandleType::NORMAL);
        } else if (mode == ModeRadial) {
            assistant->addHandle(new KisPaintingAssistantHandle(centerDoc), HandleType::NORMAL);
        } else {
            const double rad = (mode == ModeEllipse) ? qDegreesToRadians(double(m_angleDeg)) : 0.0;
            const double ratio = (mode == ModeEllipse) ? m_ellipseRatio : 1.0;
            const QPointF major(std::cos(rad) * m_radiusDoc, std::sin(rad) * m_radiusDoc);
            const QPointF minor(-std::sin(rad) * m_radiusDoc * ratio, std::cos(rad) * m_radiusDoc * ratio);
            assistant->addHandle(new KisPaintingAssistantHandle(centerDoc - major), HandleType::NORMAL);
            assistant->addHandle(new KisPaintingAssistantHandle(centerDoc + major), HandleType::NORMAL);
            assistant->addHandle(new KisPaintingAssistantHandle(centerDoc + minor), HandleType::NORMAL);
        }

        deco->addAssistant(assistant);
        deco->setAssistantVisible(true);
        deco->setOutlineVisible(true);
        deco->setOnlyOneAssistantSnap(true);
        deco->setVisible(true);
        deco->uncache();
        m_owned = assistant;

        {
            QSignalBlocker b(m_btnMove);
            m_btnMove->setChecked(false);
        }
        if (onEnsureBrushAndSnap) onEnsureBrushAndSnap();

        syncUiState();
        adjustSize();
        clampInsideParent();
        canvas->updateCanvas();
    }

    void clearRuler()
    {
        if (KisCanvas2 *canvas = activeCanvas()) {
            if (KisPaintingAssistantsDecorationSP deco = canvas->paintingAssistantsDecoration()) {
                removeOwnedAssistant(deco);
                deco->uncache();
            }
            canvas->updateCanvas();
        }
        m_mode = ModeNone;
        m_hasCustomCenter = false;
        {
            QSignalBlocker b(m_btnMove);
            m_btnMove->setChecked(false);
        }
        syncUiState();
        adjustSize();
        clampInsideParent();
        if (onCleared) onCleared();
    }

protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && e->pos().y() <= 46) {
            m_moving = true;
            m_dragStartGlobal = e->globalPos();
            m_startPos = pos();
            e->accept();
            return;
        }
        QFrame::mousePressEvent(e);
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_moving) {
            move(m_startPos + (e->globalPos() - m_dragStartGlobal));
            clampInsideParent();
            e->accept();
            return;
        }
        QFrame::mouseMoveEvent(e);
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (m_moving) {
            m_moving = false;
            e->accept();
            return;
        }
        QFrame::mouseReleaseEvent(e);
    }

private:
    QPushButton *makeModeBtn(const QString &txt, const QString &tip)
    {
        QPushButton *b = new QPushButton(txt, this);
        b->setCheckable(true);
        b->setToolTip(tip);
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    }

    QPushButton *makeActionBtn(const QString &txt, const QString &tip, bool checkable)
    {
        QPushButton *b = new QPushButton(txt, this);
        b->setCheckable(checkable);
        b->setToolTip(tip);
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    }

    QPushButton *makeMiniBtn(const QString &txt)
    {
        QPushButton *b = new QPushButton(txt, m_controls);
        b->setFocusPolicy(Qt::NoFocus);
        b->setStyleSheet(QStringLiteral("min-height: 30px; max-height: 30px; padding: 0 8px; font-size: 12px;"));
        return b;
    }

    KisCanvas2 *activeCanvas() const
    {
        if (!m_mw) return nullptr;
        KisView *v = m_mw->activeView();
        return v ? v->canvasBase() : nullptr;
    }

    static QPointF visibleCenterDoc(KisCanvas2 *canvas)
    {
        if (!canvas || !canvas->coordinatesConverter()) return QPointF(200.0, 200.0);
        if (QWidget *cw = canvas->canvasWidget()) {
            return canvas->coordinatesConverter()->widgetToDocument(
                QPointF(cw->width() * 0.5, cw->height() * 0.5));
        }
        return QPointF(200.0, 200.0);
    }

    static double visibleRadiusDoc(KisCanvas2 *canvas)
    {
        if (!canvas || !canvas->coordinatesConverter() || !canvas->canvasWidget()) return 140.0;
        QWidget *cw = canvas->canvasWidget();
        const qreal halfMin = qMin(cw->width(), cw->height()) * 0.22;
        const QPointF p0 = canvas->coordinatesConverter()->widgetToDocument(QPointF(cw->width() * 0.5, cw->height() * 0.5));
        const QPointF p1 = canvas->coordinatesConverter()->widgetToDocument(QPointF(cw->width() * 0.5 + halfMin, cw->height() * 0.5));
        return qMax(24.0, std::hypot(p1.x() - p0.x(), p1.y() - p0.y()));
    }

    void removeOwnedAssistant(KisPaintingAssistantsDecorationSP deco)
    {
        if (KisPaintingAssistantSP owned = m_owned.toStrongRef()) {
            deco->removeAssistant(owned);
        }
        m_owned.clear();
    }

    void updateActiveAssistantGeometry()
    {
        KisCanvas2 *canvas = activeCanvas();
        if (!canvas) return;
        KisPaintingAssistantsDecorationSP deco = canvas->paintingAssistantsDecoration();
        KisPaintingAssistantSP a = m_owned.toStrongRef();
        if (!deco || !a) return;

        auto setHandlePos = [](KisPaintingAssistantHandleSP h, const QPointF &pt) {
            h->setX(pt.x());
            h->setY(pt.y());
        };
        QList<KisPaintingAssistantHandleSP> hs = a->handles();
        if (m_mode == ModeParallel && hs.size() >= 2) {
            const QPointF mid = (*hs[0] + *hs[1]) * 0.5;
            const double halfLen = qMax(24.0, std::hypot(hs[1]->x() - hs[0]->x(), hs[1]->y() - hs[0]->y()) * 0.5);
            const double rad = qDegreesToRadians(double(m_angleDeg));
            const QPointF d(std::cos(rad) * halfLen, std::sin(rad) * halfLen);
            setHandlePos(hs[0], mid - d);
            setHandlePos(hs[1], mid + d);
            m_centerDoc = mid;
            m_hasCustomCenter = true;
        } else if (m_mode == ModeEllipse && hs.size() >= 3) {
            const QPointF mid = (*hs[0] + *hs[1]) * 0.5;
            const double halfLen = qMax(24.0, std::hypot(hs[1]->x() - hs[0]->x(), hs[1]->y() - hs[0]->y()) * 0.5);
            const double rad = qDegreesToRadians(double(m_angleDeg));
            const QPointF major(std::cos(rad) * halfLen, std::sin(rad) * halfLen);
            const QPointF minor(-std::sin(rad) * halfLen * m_ellipseRatio, std::cos(rad) * halfLen * m_ellipseRatio);
            setHandlePos(hs[0], mid - major);
            setHandlePos(hs[1], mid + major);
            setHandlePos(hs[2], mid + minor);
            m_centerDoc = mid;
            m_hasCustomCenter = true;
        }
        deco->uncache();
        canvas->updateCanvas();
    }

    void syncUiState()
    {
        QSignalBlocker b1(m_btnParallel), b2(m_btnRadial), b3(m_btnCircle), b4(m_btnEllipse);
        m_btnParallel->setChecked(m_mode == ModeParallel);
        m_btnRadial->setChecked(m_mode == ModeRadial);
        m_btnCircle->setChecked(m_mode == ModeCircle);
        m_btnEllipse->setChecked(m_mode == ModeEllipse);

        const bool hasMode = (m_mode != ModeNone);
        m_btnMove->setEnabled(hasMode);
        m_btnClear->setEnabled(hasMode);
        m_controls->setVisible(hasMode);
        m_anglePresets->setVisible(m_mode == ModeParallel);
        m_angleBox->setVisible(m_mode == ModeParallel || m_mode == ModeEllipse);
        m_ratioBox->setVisible(m_mode == ModeEllipse);
    }

    QPointer<KisMainWindow> m_mw;
    KisPaintingAssistantWSP m_owned;
    Mode m_mode = ModeNone;
    int m_angleDeg = 0;
    double m_ellipseRatio = 0.55;
    QPointF m_centerDoc;
    double m_radiusDoc = 140.0;
    bool m_hasCustomCenter = false;

    QLabel *m_title = nullptr;
    QPushButton *m_btnParallel = nullptr;
    QPushButton *m_btnRadial = nullptr;
    QPushButton *m_btnCircle = nullptr;
    QPushButton *m_btnEllipse = nullptr;
    QPushButton *m_btnMove = nullptr;
    QPushButton *m_btnClear = nullptr;
    QToolButton *m_btnClose = nullptr;

    QWidget *m_controls = nullptr;
    QWidget *m_anglePresets = nullptr;
    QWidget *m_angleBox = nullptr;
    QWidget *m_ratioBox = nullptr;
    QSlider *m_angleSlider = nullptr;
    QLabel *m_angleVal = nullptr;
    QSlider *m_ratioSlider = nullptr;
    QLabel *m_ratioVal = nullptr;
    QPushButton *m_btnCenter = nullptr;

    bool m_moving = false;
    QPoint m_dragStartGlobal;
    QPoint m_startPos;
};

} // namespace NanquimActionRuler

#endif
