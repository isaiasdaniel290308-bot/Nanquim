/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// Escolha de quantos núcleos usar (NanquimCores.h). Sai com 1 se algo falhar.

#include <cstdio>
#include "NanquimCores.h"

using namespace NanquimCores;

static int falhas = 0;
static void check(bool ok, const char *o_que)
{
    std::printf("   %s  %s\n", ok ? "ok    " : "FALHOU", o_que);
    if (!ok) ++falhas;
}

static Trial medida(int cores, QVector<double> ms)
{
    Trial t;
    t.cores = cores;
    t.ms = ms;
    return t;
}

int main()
{
    check(candidates(8) == QVector<int>({8, 6, 4}), "8 nucleos: mede 8, 6 e 4");
    check(candidates(4) == QVector<int>({4, 3, 2}), "4 nucleos: mede 4, 3 e 2");
    check(candidates(2) == QVector<int>({2}), "2 nucleos: nao ha o que comparar");
    check(median({3, 90, 1}) == 3.0, "um engasgo no meio nao muda a medida");
    check(best({medida(8, {84, 86, 85}), medida(6, {70, 71, 72}), medida(4, {61, 60, 62})}, 8) == 4, "o mais rapido ganha");
    check(best({medida(8, {60, 61, 62}), medida(6, {59, 58, 60}), medida(4, {58, 59, 60})}, 8) == 8, "diferenca pequena: fica com todos");
    check(best({medida(8, {60, 61, 62}), medida(4, {90, 91, 92})}, 8) == 8, "menos nucleos mais lento: fica com todos");
    check(best({medida(8, {60}), medida(6, {}), medida(4, {})}, 8) == 8, "medida que faltou nao ganha");
    return falhas ? 1 : 0;
}
