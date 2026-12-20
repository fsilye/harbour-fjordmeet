// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// The cover (mockup H): how many unread messages, and the newest
// conversations with unread messages; the icon when everything is read.
// A call in progress comes here with calls (0.11 and later).
CoverBackground {
    id: cover

    property var unread: []
    function refresh() {
        unread = conversations.unreadList(4)
    }
    Component.onCompleted: refresh()
    Connections {
        target: conversations
        onUnreadChanged: cover.refresh()
    }

    readonly property bool allRead: conversations.unreadMessages === 0

    Image {
        visible: cover.allRead
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -Theme.paddingLarge
        source: "/usr/share/icons/hicolor/172x172/apps/harbour-fjordmeet.png"
        width: parent.width * 0.5
        height: width
        sourceSize.width: width
        sourceSize.height: height
        opacity: 0.8
    }

    Label {
        visible: cover.allRead
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Theme.paddingLarge * 2
        }
        text: "FjordMeet"
        color: Theme.highlightColor
    }

    Column {
        visible: !cover.allRead
        x: Theme.paddingLarge
        y: Theme.paddingLarge
        width: parent.width - 2 * x
        spacing: Theme.paddingSmall

        Row {
            spacing: Theme.paddingMedium
            Label {
                id: count
                text: conversations.unreadMessages > 99 ? "99+" : conversations.unreadMessages
                font.pixelSize: Theme.fontSizeHuge
                color: Theme.highlightColor
            }
            Label {
                anchors.verticalCenter: count.verticalCenter
                width: cover.width - 2 * Theme.paddingLarge - count.width - Theme.paddingMedium
                //: Cover: next to the number of unread messages
                text: qsTr("unread", "", conversations.unreadMessages)
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.highlightColor
            }
        }

        Repeater {
            model: cover.unread
            Label {
                width: parent.width
                text: (modelData.mention ? "@ " : "") + modelData.displayName
                truncationMode: TruncationMode.Fade
                font.pixelSize: Theme.fontSizeSmall
                font.bold: modelData.mention
                color: Theme.primaryColor
            }
        }
    }

    // Do not disturb is on
    Image {
        visible: notifier.quiet
        anchors {
            right: parent.right
            top: parent.top
            margins: Theme.paddingMedium
        }
        source: "image://theme/icon-status-do-not-disturb"
    }

    CoverActionList {
        enabled: account.loggedIn
        CoverAction {
            iconSource: "image://theme/icon-cover-refresh"
            onTriggered: sync.syncAll()
        }
    }
}
