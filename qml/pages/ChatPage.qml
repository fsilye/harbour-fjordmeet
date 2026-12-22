// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import QtMultimedia 5.6
import FjordMeet 1.0

// A conversation's chat (mockup B), newest at the bottom. Shows the stored
// messages at once and fetches the newest; scrolling up fetches older ones.
// testMessages > 0: made-up messages and a frame meter, for stop point 1.
Page {
    id: page

    property string token
    property string displayName
    // Found by shared items and search (0.10)
    readonly property bool isChatPage: true
    property int testMessages: 0
    property bool readOnly: false
    // Opened by "Reply" in a notification: the keyboard comes up
    property bool focusOnOpen: false
    function focusInput() {
        if (canWrite)
            input.focusEditor()
    }
    readonly property bool canWrite: !readOnly && testMessages === 0

    // Writing: the message answered or being changed (0: none)
    property var replyId: 0
    property string replyActor
    property string replyText
    property var editId: 0
    property string actionError
    // A short message that is not an error ("Saved to Downloads")
    property bool actionInfo: false
    function showInfo(text) {
        actionError = text
        actionInfo = true
        errorTimer.restart()
    }

    // Files (0.7): attach from the phone; the text written becomes the caption
    readonly property bool canAttach: account.attachmentsAllowed
    function attach() {
        var picker = pageStack.push("Sailfish.Pickers.ContentPickerPage", {
            //: Title of the picker for a file to send
            title: qsTr("Send a file")
        })
        picker.selectedContentPropertiesChanged.connect(function() {
            var path = picker.selectedContentProperties.filePath
            if (!path)
                return
            // Uploaded now, sent with the next message (0.11.3)
            files.stage(page.token, path)
        })
    }
    // Files waiting above the text field for this conversation
    readonly property var stagedFiles: {
        var list = []
        var all = files.staged
        for (var i = 0; i < all.length; ++i)
            if (all[i].token === page.token)
                list.push(all[i])
        return list
    }
    readonly property bool hasStaged: stagedFiles.length > 0

    // Voice messages: one player for the page; the message shows the position
    property string playingId
    property string fetchingVoiceId
    function playVoice(file) {
        if (playingId === file.id && player.source != "") {
            if (player.playbackState === Audio.PlayingState)
                player.pause()
            else
                player.play()
            return
        }
        player.stop()
        playingId = ""
        fetchingVoiceId = file.id
        files.fetch(file.id, file.path, file.name, file.size)
    }

    Audio {
        id: player
        autoLoad: true
        onStopped: if (position >= duration - 100) page.playingId = ""
    }

    Connections {
        target: files
        onDownloaded: {
            if (fileId === page.fetchingVoiceId) {
                page.fetchingVoiceId = ""
                page.playingId = fileId
                player.source = localUrl
                player.play()
            }
        }
        onDownloadFailed: {
            if (fileId === page.fetchingVoiceId)
                page.fetchingVoiceId = ""
            //: %1 is the HTTP status or the network's error
            page.actionError = qsTr("Could not download the file (%1)").arg(detail)
            page.actionInfo = false
            errorTimer.restart()
        }
        //: After "Save the file". %1 is the folder
        onSaved: page.showInfo(qsTr("Saved in %1").arg(localPath))
    }

    VoiceRecorder {
        id: recorder
        onRecorded: if (path !== "") files.upload(page.token, path, "", true)
        onErrorChanged: {
            if (error !== "") {
                //: %1 is the recorder's error
                page.actionError = qsTr("Could not record (%1)").arg(error)
                page.actionInfo = false
                errorTimer.restart()
            }
        }
    }
    readonly property bool canRecord: account.hasFeature("voice-message-sharing") && account.attachmentsAllowed

    function reply(id) {
        editId = 0
        replyId = id
        replyActor = chat.actorName(id)
        replyText = chat.plainText(id)
        input.focusEditor()
    }
    function edit(id) {
        replyId = 0
        editId = id
        input.setText(chat.editableText(id))
        input.focusEditor()
    }
    function cancelWriting() {
        if (editId)
            input.clear()
        replyId = 0
        editId = 0
    }
    function sendInput() {
        var text = input.content()
        if (page.tooLong)
            return
        if (!editId && page.hasStaged) {
            // The files with the text as their caption, in one message
            var captions = account.hasFeature("media-caption")
            // False when only failed ones wait: then the text goes alone
            if (files.sendStaged(page.token, captions ? text.trim() : "")) {
                if (!captions && text.trim() !== "")
                    chat.send(text, replyId)
                input.clear()
                replyId = 0
                mentions.clear()
                list.positionViewAtBeginning()
                return
            }
        }
        if (text.trim() === "")
            return
        if (editId)
            chat.editMessage(editId, text)
        else
            chat.send(text, replyId)
        input.clear()
        replyId = 0
        editId = 0
        mentions.clear()
        list.positionViewAtBeginning()
    }
    readonly property int maxLength: account.maxMessageLength > 0 ? account.maxMessageLength : 32000
    readonly property bool tooLong: input.textLength > maxLength

    // @ before the cursor: suggest people
    function updateMentions() {
        var before = input.plainText().substring(0, input.cursorPosition)
        var match = /(?:^|\s)@([^\s@"]*)$/.exec(before)
        if (match && input.focused)
            mentions.find(match[1])
        else
            mentions.clear()
    }
    function insertMention(mention) {
        var before = input.plainText().substring(0, input.cursorPosition)
        var match = /@([^\s@"]*)$/.exec(before)
        if (match)
            input.replaceBefore(match[0].length, "@" + mention + " ")
        mentions.clear()
    }

    MentionsModel {
        id: mentions
        token: page.token
    }

    Timer {
        id: errorTimer
        interval: 5000
        onTriggered: {
            page.actionError = ""
            page.actionInfo = false
        }
    }

    allowedOrientations: Orientation.All

    onStatusChanged: {
        // No notifications for the conversation on screen
        if (testMessages === 0) {
            if (status === PageStatus.Active) {
                notifier.shownToken = token
                if (focusOnOpen) {
                    focusOnOpen = false
                    focusInput()
                }
            } else if (status === PageStatus.Deactivating && notifier.shownToken === token) {
                notifier.shownToken = ""
            }
        }
        if (status === PageStatus.Deactivating) {
            player.stop()
            if (recorder.recording)
                recorder.cancel()
        }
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
        onMessageShown: {
            page.actionError = ""
            page.actionInfo = false
            list.positionViewAtIndex(row, ListView.Center)
            page.highlightId = page.seekId
            highlightTimer.restart()
        }
        //: The message from search or shared items is not in the chat (deleted, expired or too old)
        onMessageNotFound: page.showInfo(qsTr("Could not find the message in the chat"))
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
        // Above the part of the writing panel (the header) that is in sight
        var header = list.headerItem
        var panelShown = header ? Math.max(0, Math.min(header.height, list.contentY + list.height - header.y)) : 0
        var bottom = list.indexAt(list.width / 2, list.contentY + list.height - panelShown - Theme.paddingLarge)
        return bottom >= 0 && bottom <= 1
    }

    // Tap the name: about the conversation (mockup E)
    MouseArea {
        anchors.fill: header
        enabled: page.testMessages === 0
        onClicked: page.openInfo()
    }
    // 0.10: polls, search, forwarding and jumping to a message
    property var highlightId: 0
    property var seekId: 0
    property bool moderator: false
    function openPoll(pollId) {
        pageStack.push(Qt.resolvedUrl("PollPage.qml"),
                       { token: page.token, pollId: pollId, moderator: page.moderator, canVote: page.canWrite })
    }
    function openSearch() {
        var search = pageStack.push(Qt.resolvedUrl("SearchPage.qml"),
                                    { token: page.token, displayName: page.displayName })
        search.chosen.connect(function(messageId) { page.showMessage(messageId) })
    }
    function showMessage(messageId) {
        //: While the chat fetches older messages to show one from search or shared items
        page.showInfo(qsTr("Finding the message…"))
        page.seekId = messageId
        chat.showMessage(messageId)
    }
    function forward(id) {
        var path = chat.filePath(id)
        var fileName = path !== "" ? path.split("/").pop() : ""
        var forwardPage = pageStack.push(Qt.resolvedUrl("ForwardPage.qml"),
                                         { text: chat.forwardText(id), filePath: path, fileName: fileName })
        forwardPage.forwarded.connect(function(name) {
            //: After forwarding; %1 is the conversation
            page.showInfo(qsTr("Forwarded to %1").arg(name))
        })
    }
    Timer {
        id: highlightTimer
        interval: 3000
        onTriggered: page.highlightId = 0
    }
    Room {
        // Only to know whether the user moderates (closing polls)
        id: room
        token: page.testMessages > 0 ? "" : page.token
        onDataChanged: page.moderator = room.canModerate
    }
    // "Ola is typing …" over the signaling server (0.11)
    Signaling {
        id: signaling
        token: page.testMessages > 0 ? "" : page.token
        active: page.status === PageStatus.Active && Qt.application.state === Qt.ApplicationActive
    }
    function typingText() {
        var names = signaling.typing
        if (names.length === 0)
            return ""
        //: One person is typing; %1 is the name
        if (names.length === 1) return qsTr("%1 is typing …").arg(names[0])
        //: Two people are typing
        if (names.length === 2) return qsTr("%1 and %2 are typing …").arg(names[0]).arg(names[1])
        //: More than two are typing; %1 is the first name, %n how many others
        return qsTr("%1 and %n other(s) are typing …", "", names.length - 1).arg(names[0])
    }

    Connections {
        target: files
        //: %1 is the HTTP status or the server's error
        onForwardFailed: page.actionError = qsTr("Could not forward the file (%1)").arg(detail)
    }

    // Calls (0.12, video 0.13): the server's call page in the web view (way A)
    readonly property bool hasCall: room.data.hasCall === true
    readonly property bool inCall: (room.data.participantFlags || 0) > 0
    // video: start with the camera; without it an audio call (Answer from
    // a notification is audio: the camera can be turned on in the call)
    function openCall(video) {
        pageStack.push(Qt.resolvedUrl("CallPage.qml"),
                       { token: page.token, displayName: page.displayName, testBar: false,
                         video: video === true, ringBack: !page.hasCall })
    }
    Timer {
        // Whether a call goes on: asked again while the chat is open
        interval: 15000
        repeat: true
        running: page.status === PageStatus.Active && page.testMessages === 0
                 && Qt.application.state === Qt.ApplicationActive && account.callsEnabled
        onTriggered: room.refresh()
    }

    function openInfo() {
        var info = pageStack.push(Qt.resolvedUrl("ConversationInfoPage.qml"),
                                  { token: page.token, displayName: page.displayName })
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

    // A call goes on (0.12): tap to join
    BackgroundItem {
        id: callBar
        visible: page.hasCall && account.callsEnabled && page.testMessages === 0
        anchors.top: header.bottom
        width: parent.width
        height: visible ? Theme.itemSizeSmall : 0
        onClicked: page.openCall(false)
        Rectangle {
            anchors.fill: parent
            color: Theme.rgba("#3fb950", callBar.highlighted ? 0.45 : 0.25)
        }
        // Join with audio (the bar itself) or with video
        IconButton {
            id: joinVideo
            visible: !page.inCall
            anchors { right: parent.right; rightMargin: Theme.horizontalPageMargin - Theme.paddingMedium; verticalCenter: parent.verticalCenter }
            icon.source: "image://theme/icon-m-video"
            onClicked: page.openCall(true)
        }
        IconButton {
            id: joinAudio
            visible: !page.inCall
            anchors { right: joinVideo.left; verticalCenter: parent.verticalCenter }
            icon.source: "image://theme/icon-m-call"
            onClicked: page.openCall(false)
        }
        Label {
            x: Theme.horizontalPageMargin
            width: (page.inCall ? parent.width : joinAudio.x) - x - Theme.paddingMedium
            anchors.verticalCenter: parent.verticalCenter
            truncationMode: TruncationMode.Fade
            text: page.inCall
                  //: Bar in a chat: the user is in the call (on this or another device)
                  ? qsTr("📞 You are in the call")
                  //: Bar in a chat: a call goes on in this conversation
                  : qsTr("📞 A call is going on · join")
            color: Theme.primaryColor
            font.pixelSize: Theme.fontSizeSmall
        }
    }

    SilicaListView {
        id: list
        anchors {
            top: callBar.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        clip: true
        model: chat
        verticalLayoutDirection: ListView.BottomToTop
        cacheBuffer: page.height
        // Below the newest message (the list grows upwards): the writing
        // panel sits here (0.12.3), so the push-up menu comes out under it,
        // at the bottom of the screen
        header: Item {
            width: list.width
            height: panel.height
        }
        // The keyboard came up: keep the text field in sight
        onHeightChanged: if (input.focused) positionViewAtBeginning()
        delegate: MessageItem {
            canWrite: page.canWrite
            onReplyRequested: page.reply(id)
            onEditRequested: page.edit(id)
            onPlayRequested: page.playVoice(file)
            onPollRequested: page.openPoll(pollId)
            onForwardRequested: page.forward(id)
            marked: page.highlightId !== 0 && page.highlightId === model.messageId
            playingId: page.playingId
            playPosition: player.duration > 0 ? player.position / player.duration : 0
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
                //: Chat pulley: settings and participants of the conversation
                text: qsTr("About the conversation")
                onClicked: page.openInfo()
            }
            MenuItem {
                // Talk 21 (Nextcloud 31) and newer, for moderators (0.16)
                visible: page.testMessages === 0 && page.moderator && account.hasFeature("schedule-meeting")
                         && room.data.type !== 5
                //: Chat pulley: put a meeting for this conversation in the calendar and invite the participants
                text: qsTr("Schedule a meeting")
                onClicked: pageStack.push(Qt.resolvedUrl("ScheduleMeetingPage.qml"),
                                          { token: page.token, conversationName: page.displayName })
            }
            MenuItem {
                visible: page.testMessages === 0
                //: Chat pulley: search the messages of this conversation
                text: qsTr("Search messages")
                onClicked: page.openSearch()
            }
            MenuItem {
                visible: page.testMessages === 0 && account.callsEnabled && !page.readOnly
                text: page.hasCall
                      //: Chat pulley: take part in the call going on, camera on
                      ? qsTr("Join with video")
                      //: Chat pulley: start a call with the camera on
                      : qsTr("Video call")
                onClicked: page.openCall(true)
            }
            MenuItem {
                visible: page.testMessages === 0 && account.callsEnabled && !page.readOnly
                text: page.hasCall
                      //: Chat pulley: take part in the call going on, camera off
                      ? qsTr("Join with audio")
                      //: Chat pulley: start a call without the camera
                      : qsTr("Audio call")
                onClicked: page.openCall(false)
            }
            MenuItem {
                visible: page.testMessages === 0 && account.callsEnabled
                //: Chat pulley: stop point 4, the server's call page in the app's web view
                text: qsTr("Call in the web view (test)")
                onClicked: pageStack.push(Qt.resolvedUrl("CallPage.qml"),
                                          { token: page.token, displayName: page.displayName })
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
        color: page.actionInfo ? Theme.highlightColor : Theme.errorColor
    }

    // New messages below while the user reads older ones
    BackgroundItem {
        visible: page.unseen > 0
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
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
    // Lives in the list's header (0.12.3), so it scrolls with the messages
    // and the push-up menu is below it; declared here so its ids reach the page
    Column {
        id: panel
        parent: list.headerItem ? list.headerItem : page
        anchors.bottom: parent.bottom
        width: list.width
        visible: page.canWrite
        height: visible ? implicitHeight : 0

        // "Kari is typing …" (0.11)
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            height: text !== "" ? implicitHeight + Theme.paddingSmall : 0
            visible: text !== ""
            text: page.typingText()
            truncationMode: TruncationMode.Fade
            font.pixelSize: Theme.fontSizeExtraSmall
            font.italic: true
            color: Theme.secondaryHighlightColor
        }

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

        // Files chosen, waiting to be sent with the message (0.11.3)
        Flickable {
            visible: page.hasStaged
            width: panel.width
            height: visible ? Theme.itemSizeLarge + Theme.paddingMedium : 0
            contentWidth: stagedRow.width + 2 * Theme.horizontalPageMargin
            flickableDirection: Flickable.HorizontalFlick
            clip: true
            Row {
                id: stagedRow
                x: Theme.horizontalPageMargin
                y: Theme.paddingSmall
                spacing: Theme.paddingMedium
                Repeater {
                    model: page.stagedFiles
                    Item {
                        width: Theme.itemSizeLarge
                        height: Theme.itemSizeLarge
                        Rectangle {
                            anchors.fill: parent
                            radius: Theme.paddingSmall
                            color: Theme.rgba(Theme.primaryColor, 0.08)
                        }
                        Image {
                            anchors.fill: parent
                            visible: modelData.image
                            source: modelData.image ? modelData.url : ""
                            sourceSize.width: 2 * Theme.itemSizeLarge
                            sourceSize.height: 2 * Theme.itemSizeLarge
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            clip: true
                            opacity: modelData.state === "ready" ? 1 : 0.6
                        }
                        Label {
                            visible: !modelData.image
                            anchors.centerIn: parent
                            width: parent.width - Theme.paddingSmall
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WrapAnywhere
                            maximumLineCount: 3
                            elide: Text.ElideRight
                            text: "📎 " + modelData.name
                            font.pixelSize: Theme.fontSizeTiny
                        }
                        // Uploading
                        ProgressBar {
                            visible: modelData.state === "uploading" || modelData.state === "waiting"
                            anchors.bottom: parent.bottom
                            width: parent.width
                            leftMargin: 0
                            rightMargin: 0
                            minimumValue: 0
                            maximumValue: 1
                            indeterminate: modelData.state === "waiting"
                            value: modelData.state === "uploading" ? files.uploadProgress : 0
                        }
                        // Failed: tap to try again
                        Rectangle {
                            visible: modelData.state === "failed"
                            anchors.fill: parent
                            radius: Theme.paddingSmall
                            color: Theme.rgba(Theme.errorColor, 0.35)
                            IconButton {
                                anchors.centerIn: parent
                                icon.source: "image://theme/icon-m-refresh"
                                onClicked: files.retryStaged(modelData.id)
                            }
                        }
                        // Take it back
                        IconButton {
                            anchors {
                                top: parent.top
                                right: parent.right
                                topMargin: -Theme.paddingMedium
                                rightMargin: -Theme.paddingMedium
                            }
                            icon.source: "image://theme/icon-s-clear-opaque-cross"
                            onClicked: files.unstage(modelData.id)
                        }
                    }
                }
            }
        }

        // Sending a file: its name and progress, or why it failed
        Item {
            visible: (files.uploading && !files.uploadStaged) || files.failedName !== ""
            width: panel.width
            height: visible ? Theme.itemSizeSmall : 0
            Label {
                id: uploadLabel
                x: Theme.horizontalPageMargin
                y: Theme.paddingSmall
                width: parent.width - x - (failedButtons.visible ? failedButtons.width : 0) - Theme.horizontalPageMargin
                truncationMode: TruncationMode.Fade
                font.pixelSize: Theme.fontSizeExtraSmall
                color: files.uploading && !files.uploadStaged ? Theme.highlightColor : Theme.errorColor
                text: files.uploading && !files.uploadStaged
                      ? (files.uploadsWaiting > 0
                         //: Sending a file. %1 is its name, %2 how many wait after it
                         ? qsTr("Sending %1 (+%2)").arg(files.uploadName).arg(files.uploadsWaiting)
                         //: Sending a file. %1 is its name
                         : qsTr("Sending %1").arg(files.uploadName))
                        //: A file could not be sent. %1 its name, %2 the HTTP status or the network's error
                      : qsTr("Not sent: %1 (%2)").arg(files.failedName).arg(files.failedDetail)
            }
            ProgressBar {
                visible: files.uploading && !files.uploadStaged
                anchors.top: uploadLabel.bottom
                width: parent.width
                height: Theme.paddingLarge
                leftMargin: Theme.horizontalPageMargin
                rightMargin: Theme.horizontalPageMargin
                minimumValue: 0
                maximumValue: 1
                value: files.uploadProgress
            }
            Row {
                id: failedButtons
                visible: (!files.uploading || files.uploadStaged) && files.failedName !== ""
                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                IconButton {
                    icon.source: "image://theme/icon-m-refresh"
                    onClicked: files.retryUpload()
                }
                IconButton {
                    icon.source: "image://theme/icon-m-clear"
                    onClicked: files.dismissFailed()
                }
            }
        }

        // Recording a voice message: the time, throw away or send
        Item {
            visible: recorder.recording
            width: panel.width
            height: visible ? Theme.itemSizeMedium : 0
            IconButton {
                id: cancelRecording
                x: Theme.horizontalPageMargin - Theme.paddingMedium
                anchors.verticalCenter: parent.verticalCenter
                icon.source: "image://theme/icon-m-delete"
                onClicked: recorder.cancel()
            }
            Rectangle {
                id: recDot
                anchors {
                    left: cancelRecording.right
                    leftMargin: Theme.paddingMedium
                    verticalCenter: parent.verticalCenter
                }
                width: Theme.paddingLarge
                height: width
                radius: width / 2
                color: Theme.errorColor
                SequentialAnimation on opacity {
                    running: recorder.recording
                    loops: Animation.Infinite
                    NumberAnimation { to: 0.2; duration: 600 }
                    NumberAnimation { to: 1; duration: 600 }
                }
            }
            Label {
                anchors {
                    left: recDot.right
                    leftMargin: Theme.paddingMedium
                    verticalCenter: parent.verticalCenter
                }
                //: While recording a voice message. %1 is the time, like 0:07
                text: qsTr("Recording %1").arg(Math.floor(recorder.seconds / 60) + ":"
                                                + ("0" + recorder.seconds % 60).slice(-2))
                color: Theme.highlightColor
            }
            IconButton {
                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin - Theme.paddingMedium
                    verticalCenter: parent.verticalCenter
                }
                icon.source: "image://theme/icon-m-enter-accept"
                onClicked: recorder.stop()
            }
        }

        ChatInput {
            id: input
            visible: !recorder.recording
            width: panel.width
            //: The text field of a chat
            placeholderText: qsTr("Write a message")
            label: page.tooLong
                   //: Below the text field: the message is longer than the server allows. %1 length, %2 the most
                   ? qsTr("Too long: %1 of %2 characters").arg(textLength).arg(page.maxLength)
                   : ""
            canAttach: page.canAttach && !page.editId
            canRecord: page.canRecord && !page.editId
            canSend: !page.tooLong
            hasAttachment: page.hasStaged && !page.editId
            onChanged: {
                page.updateMentions()
                if (input.textLength > 0)
                    signaling.typed()
                else
                    signaling.stopped()
            }
            onSendRequested: page.sendInput()
            onAttachRequested: page.attach()
            onMicRequested: recorder.start(files.newRecordingPath(page.displayName))
            onLinkRequested: {
                var dialog = pageStack.push(Qt.resolvedUrl("LinkDialog.qml"))
                dialog.accepted.connect(function() { input.insertLink(dialog.url, dialog.linkText) })
            }
            // Emoji on in Settings (0.12.1): the emoji button in the toolbar
            canEmoji: twemoji.installed
            onEmojiRequested: {
                var picker = pageStack.push(Qt.resolvedUrl("EmojiPicker.qml"))
                picker.chosen.connect(function(glyph) { input.insertEmoji(glyph) })
            }
            Component.onCompleted: setRich(settings.richTextEditor)
            Connections {
                target: settings
                onChanged: input.setRich(settings.richTextEditor)
            }
        }
    }
}
