/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_WINDOW_FIT_H
#define NANQUIM_WINDOW_FIT_H

#include <QAbstractButton>
#include <QApplication>
#include <QBoxLayout>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QGuiApplication>
#include <QLayout>
#include <QPointer>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVector>
#include <QWidget>

/**
 * Nenhuma janela pode abrir cortada ou com parte fora da tela.
 *
 * Toda QDialog (folha do Nanquim ou janela do Krita) passa por fitDialog() ao
 * aparecer, ao mudar de tamanho e quando o conteúdo cresce:
 *  1. se o conteúdo não cabe na altura, o miolo ganha rolagem e o cabeçalho com
 *     o X e a linha de botões do rodapé continuam sempre à vista;
 *  2. a janela nunca fica maior que a área útil (tela sem as barras do sistema);
 *  3. a posição é corrigida para ficar inteira dentro dela.
 *
 * Só depende do Qt, para ter teste (testes/janelas.cpp).
 */
namespace NanquimWindowFit
{

constexpr int MARGIN = 12;

// Encaixa um retângulo dentro da área: encolhe se for maior e depois desloca.
inline QRect fitRect(QRect r, const QRect &area)
{
    if (!area.isValid()) return r;
    r.setSize(r.size().boundedTo(area.size()));
    r.moveLeft(qBound(area.left(), r.left(), area.right() - r.width() + 1));
    r.moveTop(qBound(area.top(), r.top(), area.bottom() - r.height() + 1));
    return r;
}

// Área útil para janelas, em coordenadas globais.
inline QRect usableArea(const QWidget *w, const QWidget *mainWindow)
{
    QScreen *screen = mainWindow ? mainWindow->screen() : nullptr;
    if (!screen && w) screen = w->screen();
    if (!screen) screen = QGuiApplication::primaryScreen();
    if (!screen) return QRect();
    QRect area = screen->availableGeometry();
#ifdef Q_OS_ANDROID
    // janela dividida: o app ocupa só uma parte da tela
    if (mainWindow && mainWindow->isVisible()) {
        const QRect in = area.intersected(QRect(mainWindow->mapToGlobal(QPoint(0, 0)), mainWindow->size()));
        if (in.width() > 200 && in.height() > 200) area = in;
    }
#endif
    return area.adjusted(MARGIN, MARGIN, -MARGIN, -MARGIN);
}

// Área útil dentro da janela principal, para painéis que são filhos dela.
inline QRect usableInside(const QWidget *mainWindow, int margin = MARGIN)
{
    if (!mainWindow) return QRect();
    QRect r = mainWindow->rect();
    if (QScreen *screen = mainWindow->screen()) {
        const QRect avail(mainWindow->mapFromGlobal(screen->availableGeometry().topLeft()),
                          screen->availableGeometry().size());
        const QRect in = r.intersected(avail);
        if (in.width() > 200 && in.height() > 200) r = in;
    }
    return r.adjusted(margin, margin, -margin, -margin);
}

inline bool itemHasButton(QLayoutItem *item, const QString &name = QString())
{
    if (!item) return false;
    if (QWidget *w = item->widget()) {
        if (name.isEmpty() && qobject_cast<QDialogButtonBox *>(w)) return true;
        QAbstractButton *b = qobject_cast<QAbstractButton *>(w);
        return b && (name.isEmpty() || b->objectName() == name);
    }
    if (QLayout *l = item->layout()) {
        for (int i = 0; i < l->count(); ++i) {
            if (itemHasButton(l->itemAt(i), name)) return true;
        }
    }
    return false;
}

// Rodapé: caixa de botões, botão solto ou linha horizontal baixa com botões.
inline bool isFooter(QLayoutItem *item)
{
    if (!itemHasButton(item)) return false;
    if (item->layout() && !qobject_cast<QHBoxLayout *>(item->layout())) return false;
    return item->minimumSize().height() <= 96;
}

inline int neededHeight(const QWidget *w)
{
    QLayout *l = w->layout();
    if (!l) return w->minimumSizeHint().height();
    int h = l->totalMinimumSize().height();
    if (l->hasHeightForWidth()) {
        const int width = qMax(w->width(), l->totalMinimumSize().width());
        h = qMax(h, l->totalHeightForWidth(width));
    }
    return h;
}

inline QScrollArea *newScroll(QWidget *parent)
{
    QScrollArea *s = new QScrollArea(parent);
    s->setObjectName(QStringLiteral("nanquimFitScroll"));
    s->setFrameShape(QFrame::NoFrame);
    s->setWidgetResizable(true);
    s->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    s->setStyleSheet(QStringLiteral(
        "QScrollArea#nanquimFitScroll, QWidget#nanquimFitBody { background: transparent; border: none; }"));
    s->viewport()->setAutoFillBackground(false);
    return s;
}

// Põe o miolo da janela dentro de uma rolagem. Devolve false se não há o que rolar.
inline bool makeScrollable(QDialog *d)
{
    if (d->findChild<QScrollArea *>(QStringLiteral("nanquimFitScroll"))) return false;
    QLayout *root = d->layout();
    if (!root || root->count() == 0) return false;

    QScrollArea *scroll = newScroll(d);
    QWidget *body = new QWidget;
    body->setObjectName(QStringLiteral("nanquimFitBody"));

    QVBoxLayout *box = qobject_cast<QVBoxLayout *>(root);
    if (!box) {
        // grade ou formulário: o arranjo inteiro muda para dentro da rolagem
        const QMargins m = root->contentsMargins();
        body->setLayout(root);
        root->setContentsMargins(0, 0, 0, 0);
        QVBoxLayout *outer = new QVBoxLayout(d);
        outer->setContentsMargins(m);
        outer->addWidget(scroll);
    } else {
        const int first = itemHasButton(box->itemAt(0), QStringLiteral("nqClose")) ? 1 : 0;
        int last = box->count() - 1;
        if (last > first && isFooter(box->itemAt(last))) --last;
        if (last < first) {
            delete scroll;
            delete body;
            return false;
        }
        QVBoxLayout *inner = new QVBoxLayout(body);
        inner->setContentsMargins(0, 0, 0, 0);
        inner->setSpacing(box->spacing());
        for (int n = last - first + 1; n > 0; --n) {
            const int stretch = box->stretch(first);
            QLayoutItem *item = box->takeAt(first);
            if (QWidget *w = item->widget()) {
                // apaga o item antigo antes: com os dois vivos, o Qt não avisa o novo quando o
                // conteúdo muda e a altura antiga fica guardada para sempre
                const Qt::Alignment align = item->alignment();
                delete item;
                inner->addWidget(w, stretch, align);
            } else if (QLayout *l = item->layout()) {
                const Qt::Alignment align = l->alignment();
                inner->addLayout(l, stretch);
                l->setAlignment(align);
            } else {
                inner->addItem(item);
                inner->setStretch(inner->count() - 1, stretch);
            }
        }
        box->insertWidget(first, scroll, 1);
    }
    scroll->setWidget(body);
    body->show();
    scroll->show();
    return true;
}

inline bool isManaged(const QWidget *w)
{
    if (!w || !w->isWindow()) return false;
    if (!qobject_cast<const QDialog *>(w)) return false;
    // trocada por uma folha do Nanquim, fica escondida fora da tela de propósito
    if (w->property("nanquimReplacing").toBool() || w->x() < -10000) return false;
    return !(w->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen | Qt::WindowMinimized));
}

