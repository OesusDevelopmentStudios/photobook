// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import org.kde.ki18n

// The toolbar's ring while downloads run; a click shows what is on its way and offers to stop.
TransferIndicator {
    id: indicator

    property string fileName  // the file on its way
    property int filesDone: 0
    property int filesInRun: 0

    signal stopRequested()

    onClicked: menu.popup(indicator, 0, indicator.height)

    Controls.Menu {
        id: menu

        objectName: "downloadMenu"

        Controls.MenuItem {
            enabled: false
            text: KI18n.i18nc("@info %1 is a file name; %2 of %3 counts the files", "%1, %2 of %3",
                              indicator.fileName, Math.min(indicator.filesDone + 1, indicator.filesInRun),
                              indicator.filesInRun)
        }

        Controls.MenuSeparator {}

        Controls.MenuItem {
            icon.name: "process-stop"
            text: KI18n.i18nc("@action:inmenu", "Stop Downloads")
            onTriggered: indicator.stopRequested()
        }
    }
}
