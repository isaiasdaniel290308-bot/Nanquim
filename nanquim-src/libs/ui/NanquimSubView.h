/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_SUB_VIEW_H
#define NANQUIM_SUB_VIEW_H

#include <QFrame>
#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QTouchEvent>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPushButton>
#include <QToolButton>
#include <QLabel>
#include <QImage>
#include <QImageReader>
#include <QFileInfo>
#include <QLineF>
#include <QStringList>
#include <QtMath>
#include <functional>
#include <kconfiggroup.h>
#include <ksharedconfig.h>
#include "NanquimTheme.h"

/**
 * Nanquim: Janela de Referência Flutuante (estilo Sub View do Clip Studio).
 *
 * Flutua sobre a área de desenho (inclusive no Modo Foco), independente do zoom
 * e da rotação da página:
 *  - Álbum com várias imagens (< 1/N >) salvo entre sessões
 *  - Conta-gotas direto com lupa de cor ao vivo para jogar a cor no pincel
 *  - Pinça com 2 dedos para zoom/pan, espelhar horizontal (⇄) e modo P&B (estudo de valores)
 *  - Recolhe para uma pílula compacta ("Referência ▾") em 1 toque para liberar a tela
 *  - Redimensionável pelo canto inferior direito e arrastável pelo cabeçalho
 */
namespace NanquimSubView
{

class ImageCanvas : public QWidget
{
public:
    explicit ImageCanvas(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumSize(180, 140);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setAttribute(Qt::WA_AcceptTouchEvents, true);
        setFocusPolicy(Qt::NoFocus);
    }

    bool pickMode = true;   // true = 1 dedo/caneta captura cor; false = 1 dedo move a imagem
    bool mirrorH = false;
    bool grayscale = false;

    std::function<void(const QColor &)> onPickColor;
    std::function<void()> onRequestAddImage;

    void setImage(const QImage &raw)
    {
        m_src = raw;
        rebuildDisplayImage();
        resetView();
    }

    bool hasImage() const { return !m_src.isNull(); }

    void rebuildDisplayImage()
    {
        if (m_src.isNull()) {
            m_display = QImage();
            update();
            return;
        }
        QImage img = mirrorH ? m_src.mirrored(true, false) : m_src;
        const bool hasAlpha = img.hasAlphaChannel();
        if (grayscale) {
            img = img.convertToFormat(hasAlpha ? QImage::Format_ARGB32 : QImage::Format_RGB32);
            for (int y = 0; y < img.height(); ++y) {
                QRgb *row = reinterpret_cast<QRgb*>(img.scanLine(y));
                for (int x = 0; x < img.width(); ++x) {
                    const int g = qGray(row[x]);
                    row[x] = hasAlpha ? qRgba(g, g, g, qAlpha(row[x])) : qRgb(g, g, g);
                }
            }
        } else if (!hasAlpha && img.format() != QImage::Format_RGB32) {
            img = img.convertToFormat(QImage::Format_RGB32);
        }
        m_display = img;
        update();
    }

    void resetView()
    {
        m_zoom = 1.0;
        m_pan = QPointF(0.0, 0.0);
        update();
    }

    void stepZoom(double factor)
    {
        m_zoom = qBound(0.25, m_zoom * factor, 8.0);
        clampPan();
        update();
    }

protected:
    QRectF targetImageRect() const
    {
        if (m_display.isNull() || width() < 4 || height() < 4) return QRectF();
        const double availW = width() - 12.0;
        const double availH = height() - 12.0;
        const double fit = qMin(availW / qMax(1, m_display.width()),
                                availH / qMax(1, m_display.height()));
        const double sc = fit * m_zoom;
        const double dw = m_display.width() * sc;
        const double dh = m_display.height() * sc;
        const QPointF center(width() * 0.5 + m_pan.x(), height() * 0.5 + m_pan.y());
        return QRectF(center.x() - dw * 0.5, center.y() - dh * 0.5, dw, dh);
    }

    void clampPan()
    {
        if (m_display.isNull()) {
            m_pan = QPointF(0, 0);
            return;
        }
        const double maxX = qMax(24.0, width() * 0.45 * m_zoom);
        const double maxY = qMax(24.0, height() * 0.45 * m_zoom);
        m_pan.setX(qBound(-maxX, m_pan.x(), maxX));
        m_pan.setY(qBound(-maxY, m_pan.y(), maxY));
    }