inline void fitDialog(QDialog *d, const QWidget *mainWindow)
{
    if (!isManaged(d) || d->property("nanquimFitting").toBool()) return;
    const QRect area = usableArea(d, mainWindow);
    if (!area.isValid()) return;
    d->setProperty("nanquimFitting", true);

    // caixas de mensagem e seletores refazem o próprio arranjo: só tamanho e posição
    const bool ownLayout = d->inherits("QMessageBox") || d->inherits("QFileDialog")
            || d->inherits("QColorDialog") || d->inherits("QFontDialog");
    const int limit = qMin(area.height(), d->maximumHeight());
    int need = neededHeight(d);
    if (!ownLayout && need > limit && makeScrollable(d)) {
        d->layout()->activate();
        // a barra de rolagem não pode comer a largura do conteúdo
        if (QScrollArea *s = d->findChild<QScrollArea *>(QStringLiteral("nanquimFitScroll"))) {
            const int extra = s->widget()->minimumSizeHint().width()
                    + s->verticalScrollBar()->sizeHint().width() - s->viewport()->width();
            if (extra > 0 && d->width() + extra <= area.width()) {
                if (d->minimumWidth() == d->maximumWidth()) d->setFixedWidth(d->width() + extra);
                else d->resize(d->width() + extra, d->height());
            }
        }
        if (d->minimumHeight() != d->maximumHeight()) d->resize(d->width(), limit);
    }

    // mínimo declarado maior que a tela impede a janela de encolher
    if (d->minimumWidth() > area.width()) d->setMinimumWidth(area.width());
    if (d->minimumHeight() > area.height()) d->setMinimumHeight(area.height());
    const QRect now(d->pos(), d->size());
    const QRect fit = fitRect(now, area);
    if (fit.size() != now.size()) d->resize(fit.size());
    if (d->pos() != fit.topLeft()) d->move(fit.topLeft());
    d->setProperty("nanquimFitting", false);
}

