// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

Item {
    id: root

    width: 700
    height: 200

    TestCase {
        name: "ServerUpdateBanner"
        when: windowShown

        Component {
            id: bannerComponent

            ServerUpdateBanner {
                width: root.width
                notice: TestServices.serverUpdateNotice
            }
        }

        function init() {
            TestServices.announceServerRelease("", true);  // no notice from an earlier test
        }

        function action(banner: ServerUpdateBanner, text: string): Kirigami.Action {
            return banner.actions.find(action => action.text === text) ?? null;
        }

        function test_showsTheServersUpdate() {
            const banner = createTemporaryObject(bannerComponent, root);
            verify(!banner.visible);

            TestServices.announceServerRelease("0.3.1", true);

            tryVerify(() => banner.visible);
            compare(banner.text, "photobook-db 0.3.1 is available for the server.");
            compare(banner.type, Kirigami.MessageType.Information);
            // Not triggered: it would open the test machine's browser.
            verify(action(banner, "Server Management") !== null);
            compare(TestServices.serverUpdateNotice.pageUrl, "https://photos.example.org/admin/settings?section=updates");
        }

        function test_warnsOfANewLine() {
            const banner = createTemporaryObject(bannerComponent, root);

            TestServices.announceServerRelease("0.4.0", false);

            tryVerify(() => banner.visible);
            compare(banner.type, Kirigami.MessageType.Warning);
            verify(banner.text.includes("It starts a new line: once the server has it, this Photobook needs updating too"),
                   banner.text);
        }

        function test_aDismissedVersionStaysAway() {
            const banner = createTemporaryObject(bannerComponent, root);
            TestServices.announceServerRelease("0.3.2", true);
            tryVerify(() => banner.visible);

            action(banner, "Dismiss").trigger();

            verify(!banner.visible);
            TestServices.announceServerRelease("0.3.2", true);
            wait(50);
            verify(!banner.visible);
            TestServices.announceServerRelease("0.3.3", true);
            tryVerify(() => banner.visible);
        }

        function test_goesOnceTheServerIsUpdated() {
            const banner = createTemporaryObject(bannerComponent, root);
            TestServices.announceServerRelease("0.3.4", true);
            tryVerify(() => banner.visible);

            TestServices.announceServerRelease("", true);

            verify(!banner.visible);
        }
    }
}
