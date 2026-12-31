/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_SLIDER_H
#define NANQUIM_SLIDER_H

#include <QWidget>
#include <QSlider>
#include <QObject>
#include <QEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QPainter>
#include <QPainterPath>
#include <QFontMetrics>
#include <QPointer>
#include <QVariant>
#include <QCoreApplication>
#include <QScrollArea>
#include <QtMath>
#include <cmath>
#include <functional>
#include "NanquimTheme.h"

/**
 * Nanquim: Sliders responsivos para tablet e S Pen.
 *
 * 1. ValueBubble: bolha flutuante que acompanha a bolinha/dedo durante o arraste,
 *    mostrando o número em destaque (e círculo de prévia para tamanho de pincel).
 * 2. FocusSlider: trilho clássico com bolinha grande (20/24 px), toque direto sem
 *    salto de página e modo de precisão fina automático ao afastar o dedo do trilho.
 * 3. SliderTouchFilter: eventFilter leve instalado no qApp que transforma TODOS os
 *    QSlider do Nanquim (barra lateral vertical, Pincéis, Camadas, Cenário 3D, etc.)
 *    em sliders de toque direto com bolha flutuante.
 */
namespace NanquimSlider
{

inline qreal logSliderToBrushPx(int v)
{
    return qMax(1.0, std::round(std::pow(1000.0, v / 1000.0)));
}

class ValueBubble : public QWidget
{
public:
    explicit ValueBubble(QWidget *topWindow)
        : QWidget(topWindow)
    {
        setObjectName(QStringLiteral("nanquimSliderBubble"));
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setFocusPolicy(Qt::NoFocus);
        hide();
    }

    void showAt(QWidget *source, const QPoint &anchorLocal, bool vertical,
                const QString &text, qreal brushPreviewPx = -1.0, bool fineMode = false)
    {
        if (!source || !source->window()) return;
        QWidget *win = source->window();
        if (parentWidget() != win) {
            setParent(win);
        }
        m_text = fineMode ? (text + QStringLiteral(" · fino")) : text;
        m_brushPx = brushPreviewPx;

        QFont f = font();
        f.setPixelSize(12);
        f.setWeight(QFont::Bold);
        const int textW = QFontMetrics(f).horizontalAdvance(m_text);
        const int dotSpace = (m_brushPx > 0.0) ? 28 : 0;
        const int bw = qMax(54, textW + 24 + dotSpace);
        const int bh = 34;
        resize(bw, bh);

        const QPoint anchorWin = source->mapTo(win, anchorLocal);
        const QRect bounds = win->rect().adjusted(8, 8, -8, -8);

        int bx = anchorWin.x() - bw / 2;
        int by = anchorWin.y() - bh - 16;
        if (vertical) {
            // Sliders verticais na lateral esquerda: abre à direita do dedo
            bx = anchorWin.x() + 26;
            by = anchorWin.y() - bh / 2;
            if (bx + bw > bounds.right()) {
                bx = anchorWin.x() - bw - 26;
            }
        } else {
            // Sliders horizontais no topo (ex.: Modo Foco): se não couber acima, abre abaixo
            if (by < bounds.top()) {
                by = anchorWin.y() + 24;
            }
        }

        bx = qBound(bounds.left(), bx, qMax(bounds.left(), bounds.right() - bw + 1));
        by = qBound(bounds.top(),  by, qMax(bounds.top(),  bounds.bottom() - bh + 1));
        move(bx, by);
        if (!isVisible()) show();
        raise();
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);
        const NanquimTheme::Palette &pal = NanquimTheme::palette();
        const QRectF r = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);

        QColor bg = pal.surface;
        bg.setAlpha(246);
        g.setPen(QPen(pal.accentLight, 1.4));
        g.setBrush(bg);
        g.drawRoundedRect(r, 10.0, 10.0);

        int textLeft = 10;
        if (m_brushPx > 0.0) {
            const qreal diam = qBound(3.0, std::sqrt(m_brushPx) * 1.15, 22.0);
            const QPointF c(r.left() + 18.0, r.center().y());
            g.setPen(QPen(QColor(0xee, 0xea, 0xe0, 220), 1.2));
            QColor fill = pal.accentLight;
            fill.setAlpha(155);
            g.setBrush(fill);
            g.drawEllipse(c, diam * 0.5, diam * 0.5);
            textLeft = 34;
        }

        QFont f = font();
        f.setPixelSize(12);
        f.setWeight(QFont::Bold);
        g.setFont(f);
        g.setPen(QColor(0xee, 0xea, 0xe0));
        g.drawText(r.adjusted(textLeft, 0, -10, 0),
                   (m_brushPx > 0.0 ? Qt::AlignLeft : Qt::AlignCenter) | Qt::AlignVCenter,
                   m_text);
    }

