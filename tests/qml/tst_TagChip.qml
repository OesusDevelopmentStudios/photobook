// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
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
            const filter = chipWith({tag: "rating:private", name: "rating:private", change: TagRowsEditor.Change.Kept});

            compare(plain.labelItem.text, "beach");
            compare(plain.Accessible.name, "beach");
            compare(filter.labelItem.text, "rating:private");  // hidden filters give no owner
        }

        // Styled text would read them as markup.
        function test_escapesTheCharactersOfMarkup() {
            const chip = chipWith({tag: "general:q&a<b>", name: "q&a<b>", owner: "a&b",
                                   change: TagRowsEditor.Change.Kept});

            verify(chip.labelItem.text.startsWith("q&amp;a&lt;b&gt; <font"));
            verify(chip.labelItem.text.endsWith(">(a&amp;b)</font>"));
        }

        function test_keepsARemovedTagWhenClicked() {
            const chip = chipFor(TagRowsEditor.Change.Removed);
            verify(!chip.indicator.visible, "no ✕ on a removed tag");

            mouseClick(chip);

            compare(chip.editor.calls, ["restoreTag general:beach"]);
        }
    }
}
