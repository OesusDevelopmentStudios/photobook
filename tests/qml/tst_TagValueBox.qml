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

        name: "TagValueBox"
        when: windowShown

        Component {
            id: boxComponent

            TagValueBox {
                editor: FakeTagRowsEditor {}
                namespaceName: "category"
                options: ["photo", "artwork"]
                value: ""
                changed: false
                fixedValues: false
                mandatory: false
                keepable: false
            }
        }

        function box(properties: var): TagValueBox {
            return createTemporaryObject(boxComponent, root, properties);
        }

        // For one image: "–", then the values
        function test_showsTheItemsValue() {
            compare(box({value: "artwork"}).currentText, "artwork");
            compare(box({value: ""}).currentText, "–");
        }

        function test_setsTheChosenValue() {
            const valueBox = box({value: "photo"});

            valueBox.activated(2);  // artwork

            compare(valueBox.editor.calls, ["setSingleValue category artwork"]);
        }

        function test_setsNoValue() {
            const valueBox = box({value: "photo"});

            valueBox.activated(0);  // –

            compare(valueBox.editor.calls, ["setSingleValue category"]);
        }

        // For many images: "Keep as is" first, chosen until something else is
        function test_keepsAsIsForManyItems() {
            const valueBox = box({keepable: true, value: "", changed: false});
            compare(valueBox.currentIndex, 0);

            valueBox.activated(1);  // –
            valueBox.activated(0);  // keep as is

            compare(valueBox.editor.calls, ["setSingleValue category", "keepValue category"]);
        }

        function test_showsTheValueManyItemsShare() {
            const valueBox = box({keepable: true, value: "artwork", changed: false});

            compare(valueBox.currentText, "artwork");
            compare(valueBox.font.bold, false);  // not a change
        }

        // The ratings: every item has one, so there is no "–"
        function test_offersNoNoneWhereAValueIsMandatory() {
            const ratings = {namespaceName: "rating", options: ["public", "private"], fixedValues: true, mandatory: true};
            const one = box(Object.assign({value: "private"}, ratings));
            compare(one.model, ["public", "private"]);
            compare(one.currentText, "private");

            one.activated(0);

            compare(one.editor.calls, ["setSingleValue rating public"]);

            const many = box(Object.assign({value: "", keepable: true}, ratings));
            compare(many.model, [many.keepText, "public", "private"]);
            compare(many.currentIndex, 0);

            const upload = box(Object.assign({value: ""}, ratings));
            compare(upload.currentText, "public");  // as the server rates it without one
        }

        // The ratings: only the server's values, nothing typed
        function test_ratingsAreFixed() {
            verify(!box({fixedValues: true}).editable);
            verify(box({fixedValues: false}).editable);
        }
    }
}