private:
    QString m_text;
    qreal m_brushPx = -1.0;
};

// Slider horizontal responsivo com trilho clássico, bolinha grande (20/24 px),
// toque direto (sem salto de página) e bolha flutuante acima/abaixo do dedo.
class FocusSlider : public QWidget
{
public:
    FocusSlider(const QString &label, int minVal, int maxVal, int widthPx = 152, QWidget *parent = nullptr)
        : QWidget(parent), m_label(label), m_min(minVal), m_max(maxVal), m_value(minVal)
    {
        setFocusPolicy(Qt::NoFocus);
        setFixedSize(widthPx, 44);
        setCursor(Qt::PointingHandCursor);
    }

    ~FocusSlider() override
    {
        if (m_bubble) m_bubble->deleteLater();
    }

    void setSilentValue(int v, const QString &text)
    {
        m_value = qBound(m_min, v, m_max);
        m_valueText = text;
        update();
    }

    int value() const { return m_value; }

    std::function<void(int)> onChanged;
    std::function<QString(int)> formatText;
    std::function<qreal(int)> brushPreviewPx;

protected:
    static constexpr qreal PAD_X = 12.0;

    qreal trackLeft() const { return PAD_X; }
    qreal trackRight() const { return qMax(PAD_X + 1.0, width() - PAD_X); }
    qreal trackY() const { return height() - 13.0; }

    qreal valueToX(int v) const
    {
        const qreal span = qMax(1, m_max - m_min);
        const qreal t = qBound(0.0, qreal(v - m_min) / span, 1.0);
        return trackLeft() + t * (trackRight() - trackLeft());
    }

    int xToValue(qreal x) const
    {
        const qreal t = qBound(0.0, (x - trackLeft()) / qMax(1.0, trackRight() - trackLeft()), 1.0);
        return qBound(m_min, qRound(m_min + t * (m_max - m_min)), m_max);
    }

    void updateBubble(bool fine)
    {
        if (!window()) return;
        if (!m_bubble) m_bubble = new ValueBubble(window());
        const QString txt = formatText ? formatText(m_value) : m_valueText;
        const qreal px = brushPreviewPx ? brushPreviewPx(m_value) : -1.0;
        m_bubble->showAt(this, QPoint(qRound(valueToX(m_value)), qRound(trackY())), false, txt, px, fine);
    }

    void emitIfChanged(int next)
    {
        next = qBound(m_min, next, m_max);
        if (next != m_value) {
            m_value = next;
            if (formatText) m_valueText = formatText(m_value);
            update();
            if (onChanged) onChanged(m_value);
        }
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) return;
        m_dragging = true;
        m_fineMode = false;
        m_lastX = e->pos().x();
        const int next = xToValue(e->pos().x());
        m_fineAccum = next;
        emitIfChanged(next);
        updateBubble(false);
        update();
        e->accept();
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!m_dragging) return;
        const qreal dy = std::abs(e->pos().y() - trackY());
        const bool wantFine = (dy > 52.0);
        if (wantFine) {
            if (!m_fineMode) {
                m_fineMode = true;
                m_fineAccum = m_value;
            }
            const qreal dx = e->pos().x() - m_lastX;
            const qreal spanPx = qMax(1.0, trackRight() - trackLeft());
            const qreal dv = (dx / spanPx) * (m_max - m_min) * 0.28;
            m_fineAccum = qBound(qreal(m_min), m_fineAccum + dv, qreal(m_max));
            emitIfChanged(qRound(m_fineAccum));
        } else {
            m_fineMode = false;
            const int next = xToValue(e->pos().x());
            m_fineAccum = next;
            emitIfChanged(next);
        }
        m_lastX = e->pos().x();
        updateBubble(m_fineMode);
        e->accept();
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (!m_dragging) return;
        m_dragging = false;
        m_fineMode = false;
        if (m_bubble) m_bubble->hide();
        update();
        e->accept();
    }

    void wheelEvent(QWheelEvent *e) override
    {
        const int step = qMax(1, (m_max - m_min) / 40);
        emitIfChanged(m_value + (e->angleDelta().y() > 0 ? step : -step));
        e->accept();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);
        const NanquimTheme::Palette &pal = NanquimTheme::palette();

        // Cabeçalho compacto: rótulo à esquerda, valor em negrito à direita
        const QRectF hdr(PAD_X - 2.0, 2.0, width() - (PAD_X - 2.0) * 2.0, 16.0);
        QFont f = font();
        f.setPixelSize(11);
        f.setWeight(QFont::DemiBold);
        g.setFont(f);
        g.setPen(QColor(0xa8, 0xa3, 0x98));
        g.drawText(hdr, Qt::AlignLeft | Qt::AlignVCenter, m_label);

        f.setPixelSize(12);
        f.setWeight(QFont::Bold);
        g.setFont(f);
        g.setPen(m_dragging ? pal.accentLight : QColor(0xee, 0xea, 0xe0));
        g.drawText(hdr, Qt::AlignRight | Qt::AlignVCenter, m_valueText);

        // Trilho clássico (6 px) + preenchimento com a cor de destaque
        const qreal lx = trackLeft();
        const qreal rx = trackRight();
        const qreal cy = trackY();
        const qreal tx = valueToX(m_value);

        const QRectF groove(lx, cy - 3.0, rx - lx, 6.0);
        g.setPen(Qt::NoPen);
        g.setBrush(pal.line);
        g.drawRoundedRect(groove, 3.0, 3.0);

        if (tx > lx + 0.5) {
            const QRectF filled(lx, cy - 3.0, tx - lx, 6.0);
            g.setBrush(m_dragging ? pal.accentLight : pal.accent);
            g.drawRoundedRect(filled, 3.0, 3.0);
        }

        // Halo translúcido ao arrastar
        if (m_dragging) {
            QColor halo = pal.accentLight;
            halo.setAlpha(68);
            g.setPen(Qt::NoPen);
            g.setBrush(halo);
            g.drawEllipse(QPointF(tx, cy), 14.5, 14.5);
        }

        // Bolinha grande (20 px em repouso, 22 px ao arrastar)
        const qreal r = m_dragging ? 10.5 : 9.5;
        g.setPen(QPen(m_dragging ? pal.accentLight : pal.accent, 2.2));
        g.setBrush(QColor(0xf4, 0xf1, 0xe8));
        g.drawEllipse(QPointF(tx, cy), r, r);
    }

