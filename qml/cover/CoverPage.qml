// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import "../pages"

// The cover (mockup H): the icon when everything is read; else how many
// unread messages and the three latest conversations (channels or direct
// messages) with unread messages, over the icon as a faint background
// picture (0.12.5).
CoverBackground {
    id: cover

    property var unread: []
    function refresh() {
        unread = conversations.unreadList(3)
    }
    Component.onCompleted: refresh()
    Connections {
        target: conversations
        onUnreadChanged: cover.refresh()
    }

    readonly property bool allRead: conversations.unreadMessages === 0

    // The icon: in the middle when all is read, else large and faint behind
    Image {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: cover.allRead ? -Theme.paddingLarge : Theme.paddingLarge
        source: "/usr/share/icons/hicolor/172x172/apps/harbour-fjordmeet.png"
        width: parent.width * (cover.allRead ? 0.5 : 1.1)
        height: width
        sourceSize.width: 172
        sourceSize.height: 172
        opacity: cover.allRead ? 0.8 : 0.15
        Behavior on opacity { FadeAnimation {} }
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
        spacing: Theme.paddingMedium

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
            Item {
                width: parent.width
                height: Math.max(face.height, name.height)

                ConversationAvatar {
                    id: face
                    anchors.verticalCenter: parent.verticalCenter
                    size: Theme.iconSizeSmallPlus
                    token: modelData.token
                    type: modelData.type
                    name: modelData.name
                    displayName: modelData.displayName
                    avatarVersion: modelData.avatarVersion
                }
                Label {
                    id: name
                    anchors {
                        left: face.right
                        leftMargin: Theme.paddingSmall
                        right: number.left
                        rightMargin: Theme.paddingSmall
                        verticalCenter: parent.verticalCenter
                    }
                    text: modelData.displayName
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    font.bold: modelData.mention
                    color: Theme.primaryColor
                }
                Label {
                    id: number
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    text: (modelData.mention ? "@" : "") + (modelData.unread > 99 ? "99+" : modelData.unread)
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.highlightColor
                }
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
