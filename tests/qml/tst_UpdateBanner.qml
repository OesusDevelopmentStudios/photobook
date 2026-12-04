// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The app is 0.3.0. Releases are announced as if an earlier check had found them, so nothing goes to the network.
Item {
    id: root

    width: 700
    height: 200

    TestCase {
        name: "UpdateBanner"
        when: windowShown

        Component {
            id: bannerComponent

            UpdateBanner {
                width: root.width
                updateCheck: TestServices.updateCheck
            }
        }

        // No notice from an earlier test: turned off, the check drops it.
        function init() {
            TestServices.updateCheck.enabled = false;
            TestServices.updateCheck.enabled = true;
        }

        function action(banner: UpdateBanner, text: string): Kirigami.Action {
            return banner.actions.find(action => action.text === text) ?? null;
        }

        function test_showsANewerRelease() {
            const banner = createTemporaryObject(bannerComponent, root);
            verify(!banner.visible);

            TestServices.announceRelease("0.3.1");

            tryVerify(() => banner.visible);
            compare(banner.text, "Photobook 0.3.1 is available.");
            compare(banner.position, Kirigami.InlineMessage.Position.Header);
            // Release Page is not triggered here: it would open the test machine's browser.
            verify(action(banner, "Release Page") !== null);
            compare(TestServices.updateCheck.releaseUrl,
                    "https://github.com/example/photobook/releases/tag/v0.3.1");
        }

        function test_aDismissedVersionStaysAway() {
            const banner = createTemporaryObject(bannerComponent, root);
            TestServices.announceRelease("0.3.2");
            tryVerify(() => banner.visible);

            action(banner, "Dismiss").trigger();

            verify(!banner.visible);
            TestServices.announceRelease("0.3.2");
            wait(50);
            verify(!banner.visible);
            TestServices.announceRelease("0.3.3");  // a newer one still comes
            tryVerify(() => banner.visible);
            compare(banner.text, "Photobook 0.3.3 is available.");
        }

        function test_anOlderReleaseShowsNothing() {
            const banner = createTemporaryObject(bannerComponent, root);

            TestServices.announceRelease("0.2.0");

            wait(50);
            verify(!banner.visible);
        }

        function test_turningTheCheckOffHidesIt() {
            const banner = createTemporaryObject(bannerComponent, root);
            TestServices.announceRelease("0.3.4");
            tryVerify(() => banner.visible);

            TestServices.updateCheck.enabled = false;

            verify(!banner.visible);
        }
    }
}
