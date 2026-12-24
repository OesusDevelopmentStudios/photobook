/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QString>

namespace photobook::viewer
{

// The camera for people: its maker once, though many files repeat it in the model ("Canon", "Canon EOS 6D").
QString cameraText(const QString& make, const QString& model);

// Phones write their firmware where editors write their name; beside a camera, it says nothing.
bool isFirmware(const QString& software);

}  // namespace photobook::viewer
