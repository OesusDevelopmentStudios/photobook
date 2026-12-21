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
    height: 100

    TestCase {
        id: testCase

        name: "TagChip"
        when: windowShown

        Component {
            id: chipComponent

            TagChip {
                editor: FakeTagRowsEditor {}
            }
        }

        function chipFor(change: int): TagChip {
            const tag = {tag: "general:beach", name: "beach", owner: "", change: change};
            return createTemporaryObject(chipComponent, root, {modelData: tag});
        }

        function chipWith(tag: var): TagChip {
            return createTemporaryObject(chipComponent, root, {modelData: tag});
        }

        function clickRemove(chip: TagChip) {
            const button = chip.indicator;
            verify(button.visible, "the chip has its ✕");
            mouseClick(button);
        }

        // A property named "removed" would hide Chip.removed(), and ✕ would do nothing.
        function test_removesAKeptTag() {
            const chip = chipFor(TagRowsEditor.Change.Kept);

            clickRemove(chip);

            compare(chip.editor.calls, ["removeTag general:beach"]);
        }

        function test_hasNoRemoveButtonForATagThatWouldComeBack() {
            const tag = {tag: "copyright:sample_studio", name: "sample_studio", owner: "", removable: false,
                         change: TagRowsEditor.Change.Kept};

            verify(!chipWith(tag).indicator.visible);
        }

        function test_dropsAnAddedTag() {
            const chip = chipFor(TagRowsEditor.Change.Added);
            verify(chip.isAdded);

            clickRemove(chip);

            compare(chip.editor.calls, ["removeTag general:beach"]);
        }

        function test_showsTheOwnerDimmedAfterTheName() {
            const chip = chipWith({tag: "character:hero@sample_studio", name: "hero", owner: "sample_studio",
                                   change: TagRowsEditor.Change.Kept});

            const parts = chip.labelItem.text.match(/^hero <font color="(#[0-9a-f]+)">\(sample_studio\)<\/font>$/);
            verify(parts !== null, chip.labelItem.text);
            compare(chip.labelItem.textFormat, Text.StyledText);
            verify(!Qt.colorEqual(parts[1], chip.labelItem.color), "the owner is dimmed, the name is not");
            compare(chip.Accessible.name, "hero, owned by sample_studio");
        }

        function test_showsANameWithoutOwnerAsItIs() {
            const plain = chipFor(TagRowsEditor.Change.Kept);

            compare(plain.labelItem.text, "beach");
            compare(plain.Accessible.name, "beach");
        }

        // Styled text would read them as markup.
        function test_escapesTheCharactersOfMarkup() {
            const chip = chipWith({tag: "general:q&a<b>", name: "q&a<b>", owner: "a&b",
                                   change: TagRowsEditor.Change.Kept});

            verify(chip.labelItem.text.startsWith("q&amp;a&lt;b&gt; <font"));
            verify(chip.labelItem.text.endsWith(">(a&amp;b)</font>"));
        }

        function test_restoresARemovedTagWhenClicked() {
            const chip = chipFor(TagRowsEditor.Change.Removed);
            verify(!chip.indicator.visible, "no ✕ on a removed tag");
            compare(chip.Controls.ToolTip.text, "Restore this tag");

            mouseClick(chip);

            compare(chip.editor.calls, ["restoreTag general:beach"]);
        }

        function test_marksAnAutomaticTag() {
            const chip = chipWith({tag: "general:beach", name: "beach", owner: "", change: TagRowsEditor.Change.Kept,
                                   automatic: true});

            compare(chip.icon.name, "tools-wizard");
            verify(Qt.colorEqual(chip.icon.color, chip.Kirigami.Theme.disabledTextColor));
            mouseMove(chip, chip.width / 2, chip.height / 2);
            tryVerify(() => chip.Controls.ToolTip.toolTip.visible);
            compare(chip.Controls.ToolTip.text, "Automatic");
        }

        function test_namesTheOwnerAndTheMarkInTheToolTip() {
            const chip = chipWith({tag: "general:hero@sample_studio", name: "hero", owner: "sample_studio",
                                   change: TagRowsEditor.Change.Kept, automatic: true});

            compare(chip.Controls.ToolTip.text, "hero, owned by sample_studio\nAutomatic");
        }

        function test_aTagOfAHumanOrBeingAddedHasNoMark() {
            compare(chipFor(TagRowsEditor.Change.Kept).icon.name, "");
            const added = chipWith({tag: "general:beach", name: "beach", owner: "", change: TagRowsEditor.Change.Added,
                                    automatic: true});
            compare(added.icon.name, "list-add");
        }
    }
}
