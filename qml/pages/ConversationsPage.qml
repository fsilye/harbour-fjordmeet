// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// The user's Talk conversations (mockup A): favourites first, then the
// most recent, with search. Shown from the local database at once and
// updated from the server in the background.
Page {
    id: page

    // Found by the window when a notification opens a conversation
    readonly property bool isConversationList: true

    allowedOrientations: Orientation.All

    readonly property bool hasStored: conversations.total > 0

    // Unread counts and new conversations while the list is on the screen,
    // every 30 seconds, as Talk on the web does
    Timer {
        interval: 30000
        repeat: true
        running: page.status === PageStatus.Active && account.loggedIn
                 && Qt.application.state === Qt.ApplicationActive
        onTriggered: sync.syncAll()
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: conversations

        PullDownMenu {
            busy: sync.syncing
            MenuItem {
                //: Pulley menu of the conversations page
                text: qsTr("About FjordMeet")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }
            MenuItem {
                //: Pulley menu of the conversations page: notifications, writing
                text: qsTr("Settings")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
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
            MenuItem {
                visible: account.loggedIn
                //: Pulley menu of the conversations page: fetch the conversations again
                text: qsTr("Update")
                onClicked: sync.syncAll()
            }
        }

        header: Column {
            width: list.width

            PageHeader {
                //: The page with the user's Talk conversations
                title: qsTr("Conversations")
                description: account.server !== "" ? account.server.replace(/^https?:\/\//, "") : ""
            }

            ErrorText {}

            SyncStatus {}

            SearchField {
                id: search
                width: parent.width
                visible: page.hasStored
                //: Search field above the conversations: filters them by name
                placeholderText: qsTr("Search")
                inputMethodHints: Qt.ImhNoAutoUppercase
                onTextChanged: conversations.filter = text
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: focus = false
                Connections {
                    target: account
                    // Logged out: start the next account without a search
                    onStateChanged: if (account.state === Account.LoggedOut) search.text = ""
                }
            }
        }

        section.property: conversations.hasFavorites ? "section" : ""
        section.delegate: SectionHeader {
            text: section === "favorites"
                  //: Section of the conversation list: the user's favourite conversations
                  ? qsTr("Favorites")
                  //: Section of the conversation list after the favourites
                  : qsTr("Conversations")
        }

        delegate: ConversationItem {
            onClicked: pageStack.push(Qt.resolvedUrl("ChatPage.qml"),
                                      { token: model.token, displayName: model.displayName,
                                        readOnly: model.readOnly })
        }

        ViewPlaceholder {
            enabled: list.count === 0 && account.state !== Account.Restoring
                     && !(sync.syncing && !page.hasStored)
            text: {
                switch (account.state) {
                case Account.LoggedIn:
                    if (page.hasStored) {
                        //: Searching found nothing
                        return qsTr("No conversations match")
                    }
                    if (sync.error !== SyncEngine.NoError) {
                        //: Nothing stored and the server could not be reached
                        return qsTr("Could not fetch the conversations")
                    }
                    //: The user has no conversations on the server
                    return qsTr("No conversations yet")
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
                    if (page.hasStored)
                        return ""
                    if (sync.error !== SyncEngine.NoError) {
                        //: Below "Could not fetch the conversations"
                        return qsTr("Pull down to try again")
                    }
                    //: Below "No conversations yet"
                    return qsTr("Start a conversation in Talk on the web. Starting conversations here comes in a later version.")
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
        running: account.state === Account.Restoring || (sync.syncing && !page.hasStored)
    }
}
