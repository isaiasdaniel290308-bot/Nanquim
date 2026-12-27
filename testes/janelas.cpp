/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// Teste do NanquimWindowFit.h: nenhuma janela abre cortada ou fora da tela, o X e os
// botões do rodapé ficam à vista e todo o miolo continua alcançável pela rolagem.

#include <QApplication>
#include <QDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <cstdio>
#include "NanquimSlider.h"
#include "NanquimWindowFit.h"

static int falhas = 0;
static void check(bool ok, const char *o_que)
{
    std::printf("   %s  %s\n", ok ? "ok    " : "FALHOU", o_que);
    if (!ok) ++falhas;
}

static void esperar()
{
    for (int i = 0; i < 6; ++i) {
        QApplication::sendPostedEvents();
        QApplication::processEvents(QEventLoop::AllEvents, 10);
    }
}

static QScrollArea *rolagem(QWidget *d) { return d->findChild<QScrollArea *>(QStringLiteral("nanquimFitScroll")); }
static bool dentro(QWidget *d, QWidget *mw) { return NanquimWindowFit::usableArea(d, mw).contains(QRect(d->pos(), d->size())); }

struct Folha { QDialog *d; QPushButton *fechar; QPushButton *ok; QVBoxLayout *root; QVector<QPushButton *> linhas; };

static Folha folha(QWidget *mw, int linhas, int altura = 0)
{
    Folha f;
    f.d = new QDialog(mw);
    f.d->setObjectName(QStringLiteral("nanquimSheet"));
    f.d->setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    f.d->setFixedWidth(560);
    if (altura) f.d->setFixedHeight(altura);
    f.root = new QVBoxLayout(f.d);
    f.root->setContentsMargins(24, 20, 24, 20);
    QHBoxLayout *cab = new QHBoxLayout;
    cab->addWidget(new QLabel(QStringLiteral("Título"), f.d), 1);
    f.fechar = new QPushButton(QStringLiteral("×"), f.d);
    f.fechar->setObjectName(QStringLiteral("nqClose"));
    cab->addWidget(f.fechar);
    f.root->addLayout(cab);
    for (int i = 0; i < linhas; ++i) {
        QPushButton *b = new QPushButton(QStringLiteral("Opção %1").arg(i), f.d);
        b->setMinimumHeight(44);
        if (i % 3 == 0) {
            QHBoxLayout *h = new QHBoxLayout;
            h->addWidget(new QLabel(QStringLiteral("Rótulo"), f.d));
            h->addWidget(b, 1);
            f.root->addLayout(h);
        } else {
            f.root->addWidget(b);
        }
        f.linhas << b;
    }
    f.root->addStretch(1);
    QHBoxLayout *rod = new QHBoxLayout;
    rod->addStretch(1);
    f.ok = new QPushButton(QStringLiteral("Aplicar"), f.d);
    f.ok->setMinimumHeight(44);
    rod->addWidget(f.ok);
    f.root->addLayout(rod);
    return f;
}

static bool visivelNaJanela(QWidget *w, QWidget *d)
{
    return w->isVisible() && !w->visibleRegion().isEmpty()
            && d->rect().contains(QRect(w->mapTo(d, QPoint(0, 0)), w->size()));
}

