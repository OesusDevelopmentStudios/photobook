// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// Floats over the media while the item shown has variants; a click opens them all above it. The menu stays open while
// going from one to the other.
Controls.AbstractButton {
    id: button

    required property Variants variants
    property bool canChoose: true  // another one may be shown now
    property real maximumMenuWidth: Kirigami.Units.gridUnit * 30
    readonly property alias menuOpen: menu.visible

    readonly property bool hasVariants: variants.count > 0

    implicitWidth: Kirigami.Units.iconSizes.smallMedium + Kirigami.Units.largeSpacing * 2
    implicitHeight: Kirigami.Units.iconSizes.smallMedium + Kirigami.Units.smallSpacing
    text: KI18n.i18nc("@action:button Other versions of the same photo or video", "Variants")
    onClicked: menu.visible ? menu.close() : menu.open()

    // The menu lies outside the page's items: it does not go with them.
    onVisibleChanged: {
        if (!visible) {
            menu.close();
        }
    }

    Controls.ToolTip.text: text
    Controls.ToolTip.visible: hovered && !menu.visible
    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay

    background: Rectangle {
        radius: height / 2
        color: Qt.alpha(Kirigami.Theme.backgroundColor, button.hovered || menu.visible ? 0.95 : 0.7)
        border.color: button.visualFocus ? Kirigami.Theme.focusColor
                                         : Qt.alpha(Kirigami.Theme.textColor, 0.2)
    }

    contentItem: Item {
        Kirigami.Icon {
            anchors.centerIn: parent
            width: Kirigami.Units.iconSizes.smallMedium
            height: width
            source: "view-more-horizontal-symbolic"
        }
    }

    Controls.Popup {
        id: menu

        objectName: "variantsMenu"
        x: (button.width - width) / 2
        y: -height - Kirigami.Units.smallSpacing
        margins: Kirigami.Units.smallSpacing  // stays inside the window
        padding: Kirigami.Units.smallSpacing
        width: Math.min(implicitWidth, button.maximumMenuWidth)
        focus: true  // for Escape
        closePolicy: Controls.Popup.CloseOnEscape | Controls.Popup.CloseOnPressOutsideParent
        onOpened: strip.showCurrent()

        background: Rectangle {
            radius: Kirigami.Units.cornerRadius
            color: Qt.alpha(Kirigami.Theme.backgroundColor, 0.95)
            border.color: Qt.alpha(Kirigami.Theme.textColor, 0.2)
        }

        contentItem: Flickable {
            id: strip

            function showCurrent() {
                const current = miniatures.itemAt(button.variants.currentRow);
                if (current) {
                    contentX = Math.max(0, Math.min(current.x + (current.width - width) / 2, contentWidth - width));
                }
            }

            objectName: "variantsStrip"
            implicitWidth: row.implicitWidth
            implicitHeight: row.implicitHeight + (contentWidth > width ? scrollBar.implicitHeight : 0)
            contentWidth: row.implicitWidth
            contentHeight: height
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Controls.ScrollBar.horizontal: Controls.ScrollBar {
                id: scrollBar
            }

            // Sideways with an ordinary wheel too
            WheelHandler {
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                onWheel: event => {
                    const turned = event.angleDelta.x !== 0 ? event.angleDelta.x : event.angleDelta.y;
                    strip.contentX = Math.max(0, Math.min(strip.contentX - turned,
                                                          strip.contentWidth - strip.width));
                }
            }

            RowLayout {
                id: row

                spacing: Kirigami.Units.smallSpacing

                Repeater {
                    id: miniatures

                    model: button.variants

                    ColumnLayout {
                        id: variant

                        required property int index
                        required property string fileName
                        required property url thumbnailUrl
                        required property bool isVideo
                        required property string durationText
                        readonly property bool current: index === button.variants.currentRow
                        readonly property bool first: index === 0

                        spacing: 0

                        Controls.AbstractButton {
                            id: miniature

                            objectName: "variant_" + variant.index
                            implicitWidth: Kirigami.Units.gridUnit * 6
                            implicitHeight: implicitWidth
                            padding: Kirigami.Units.smallSpacing
                            enabled: button.canChoose || variant.current
                            opacity: enabled ? 1 : 0.5
                            text: variant.fileName
                            onClicked: button.variants.choose(variant.index)

                            Controls.ToolTip.text: text
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay

                            background: Rectangle {
                                radius: Kirigami.Units.cornerRadius
                                color: miniature.hovered ? Qt.alpha(Kirigami.Theme.hoverColor, 0.3) : "transparent"
                                border.width: variant.current ? 2 : 1
                                border.color: variant.current ? Kirigami.Theme.highlightColor
                                              : miniature.hovered || miniature.visualFocus ? Kirigami.Theme.hoverColor
                                                                                           : "transparent"
                            }

                            contentItem: Image {
                                source: variant.thumbnailUrl
                                sourceSize: Qt.size(width, height)
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true

                                ThumbnailBadge {
                                    objectName: "videoBadge"
                                    anchors.top: parent.top
                                    anchors.right: parent.right
                                    anchors.margins: Kirigami.Units.smallSpacing
                                    visible: variant.isVideo
                                    iconName: "media-playback-start"
                                    text: variant.durationText
                                    Accessible.name: KI18n.i18nc("@info:tooltip %1 is a duration such as 3:42", "Video, %1", text)
                                }
                            }
                        }

                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 0

                            IconButton {
                                objectName: "putFirst_" + variant.index
                                enabled: variant.first || !button.variants.changing
                                icon.name: variant.first ? "favorite-favorited" : "favorite"
                                text: variant.first
                                      ? KI18n.i18nc("@info:tooltip This variant stands for the others", "Shown in the library")
                                      : KI18n.i18nc("@action:button Let this variant stand for the others",
                                                    "Show in the Library")
                                onClicked: button.variants.putFirst(variant.index)  // nothing for the first one
                            }

                            IconButton {
                                objectName: "unlink_" + variant.index
                                enabled: !button.variants.changing
                                icon.name: "remove-link"
                                text: KI18n.i18nc("@action:button Make it a photo or video of its own", "Unlink")
                                onClicked: button.variants.unlink(variant.index)
                            }
                        }
                    }
                }
            }
        }
    }
}
