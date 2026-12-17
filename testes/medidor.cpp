/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// Teste do medidor de fluidez (NanquimAnimMeter.h). O caso principal é o crash do PR #11:
// animação apagada no meio (sozinha ou junto com o pai, como nas transições com foto)
// com o medidor ligado. Sai com 1 se algo falhar; um crash também derruba o CI.

#include <QCoreApplication>
#include <QObject>
#include <QPropertyAnimation>
#include <QTimer>
#include <QVariantAnimation>
#include <cstdio>
#include "NanquimAnimMeter.h"

static int falhas = 0;
static void check(bool ok, const char *o_que)
{
    std::printf("   %s  %s\n", ok ? "ok    " : "FALHOU", o_que);
    if (!ok) ++falhas;
}

static QVariantAnimation *nova(QObject *pai, int ms)
{
    QVariantAnimation *a = new QVariantAnimation(pai);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setDuration(ms);
    return a;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    setNqAnimMeterOn(true);

    // 1. Termina normalmente
    QVariantAnimation *normal = nova(nullptr, 150);
    nqTrackAnimation(normal, QStringLiteral("Normal"));
    normal->start(QAbstractAnimation::DeleteWhenStopped);

    // 2. Apagada no meio, sozinha (o crash do tablet)
    QVariantAnimation *apagada = nova(nullptr, 500);
    nqTrackAnimation(apagada, QStringLiteral("Apagada no meio"));
    apagada->start();
    QTimer::singleShot(100, [apagada]() { delete apagada; });

    // 3. Apagada junto com o pai (overlay trocado por outro no meio da transição)
    QObject *overlay = new QObject;
    QVariantAnimation *filha = nova(overlay, 500);
    nqTrackAnimation(filha, QStringLiteral("Pai apagado no meio"));
    filha->start();
    QTimer::singleShot(120, [overlay]() { overlay->deleteLater(); });

    // 4. Interrompida com stop() e DeleteWhenStopped
    QVariantAnimation *parada = nova(nullptr, 500);
    nqTrackAnimation(parada, QStringLiteral("Parada no meio"));
    parada->start(QAbstractAnimation::DeleteWhenStopped);
    QTimer::singleShot(90, [parada]() { parada->stop(); });

    // 5. Reaproveitada (gaveta): o medidor é ligado uma vez e mede cada execução
    QObject alvo;
    QVariantAnimation *gaveta = nova(nullptr, 80);
    nqTrackAnimation(gaveta, QStringLiteral("Reaproveitada"));
    int voltas = 0;
    QObject::connect(gaveta, &QAbstractAnimation::finished, [&voltas, gaveta]() {
        if (++voltas < 3) QTimer::singleShot(0, gaveta, [gaveta]() { gaveta->start(); });
    });
    gaveta->start();

    // 6. Já rodando quando o medidor é ligado
    QVariantAnimation *atrasada = nova(nullptr, 150);
    atrasada->start(QAbstractAnimation::DeleteWhenStopped);
    nqTrackAnimation(atrasada, QStringLiteral("Ligado depois do start"));

    QTimer::singleShot(700, &app, &QCoreApplication::quit);
    app.exec();
    delete gaveta;

    auto count = [](const char *n) {
        int c = 0;
        for (const NqAnimSample &s : nqAnimLog()) if (s.name == QLatin1String(n)) ++c;
        return c;
    };
    auto planned = [](const char *n) {
        for (const NqAnimSample &s : nqAnimLog()) if (s.name == QLatin1String(n)) return s.planned;
        return -1;
    };
    std::printf("== Medidor de fluidez\n");
    check(count("Normal") == 1 && planned("Normal") == 150, "animação que termina normalmente");
    check(count("Apagada no meio") == 1 && planned("Apagada no meio") == 500, "animação apagada no meio (sem crash)");
    check(count("Pai apagado no meio") == 1, "animação apagada junto com o pai (sem crash)");
    check(count("Parada no meio") == 1, "animação parada com stop()");
    check(count("Reaproveitada") == 3, "animação reaproveitada mede cada execução");
    check(count("Ligado depois do start") == 1, "medidor ligado com a animação já rodando");

    // 7. Desligado: não mede nada
    setNqAnimMeterOn(false);
    const int antes = nqAnimLog().size();
    QVariantAnimation *off = nova(nullptr, 60);
    nqTrackAnimation(off, QStringLiteral("Desligado"));
    off->start(QAbstractAnimation::DeleteWhenStopped);
    QTimer::singleShot(150, &app, &QCoreApplication::quit);
    app.exec();
    check(nqAnimLog().size() == antes, "desligado não mede");

    // 8. Relatório: limite de 400 medições, nome com '%' e ordem pior primeiro
    for (int i = 0; i < 600; ++i) {
        NqAnimSample s;
        s.name = (i % 2) ? QStringLiteral("Lenta 100%") : QStringLiteral("Rápida");
        s.ms = 180; s.planned = 180; s.frames = 12;
        s.slow = (i % 2) ? 6 : 0;
        s.maxGap = (i % 2) ? 60 : 17;
        nqAnimLog().push_back(s);
        if (nqAnimLog().size() > 400) nqAnimLog().removeFirst();
    }
    const QString rep = nqAnimReport();
    check(nqAnimLog().size() == 400, "guarda no máximo 400 medições");
    const int iLenta = rep.indexOf(QStringLiteral("Lenta 100% |")), iRapida = rep.indexOf(QStringLiteral("Rápida |"));
    check(iLenta > 0 && iRapida > iLenta, "relatório: nome com % intacto e pior primeiro");
    nqAnimLog().clear();
    check(nqAnimReport().contains(QStringLiteral("nenhuma animação")), "relatório vazio");

    setNqAnimMeterOn(true);
    nqLogTiming(QStringLiteral("Abrir página: teste.kra"), 1234);
    check(nqAnimReport().contains(QStringLiteral("Abrir página: teste.kra | 1234 ms")), "tempo de abertura no relatório");
    nqClearMeasurements();
    check(nqTimingLog().isEmpty() && nqAnimLog().isEmpty(), "limpar apaga animações e tempos");

    std::printf("\n%s\n", falhas ? "FALHOU" : "OK");
    return falhas ? 1 : 0;
}