// Folha que troca de conteúdo depois de aberta: volta à altura do conteúdo novo, no meio
// da área. O adjustSize() do Qt não serve: com rolagem ele encolhe tudo para uns 400 px.
inline void resizeToContent(QDialog *d, const QWidget *mainWindow)
{
    if (!isManaged(d) || !d->layout()) return;
    d->layout()->activate();
    int need = neededHeight(d);
    if (QScrollArea *s = d->findChild<QScrollArea *>(QStringLiteral("nanquimFitScroll"))) {
        // o que a rolagem esconde também conta
        s->widget()->layout()->activate();
        need += neededHeight(s->widget()) - s->minimumSizeHint().height();
    }
    const QRect area = usableArea(d, mainWindow);
    if (!area.isValid()) return;
    const QSize size(d->width(), qBound(d->minimumHeight(), need, qMin(area.height(), d->maximumHeight())));
    d->resize(size);
    d->move(area.center() - QPoint(size.width() / 2, size.height() / 2));
    fitDialog(d, mainWindow);
}

class Fitter : public QObject
{
public:
    explicit Fitter(QWidget *mainWindow) : QObject(mainWindow), m_main(mainWindow) {}

protected:
    bool eventFilter(QObject *obj, QEvent *e) override
    {
        const QEvent::Type t = e->type();
        if (t != QEvent::Show && t != QEvent::Resize && t != QEvent::LayoutRequest) return false;
        if (!obj->isWidgetType()) return false;
        QWidget *w = static_cast<QWidget *>(obj);
        if (t == QEvent::Resize && w == m_main) {
            // girou o tablet ou mudou a janela dividida: reajusta o que está aberto
            const QWidgetList tops = QApplication::topLevelWidgets();
            for (QWidget *top : tops) {
                if (top->isVisible() && isManaged(top)) queue(static_cast<QDialog *>(top));
            }
            return false;
        }
        if (!isManaged(w)) return false;
        QDialog *d = static_cast<QDialog *>(w);
        if (t == QEvent::Show) {
            fitDialog(d, m_main);   // antes de aparecer, para não piscar
            queue(d);               // o Krita ainda mexe no tamanho logo depois
        } else if (d->isVisible() && !d->property("nanquimFitting").toBool()) {
            queue(d);
        }
        return false;
    }

private:
    void queue(QDialog *d)
    {
        if (d->property("nanquimFitQueued").toBool()) return;
        d->setProperty("nanquimFitQueued", true);
        QPointer<QDialog> guard(d);
        QPointer<QWidget> main(m_main);
        QTimer::singleShot(0, d, [guard, main]() {
            if (!guard) return;
            guard->setProperty("nanquimFitQueued", false);
            if (guard->isVisible()) fitDialog(guard, main);
        });
    }

    QPointer<QWidget> m_main;
};

}

#endif
