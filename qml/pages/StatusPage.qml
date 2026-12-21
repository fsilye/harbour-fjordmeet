// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import "../js/status.js" as Status

// The user's status and status message (0.12.4, mockup J): the same as in
// Talk on the web (Nextcloud's user_status). Saved when accepted.
Dialog {
    id: dialog

    allowedOrientations: Orientation.All

    property string chosen: myAccount.status === "busy" || myAccount.status === "offline" || myAccount.status === ""
                            ? "online" : myAccount.status
    property string icon: myAccount.icon
    property string predefinedId: myAccount.messageId
    readonly property var kinds: ["never", "30m", "1h", "4h", "day", "week"]
    property string kind: {
        var at = myAccount.clearAt
        if (!at || isNaN(at.getTime()))
            return "never"
        return at.toDateString() === new Date().toDateString() ? "day" : "week"
    }
    // What the server has now, to see what was changed
    readonly property string startIcon: myAccount.icon
    readonly property string startMessage: myAccount.message
    property string startKind
    Component.onCompleted: startKind = kind
    // A ready-made message was chosen (its text and time may still be edited)
    property bool messageTouched: false

    function choosePredefined(p) {
        icon = p.icon
        messageField.text = p.message
        predefinedId = p.id
        kind = p.clearKind
        messageTouched = true
    }

    // The keyboard may still hold the last word (predictive text): put it
    // into the field before it is read
    onAcceptPendingChanged: if (acceptPending) Qt.inputMethod.commit()

    onAccepted: {
        Qt.inputMethod.commit()
        // Always: so it is the user's own choice on the server, not the
        // automatic one (before 0.12.5 an unchanged choice was not sent)
        myAccount.setStatus(chosen)
        if (!twemoji.installed)
            icon = iconField.text.trim()
        var text = messageField.text.trim()
        if (!messageTouched && text === startMessage && icon === startIcon && kind === startKind)
            return
        if (text === "") {
            if (myAccount.message !== "" || myAccount.icon !== "")
                myAccount.clearMessage()
            return
        }
        var predefined = null
        for (var i = 0; i < myAccount.predefined.length; i++)
            if (myAccount.predefined[i].id === predefinedId)
                predefined = myAccount.predefined[i]
        if (predefined && predefined.message === text && predefined.icon === icon)
            myAccount.setPredefined(predefinedId, kind)
        else
            myAccount.setMessage(icon, text, kind)
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width

            DialogHeader {
                //: Status page: accept button
                acceptText: qsTr("Save")
                //: Status page title
                title: qsTr("Status")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                //: Status page: below the title
                text: qsTr("Shown to others in Talk, as on the web.")
            }

            Item { width: 1; height: Theme.paddingMedium }

            Repeater {
                model: [
                    { status: "online", note: "" },
                    { status: "away", note: "" },
                    //: Status page: below "Do not disturb"
                    { status: "dnd", note: qsTr("Notifications without sound or banner, also on the phone. The same as Do not disturb in Settings.") },
                    //: Status page: below "Invisible"
                    { status: "invisible", note: qsTr("Looks offline to others") }
                ]
                BackgroundItem {
                    width: column.width
                    height: Math.max(Theme.itemSizeSmall, optionColumn.height + 2 * Theme.paddingMedium)
                    highlighted: down || dialog.chosen === modelData.status
                    onClicked: dialog.chosen = modelData.status

                    StatusDot {
                        id: optionDot
                        x: Theme.horizontalPageMargin
                        y: optionColumn.y + (optionName.height - height) / 2
                        size: Theme.paddingLarge
                        status: modelData.status
                        ringColor: "transparent"
                    }
                    Column {
                        id: optionColumn
                        anchors { left: optionDot.right; leftMargin: Theme.paddingLarge; right: parent.right; rightMargin: Theme.horizontalPageMargin; verticalCenter: parent.verticalCenter }
                        Label {
                            id: optionName
                            width: parent.width
                            text: Status.name(modelData.status)
                            color: dialog.chosen === modelData.status ? Theme.highlightColor : Theme.primaryColor
                        }
                        Label {
                            visible: modelData.note !== ""
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: modelData.note
                            font.pixelSize: Theme.fontSizeExtraSmall
                            color: Theme.secondaryColor
                        }
                    }
                }
            }

            SectionHeader {
                //: Status page section
                text: qsTr("Status message")
            }

            Item {
                width: parent.width
                height: messageField.height

                // The emoji: the picker when emoji are on, else typed
                BackgroundItem {
                    id: emojiButton
                    visible: twemoji.installed
                    x: Theme.horizontalPageMargin - Theme.paddingMedium
                    width: Theme.itemSizeSmall
                    height: Theme.itemSizeSmall
                    onClicked: {
                        var picker = pageStack.push(Qt.resolvedUrl("EmojiPicker.qml"))
                        picker.chosen.connect(function(glyph) {
                            dialog.icon = glyph
                            dialog.messageTouched = true
                        })
                    }
                    EmojiCell {
                        anchors.centerIn: parent
                        size: Theme.iconSizeMedium * 0.8
                        glyph: dialog.icon !== "" ? dialog.icon : "😶"
                        opacity: dialog.icon !== "" ? 1 : 0.4
                    }
                }
                TextField {
                    id: iconField
                    visible: !twemoji.installed
                    width: Theme.itemSizeMedium + Theme.horizontalPageMargin
                    text: dialog.icon
                    //: Status page: the field for the status message's emoji
                    label: qsTr("Emoji")
                    placeholderText: "😶"
                }
                TextField {
                    id: messageField
                    anchors { left: emojiButton.visible ? emojiButton.right : iconField.right; right: clearButton.left }
                    text: myAccount.message
                    //: Status page: placeholder of the status message
                    placeholderText: qsTr("What is your status?")
                    label: qsTr("Status message")
                    EnterKey.iconSource: "image://theme/icon-m-enter-close"
                    EnterKey.onClicked: focus = false
                }
                IconButton {
                    id: clearButton
                    anchors { right: parent.right; rightMargin: Theme.horizontalPageMargin - Theme.paddingMedium; top: parent.top }
                    icon.source: "image://theme/icon-m-clear"
                    enabled: messageField.text !== "" || dialog.icon !== ""
                    onClicked: {
                        messageField.text = ""
                        dialog.icon = ""
                        dialog.predefinedId = ""
                        dialog.kind = "never"
                        dialog.messageTouched = true
                    }
                }
            }

            Repeater {
                model: myAccount.predefined
                BackgroundItem {
                    width: column.width
                    height: Theme.itemSizeSmall
                    onClicked: dialog.choosePredefined(modelData)
                    EmojiCell {
                        id: predefinedIcon
                        x: Theme.horizontalPageMargin
                        anchors.verticalCenter: parent.verticalCenter
                        size: Theme.iconSizeSmallPlus
                        glyph: modelData.icon
                    }
                    Label {
                        anchors { left: predefinedIcon.right; leftMargin: Theme.paddingLarge; right: predefinedTime.left; rightMargin: Theme.paddingMedium; verticalCenter: parent.verticalCenter }
                        truncationMode: TruncationMode.Fade
                        text: modelData.message
                        color: dialog.predefinedId === modelData.id && messageField.text === modelData.message
                               ? Theme.highlightColor : Theme.primaryColor
                    }
                    Label {
                        id: predefinedTime
                        anchors { right: parent.right; rightMargin: Theme.horizontalPageMargin; verticalCenter: parent.verticalCenter }
                        text: clearAfter.names[dialog.kinds.indexOf(modelData.clearKind)] || ""
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryColor
                    }
                }
            }

            ComboBox {
                id: clearAfter
                readonly property var names: [
                    //: Status page: the message stays until it is changed
                    qsTr("Do not clear"),
                    //: Status page: clear the message after
                    qsTr("30 minutes"),
                    //: Status page: clear the message after
                    qsTr("1 hour"),
                    //: Status page: clear the message after
                    qsTr("4 hours"),
                    //: Status page: clear the message at the end of today
                    qsTr("Today"),
                    //: Status page: clear the message at the end of this week
                    qsTr("This week")
                ]
                //: Status page: when the status message goes away
                label: qsTr("Clear after")
                currentIndex: Math.max(0, dialog.kinds.indexOf(dialog.kind))
                menu: ContextMenu {
                    Repeater {
                        model: clearAfter.names
                        MenuItem {
                            text: modelData
                            onClicked: {
                                dialog.kind = dialog.kinds[index]
                                dialog.messageTouched = true
                            }
                        }
                    }
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
