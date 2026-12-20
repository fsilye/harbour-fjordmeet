// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import "../js/dates.js" as Dates
import "../js/twemoji.js" as Twemoji

// One conversation in the list (mockup A): picture, name, the last message,
// when it came, and how many are unread. Bold name while unread.
ListItem {
    id: item

    contentHeight: Math.max(Theme.itemSizeLarge, texts.height + 2 * Theme.paddingMedium)

    readonly property bool unreadMessages: model.unread > 0
    readonly property bool oneToOne: model.type === 1

    function preview() {
        if (model.hasCall) {
            //: In the conversation list: there is a call in this conversation now
            return qsTr("Call in progress")
        }
        var text = model.lastDeleted
                //: In the conversation list: the last message was deleted
                ? qsTr("Message deleted")
                : model.lastText
        if (text === "")
            return ""
        if (model.lastActorIsMe) {
            //: In the conversation list: a message the user wrote. %1 is the message
            return qsTr("You: %1").arg(text)
        }
        if (!item.oneToOne && model.lastActor !== "") {
            //: In the conversation list: who wrote the last message (%1) and the message (%2)
            return qsTr("%1: %2").arg(model.lastActor).arg(text)
        }
        return text
    }

    ConversationAvatar {
        id: avatar
        x: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        token: model.token
        type: model.type
        name: model.name
        displayName: model.displayName
        avatarVersion: model.avatarVersion
        status: model.status
        hasCall: model.hasCall
    }

    Column {
        id: texts
        anchors {
            left: avatar.right
            leftMargin: Theme.paddingLarge
            right: side.left
            rightMargin: Theme.paddingMedium
            verticalCenter: parent.verticalCenter
        }

        Label {
            width: parent.width
            textFormat: twemoji.installed ? Text.StyledText : Text.PlainText
            text: twemoji.installed ? Twemoji.emojifyText(model.displayName, Math.round(font.pixelSize * 1.1), twemoji)
                                    : model.displayName
            truncationMode: TruncationMode.Fade
            font.bold: item.unreadMessages
            color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
        }

        Label {
            width: parent.width
            visible: text !== ""
            textFormat: twemoji.installed ? Text.StyledText : Text.AutoText
            text: twemoji.installed ? Twemoji.emojifyText(item.preview(), Math.round(font.pixelSize * 1.1), twemoji)
                                    : item.preview()
            truncationMode: TruncationMode.Fade
            font.pixelSize: Theme.fontSizeSmall
            font.italic: model.lastDeleted && !model.hasCall
            color: model.hasCall || item.highlighted ? Theme.highlightColor : Theme.secondaryColor
        }
    }

    Column {
        id: side
        anchors {
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }
        spacing: Theme.paddingSmall

        Label {
            anchors.right: parent.right
            text: Dates.listTime(model.lastActivity)
            font.pixelSize: Theme.fontSizeExtraSmall
            color: item.unreadMessages ? Theme.highlightColor : Theme.secondaryColor
        }

        Row {
            anchors.right: parent.right
            spacing: Theme.paddingSmall
            visible: item.unreadMessages

            // @: someone mentioned you (or everybody)
            Rectangle {
                visible: model.mention
                width: Theme.iconSizeSmall
                height: width
                radius: width / 2
                color: Theme.errorColor
                Label {
                    anchors.centerIn: parent
                    text: "@"
                    font.pixelSize: Theme.fontSizeExtraSmall
                    font.bold: true
                    color: "white"
                }
            }

            // The number of unread messages; stronger when they are meant for you
            Rectangle {
                readonly property bool forYou: model.mentionDirect || item.oneToOne
                width: Math.max(Theme.iconSizeSmall, count.implicitWidth + Theme.paddingMedium)
                height: Theme.iconSizeSmall
                radius: height / 2
                color: forYou ? (model.mention ? Theme.errorColor : Theme.highlightBackgroundColor)
                              : Theme.rgba(Theme.highlightBackgroundColor, 0.4)
                Label {
                    id: count
                    anchors.centerIn: parent
                    text: model.unread > 999 ? "999+" : model.unread
                    font.pixelSize: Theme.fontSizeExtraSmall
                    font.bold: true
                    color: parent.forYou ? "white" : Theme.primaryColor
                }
            }
        }
    }
}