    bool sampleAt(const QPointF &pos, QColor &outColor) const
    {
        if (m_display.isNull()) return false;
        const QRectF r = targetImageRect();
        if (!r.contains(pos) || r.width() < 1.0 || r.height() < 1.0) return false;
        const int ix = qBound(0, int((pos.x() - r.left()) / r.width() * m_display.width()), m_display.width() - 1);
        const int iy = qBound(0, int((pos.y() - r.top()) / r.height() * m_display.height()), m_display.height() - 1);
        const QColor c = m_display.pixelColor(ix, iy);
        if (c.alpha() < 8) return false;
        outColor = QColor(c.red(), c.green(), c.blue());
        return true;
    }

    bool event(QEvent *e) override
    {
        if (e->type() == QEvent::TouchBegin || e->type() == QEvent::TouchUpdate || e->type() == QEvent::TouchEnd) {
            QTouchEvent *te = static_cast<QTouchEvent*>(e);
            const auto pts = te->touchPoints();
            if (pts.size() >= 2) {
                const QPointF c0 = (pts[0].pos() + pts[1].pos()) * 0.5;
                const double span = QLineF(pts[0].pos(), pts[1].pos()).length();
                if (!m_twoFinger) {
                    m_twoFinger = true;
                    m_dragging = false;
                    m_picking = false;
                    m_lastTouchCenter = c0;
                    m_lastTouchSpan = qMax(12.0, span);
                } else {
                    const QPointF d = c0 - m_lastTouchCenter;
                    m_lastTouchCenter = c0;
                    if (span > 12.0 && m_lastTouchSpan > 12.0) {
                        m_zoom = qBound(0.25, m_zoom * (span / m_lastTouchSpan), 8.0);
                        m_lastTouchSpan = span;
                    }
                    m_pan += d;
                    clampPan();
                    update();
                }
                if (e->type() == QEvent::TouchEnd) m_twoFinger = false;
                e->accept();
                return true;
            }
            if (e->type() == QEvent::TouchEnd) m_twoFinger = false;
        }
        return QWidget::event(e);
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (m_twoFinger) return;
        if (m_display.isNull()) {
            if (e->button() == Qt::LeftButton && onRequestAddImage) onRequestAddImage();
            e->accept();
            return;
        }
        m_lastPos = e->pos();
        if (pickMode && e->button() == Qt::LeftButton) {
            QColor c;
            if (sampleAt(e->pos(), c)) {
                m_picking = true;
                m_loupePos = e->pos();
                m_loupeColor = c;
                if (onPickColor) onPickColor(c);
                update();
                e->accept();
                return;
            }
        }
        m_dragging = true;
        e->accept();
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_twoFinger) return;
        if (m_picking) {
            QColor c;
            if (sampleAt(e->pos(), c)) {
                m_loupePos = e->pos();
                m_loupeColor = c;
                if (onPickColor) onPickColor(c);
                update();
            }
            e->accept();
            return;
        }
        if (m_dragging) {
            const QPointF d = e->pos() - m_lastPos;
            m_lastPos = e->pos();
            m_pan += d;
            clampPan();
            update();
            e->accept();
        }
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        m_dragging = false;
        if (m_picking) {
            m_picking = false;
            update();
        }
        e->accept();
    }

    void mouseDoubleClickEvent(QMouseEvent *e) override
    {
        if (!m_display.isNull()) {
            resetView();
        }
        e->accept();
    }

    void wheelEvent(QWheelEvent *e) override
    {
        stepZoom(e->angleDelta().y() > 0 ? 1.15 : 0.87);
        e->accept();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);
        g.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const NanquimTheme::Palette &pal = NanquimTheme::palette();

        const QRectF box = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        QPainterPath clip;
        clip.addRoundedRect(box, 10.0, 10.0);
        g.save();
        g.setClipPath(clip);
        g.fillRect(box, pal.bg);

