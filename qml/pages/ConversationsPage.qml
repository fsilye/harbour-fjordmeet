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

    // Favourite and archive from the long-press menu
    function act(token, change) {
        listError = ""
        listRoom.token = token
        change()
    }
    Room {
        id: listRoom
        //: A change from the conversation menu failed. %1 is the HTTP status or the server's error
        onActionFailed: if (action !== "refresh") page.listError = qsTr("That did not work (%1)").arg(detail)
    }
    property string listError

    allowedOrientations: Orientation.All

    readonly property bool hasStored: conversations.total > 0

    // Unread counts and new conversations while the list is on the screen,
    // every 30 seconds, as Talk on the web does
    // The own status may have changed on the web
    onStatusChanged: if (status === PageStatus.Active && account.loggedIn) myAccount.refresh()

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
                //: Pulley menu of the conversations page: status, server, user, log out
                text: qsTr("My Account")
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
                visible: account.loggedIn && (conversations.archivedCount > 0 || conversations.showArchived)
                text: conversations.showArchived
                      //: Pulley menu of the conversations page: back from the archived ones
                      ? qsTr("Show conversations")
                      //: Pulley menu of the conversations page. %1 is how many are archived
                      : qsTr("Archived conversations (%1)").arg(conversations.archivedCount)
                onClicked: conversations.showArchived = !conversations.showArchived
            }
            MenuItem {
                visible: account.loggedIn
                //: Pulley menu of the conversations page: a private or group conversation
                text: qsTr("New conversation")
                onClicked: pageStack.push(Qt.resolvedUrl("NewConversationPage.qml"))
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

            Item {
                width: parent.width
                height: pageHeader.height

                PageHeader {
                    id: pageHeader
                    leftMargin: me.visible ? me.x + me.width + Theme.paddingLarge : Theme.horizontalPageMargin
                    title: conversations.showArchived
                           //: The page while it shows the archived conversations
                           ? qsTr("Archived")
                           //: The page with the user's Talk conversations
                           : qsTr("Conversations")
                    description: account.server !== "" ? account.server.replace(/^https?:\/\//, "") : ""
                }

                // The user's own picture and status (0.12.4, mockup K): opens My Account
                BackgroundItem {
                    id: me
                    visible: account.loggedIn
                    x: Theme.horizontalPageMargin - Theme.paddingMedium
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.itemSizeSmall + 2 * Theme.paddingMedium
                    height: width
                    onClicked: pageStack.push(Qt.resolvedUrl("AccountPage.qml"))
                    RoundAvatar {
                        id: meAvatar
                        anchors.centerIn: parent
                        size: Theme.itemSizeExtraSmall
                        uid: account.userId
                        name: account.displayName
                    }
                    StatusDot {
                        anchors { right: meAvatar.right; bottom: meAvatar.bottom; margins: -Theme.paddingSmall / 2 }
                        size: Theme.paddingLarge
                        status: account.hasUserStatus && !myAccount.inMeeting ? myAccount.status : ""
                    }
                    // In a meeting from the calendar (0.15): a calendar badge
                    Rectangle {
                        visible: account.hasUserStatus && myAccount.inMeeting
                        anchors { right: meAvatar.right; bottom: meAvatar.bottom; margins: -Theme.paddingSmall }
                        width: Theme.iconSizeSmall
                        height: width
                        radius: width / 2
                        color: Theme.rgba(Theme.highlightDimmerColor, 1.0)
                        Image {
                            anchors.centerIn: parent
                            width: parent.width * 0.8
                            height: width
                            sourceSize { width: width; height: height }
                            source: "image://theme/icon-s-date?#db0606"
                        }
                    }
                }
            }

            ErrorText {}

            // The keyring is still locked (e.g. right after the phone started)
            Column {
                visible: account.waitingForPassword
                width: parent.width
                spacing: Theme.paddingSmall
                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    wrapMode: Text.Wrap
                    //: The stored password cannot be read yet. %1 is the keyring's error
                    text: qsTr("Waiting for the phone's keyring to open the stored login. FjordMeet tries again by itself. (%1)").arg(account.restoreDetail)
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.secondaryHighlightColor
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    //: Give up the stored login that cannot be read, and log in again
                    text: qsTr("Log in again")
                    onClicked: account.startOver()
                }
            }

            Label {
                visible: page.listError !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                text: page.listError
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.errorColor
            }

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
            id: item
            onClicked: pageStack.push(Qt.resolvedUrl("ChatPage.qml"),
                                      { token: model.token, displayName: model.displayName,
                                        readOnly: model.readOnly })
            readonly property string itemToken: model.token
            readonly property bool itemFavorite: model.favorite
            menu: Component {
                ContextMenu {
                    MenuItem {
                        visible: account.hasFeature("favorites")
                        text: item.itemFavorite
                              //: Conversation menu
                              ? qsTr("Remove from favorites")
                              //: Conversation menu
                              : qsTr("Add to favorites")
                        onClicked: page.act(item.itemToken, function() { listRoom.setFavorite(!item.itemFavorite) })
                    }
                    MenuItem {
                        visible: account.hasFeature("archived-conversations-v2")
                        text: conversations.showArchived
                              //: Conversation menu: back among the others
                              ? qsTr("Unarchive")
                              //: Conversation menu: hide it from the list, kept under Archived
                              : qsTr("Archive")
                        onClicked: page.act(item.itemToken, function() { listRoom.setArchived(!conversations.showArchived) })
                    }
                    MenuItem {
                        //: Conversation menu: settings, participants
                        text: qsTr("About the conversation")
                        onClicked: pageStack.push(Qt.resolvedUrl("ConversationInfoPage.qml"),
                                                  { token: item.itemToken })
                    }
                }
            }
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
        running: (account.state === Account.Restoring && !page.hasStored && !account.waitingForPassword)
                 || (sync.syncing && !page.hasStored)
    }
}
