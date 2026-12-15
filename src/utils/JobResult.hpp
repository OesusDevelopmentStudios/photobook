/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <expected>

#include <QFuture>
#include <QString>

class KJob;

namespace photobook::utils
{

// How a KDE job that deletes itself ends: the reason if it failed. Ask before the job ends.
QFuture<std::expected<void, QString>> resultOf(KJob* job);

}  // namespace photobook::utils
