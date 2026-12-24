// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQml.Models
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import org.kde.purpose as Purpose

// Hands one file to one of KDE's share targets, then destroys itself. It opens only when the target has questions, e.g.
// which device, or takes a while; closed while sending, it goes on sending.
Kirigami.Dialog {
    id: dialog

    required property string target  // the name of its plugin
    required property url file
    required property string mimeType

    readonly property bool sending: jobView.state === Purpose.PurposeJobController.Running

    signal uploaded(url link)  // where the target says it is now
    signal failed(string message)

    title: KI18n.i18nc("@title:window", "Share")
    preferredWidth: Kirigami.Units.gridUnit * 22
    // Its questions come with their own buttons.
    standardButtons: sending ? Controls.Dialog.Close : Controls.Dialog.NoButton

    onClosed: {
        if (!sending) {
            destroy();
        }
    }

    Component.onCompleted: Qt.callLater(start)  // an object still being made cannot be destroyed

    function start() {
        for (let index = 0; index < targets.count; ++index) {
            if ((targets.objectAt(index) as TargetName).pluginId === target) {
                jobView.index = index;
                jobView.start();
                return;
            }
        }
        // It was there when the menu was made, e.g. a device's program quit since.
        finish(() => failed(KI18n.i18nc("@info", "It is no longer available.")));
    }

    function finish(report) {
        report();
        if (visible) {
            close();
        } else {
            destroy();
        }
    }

    component TargetName: QtObject {
        required property string pluginId
    }

    Instantiator {
        id: targets

        model: Purpose.PurposeAlternativesModel {
            id: targetModel

            pluginType: "Export"
            readonly property var sharedFile: ({urls: [dialog.file.toString()], mimeType: dialog.mimeType})
            inputData: sharedFile
        }
        delegate: TargetName {}
    }

    Timer {
        interval: 500
        running: dialog.sending
        onTriggered: dialog.open()
    }

    Purpose.JobView {
        id: jobView

        objectName: "jobView"
        // Its pages fill whatever they get; its own height is 0 while sending.
        implicitHeight: Kirigami.Units.gridUnit * 14
        model: targetModel

        // Not jobState: it is new in KDE Frameworks 6.27.
        onStateChanged: {
            switch (state) { // qmllint disable deprecated
            case Purpose.PurposeJobController.Configuring:
                dialog.open();
                break;
            case Purpose.PurposeJobController.Finished:
                dialog.finish(() => {
                    const link = job.output["url"];
                    if (link) {
                        dialog.uploaded(link);
                    }
                });
                break;
            case Purpose.PurposeJobController.Error:
                dialog.finish(() => dialog.failed(job.errorString));
                break;
            case Purpose.PurposeJobController.Cancelled:
                dialog.finish(() => {});
                break;
            }
        }
    }
}
