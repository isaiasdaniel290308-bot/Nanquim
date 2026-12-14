/*
 *  SPDX-FileCopyrightText: 2026 Nanquim
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
// Substituto mínimo do KSharedConfig do KDE, só para compilar os testes sem o Krita.
#pragma once
#include "kconfiggroup.h"
#include <memory>

struct KSharedConfig {
    KConfigGroup group(const QString &) { return {}; }
    static std::shared_ptr<KSharedConfig> openConfig() { return std::make_shared<KSharedConfig>(); }
};
