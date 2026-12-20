// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// A conversation's chat (mockup B), newest at the bottom. Shows the stored
// messages at once and fetches the newest; scrolling up fetches older ones.
// testMessages > 0: made-up messages and a frame meter, for stop point 1.
Page {
    id: page

    property string token
    property string displayName
    property int testMessages: 0
    property bool readOnly: false
    readonly property bool canWrite: !readOnly && testMessages === 0

    // Writing: the message answered or being changed (0: none)
    property var replyId: 0
    property string replyActor
    property string replyText
    property var editId: 0
    property string actionError

    function reply(id) {
        editId = 0
        replyId = id
        replyActor = chat.actorName(id)
        replyText = chat.plainText(id)
        input.forceActiveFocus()
    }
    function edit(id) {
        replyId = 0
        editId = id
        input.text = chat.editableText(id)
        input.cursorPosition = input.text.length
        input.forceActiveFocus()
    }
    function cancelWriting() {
        if (editId)
            input.text = ""
        replyId = 0
        editId = 0
    }
    function sendInput() {
        var text = input.text
        if (text.trim() === "" || page.tooLong)
            return
        if (editId)
            chat.editMessage(editId, text)
        else
            chat.send(text, replyId)
        input.text = ""
        replyId = 0
        editId = 0
        mentions.clear()
        list.positionViewAtBeginning()
    }
    readonly property int maxLength: account.maxMessageLength > 0 ? account.maxMessageLength : 32000
    readonly property bool tooLong: input.text.length > maxLength

    // @ before the cursor: suggest people
    function updateMentions() {
        var before = input.text.substring(0, input.cursorPosition)
        var match = /(?:^|\s)@([^\s@"]*)$/.exec(before)
        if (match && input.activeFocus)
            mentions.find(match[1])
        else
            mentions.clear()
    }
    function insertMention(mention) {
        var before = input.text.substring(0, input.cursorPosition)
        var after = input.text.substring(input.cursorPosition)
        before = before.replace(/@([^\s@"]*)$/, "@" + mention + " ")
        input.text = before + after
        input.cursorPosition = before.length
        mentions.clear()
    }

    MentionsModel {
        id: mentions
        token: page.token
    }

    Timer {
        id: errorTimer
        interval: 5000
        onTriggered: page.actionError = ""
    }

    allowedOrientations: Orientation.All

    onStatusChanged: {
        if (testMessages > 0)
            frameMeter.running = status === PageStatus.Active
        // Back to the list: the unread counts have changed
        else if (status === PageStatus.Deactivating)
            sync.syncAll()
    }

    ChatModel {
        id: chat
        linkColor: Theme.highlightColor
        mentionColor: Theme.highlightColor
        secondaryColor: Theme.secondaryColor
        testMessages: page.testMessages
        token: page.testMessages > 0 ? "" : page.token
        // Listen for new messages only while the chat is on the screen
        active: page.status === PageStatus.Active && Qt.application.state === Qt.ApplicationActive

        // Keep the newest message in view if the user was looking at it;
        // otherwise offer a button to jump down
        onActionFailed: {
            switch (action) {
            //: %1 is the HTTP status or the network's error
            case "edit": page.actionError = qsTr("Could not change the message (%1)").arg(detail); break
            //: %1 is the HTTP status or the network's error
            case "delete": page.actionError = qsTr("Could not delete the message (%1)").arg(detail); break
            //: %1 is the HTTP status or the network's error
            case "reaction": page.actionError = qsTr("Could not react (%1)").arg(detail); break
            //: %1 is the HTTP status or the network's error
            default: page.actionError = qsTr("Could not mark as unread (%1)").arg(detail); break
            }
            errorTimer.restart()
        }
        // Marked unread: back to the list, so new messages do not mark it read again
        onMarkedUnread: pageStack.pop()
        onNewestArriving: page.wasAtNewest = page.atNewest()
        onNewestArrived: {
            if (count <= 0)
                return
            if (page.wasAtNewest)
                list.positionViewAtBeginning()
            else
                page.unseen += count
        }
    }

    property bool wasAtNewest: true
    property int unseen: 0

    // The list grows upwards: the newest message is item 0, at the bottom
    function atNewest() {
        if (list.count === 0)
            return true
        var bottom = list.indexAt(list.width / 2, list.contentY + list.height - Theme.paddingLarge)
        return bottom >= 0 && bottom <= 1
    }

    PageHeader {
        id: header
        title: page.displayName
        description: {
            if (page.testMessages > 0) {
                //: Scroll test: %1 messages, %2 frames per second, %3 the slowest frame in ms, %4 frames slower than 33 ms
                return qsTr("%1 messages · %2 fps · slowest %3 ms · %4 slow")
                        .arg(chat.count).arg(frameMeter.fps).arg(frameMeter.worstMs).arg(frameMeter.slowFrames)
            }
            if (chat.error === ChatModel.NetworkError || !sync.online) {
                //: No connection: the chat shows the stored messages; new ones come when the network is back
                return qsTr("Offline · new messages come when the network is back")
            }
            if (chat.loading) {
                //: Fetching the newest messages
                return qsTr("Updating…")
            }
            if (chat.error === ChatModel.ServerError) {
                //: %1 is the HTTP status
                return qsTr("Could not update (%1)").arg(chat.errorDetail)
            }
            return ""
        }
    }

    SilicaListView {
        id: list
        anchors {
            top: header.bottom
            left: parent.left
            right: parent.right
            bottom: panel.top
        }
        clip: true
        model: chat
        verticalLayoutDirection: ListView.BottomToTop
        cacheBuffer: page.height
        delegate: MessageItem {
            canWrite: page.canWrite
            onReplyRequested: page.reply(id)
            onEditRequested: page.edit(id)
        }

        PushUpMenu {
            MenuItem {
                visible: page.testMessages > 0
                //: Scroll test: start measuring again
                text: qsTr("Reset the measurement")
                onClicked: frameMeter.reset()
            }
            MenuItem {
                visible: page.testMessages === 0
                //: Opens the conversation in Talk on the web, e.g. to write until the app can
                text: qsTr("Open in the browser")
                onClicked: Qt.openUrlExternally(account.server + "/index.php/call/" + page.token)
            }
            MenuItem {
                visible: page.testMessages === 0
                //: Fetch the newest messages again
                text: qsTr("Update")
                onClicked: chat.refresh()
            }
        }

        // At the top, above the oldest message (the list grows upwards)
        footer: Item {
            width: list.width
            height: chat.count > 0 ? Theme.itemSizeMedium : 0
            BusyIndicator {
                anchors.centerIn: parent
                size: BusyIndicatorSize.Small
                running: chat.loadingOlder
            }
            Label {
                anchors.centerIn: parent
                visible: chat.atBeginning && !chat.loadingOlder
                //: Above the first message of a conversation
                text: qsTr("The start of the conversation")
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
            }
        }

        ViewPlaceholder {
            enabled: chat.count === 0 && !chat.loading
            text: chat.error !== ChatModel.NoError
                  //: Nothing stored and the messages could not be fetched
                  ? qsTr("Could not fetch the messages")
                  //: A conversation without messages
                  : qsTr("No messages yet")
        }

        VerticalScrollDecorator {}

        onContentYChanged: if (page.unseen > 0 && page.atNewest()) page.unseen = 0
    }

    // A change that did not work
    Label {
        visible: page.actionError !== ""
        anchors {
            top: header.bottom
            horizontalCenter: parent.horizontalCenter
        }
        width: parent.width - 2 * Theme.horizontalPageMargin
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
        text: page.actionError
        font.pixelSize: Theme.fontSizeSmall
        color: Theme.errorColor
    }

    // New messages below while the user reads older ones
    BackgroundItem {
        visible: page.unseen > 0
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: panel.top
            bottomMargin: Theme.paddingLarge
        }
        width: newLabel.implicitWidth + 2 * Theme.paddingLarge
        height: Theme.itemSizeExtraSmall
        highlightedColor: Theme.rgba(Theme.highlightBackgroundColor, 0.6)
        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: Theme.rgba(Theme.highlightBackgroundColor, 0.9)
        }
        Label {
            id: newLabel
            anchors.centerIn: parent
            //: Button at the bottom of a chat: %n new messages came below; tap to see them
            text: qsTr("↓ %n new message(s)", "", page.unseen)
            font.pixelSize: Theme.fontSizeSmall
            color: Theme.primaryColor
        }
        onClicked: {
            list.positionViewAtBeginning()
            page.unseen = 0
        }
    }

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: chat.count === 0 && chat.loading
    }

    // Writing (mockup B): who you answer or what you change, @ suggestions,
    // and the text field with the send button
    Column {
        id: panel
        anchors.bottom: parent.bottom
        width: parent.width
        visible: page.canWrite
        height: visible ? implicitHeight : 0

        Repeater {
            model: mentions
            BackgroundItem {
                visible: index < 4
                width: panel.width
                height: visible ? Theme.itemSizeSmall : 0
                onClicked: page.insertMention(model.mention)
                RoundAvatar {
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    uid: model.uid
                    name: model.label
                }
                Label {
                    x: Theme.horizontalPageMargin + Theme.iconSizeSmallPlus + Theme.paddingMedium
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - x - Theme.horizontalPageMargin
                    text: model.label
                    truncationMode: TruncationMode.Fade
                    color: highlighted ? Theme.highlightColor : Theme.primaryColor
                }
            }
        }

        BackgroundItem {
            visible: page.replyId || page.editId
            width: panel.width
            height: visible ? Theme.itemSizeSmall : 0
            onClicked: page.cancelWriting()
            Rectangle {
                id: replyBar
                x: Theme.horizontalPageMargin
                width: Math.max(2, Theme.paddingSmall / 2)
                height: parent.height - Theme.paddingMedium
                anchors.verticalCenter: parent.verticalCenter
                color: Theme.highlightColor
            }
            Column {
                anchors {
                    left: replyBar.right
                    leftMargin: Theme.paddingMedium
                    right: closeIcon.left
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    font.bold: true
                    color: Theme.highlightColor
                    text: page.editId
                          //: Above the text field while changing a message
                          ? qsTr("Editing the message")
                          //: Above the text field while answering. %1 is who wrote the message
                          : qsTr("Reply to %1").arg(page.replyActor)
                }
                Label {
                    visible: !page.editId
                    width: parent.width
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                    text: page.replyText
                }
            }
            Image {
                id: closeIcon
                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                source: "image://theme/icon-m-clear"
            }
        }

        TextArea {
            id: input
            width: panel.width
            //: The text field of a chat
            placeholderText: qsTr("Write a message")
            label: page.tooLong
                   //: Below the text field: the message is longer than the server allows. %1 length, %2 the most
                   ? qsTr("Too long: %1 of %2 characters").arg(text.length).arg(page.maxLength)
                   : ""
            labelVisible: page.tooLong
            onTextChanged: page.updateMentions()
            onCursorPositionChanged: page.updateMentions()
            onActiveFocusChanged: page.updateMentions()
            rightItem: IconButton {
                enabled: input.text.trim() !== "" && !page.tooLong
                icon.source: "image://theme/icon-m-enter-accept"
                onClicked: page.sendInput()
            }
        }
    }
}