        if (m_display.isNull()) {
            g.setPen(QPen(pal.border2, 1.4, Qt::DashLine));
            g.setBrush(Qt::NoBrush);
            g.drawRoundedRect(box.adjusted(10, 10, -10, -10), 10.0, 10.0);
            QFont f = font();
            f.setPixelSize(12);
            f.setWeight(QFont::DemiBold);
            g.setFont(f);
            g.setPen(QColor(0xa8, 0xa3, 0x98));
            g.drawText(box.adjusted(16, 16, -16, -16), Qt::AlignCenter | Qt::TextWordWrap,
                       QStringLiteral("Toque aqui ou em +\npara abrir uma referência\n(personagem, pose ou paleta)"));
        } else {
            const QRectF imgRect = targetImageRect();
            g.drawImage(imgRect, m_display);

            // Lupa ao vivo quando o conta-gotas captura uma cor
            if (m_picking) {
                const QPointF lp(qBound(28.0, m_loupePos.x(), width() - 28.0),
                                 qMax(28.0, m_loupePos.y() - 34.0));
                g.setPen(QPen(QColor(0, 0, 0, 160), 4.0));
                g.setBrush(Qt::NoBrush);
                g.drawEllipse(lp, 18.0, 18.0);
                g.setPen(QPen(Qt::white, 2.4));
                g.setBrush(m_loupeColor);
                g.drawEllipse(lp, 18.0, 18.0);
            }
        }
        g.restore();

        g.setPen(QPen(pal.line, 1.0));
        g.setBrush(Qt::NoBrush);
        g.drawRoundedRect(box, 10.0, 10.0);
    }

private:
    QImage m_src;
    QImage m_display;
    double m_zoom = 1.0;
    QPointF m_pan;
    QPointF m_lastPos;
    bool m_dragging = false;
    bool m_picking = false;
    QPointF m_loupePos;
    QColor m_loupeColor;
    bool m_twoFinger = false;
    QPointF m_lastTouchCenter;
    double m_lastTouchSpan = 0.0;
};

