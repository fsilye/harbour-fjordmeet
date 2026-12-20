// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// The user's Talk conversations (mockup A). Version 0.2 logs in and checks
// the server; the conversations themselves come in 0.3.
Page {
    id: page

    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height

        PullDownMenu {
            MenuItem {
                //: Pulley menu of the conversations page
                text: qsTr("About FjordMeet")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }
            MenuItem {
                visible: account.loggedIn
                //: Pulley menu of the conversations page: server, user, log out
                text: qsTr("Account")
                onClicked: pageStack.push(Qt.resolvedUrl("AccountPage.qml"))
            }
            MenuItem {
                visible: !account.loggedIn && account.state !== Account.Restoring
                         && account.state !== Account.LoggingOut
                //: Pulley menu of the conversations page
                text: qsTr("Log in")
                onClicked: pageStack.push(Qt.resolvedUrl("LoginPage.qml"))
            }
        }

        Column {
            id: column
            width: parent.width

            PageHeader {
                //: The page with the user's Talk conversations
                title: qsTr("Conversations")
                description: account.loggedIn ? account.server.replace(/^https?:\/\//, "") : ""
            }

            ErrorText {}
        }

        ViewPlaceholder {
            enabled: account.state !== Account.Restoring
            text: {
                switch (account.state) {
                case Account.LoggedIn:
                    //: %1 is the user's name on the server
                    return qsTr("Logged in as %1").arg(account.displayName)
                case Account.LoggingOut:
                    //: While logging out
                    return qsTr("Logging out…")
                case Account.LoggedOut:
                    //: The app has no account yet
                    return qsTr("Not connected")
                default:
                    //: While logging in
                    return qsTr("Logging in…")
                }
            }
            hintText: {
                switch (account.state) {
                case Account.LoggedIn:
                    //: Version 0.2 logs in, the conversations come in 0.3
                    return qsTr("The conversations come in the next version")
                case Account.LoggedOut:
                    //: Hint when not logged in
                    return qsTr("Pull down to log in to your Nextcloud server")
                default:
                    return ""
                }
            }
        }

        VerticalScrollDecorator {}
    }

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: account.state === Account.Restoring
    }
}
