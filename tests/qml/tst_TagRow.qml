// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

Item {
    id: root

    width: 400
    height: 300

    TestCase {
        name: "TagRow"
        when: windowShown

        Component {
            id: rowComponent

            TagRow {
                editor: FakeTagRowsEditor {}
                width: 400
                namespaceName: "general"
                dropdown: false
                fixedValues: false
                mandatory: false
                keepable: false
                noneText: ""
                options: []
                value: ""
                changed: false
                tags: []
            }
        }

        Component {
            id: newAlbumSpyComponent

            SignalSpy {
                signalName: "newAlbumRequested"
            }
        }

        function shownRow(properties: var): TagRow {
            const row = createTemporaryObject(rowComponent, root, properties);
            waitForRendering(row);
            return row;
        }

        // The row's parts of a type that show, in their order
        function parts(item: Item, type: var): var {
            let found = [];
            for (const child of item.children) {
                if (child.visible) {
                    found = found.concat(child instanceof type ? [child] : parts(child, type));
                }
            }

            return found;
        }

        function positionOf(row: TagRow, part: Item): point {
            return part.mapToItem(row, 0, 0);
        }

        function nameOf(row: TagRow): Controls.Label {
            return parts(row, Controls.Label).find(label => label.text === row.namespaceName + ":");
        }

        function beachTag(): var {
            return {tag: "general:beach", name: "beach", owner: "", change: TagRowsEditor.Change.Kept};
        }

        function test_showsTheTagsAndAFieldToAddOne() {
            const row = shownRow({tags: [beachTag()]});

            compare(parts(row, TagChip).length, 1);
            compare(parts(row, TagNameField).length, 1);
            compare(parts(row, TagValueBox).length, 0);
        }

        // Only in the album row, and only where the page offers it; with what is typed
        function test_offersANewAlbumBesideTheAlbumField() {
            const general = shownRow({offersNewAlbum: true});
            const plain = shownRow({namespaceName: "album"});
            const album = shownRow({namespaceName: "album", offersNewAlbum: true});
            const requests = createTemporaryObject(newAlbumSpyComponent, root, {target: album});
            const field = findChild(album, "tagField_album");
            const button = findChild(album, "newAlbum_album");

            verify(!findChild(general, "newAlbum_general").visible);
            verify(!findChild(plain, "newAlbum_album").visible);
            verify(button.visible);
            verify(positionOf(album, button).x > positionOf(album, field).x + field.width - 1, "at the field's end");
            field.text = "Garden Party";
            mouseClick(button);

            compare(requests.count, 1);
            compare(requests.signalArguments[0][0], "Garden Party");
        }

        function test_showsADropdownInstead() {
            const row = shownRow({namespaceName: "category", dropdown: true, options: ["photo"], value: "photo",
                                  tags: [beachTag()]});

            compare(parts(row, TagValueBox).length, 1);
            compare(parts(row, TagChip).length, 0);
            compare(parts(row, TagNameField).length, 0);
        }

        function test_hasItsNameAboveTheRest() {
            const row = shownRow();
            const name = nameOf(row);
            const field = parts(row, TagNameField)[0];

            compare(positionOf(row, name).x, 0);
            compare(positionOf(row, field).x, 0);
            verify(positionOf(row, field).y >= name.height);
            compare(field.width, row.width);
        }

        function test_hasItsNameBesideTheFirstLine_data() {
            return [
                {tag: "dropdown", properties: {dropdown: true, options: ["photo"], value: "photo"}, type: TagValueBox},
                {tag: "tags", properties: {tags: [beachTag()]}, type: TagChip},
                {tag: "only the field", properties: {}, type: TagNameField},
            ];
        }

        function test_hasItsNameBesideTheFirstLine(data) {
            const row = shownRow(Object.assign({nameBeside: true}, data.properties));
            const name = nameOf(row);
            const first = parts(row, data.type)[0];

            compare(name.width, Kirigami.Units.gridUnit * 7);  // so the rows' contents line up
            verify(positionOf(row, first).x > name.width);
            compare(positionOf(row, name).y, 0);
            compare(name.height, Math.max(name.implicitHeight, first.height));
        }
    }
}