class FloatingSubView : public QFrame
{
public:
    explicit FloatingSubView(QWidget *parentWindow)
        : QFrame(parentWindow)
    {
        setObjectName(QStringLiteral("nanquimSubView"));
        setAttribute(Qt::WA_StyledBackground, true);
        setFocusPolicy(Qt::NoFocus);

        m_root = new QVBoxLayout(this);
        m_root->setContentsMargins(10, 8, 10, 10);
        m_root->setSpacing(6);

        // --- Cabeçalho arrastável ---
        QHBoxLayout *head = new QHBoxLayout();
        head->setSpacing(4);
        m_title = new QLabel(QStringLiteral("Referência"), this);
        m_title->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("font-size: 14px; font-weight: 700; color: #eeeae0; background: transparent;")));
        m_title->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        head->addWidget(m_title, 1);

        m_prevBtn = makeMiniBtn(QStringLiteral("‹"), QStringLiteral("Imagem anterior"));
        m_countLbl = new QLabel(QStringLiteral("0/0"), this);
        m_countLbl->setStyleSheet(NanquimTheme::recolorStyle(QStringLiteral("font-size: 12px; color: #a8a398; padding: 0 2px; background: transparent;")));
        m_countLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        m_nextBtn = makeMiniBtn(QStringLiteral("›"), QStringLiteral("Próxima imagem"));
        m_minBtn  = makeMiniBtn(QStringLiteral("—"), QStringLiteral("Minimizar / expandir janela"));
        m_closeBtn = makeMiniBtn(QStringLiteral("×"), QStringLiteral("Fechar janela de referência"));

        head->addWidget(m_prevBtn);
        head->addWidget(m_countLbl);
        head->addWidget(m_nextBtn);
        head->addWidget(m_minBtn);
        head->addWidget(m_closeBtn);
        m_root->addLayout(head);

        // --- Corpo recolhível ---
        m_body = new QWidget(this);
        QVBoxLayout *bl = new QVBoxLayout(m_body);
        bl->setContentsMargins(0, 0, 0, 0);
        bl->setSpacing(6);

        m_canvas = new ImageCanvas(m_body);
        bl->addWidget(m_canvas, 1);

        // Barra inferior compacta: [Conta-gotas | Mover] [⇄] [P&B] [+] [🗑] + grip de tamanho
        QHBoxLayout *tools = new QHBoxLayout();
        tools->setSpacing(4);

        m_pickBtn = makePillBtn(QStringLiteral("Cor"), QStringLiteral("Toque na imagem para capturar a cor"), true);
        m_panBtn  = makePillBtn(QStringLiteral("Mover"), QStringLiteral("Arraste com 1 dedo para mover a imagem"), true);
        m_pickBtn->setChecked(true);

        m_mirrorBtn = makePillBtn(QStringLiteral("↔"), QStringLiteral("Espelhar horizontalmente"), true);
        m_grayBtn   = makePillBtn(QStringLiteral("P&B"), QStringLiteral("Ver referência em preto e branco (valores)"), true);
        m_fitBtn    = makePillBtn(QStringLiteral("1:1"), QStringLiteral("Centralizar e encaixar imagem"), false);
        m_addBtn    = makePillBtn(QStringLiteral("+"), QStringLiteral("Adicionar imagem de referência"), false);
        m_remBtn    = makePillBtn(QStringLiteral("−"), QStringLiteral("Remover imagem atual da lista"), false);

        tools->addWidget(m_pickBtn);
        tools->addWidget(m_panBtn);
        tools->addStretch(1);
        tools->addWidget(m_mirrorBtn);
        tools->addWidget(m_grayBtn);
        tools->addWidget(m_fitBtn);
        tools->addWidget(m_addBtn);
        tools->addWidget(m_remBtn);
        tools->addSpacing(10); // espaço livre no canto inferior direito para o grip de redimensionar
        bl->addLayout(tools);

        m_root->addWidget(m_body, 1);

        // Ligações
        QObject::connect(m_pickBtn, &QPushButton::clicked, this, [this]() {
            m_pickBtn->setChecked(true);
            m_panBtn->setChecked(false);
            m_canvas->pickMode = true;
        });
        QObject::connect(m_panBtn, &QPushButton::clicked, this, [this]() {
            m_panBtn->setChecked(true);
            m_pickBtn->setChecked(false);
            m_canvas->pickMode = false;
        });
        QObject::connect(m_mirrorBtn, &QPushButton::toggled, this, [this](bool on) {
            m_canvas->mirrorH = on;
            m_canvas->rebuildDisplayImage();
            saveState();
        });
        QObject::connect(m_grayBtn, &QPushButton::toggled, this, [this](bool on) {
            m_canvas->grayscale = on;
            m_canvas->rebuildDisplayImage();
            saveState();
        });
        QObject::connect(m_fitBtn, &QPushButton::clicked, this, [this]() { m_canvas->resetView(); });
        QObject::connect(m_prevBtn, &QToolButton::clicked, this, [this]() { stepImage(-1); });
        QObject::connect(m_nextBtn, &QToolButton::clicked, this, [this]() { stepImage(+1); });
        QObject::connect(m_addBtn, &QPushButton::clicked, this, [this]() {
            if (onRequestOpenFiles) onRequestOpenFiles();
        });
        m_canvas->onRequestAddImage = [this]() {
            if (onRequestOpenFiles) onRequestOpenFiles();
        };
        QObject::connect(m_remBtn, &QPushButton::clicked, this, [this]() { removeCurrentImage(); });
        QObject::connect(m_minBtn, &QToolButton::clicked, this, [this]() { setMinimized(!m_minimized); });
        QObject::connect(m_closeBtn, &QToolButton::clicked, this, [this]() {
            setUserOpen(false);
            hide();
            if (onClosed) onClosed();
        });

        refreshTheme();
        loadState();
        resize(m_expandedSize);
    }

    std::function<void(const QColor &)> onPickColor;
    std::function<void()> onRequestOpenFiles;
    std::function<void()> onClosed;

    void setPickCallback(std::function<void(const QColor &)> fn)
    {
        onPickColor = fn;
        m_canvas->onPickColor = fn;
    }

    bool isUserOpen() const { return m_userOpen; }
    void setUserOpen(bool open)
    {
        m_userOpen = open;
        KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
        cfg.writeEntry("subViewOpen", open);
        cfg.sync();
    }

    void refreshTheme()
    {
        const QString qss = NanquimTheme::recolorStyle(QStringLiteral(
            "QFrame#nanquimSubView { background: #2e2d29; border: 1px solid #524f48; border-radius: 14px; }"
            "QToolButton { background: transparent; border: none; border-radius: 10px; color: #eeeae0;"
            "  min-width: 36px; max-width: 36px; min-height: 36px; max-height: 36px; font-size: 16px; font-weight: 700; }"
            "QToolButton:pressed { background: #4a4842; }"
            "QPushButton { background: #34332e; border: 1px solid #4a4842; border-radius: 10px; color: #eeeae0;"
            "  min-height: 36px; max-height: 36px; padding: 0 8px; font-size: 12px; font-weight: 600; }"
            "QPushButton:checked { background: #2f7568; border-color: #6fbfad; color: #ffffff; }"
            "QPushButton:pressed { background: #4a4842; }"))
            + NanquimTheme::panelTextureRule(QStringLiteral("QFrame#nanquimSubView"));
        setStyleSheet(qss);
        m_canvas->update();
        update();
    }

    void addImages(const QStringList &localPaths)
    {
        bool added = false;
        for (const QString &p : localPaths) {
            if (p.isEmpty() || !QFileInfo::exists(p)) continue;
            m_paths.removeAll(p);
            m_paths.push_back(p);
            added = true;
        }
        if (added) {
            m_index = m_paths.size() - 1;
            loadCurrentImage();
            if (m_minimized) setMinimized(false);
            saveState();
        }
    }

    void clampInsideParent()
    {
        if (!parentWidget()) return;
        const QRect bounds = parentWidget()->rect().adjusted(10, 66, -10, -10);
        if (bounds.width() < 100 || bounds.height() < 80) return;
        const int nx = qBound(bounds.left(), x(), qMax(bounds.left(), bounds.right() - width() + 1));
        const int ny = qBound(bounds.top(),  y(), qMax(bounds.top(),  bounds.bottom() - height() + 1));
        move(nx, ny);
    }

    void setMinimized(bool min)
    {
        if (m_minimized == min) return;
        m_minimized = min;
        if (min) {
            m_expandedSize = size();
            m_body->hide();
            m_minBtn->setText(QStringLiteral("−"));
            setFixedSize(236, 48);
        } else {
            setMinimumSize(236, 220);
            setMaximumSize(600, 620);
            m_body->show();
            m_minBtn->setText(QStringLiteral("—"));
            resize(m_expandedSize);
        }
        clampInsideParent();
        update();
    }

