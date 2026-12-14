/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
// Substituto mínimo do KConfigGroup do KDE, só para compilar os testes sem o Krita.
#pragma once
#include <QString>
#include <QVariant>

struct KConfigGroup {
    template<class T> T readEntry(const char *, const T &d) const { return d; }
    template<class T> void writeEntry(const char *, const T &) {}
    void sync() {}
};
