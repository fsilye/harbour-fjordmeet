// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// Logging in with the server's own login page (Login Flow v2): the user
// types the address, the browser opens, the app waits for the app password.
// Or with the QR code of an app password made on the server (0.14):
// scanned, or its nc://login/ link pasted.
Page {
    id: page

    allowedOrientations: Orientation.All

    readonly property bool idle: account.state === Account.LoggedOut
    readonly property bool loggedIn: account.loggedIn
    onLoggedInChanged: {
        if (!loggedIn)
            return
        // The link holds the app password: do not leave it in the clipboard
        if (fromClipboard && account.describeLink(Clipboard.text).server !== undefined)
            Clipboard.text = ""
        pageStack.pop()
    }

    // A login link in the clipboard, {server, host, user} or {}
    readonly property var clipboardLink: Clipboard.hasText ? account.describeLink(Clipboard.text) : ({})
    property bool fromClipboard: false

    function start() {
        address.focus = false
        if (account.describeLink(address.text).server !== undefined)
            account.loginWithLink(address.text)
        else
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

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: page.idle
                //: Opens the camera to scan the QR code of an app password made on the server
                text: qsTr("Log in with a QR code")
                onClicked: pageStack.push(Qt.resolvedUrl("QrLoginPage.qml"))
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: page.idle && page.clipboardLink.server !== undefined
                width: Math.min(implicitWidth, parent.width - 2 * Theme.horizontalPageMargin)
                //: Logs in with a copied nc://login/ link. %1 is the login name, %2 the server
                text: qsTr("Log in as %1 on %2 (copied link)").arg(page.clipboardLink.user || "").arg(page.clipboardLink.host || "")
                onClicked: {
                    page.fromClipboard = true
                    account.loginWithLink(Clipboard.text)
                }
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: page.idle
                wrapMode: Text.Wrap
                color: Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeExtraSmall
                //: Below the QR code button: where the code is on the server
                text: qsTr("For the QR code: on your server, open Settings > Security > Devices & sessions, create a new app password and tap \"Show QR code for mobile apps\".")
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