private:
    QString m_label;
    QString m_valueText;
    int m_min = 0;
    int m_max = 100;
    int m_value = 0;
    bool m_dragging = false;
    bool m_fineMode = false;
    qreal m_lastX = 0.0;
    qreal m_fineAccum = 0.0;
    QPointer<ValueBubble> m_bubble;
};

// Filtro global leve: dá toque direto (sem salto de página) + bolha flutuante
// acima/ao lado do dedo para TODOS os QSlider da janela principal e dos diálogos.
class SliderTouchFilter : public QObject
{
public:
    explicit SliderTouchFilter(QWidget *mainWindow)
        : QObject(mainWindow), m_mw(mainWindow) {}

    ~SliderTouchFilter() override
    {
        if (m_bubble) m_bubble->deleteLater();
    }

protected:
    bool belongsToNanquim(QWidget *w) const
    {
        if (!w || !m_mw) return false;
        for (QWidget *p = w; p; p = p->parentWidget()) {
            if (p == m_mw) return true;
        }
        return false;
    }

    static int posToValue(const QSlider *sl, const QPoint &pos)
    {
        const int mn = sl->minimum();
        const int mx = sl->maximum();
        if (mx <= mn) return mn;
        const qreal margin = 12.0;
        qreal t = 0.0;
        if (sl->orientation() == Qt::Horizontal) {
            const qreal span = qMax(1.0, sl->width() - 2.0 * margin);
            t = qBound(0.0, (pos.x() - margin) / span, 1.0);
            if (sl->invertedAppearance()) t = 1.0 - t;
        } else {
            const qreal span = qMax(1.0, sl->height() - 2.0 * margin);
            t = qBound(0.0, 1.0 - (pos.y() - margin) / span, 1.0);
            if (sl->invertedAppearance()) t = 1.0 - t;
        }
        return qBound(mn, qRound(mn + t * (mx - mn)), mx);
    }

    static QPoint handleAnchor(const QSlider *sl)
    {
        const int mn = sl->minimum();
        const int mx = sl->maximum();
        const qreal t = (mx > mn) ? qBound(0.0, qreal(sl->value() - mn) / qreal(mx - mn), 1.0) : 0.0;
        const qreal margin = 12.0;
        if (sl->orientation() == Qt::Horizontal) {
            const qreal span = qMax(1.0, sl->width() - 2.0 * margin);
            const qreal f = sl->invertedAppearance() ? (1.0 - t) : t;
            return QPoint(qRound(margin + f * span), sl->height() / 2);
        }
        const qreal span = qMax(1.0, sl->height() - 2.0 * margin);
        const qreal f = sl->invertedAppearance() ? t : (1.0 - t);
        return QPoint(sl->width() / 2, qRound(margin + f * span));
    }

