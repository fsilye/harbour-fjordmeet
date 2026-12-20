// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import "../js/dates.js" as Dates

// One message in a chat (mockup B): the day above the first message of a
// day, system messages in the middle, the user's own messages on the right,
// others on the left with picture and name at the start of a run, a quoted
// message for replies, and reactions below. Kept light: a long chat makes
// many of these while scrolling. Long press: the menu of mockup D, made
// only when it opens.
ListItem {
    id: item

    width: ListView.view.width
    contentHeight: column.height + (model.grouped ? Theme.paddingSmall : Theme.paddingLarge)
    menu: model.system ? null : menuComponent
    // The chat page answers these
    signal replyRequested(var id)
    signal editRequested(var id)
    property bool canWrite: true

    readonly property var chat: ListView.view ? ListView.view.model : null
    // Repeaters below have a model of their own: use these, not model.*
    readonly property var messageId: model.messageId
    readonly property string referenceId: model.referenceId
    readonly property bool sent: model.pending === 0 && !model.deleted
    function feature(name) { return account.talkFeatures.indexOf(name) >= 0 }

    readonly property bool showName: !model.mine && !model.grouped
    readonly property real side: Theme.horizontalPageMargin
    readonly property real avatarSpace: Theme.iconSizeSmallPlus + Theme.paddingMedium
    readonly property real maxBubble: width - 2 * side - avatarSpace - Theme.paddingLarge
    readonly property real pad: Theme.paddingMedium
    readonly property var reactions: model.reactions

    // Ask for older messages while the oldest loaded are coming into view
    Component.onCompleted: if (index >= ListView.view.count - 20) ListView.view.model.fetchOlder()

    Column {
        id: column
        width: parent.width
        anchors.bottom: parent.bottom

        // The day
        Item {
            width: parent.width
            height: visible ? dayLabel.height + Theme.paddingLarge : 0
            visible: model.dayBreak
            Label {
                id: dayLabel
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                text: Dates.dayLabel(model.timestamp)
                font.pixelSize: Theme.fontSizeExtraSmall
                font.bold: true
                color: Theme.secondaryHighlightColor
            }
        }

        // A system message
        Label {
            visible: model.system
            x: item.side
            width: parent.width - 2 * item.side
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            textFormat: Text.StyledText
            text: model.system ? model.text : ""
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
            linkColor: Theme.highlightColor
            onLinkActivated: Qt.openUrlExternally(link)
        }

        // A chat message
        Item {
            visible: !model.system
            width: parent.width
            height: visible ? bubble.height : 0

            RoundAvatar {
                visible: item.showName
                x: item.side
                uid: model.actorType === "users" ? model.actorId : ""
                name: model.actorName
                size: Theme.iconSizeSmallPlus
            }

            Rectangle {
                id: bubble
                x: model.mine ? parent.width - width - item.side : item.side + item.avatarSpace
                width: Math.min(item.maxBubble,
                                Math.max(name.visible ? name.implicitWidth : 0,
                                         quote.visible ? quote.implicitWidth : 0,
                                         messageText.implicitWidth, foot.implicitWidth) + 2 * item.pad)
                height: inner.height + 2 * item.pad
                radius: Theme.paddingMedium
                color: model.mine ? Theme.rgba(Theme.highlightBackgroundColor, 0.25)
                                  : Theme.rgba(Theme.primaryColor, 0.08)

                Column {
                    id: inner
                    x: item.pad
                    y: item.pad
                    width: bubble.width - 2 * item.pad
                    spacing: Theme.paddingSmall / 2

                    Label {
                        id: name
                        visible: item.showName
                        width: Math.min(implicitWidth, parent.width)
                        text: model.actorName
                        truncationMode: TruncationMode.Fade
                        font.pixelSize: Theme.fontSizeExtraSmall
                        font.bold: true
                        color: Theme.highlightColor
                    }

                    // The message this one answers
                    Row {
                        id: quote
                        visible: model.hasParent
                        spacing: Theme.paddingSmall
                        readonly property real implicitWidth: bar.width + spacing
                                + Math.max(quoteName.implicitWidth, quoteText.implicitWidth)
                        Rectangle {
                            id: bar
                            width: Math.max(2, Theme.paddingSmall / 2)
                            height: quoteColumn.height
                            color: Theme.highlightColor
                        }
                        Column {
                            id: quoteColumn
                            width: inner.width - bar.width - quote.spacing
                            Label {
                                id: quoteName
                                width: parent.width
                                text: model.parentActor
                                truncationMode: TruncationMode.Fade
                                font.pixelSize: Theme.fontSizeTiny
                                font.bold: true
                                color: Theme.secondaryHighlightColor
                            }
                            Label {
                                id: quoteText
                                width: parent.width
                                text: model.parentDeleted
                                      //: A reply to a message that has been deleted
                                      ? qsTr("Message deleted")
                                      : model.parentText
                                maximumLineCount: 2
                                wrapMode: Text.Wrap
                                elide: Text.ElideRight
                                font.pixelSize: Theme.fontSizeExtraSmall
                                font.italic: model.parentDeleted
                                color: Theme.secondaryColor
                            }
                        }
                    }

                    Label {
                        id: messageText
                        width: parent.width
                        wrapMode: Text.Wrap
                        textFormat: model.deleted ? Text.PlainText : Text.StyledText
                        text: model.deleted
                              //: A message that has been deleted
                              ? qsTr("Message deleted")
                              : (model.system ? "" : model.text)
                        font.italic: model.deleted
                        color: model.deleted ? Theme.secondaryColor : Theme.primaryColor
                        linkColor: Theme.highlightColor
                        onLinkActivated: Qt.openUrlExternally(link)
                    }

                    Label {
                        id: foot
                        anchors.right: parent.right
                        // ✓ sent, ✓✓ read by everybody (when the server tells)
                        text: Qt.formatTime(model.timestamp, "hh:mm")
                              + (model.edited
                                 //: After the time of a message that has been changed
                                 ? " · " + qsTr("edited") : "")
                              + (model.readStatus === 2 ? "  ✓✓" : model.readStatus === 1 ? "  ✓" : "")
                              + (model.pending === 1 ? "  ⏱"
                                 //: A message the server refused; long press to try again
                                 : model.pending === 2 ? "  ⚠ " + qsTr("Not sent") : "")
                        font.pixelSize: Theme.fontSizeTiny
                        color: model.pending === 2 ? Theme.errorColor : Theme.secondaryColor
                    }
                }
            }
        }

        // Reactions: 👍 3
        Item {
            visible: item.reactions.length > 0
            width: 1
            height: visible ? Theme.paddingSmall : 0
        }
        Flow {
            visible: item.reactions.length > 0
            x: model.mine ? parent.width - item.side - width : item.side + item.avatarSpace
            width: item.maxBubble
            layoutDirection: model.mine ? Qt.RightToLeft : Qt.LeftToRight
            spacing: Theme.paddingSmall
            Repeater {
                model: item.reactions
                delegate: BackgroundItem {
                    width: reaction.implicitWidth + 2 * Theme.paddingMedium
                    height: reaction.implicitHeight + Theme.paddingSmall
                    enabled: item.canWrite && item.feature("reactions")
                    // Tap a reaction to give it too, or take yours back
                    onClicked: item.chat.toggleReaction(item.messageId, modelData.emoji)
                    Rectangle {
                        anchors.fill: parent
                        radius: height / 2
                        color: Theme.rgba(Theme.primaryColor, 0.08)
                        border.width: modelData.self ? 2 : 0
                        border.color: Theme.highlightColor
                    }
                    Label {
                        id: reaction
                        anchors.centerIn: parent
                        text: modelData.emoji + " " + modelData.count
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: modelData.self ? Theme.highlightColor : Theme.primaryColor
                    }
                }
            }
        }
    }

    Component {
        id: menuComponent
        ContextMenu {
            // Quick reactions
            Row {
                visible: item.sent && item.canWrite && item.feature("reactions")
                anchors.horizontalCenter: parent.horizontalCenter
                Repeater {
                    model: ["👍", "❤️", "😂", "😮", "😢", "🎉"]
                    BackgroundItem {
                        width: Theme.itemSizeSmall
                        height: Theme.itemSizeSmall
                        onClicked: {
                            item.chat.toggleReaction(item.messageId, modelData)
                            item.closeMenu()
                        }
                        Label {
                            anchors.centerIn: parent
                            text: modelData
                            font.pixelSize: Theme.fontSizeLarge
                        }
                    }
                }
            }
            MenuItem {
                visible: item.sent && item.canWrite
                //: Message menu: answer this message with a quote
                text: qsTr("Reply")
                onClicked: item.replyRequested(item.messageId)
            }
            MenuItem {
                visible: !model.deleted
                //: Message menu: copy the text
                text: qsTr("Copy")
                onClicked: Clipboard.text = item.chat.plainText(item.messageId)
            }
            MenuItem {
                visible: item.sent && model.mine && item.canWrite && !model.hasFile
                         && item.feature("edit-messages")
                //: Message menu: change your own message
                text: qsTr("Edit")
                onClicked: item.editRequested(item.messageId)
            }
            MenuItem {
                visible: item.sent
                //: Message menu: mark this message and the ones after it as unread, and go back to the list
                text: qsTr("Mark as unread")
                onClicked: item.chat.markUnread(item.messageId)
            }
            MenuItem {
                visible: model.pending === 2
                //: Message menu: send a refused message again
                text: qsTr("Try again")
                onClicked: item.chat.retry(item.referenceId)
            }
            MenuItem {
                visible: model.pending > 0
                //: Message menu: take a message out of the outbox
                text: qsTr("Do not send")
                onClicked: item.chat.discard(item.referenceId)
            }
            MenuItem {
                visible: item.sent && model.mine && item.canWrite && item.feature("delete-messages")
                //: Message menu: delete your own message
                text: qsTr("Delete")
                onClicked: {
                    var chat = item.chat
                    var id = item.messageId
                    //: Remorse before deleting a message
                    item.remorseAction(qsTr("Deleting"), function() { chat.deleteMessage(id) })
                }
            }
        }
    }
}