static bool alcancavel(QWidget *w, QWidget *d)
{
    if (QScrollArea *s = rolagem(d)) s->ensureWidgetVisible(w, 0, 0);
    esperar();
    return visivelNaJanela(w, d) && w->visibleRegion().boundingRect() == w->rect();
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QWidget mw;
    mw.setGeometry(QGuiApplication::primaryScreen()->availableGeometry());
    app.installEventFilter(new NanquimWindowFit::Fitter(&mw));
    mw.show();
    esperar();

    {
        Folha f = folha(&mw, 4);
        const QSize antes = f.d->sizeHint();
        f.d->open();
        esperar();
        check(!rolagem(f.d) && f.d->height() == antes.height() && dentro(f.d, &mw), "folha que cabe fica como era, sem rolagem");
        delete f.d;
    }
    {
        Folha f = folha(&mw, 30);
        f.linhas[7]->hide();
        f.d->open();
        esperar();
        check(dentro(f.d, &mw), "folha alta fica inteira dentro da tela");
        check(rolagem(f.d), "folha alta ganha rolagem");
        check(visivelNaJanela(f.fechar, f.d) && visivelNaJanela(f.ok, f.d), "X e botões do rodapé sempre à vista");
        check(f.linhas[7]->isHidden(), "o que estava escondido continua escondido");
        bool todas = true;
        for (int i = 0; i < f.linhas.size(); ++i) if (i != 7) todas = todas && alcancavel(f.linhas[i], f.d);
        check(todas, "todas as opções são alcançadas rolando");
        check(visivelNaJanela(f.fechar, f.d) && visivelNaJanela(f.ok, f.d), "X e rodapé continuam à vista depois de rolar");
        int cliques = 0;
        QObject::connect(f.linhas[29], &QPushButton::clicked, [&cliques]() { ++cliques; });
        f.linhas[29]->click();
        check(cliques == 1, "botão movido para a rolagem continua funcionando");
        if (argc > 1) f.d->grab().save(QString::fromLocal8Bit(argv[1]));
        delete f.d;
    }
    {
        Folha f = folha(&mw, 14, 520);
        f.d->open();
        esperar();
        check(f.d->height() == 520 && rolagem(f.d) && alcancavel(f.linhas.last(), f.d) && visivelNaJanela(f.ok, f.d),
              "folha de altura fixa com conteúdo maior rola em vez de cortar");
        delete f.d;
    }
    {
        Folha f = folha(&mw, 4);
        f.d->open();
        esperar();
        QPushButton *ultimo = nullptr;
        for (int i = 0; i < 25; ++i) {
            ultimo = new QPushButton(QStringLiteral("Novo"), f.d);
            ultimo->setMinimumHeight(44);
            f.root->insertWidget(f.root->count() - 1, ultimo);
        }
        esperar();
        check(dentro(f.d, &mw) && rolagem(f.d) && alcancavel(ultimo, f.d), "conteúdo que cresce com a folha aberta não sai da tela");
        delete f.d;
    }
    {
        // folha que troca de conteúdo como o Aliviar página: pouco -> muito -> pouco,
        // com textos que quebram linha e sem dar tempo de os avisos do Qt chegarem
        Folha f = folha(&mw, 0);
        QWidget *vaga = new QWidget(f.d);
        QVBoxLayout *vv = new QVBoxLayout(vaga);
        vv->setContentsMargins(0, 0, 0, 0);
        f.root->insertWidget(1, vaga, 1);
        QWidget *conteudo = nullptr;
        QWidget *ultimo = nullptr;
        auto trocar = [&](int linhas) {
            if (conteudo) {
                vv->removeWidget(conteudo);
                conteudo->hide();
                conteudo->deleteLater();
            }
            conteudo = new QWidget(vaga);
            vv->addWidget(conteudo);
            QVBoxLayout *v = new QVBoxLayout(conteudo);
            for (int i = 0; i < linhas; ++i) {
                QLabel *l = new QLabel(QStringLiteral("Camada %1, com um texto comprido o bastante para quebrar em mais de uma linha na folha").arg(i), conteudo);
                l->setWordWrap(true);
                v->addWidget(ultimo = l);
            }
            conteudo->show();
            QTimer::singleShot(0, f.d, [&f, &mw]() { NanquimWindowFit::resizeToContent(f.d, &mw); });
            esperar();
        };
        trocar(1);
        f.d->open();
        esperar();
        const int baixa = f.d->height();
        trocar(40);
        check(f.d->height() == NanquimWindowFit::usableArea(f.d, &mw).height() && alcancavel(ultimo, f.d),
              "conteúdo novo e longo usa a altura toda da tela");
        trocar(1);
        check(qAbs(f.d->height() - baixa) <= 12 && dentro(f.d, &mw), "conteúdo curto de novo: a folha volta a ficar baixa");
        delete f.d;
    }
    {
        QDialog d(&mw);
        QGridLayout *g = new QGridLayout(&d);
        QPushButton *ult = nullptr;
        for (int i = 0; i < 30; ++i) {
            g->addWidget(new QLabel(QStringLiteral("Campo %1").arg(i), &d), i, 0);
            ult = new QPushButton(QStringLiteral("Valor"), &d);
            ult->setMinimumHeight(40);
            g->addWidget(ult, i, 1);
        }
        d.show();
        esperar();
        check(dentro(&d, &mw) && alcancavel(ult, &d), "janela em grade (Krita) cabe na tela e rola");
    }
    {
        QDialog d(&mw);
        d.setMinimumSize(1400, 1200);
        d.show();
        esperar();
        check(dentro(&d, &mw), "mínimo maior que a tela não impede o encaixe");
    }
    {
        Folha f = folha(&mw, 3);
        f.d->show();
        f.d->move(700, 760);
        f.d->resize(f.d->width(), f.d->height() + 1);
        esperar();
        check(dentro(f.d, &mw), "janela empurrada para fora volta para dentro");
        delete f.d;
    }
    {
        QMessageBox mb(QMessageBox::Question, QStringLiteral("t"), QStringLiteral("Salvar antes de fechar?"),
                       QMessageBox::Yes | QMessageBox::No, &mw);
        mb.show();
        esperar();
        check(dentro(&mb, &mw) && !rolagem(&mb) && mb.button(QMessageBox::Yes)->isVisible(), "caixa de mensagem fica intacta");
    }
    {
        const QRect area(12, 12, 1000, 600);
        check(area.contains(NanquimWindowFit::fitRect(QRect(900, 500, 440, 620), area))
              && NanquimWindowFit::fitRect(QRect(50, 60, 300, 200), area) == QRect(50, 60, 300, 200),
              "painel é encaixado na área, e o que já cabe não se mexe");
    }
    {
        QWidget mw;
        qApp->installEventFilter(new NanquimSlider::SliderTouchFilter(&mw));
        QScrollArea *area = new QScrollArea(&mw);
        area->resize(300, 200);
        QWidget *host = new QWidget;
        QVBoxLayout *l = new QVBoxLayout(host);
        QSlider *preso = new QSlider(Qt::Horizontal, host);
        preso->setValue(50);
        l->addWidget(preso);
        l->addSpacing(900);
        area->setWidget(host);
        QSlider *solto = new QSlider(Qt::Horizontal, &mw);
        solto->setGeometry(0, 220, 300, 30);
        solto->setValue(50);
        mw.resize(320, 260);
        mw.show();
        esperar();
        for (QSlider *s : {preso, solto}) {
            const QPoint c = s->rect().center();
            QWheelEvent roda(c, s->mapToGlobal(c), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(s, &roda);
        }
        check(preso->value() == 50 && area->verticalScrollBar()->value() > 0, "rodinha sobre um controle rola o painel sem mudar o valor");
        check(solto->value() != 50, "controle fora de painel com rolagem continua aceitando a rodinha");
    }
    std::printf("%s\n", falhas ? "FALHAS" : "OK");
    return falhas ? 1 : 0;
}