    static QString formatSliderValue(const QSlider *sl, qreal &outBrushPx)
    {
        outBrushPx = -1.0;
        const int v = sl->value();
        const QString mode = sl->property("nanquimSliderMode").toString();
        if (mode == QLatin1String("brushSize")) {
            const qreal px = logSliderToBrushPx(v);
            outBrushPx = px;
            return QStringLiteral("%1 px").arg(qRound(px));
        }
        const QString unit = sl->property("nanquimSliderUnit").toString();
        const double scale = sl->property("nanquimSliderScale").toDouble();
        if (scale > 0.0) {
            return QStringLiteral("%1%2").arg(v * scale, 0, 'f', 1).arg(unit);
        }
        if (!unit.isEmpty()) {
            return QStringLiteral("%1%2").arg(v).arg(unit);
        }
        if (sl->minimum() == 0 && sl->maximum() == 1000 && sl->orientation() == Qt::Vertical) {
            // Sliders verticais de tamanho de pincel na barra lateral (0..1000)
            const qreal px = logSliderToBrushPx(v);
            outBrushPx = px;
            return QStringLiteral("%1 px").arg(qRound(px));
        }
        if ((sl->minimum() == 0 || sl->minimum() == 1) && sl->maximum() == 100) {
            return QStringLiteral("%1%").arg(v);
        }
        return QString::number(v);
    }

    void showBubbleFor(QSlider *sl)
    {
        if (!sl || !sl->window()) return;
        if (!m_bubble) m_bubble = new ValueBubble(sl->window());
        qreal brushPx = -1.0;
        const QString txt = formatSliderValue(sl, brushPx);
        m_bubble->showAt(sl, handleAnchor(sl), sl->orientation() == Qt::Vertical, txt, brushPx, false);
    }

    bool eventFilter(QObject *obj, QEvent *e) override
    {
        const QEvent::Type t = e->type();
        if (t == QEvent::Wheel) {
            // rodinha do mouse em cima de um controle, dentro de um painel que rola: quem anda é o painel.
            // Sem isto, passar pela lista ia mudando os valores no caminho.
            QSlider *over = qobject_cast<QSlider*>(obj);
            if (!over || !belongsToNanquim(over)) return false;
            for (QWidget *p = over->parentWidget(); p; p = p->parentWidget()) {
                QScrollArea *area = qobject_cast<QScrollArea*>(p);
                if (!area) continue;
                const QWheelEvent *w = static_cast<QWheelEvent*>(e);
                QWheelEvent pass(area->viewport()->mapFromGlobal(w->globalPosition().toPoint()), w->globalPosition(),
                                 w->pixelDelta(), w->angleDelta(), w->buttons(), w->modifiers(), w->phase(), w->inverted());
                QCoreApplication::sendEvent(area->viewport(), &pass);
                e->accept();
                return true;
            }
            return false;
        }
        if (t != QEvent::MouseButtonPress && t != QEvent::MouseMove && t != QEvent::MouseButtonRelease) {
            return false;
        }
        QSlider *sl = qobject_cast<QSlider*>(obj);
        if (!sl || !sl->isEnabled() || !belongsToNanquim(sl)) return false;

        QMouseEvent *me = static_cast<QMouseEvent*>(e);
        if (t == QEvent::MouseButtonPress) {
            if (me->button() != Qt::LeftButton) return false;
            m_active = sl;
            sl->setSliderDown(true);
            const int v = posToValue(sl, me->pos());
            sl->setSliderPosition(v);
            sl->setValue(v);
            showBubbleFor(sl);
            me->accept();
            return true;
        }
        if (t == QEvent::MouseMove) {
            if (m_active != sl) return false;
            const int v = posToValue(sl, me->pos());
            sl->setSliderPosition(v);
            sl->setValue(v);
            showBubbleFor(sl);
            me->accept();
            return true;
        }
        if (t == QEvent::MouseButtonRelease) {
            if (m_active != sl) return false;
            const int v = posToValue(sl, me->pos());
            sl->setSliderPosition(v);
            sl->setValue(v);
            sl->setSliderDown(false);
            m_active.clear();
            if (m_bubble) m_bubble->hide();
            me->accept();
            return true;
        }
        return false;
    }

private:
    QPointer<QWidget> m_mw;
    QPointer<QSlider> m_active;
    QPointer<ValueBubble> m_bubble;
};

} // namespace NanquimSlider

#endif
