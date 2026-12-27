/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NANQUIM_CORES_H
#define NANQUIM_CORES_H

#include <QVector>
#include <algorithm>

/**
 * Quantos núcleos do processador o Krita deve usar.
 *
 * O padrão são todos. Em tablet, metade costuma ser de núcleos econômicos, bem mais lentos: o quadro só
 * fica pronto quando o último núcleo acaba, então usar menos pode sair mais rápido. Depende do aparelho
 * e da página, por isso o app mede (NanquimCores.inc.h) e aqui fica só a conta.
 */
namespace NanquimCores
{

struct Trial {
    int cores = 0;
    QVector<double> ms;
};

// Com quantos núcleos medir: todos, três quartos e metade
inline QVector<int> candidates(int all)
{
    QVector<int> out;
    for (int n : {all, (all * 3 + 2) / 4, (all + 1) / 2}) {
        if (n >= 2 && !out.contains(n)) out.push_back(n);
    }
    return out;
}

inline double median(QVector<double> v)
{
    if (v.isEmpty()) return 0.0;
    std::sort(v.begin(), v.end());
    const int n = v.size();
    return n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) * 0.5;
}

// Todos os núcleos continuam sendo a escolha, a não ser que menos ganhe por uma folga que não seja acaso
inline int best(const QVector<Trial> &trials, int all)
{
    int pick = all;
    double limit = 0.0;
    for (const Trial &t : trials) {
        if (t.cores == all) limit = median(t.ms) * 0.94;
    }
    for (const Trial &t : trials) {
        const double m = median(t.ms);
        if (t.cores != all && m > 0.0 && m < limit) {
            limit = m;
            pick = t.cores;
        }
    }
    return pick;
}

} // namespace NanquimCores

#endif // NANQUIM_CORES_H
