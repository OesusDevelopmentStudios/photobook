// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// Before an action that would lose an editor's unsaved changes (an item's tags, an album, or bulk changes): Save, or
// Apply for bulk changes, then the action; Discard, then the action; or Cancel. The action never waits for a later
// save after a refused one.
Kirigami.PromptDialog {
    id: dialog

    property var editor: null
    property var action: null

    readonly property bool bulk: editor instanceof BulkEditor
    readonly property bool forAlbums: editor instanceof BulkAlbumEditor
    readonly property bool forAlbum: editor instanceof AlbumEditor
    // With no item selected, bulk changes have nothing to apply to; with too many, the server would refuse them.
    readonly property int selectedCount: bulk ? editor.itemCount : 0
    readonly property bool canApply: selectedCount > 0 && selectedCount <= editor.maximumItemCount

    function settle(changedEditor, afterwards) {
        if (!changedEditor.hasChanges) {
            afterwards();
            return;
        }

        editor = changedEditor;
        action = afterwards;
        open();
    }

    function forget() {
        action = null;
        editor = null;
    }

    function runAction() {
        const afterwards = action;
        forget();
        afterwards?.();
    }

    // Refused at once, e.g. a typed tag that is not valid: otherwise the next save, long after, would run the action.
    function forgetUnlessUnderway() {
        if (editor !== null && !editor.busy) {
            forget();
        }
    }

    title: forAlbums ? KI18n.i18nc("@title:window", "Changes Not Applied")
                : bulk ? KI18n.i18nc("@title:window", "Tag Changes Not Applied")
                : forAlbum ? KI18n.i18nc("@title:window", "Unsaved Changes")
                           : KI18n.i18nc("@title:window", "Unsaved Tags")
    subtitle: {
        if (!bulk) {
            return forAlbum ? KI18n.i18nc("@info", "Save the changes to this album?")
                            : KI18n.i18nc("@info", "Save the changes to this item's tags?");
        }

        if (forAlbums) {
            return canApply
                ? KI18n.i18ncp("@info", "Apply the changes to the selected album?",
                               "Apply the changes to the %1 selected albums?", selectedCount)
                : selectedCount === 0
                ? KI18n.i18nc("@info", "No album is selected to apply the changes to.")
                : KI18n.i18nc("@info %1 is how many are selected, %2 the most",
                              "%1 albums are selected, but at most %2 can be changed at once.",
                              selectedCount, editor.maximumItemCount);
        }

        if (canApply) {
            return KI18n.i18ncp("@info", "Apply the tag changes to the selected item?",
                                "Apply the tag changes to the %1 selected items?", selectedCount);
        }

        return selectedCount === 0
            ? KI18n.i18nc("@info", "No item is selected to apply the tag changes to.")
            : KI18n.i18nc("@info %1 is how many are selected, %2 the most",
                          "%1 items are selected, but tags can be changed for at most %2 at once.",
                          selectedCount, editor.maximumItemCount);
    }
    standardButtons: {
        const keep = bulk ? (canApply ? Kirigami.Dialog.Apply : Kirigami.Dialog.NoButton) : Kirigami.Dialog.Save;
        return keep | Kirigami.Dialog.Discard | Kirigami.Dialog.Cancel;
    }

    onAccepted: {
        editor.save();  // the action follows once saved
        forgetUnlessUnderway();
    }
    onApplied: {
        editor.apply();  // the action follows once applied
        close();
        forgetUnlessUnderway();
    }
    onDiscarded: {
        if (bulk) {
            editor.clear();
        } else {
            editor.cancel();
        }
        close();
        runAction();
    }
    onRejected: forget()

    Connections {
        target: dialog.editor
        ignoreUnknownSignals: true  // the bulk editors apply; the others save

        function onSaved() {
            dialog.runAction();
        }

        function onApplied() {
            dialog.runAction();
        }

        function onErrorMessageChanged() {
            if (dialog.editor.errorMessage.length > 0) {
                dialog.forget();
            }
        }
    }
}
