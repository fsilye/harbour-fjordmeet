// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// The account: server, user, what the server's Talk allows, and logging out
Page {
    id: page

    allowedOrientations: Orientation.All

    readonly property bool loggedOut: account.state === Account.LoggedOut
    onLoggedOutChanged: if (loggedOut) pageStack.pop()

    function yesNo(value) {
        //: Answer on the account page
        return value ? qsTr("Yes")
                     //: Answer on the account page
                     : qsTr("No")
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                //: Header of the account page
                title: qsTr("Account")
                description: account.displayName
            }

            DetailItem {
                //: The address of the user's server
                label: qsTr("Server")
                value: account.server.replace(/^https:\/\//, "")
            }
            DetailItem {
                //: The user's id on the server
                label: qsTr("User")
                value: account.userId
            }
            DetailItem {
                visible: account.serverVersion !== ""
                //: Version of the Nextcloud server
                label: qsTr("Server version")
                value: account.serverVersion
            }
            DetailItem {
                //: Version of the Talk app on the server
                label: qsTr("Talk version")
                value: account.talkVersion !== "" ? account.talkVersion : "–"
            }

            SectionHeader {
                //: Section on the account page: what the server allows this user
                text: qsTr("Allowed on this server")
            }
            DetailItem {
                //: Whether the server allows audio and video calls
                label: qsTr("Calls")
                value: page.yesNo(account.callsEnabled)
            }
            DetailItem {
                //: Whether this user may start new group conversations
                label: qsTr("New conversations")
                value: page.yesNo(account.canCreateConversations)
            }
            DetailItem {
                //: Whether this user may share files in conversations
                label: qsTr("Sharing files")
                value: page.yesNo(account.attachmentsAllowed)
            }
            DetailItem {
                visible: account.maxMessageLength > 0
                //: The longest message the server accepts
                label: qsTr("Longest message")
                //: %n is a number of characters
                value: qsTr("%n character(s)", "", account.maxMessageLength)
            }
            DetailItem {
                //: How many Talk features the server reports
                label: qsTr("Talk features")
                value: account.talkFeatures.length
            }

            ErrorText {}

            Item { width: 1; height: Theme.paddingLarge }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                enabled: account.loggedIn
                //: Button on the account page
                text: qsTr("Log out")
                //: Remorse timer text before logging out
                onClicked: remorse.execute(qsTr("Logging out"), function() { account.logout() })
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                color: Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeSmall
                //: Below the log out button
                text: qsTr("Logging out also deletes FjordMeet's app password on the server.")
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: visible
                visible: account.state === Account.LoggingOut
            }
        }

        VerticalScrollDecorator {}
    }

    RemorsePopup { id: remorse }
}
