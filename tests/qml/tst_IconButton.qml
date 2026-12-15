// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook

Item {
    id: root

    width: 200
    height: 100

    TestCase {
        name: "IconButton"
        when: windowShown

        Component {
            id: buttonComponent

            IconButton {
                hoverEnabled: true  // off on the offscreen platform
                icon.name: "go-next"
                text: "Next"
            }
        }

        Component {
            id: explainedComponent

            IconButton {
                icon.name: "view-fullscreen"
                text: "Full Screen"
                Controls.ToolTip.text: text + " (F11)"
            }
        }

        // Without a label, the tooltip says what it does.
        function test_tellsItsTextOnHover() {
            const button = createTemporaryObject(buttonComponent, root);
            const labelled = createTemporaryObject(buttonComponent, root, {display: Controls.AbstractButton.TextBesideIcon});
            verify(button.implicitWidth < labelled.implicitWidth);
            labelled.visible = false;
            verify(!button.Controls.ToolTip.visible);
            compare(button.Controls.ToolTip.delay, Kirigami.Units.toolTipDelay);

            mouseMove(button, button.width / 2, button.height / 2);

            tryVerify(() => button.Controls.ToolTip.visible);
            compare(button.Controls.ToolTip.text, "Next");
            button.text = "Last";
            compare(button.Controls.ToolTip.text, "Last");
            mouseMove(root, root.width - 1, root.height - 1);
            tryVerify(() => !button.Controls.ToolTip.visible);
        }

        function test_aButtonMaySayMore() {
            compare(createTemporaryObject(explainedComponent, root).Controls.ToolTip.text, "Full Screen (F11)");
        }
    }
}