protected:
    bool inResizeCorner(const QPoint &p) const
    {
        return !m_minimized && p.x() >= width() - 24 && p.y() >= height() - 24;
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) return;
        if (inResizeCorner(e->pos())) {
            m_resizing = true;
            m_dragStartGlobal = e->globalPos();
            m_startSize = size();
            e->accept();
            return;
        }
        if (e->pos().y() <= 46 || m_minimized) {
            m_movingWindow = true;
            m_dragStartGlobal = e->globalPos();
            m_startWindowPos = pos();
            e->accept();
            return;
        }
        QFrame::mousePressEvent(e);
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_resizing) {
            const QPoint d = e->globalPos() - m_dragStartGlobal;
            const int nw = qBound(236, m_startSize.width() + d.x(), 600);
            const int nh = qBound(220, m_startSize.height() + d.y(), 620);
            m_expandedSize = QSize(nw, nh);
            resize(nw, nh);
            clampInsideParent();
            e->accept();
            return;
        }
        if (m_movingWindow) {
            const QPoint d = e->globalPos() - m_dragStartGlobal;
            move(m_startWindowPos + d);
            clampInsideParent();
            e->accept();
            return;
        }
        QFrame::mouseMoveEvent(e);
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (m_resizing || m_movingWindow) {
            m_resizing = false;
            m_movingWindow = false;
            saveState();
            e->accept();
            return;
        }
        QFrame::mouseReleaseEvent(e);
    }

    void paintEvent(QPaintEvent *ev) override
    {
        QFrame::paintEvent(ev);
        if (m_minimized) return;
        // Desenha discreto grip diagonal no canto inferior direito para redimensionar
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);
        g.setPen(QPen(QColor(0xa8, 0xa3, 0x98, 150), 1.5, Qt::SolidLine, Qt::RoundCap));
        g.drawLine(width() - 14, height() - 6, width() - 6, height() - 14);
        g.drawLine(width() - 9,  height() - 6, width() - 6, height() - 9);
    }

