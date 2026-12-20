// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import "../js/dates.js" as Dates
import "../js/twemoji.js" as Twemoji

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
    signal playRequested(var file)
    signal pollRequested(int pollId)
    signal forwardRequested(var id)
    property bool canWrite: true
    // Found by search or shared items (0.10): shown for a moment
    property bool marked: false
    // The voice message playing on the chat page, and how far (0..1)
    property string playingId
    property real playPosition

    readonly property var file: model.file
    readonly property bool hasPicture: model.hasFile && !model.voice && file.preview === true
                                       && (file.mime.indexOf("image/") === 0 || file.mime.indexOf("video/") === 0)
    readonly property bool hasPoll: model.poll !== undefined && model.poll.id > 0 && !model.deleted
    readonly property bool hasCard: model.hasFile && !hasPicture && !model.voice && !model.deleted
    readonly property real pictureWidth: Math.min(maxBubble - 2 * pad, width * 0.7)
    readonly property real pictureHeight: file.width > 0 && file.height > 0
                                          ? Math.min(pictureWidth * file.height / file.width, pictureWidth * 1.3)
                                          : pictureWidth * 0.75
    property real downloadProgress: -1   // -1: not downloading

    function openFile() {
        downloadProgress = 0
        files.open(file.id, file.path, file.name, file.size)
    }

    Connections {
        target: model.hasFile ? files : null
        onProgress: if (fileId === item.file.id) item.downloadProgress = fraction
        onDownloaded: if (fileId === item.file.id) item.downloadProgress = -1
        onDownloadFailed: if (fileId === item.file.id) item.downloadProgress = -1
    }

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
                                         picture.visible ? item.pictureWidth : 0,
                                         card.visible ? card.implicitWidth : 0,
                                         pollCard.visible ? pollCard.implicitWidth : 0,
                                         voice.visible ? voice.implicitWidth : 0,
                                         messageText.visible ? messageText.implicitWidth : 0,
                                         foot.implicitWidth) + 2 * item.pad)
                height: inner.height + 2 * item.pad
                radius: Theme.paddingMedium
                color: item.marked ? Theme.rgba(Theme.highlightBackgroundColor, 0.6)
                                   : model.mine ? Theme.rgba(Theme.highlightBackgroundColor, 0.25)
                                                : Theme.rgba(Theme.primaryColor, 0.08)
                Behavior on color { ColorAnimation { duration: 300 } }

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
                                textFormat: twemoji.installed && !model.parentDeleted ? Text.StyledText : Text.AutoText
                                text: model.parentDeleted
                                      //: A reply to a message that has been deleted
                                      ? qsTr("Message deleted")
                                      : twemoji.installed
                                        ? Twemoji.emojifyText(model.parentText, Math.round(font.pixelSize * 1.2), twemoji)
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

                    // A picture or video: the server's preview; tap to download and open
                    BackgroundItem {
                        id: picture
                        visible: item.hasPicture && !model.deleted
                        width: item.pictureWidth
                        height: visible ? item.pictureHeight : 0
                        onClicked: item.openFile()
                        Rectangle {
                            anchors.fill: parent
                            color: Theme.rgba(Theme.primaryColor, 0.05)
                        }
                        Image {
                            anchors.fill: parent
                            asynchronous: true
                            fillMode: Image.PreserveAspectCrop
                            clip: true
                            sourceSize.height: 512
                            // The login is added by the app's network factory
                            source: picture.visible && account.server !== ""
                                    ? account.server + "/index.php/core/preview?fileId=" + item.file.id
                                      + "&x=-1&y=512&a=1"
                                    : ""
                        }
                        ProgressBar {
                            visible: item.downloadProgress >= 0
                            anchors.centerIn: parent
                            width: parent.width
                            minimumValue: 0
                            maximumValue: 1
                            value: item.downloadProgress
                        }
                    }

                    // Another file: name and size; tap to download and open
                    BackgroundItem {
                        id: card
                        visible: item.hasCard
                        readonly property real implicitWidth: cardName.implicitWidth + Theme.paddingMedium
                        width: parent.width
                        height: visible ? cardColumn.height + Theme.paddingSmall : 0
                        onClicked: item.openFile()
                        Column {
                            id: cardColumn
                            width: parent.width
                            Label {
                                id: cardName
                                width: parent.width
                                text: "📎 " + item.file.name
                                truncationMode: TruncationMode.Fade
                                color: Theme.highlightColor
                            }
                            Label {
                                text: item.downloadProgress >= 0
                                      //: While a file downloads. %1 is the per cent done
                                      ? qsTr("Downloading %1 %").arg(Math.round(item.downloadProgress * 100))
                                      : (item.file.size > 0 ? Format.formatFileSize(item.file.size) : "")
                                visible: text !== ""
                                font.pixelSize: Theme.fontSizeExtraSmall
                                color: Theme.secondaryColor
                            }
                        }
                    }

                    // A poll (0.10): tap to vote or see the results
                    BackgroundItem {
                        id: pollCard
                        visible: item.hasPoll
                        readonly property real implicitWidth: Math.max(pollName.implicitWidth, pollHint.implicitWidth) + Theme.paddingMedium
                        width: parent.width
                        height: visible ? pollColumn.height + Theme.paddingSmall : 0
                        onClicked: item.pollRequested(model.poll.id)
                        Column {
                            id: pollColumn
                            width: parent.width
                            Label {
                                id: pollName
                                width: parent.width
                                text: "📊 " + (item.hasPoll ? model.poll.name : "")
                                wrapMode: Text.Wrap
                                color: Theme.highlightColor
                            }
                            Label {
                                id: pollHint
                                //: Under a poll in the chat
                                text: qsTr("Poll · tap to vote or see the results")
                                font.pixelSize: Theme.fontSizeExtraSmall
                                color: Theme.secondaryColor
                            }
                        }
                    }

                    // A voice message: play and pause on the chat page's player
                    Row {
                        id: voice
                        visible: model.voice && !model.deleted
                        readonly property bool playing: item.playingId !== "" && item.playingId === item.file.id
                        readonly property real implicitWidth: playButton.width + spacing + Theme.itemSizeHuge
                        spacing: Theme.paddingMedium
                        IconButton {
                            id: playButton
                            icon.source: voice.playing ? "image://theme/icon-m-pause" : "image://theme/icon-m-play"
                            onClicked: item.playRequested(item.file)
                        }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            width: inner.width - playButton.width - voice.spacing
                            ProgressBar {
                                width: parent.width
                                leftMargin: 0
                                rightMargin: 0
                                minimumValue: 0
                                maximumValue: 1
                                value: voice.playing ? item.playPosition : 0
                                indeterminate: item.downloadProgress >= 0
                            }
                        }
                    }

                    Label {
                        id: messageText
                        visible: !(model.fileOnly && !model.deleted) && !item.hasPoll
                        width: parent.width
                        wrapMode: Text.Wrap
                        textFormat: model.deleted ? Text.PlainText : Text.StyledText
                        text: model.deleted
                              //: A message that has been deleted
                              ? qsTr("Message deleted")
                              : (model.system ? ""
                                 : twemoji.installed ? Twemoji.emojify(model.text, Math.round(font.pixelSize * 1.2), twemoji)
                                 : model.text)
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
                    width: reactionRow.width + 2 * Theme.paddingMedium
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
                    Row {
                        id: reactionRow
                        anchors.centerIn: parent
                        spacing: Theme.paddingSmall
                        EmojiCell {
                            anchors.verticalCenter: parent.verticalCenter
                            glyph: modelData.emoji
                            size: Math.round(reaction.implicitHeight * 1.1)
                        }
                        Label {
                            id: reaction
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.count
                            font.pixelSize: Theme.fontSizeExtraSmall
                            color: modelData.self ? Theme.highlightColor : Theme.primaryColor
                        }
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
                        EmojiCell {
                            anchors.centerIn: parent
                            glyph: modelData
                            size: Theme.iconSizeMedium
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
                visible: item.sent && !model.deleted && !model.system && !model.voice && !item.hasPoll
                         && item.canWrite
                //: Message menu: send this message or file on to another conversation
                text: qsTr("Forward")
                onClicked: item.forwardRequested(item.messageId)
            }
            MenuItem {
                visible: item.sent && model.hasFile
                //: Message menu: download the shared file to Downloads/FjordMeet
                text: qsTr("Save the file")
                onClicked: files.save(item.file.id, item.file.path, item.file.name, item.file.size)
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
