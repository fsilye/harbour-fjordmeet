// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// Logging in with the server's own login page (Login Flow v2): the user
// types the address, the browser opens, the app waits for the app password.
Page {
    id: page

    allowedOrientations: Orientation.All

    readonly property bool idle: account.state === Account.LoggedOut
    readonly property bool loggedIn: account.loggedIn
    onLoggedInChanged: if (loggedIn) pageStack.pop()

    function start() {
        address.focus = false
        account.login(address.text)
    }

    Component.onCompleted: account.clearError()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader {
                //: Header of the login page
                title: qsTr("Log in")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                color: Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeSmall
                //: How logging in works
                text: qsTr("FjordMeet opens your server's login page in the browser. Log in there and grant access. FjordMeet then gets an app password of its own; your password never passes through the app.")
            }

            TextField {
                id: address
                width: parent.width
                enabled: page.idle
                //: Text field for the address of the user's server
                label: qsTr("Server address")
                placeholderText: "cloud.example.org"
                text: account.lastServer.replace(/^https:\/\//, "")
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                EnterKey.enabled: text.trim().length > 0
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: page.start()
            }

            ErrorText {}

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: page.idle
                enabled: address.text.trim().length > 0
                //: Starts logging in: opens the server's login page in the browser
                text: qsTr("Log in in the browser")
                onClicked: page.start()
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                size: BusyIndicatorSize.Large
                running: visible
                visible: !page.idle && !page.loggedIn
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: text !== ""
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                color: Theme.highlightColor
                text: {
                    switch (account.state) {
                    //: Asking the server for its login page
                    case Account.Starting: return qsTr("Contacting the server…")
                    //: The browser is open; the app waits until the user has granted access
                    case Account.Waiting: return qsTr("Log in in the browser and grant access. FjordMeet waits here.")
                    //: Logged in; checking that the server has Talk
                    case Account.Checking: return qsTr("Checking the server…")
                    default: return ""
                    }
                }
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: account.state === Account.Waiting
                //: Opens the server's login page again, e.g. if the browser was closed
                text: qsTr("Open the browser again")
                onClicked: Qt.openUrlExternally(account.loginUrl)
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !page.idle && !page.loggedIn
                //: Stops logging in
                text: qsTr("Cancel")
                onClicked: account.cancel()
            }
        }

        VerticalScrollDecorator {}
    }
}