private:
    QToolButton *makeMiniBtn(const QString &txt, const QString &tip)
    {
        QToolButton *b = new QToolButton(this);
        b->setText(txt);
        b->setToolTip(tip);
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    }

    QPushButton *makePillBtn(const QString &txt, const QString &tip, bool checkable)
    {
        QPushButton *b = new QPushButton(txt, this);
        b->setToolTip(tip);
        b->setCheckable(checkable);
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    }

    static QImage loadScaledImage(const QString &path)
    {
        QImageReader reader(path);
        reader.setAutoTransform(true);
        const QSize sz = reader.size();
        if (sz.isValid() && (sz.width() > 1600 || sz.height() > 1600)) {
            reader.setScaledSize(sz.scaled(1600, 1600, Qt::KeepAspectRatio));
        }
        return reader.read();
    }

    void loadCurrentImage()
    {
        // Remove caminhos que não existem mais
        for (int i = m_paths.size() - 1; i >= 0; --i) {
            if (!QFileInfo::exists(m_paths[i])) m_paths.removeAt(i);
        }
        if (m_paths.isEmpty()) {
            m_index = -1;
            m_canvas->setImage(QImage());
            m_countLbl->setText(QStringLiteral("0/0"));
            m_prevBtn->setEnabled(false);
            m_nextBtn->setEnabled(false);
            m_remBtn->setEnabled(false);
            return;
        }
        m_index = qBound(0, m_index, m_paths.size() - 1);
        const QImage img = loadScaledImage(m_paths[m_index]);
        m_canvas->setImage(img);
        m_countLbl->setText(QStringLiteral("%1/%2").arg(m_index + 1).arg(m_paths.size()));
        m_prevBtn->setEnabled(m_paths.size() > 1);
        m_nextBtn->setEnabled(m_paths.size() > 1);
        m_remBtn->setEnabled(true);
    }

    void stepImage(int delta)
    {
        if (m_paths.size() <= 1) return;
        m_index = (m_index + delta + m_paths.size()) % m_paths.size();
        loadCurrentImage();
        saveState();
    }

    void removeCurrentImage()
    {
        if (m_index < 0 || m_index >= m_paths.size()) return;
        m_paths.removeAt(m_index);
        if (m_index >= m_paths.size()) m_index = m_paths.size() - 1;
        loadCurrentImage();
        saveState();
    }

    void loadState()
    {
        KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
        m_paths = cfg.readEntry("subViewPaths", QStringList());
        m_index = cfg.readEntry("subViewIndex", 0);
        m_userOpen = cfg.readEntry("subViewOpen", false);
        const bool mir = cfg.readEntry("subViewMirror", false);
        const bool gry = cfg.readEntry("subViewGray", false);
        const int w = qBound(236, cfg.readEntry("subViewW", 292), 600);
        const int h = qBound(220, cfg.readEntry("subViewH", 336), 620);
        m_expandedSize = QSize(w, h);
        const int px = cfg.readEntry("subViewX", 78);
        const int py = cfg.readEntry("subViewY", 74);
        move(px, py);

        QSignalBlocker b1(m_mirrorBtn), b2(m_grayBtn);
        m_mirrorBtn->setChecked(mir);
        m_grayBtn->setChecked(gry);
        m_canvas->mirrorH = mir;
        m_canvas->grayscale = gry;
        loadCurrentImage();
    }

    void saveState() const
    {
        KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
        cfg.writeEntry("subViewPaths", m_paths);
        cfg.writeEntry("subViewIndex", m_index);
        cfg.writeEntry("subViewMirror", m_canvas->mirrorH);
        cfg.writeEntry("subViewGray", m_canvas->grayscale);
        cfg.writeEntry("subViewW", m_expandedSize.width());
        cfg.writeEntry("subViewH", m_expandedSize.height());
        cfg.writeEntry("subViewX", x());
        cfg.writeEntry("subViewY", y());
        cfg.sync();
    }

    QVBoxLayout *m_root = nullptr;
    QWidget *m_body = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_countLbl = nullptr;
    QToolButton *m_prevBtn = nullptr;
    QToolButton *m_nextBtn = nullptr;
    QToolButton *m_minBtn = nullptr;
    QToolButton *m_closeBtn = nullptr;
    QPushButton *m_pickBtn = nullptr;
    QPushButton *m_panBtn = nullptr;
    QPushButton *m_mirrorBtn = nullptr;
    QPushButton *m_grayBtn = nullptr;
    QPushButton *m_fitBtn = nullptr;
    QPushButton *m_addBtn = nullptr;
    QPushButton *m_remBtn = nullptr;
    ImageCanvas *m_canvas = nullptr;

    QStringList m_paths;
    int m_index = -1;
    bool m_minimized = false;
    bool m_userOpen = false;
    QSize m_expandedSize = QSize(292, 336);
    bool m_movingWindow = false;
    bool m_resizing = false;
    QPoint m_dragStartGlobal;
    QPoint m_startWindowPos;
    QSize m_startSize;
};

} // namespace NanquimSubView

#endif
