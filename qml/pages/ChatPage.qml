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
            if (chat.loading) {
                //: Fetching the newest messages
                return qsTr("Updating…")
            }
            if (chat.error === ChatModel.NetworkError) {
                //: The newest messages could not be fetched; showing the stored ones
                return qsTr("Offline")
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
            bottom: parent.bottom
        }
        clip: true
        model: chat
        verticalLayoutDirection: ListView.BottomToTop
        cacheBuffer: page.height
        delegate: MessageItem {}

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
    }

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: chat.count === 0 && chat.loading
    }
}
