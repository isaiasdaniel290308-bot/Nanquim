/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_ANIM_METER_H
#define NANQUIM_ANIM_METER_H

// Medidor de fluidez das animações (Configurações › Desempenho). Desligado, não faz
// nada. Ligado, mede o intervalo entre os quadros de cada animação: o Qt pede um quadro
// a cada ~16 ms; quando a tela demora para desenhar, o intervalo cresce.
//
// Só depende do Qt (e da configuração do KDE), para ter teste no CI: testes/medidor.cpp.

#include <QAbstractAnimation>
#include <QElapsedTimer>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVariantAnimation>
#include <QVector>
#include <algorithm>
#include <memory>
#include <kconfiggroup.h>
#include <ksharedconfig.h>

struct NqAnimSample {
    QString name;
    int ms = 0;       // duração real
    int planned = 0;  // duração pedida
    int frames = 0;   // quadros entregues
    int maxGap = 0;   // maior intervalo entre quadros (ms)
    int slow = 0;     // intervalos acima de 25 ms (pelo menos um quadro perdido)
};

inline QVector<NqAnimSample> &nqAnimLog()
{
    static QVector<NqAnimSample> v;
    return v;
}

inline int &nqAnimMeterCache()
{
    static int v = -1;
    return v;
}

inline bool nqAnimMeterOn()
{
    int &v = nqAnimMeterCache();
    if (v < 0) v = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim")).readEntry("medirAnimacoes", false) ? 1 : 0;
    return v == 1;
}

inline void setNqAnimMeterOn(bool on)
{
    KConfigGroup cfg = KSharedConfig::openConfig()->group(QStringLiteral("Nanquim"));
    cfg.writeEntry("medirAnimacoes", on);
    cfg.sync();
    nqAnimMeterCache() = on ? 1 : 0;
}

// Liga o medidor numa animação. Chamar logo depois de criar, antes ou logo depois do start().
//
// CUIDADO (crash do PR #11): quando uma animação é apagada no meio, o Qt emite
// stateChanged(Stopped) de dentro do destrutor de QAbstractAnimation. Nessa hora a parte
// QVariantAnimation já foi destruída, e chamar qualquer função dela (duration() é virtual
// pura) derruba o app. Por isso o aviso de "parou" usa só o que foi guardado em 'st'
// quando a animação começou, e nunca toca na animação.
inline void nqTrackAnimation(QVariantAnimation *a, const QString &name)
{
    if (!a || !nqAnimMeterOn()) return;
    struct St {
        QElapsedTimer t;
        qint64 last = -1;
        int frames = 0, maxGap = 0, slow = 0, planned = 0;
        bool running = false;
    };
    auto st = std::make_shared<St>();
    // Só roda com a animação inteira (início de execução), então pode ler a duração
    auto begin = [st, a]() {
        st->t.start();
        st->last = 0;
        st->frames = 0;
        st->maxGap = 0;
        st->slow = 0;
        st->planned = a->duration();
        st->running = true;
    };
    if (a->state() == QAbstractAnimation::Running) begin();
    QObject::connect(a, &QAbstractAnimation::stateChanged, a,
                     [st, begin, name](QAbstractAnimation::State now, QAbstractAnimation::State) {
        if (now == QAbstractAnimation::Running) {
            begin();
            return;
        }
        if (!st->running) return;
        // Parou (terminou, foi interrompida ou está sendo apagada): só dados de 'st' daqui em diante
        st->running = false;
        if (st->frames < 2) return;
        NqAnimSample s;
        s.name = name;
        s.ms = int(st->t.elapsed());
        s.planned = st->planned;
        s.frames = st->frames;
        s.maxGap = st->maxGap;
        s.slow = st->slow;
        QVector<NqAnimSample> &log = nqAnimLog();
        log.push_back(s);
        if (log.size() > 400) log.removeFirst();
    });
    QObject::connect(a, &QVariantAnimation::valueChanged, a, [st]() {
        if (!st->running) return;
        const qint64 now = st->t.elapsed();
        if (st->frames > 0) {
            const int gap = int(now - st->last);
            st->maxGap = qMax(st->maxGap, gap);
            if (gap > 25) ++st->slow;
        }
        st->last = now;
        ++st->frames;
    });
}

// Relatório em texto (para colar numa conversa ou num issue), pior primeiro
// Tempos de abertura (app e páginas), medidos só com o medidor ligado, para
// otimizar com números e não no chute
struct NqTiming {
    QString name;
    int ms = 0;
};

inline QVector<NqTiming> &nqTimingLog()
{
    static QVector<NqTiming> v;
    return v;
}

inline void nqLogTiming(const QString &name, qint64 ms)
{
    if (!nqAnimMeterOn()) return;
    QVector<NqTiming> &v = nqTimingLog();
    v.push_back({name, int(qMin<qint64>(ms, 3600000))});
    if (v.size() > 60) v.remove(0);
}

inline void nqClearMeasurements()
{
    nqAnimLog().clear();
    nqTimingLog().clear();
}

inline QString nqAnimReport()
{
    struct Agg { int n = 0; qint64 ms = 0, frames = 0, gaps = 0, slow = 0; int worstGap = 0; int planned = 0; };
    QMap<QString, Agg> agg;
    for (const NqAnimSample &s : nqAnimLog()) {
        Agg &g = agg[s.name];
        ++g.n;
        g.ms += s.ms;
        g.frames += s.frames;
        g.gaps += qMax(0, s.frames - 1);
        g.slow += s.slow;
        g.worstGap = qMax(g.worstGap, s.maxGap);
        g.planned = s.planned;
    }
    struct Row { QString name; Agg g; double ratio; };
    QVector<Row> rows;
    for (auto it = agg.cbegin(); it != agg.cend(); ++it) {
        const Agg &g = it.value();
        rows.push_back({it.key(), g, g.gaps ? double(g.slow) / double(g.gaps) : 0.0});
    }
    std::sort(rows.begin(), rows.end(), [](const Row &x, const Row &y) {
        if (x.ratio != y.ratio) return x.ratio > y.ratio;
        return x.name < y.name;
    });
    QString out = QStringLiteral("Medidor de fluidez do Nanquim\n");
    out += QStringLiteral("animação | vezes | quadros/s | quadros perdidos | pior intervalo | duração pedida/real\n");
    for (const Row &r : rows) {
        const Agg &g = r.g;
        const double fps = g.ms > 0 ? 1000.0 * double(g.frames) / double(g.ms) : 0.0;
        const int pct = g.gaps ? qRound(100.0 * double(g.slow) / double(g.gaps)) : 0;
        // Concatena em vez de encadear .arg(): um nome com '%' não bagunça as colunas
        out += r.name
            + QStringLiteral(" | %1 | %2 | %3% | %4 ms | %5/%6 ms\n")
                  .arg(g.n).arg(fps, 0, 'f', 0).arg(pct).arg(g.worstGap)
                  .arg(g.planned).arg(g.n ? int(g.ms / g.n) : 0);
    }
    if (rows.isEmpty()) out += QStringLiteral("(nenhuma animação medida ainda)\n");
    if (!nqTimingLog().isEmpty()) {
        out += QStringLiteral("\nTempos de abertura\n");
        for (const NqTiming &t : nqTimingLog()) {
            out += t.name + QStringLiteral(" | %1 ms\n").arg(t.ms);
        }
    }
    return out;
}

#endif
