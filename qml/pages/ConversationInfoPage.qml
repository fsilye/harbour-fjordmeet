// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// About a conversation (mockup E): its description, notifications,
// favourite, the participants and their roles. Pulley: rename, description,
// lobby, guests, open conversation, archive, leave, delete.
// What is shared in the conversation, by kind (0.10).
Page {
    id: page

    property string token
    property string displayName
    // Set when the conversation was left or deleted, for the chat page under this one
    signal gone()

    allowedOrientations: Orientation.All

    readonly property var d: room.data
    readonly property bool loaded: d.token !== undefined
    readonly property int type: loaded ? d.type : 0
    readonly property bool oneToOne: type === 1 || type === 5
    readonly property bool groupLike: type === 2 || type === 3
    readonly property bool moderator: room.canModerate
    property string actionError

    function feature(name) { return account.hasFeature(name) }
    function showError(text) {
        actionError = text
        errorTimer.restart()
    }

    function typeText() {
        switch (type) {
        //: About a conversation: its kind
        case 1: return qsTr("Private conversation")
        //: About a conversation: its kind
        case 2: return qsTr("Group conversation")
        //: About a conversation: its kind (guests may join by the link)
        case 3: return qsTr("Public conversation")
        //: About a conversation: its kind
        case 4: return qsTr("Changelog")
        //: About a conversation: a one-to-one conversation whose other user is gone
        case 5: return qsTr("Former private conversation")
        //: About a conversation: its kind
        case 6: return qsTr("Note to self")
        }
        return ""
    }

    function roleText(participantType, actorType) {
        switch (participantType) {
        //: Participant role
        case Room.Owner: return qsTr("Owner")
        //: Participant role
        case Room.Moderator: return qsTr("Moderator")
        //: Participant role
        case Room.GuestModerator: return qsTr("Guest moderator")
        //: Participant role
        case Room.Guest: return qsTr("Guest")
        }
        //: A participant that is a whole group of users
        if (actorType === "groups") return qsTr("Group")
        //: A participant that is a team (circle)
        if (actorType === "circles") return qsTr("Team")
        //: A participant invited by e-mail
        if (actorType === "emails") return qsTr("By e-mail")
        return ""
    }

    function askText(title, label, text, done) {
        var dialog = pageStack.push(Qt.resolvedUrl("TextInputDialog.qml"),
                                    { title: title, label: label, text: text })
        dialog.accepted.connect(function() { done(dialog.text) })
    }

    Timer {
        id: errorTimer
        interval: 6000
        onTriggered: page.actionError = ""
    }

    Room {
        id: room
        token: page.token
        onActionFailed: {
            switch (action) {
            case "leave":
                //: Leaving failed; %1 is the server's answer. The last moderator must hand over first
                page.showError(qsTr("Could not leave the conversation (%1). If you are its only moderator, make someone else moderator first.").arg(detail))
                break
            //: %1 is the HTTP status or the server's error
            default: page.showError(qsTr("That did not work (%1)").arg(detail))
            }
        }
        onGone: {
            page.gone()
            // Back to the list of conversations
            var list = pageStack.find(function(p) { return p.hasOwnProperty("isConversationList") })
            if (list)
                pageStack.pop(list)
        }
    }

    // The overview of what is shared (0.10)
    SharedItemsModel {
        id: shared
        token: page.token
    }
    function sharedTitle(kind) {
        switch (kind) {
        //: Shared in a conversation: a kind
        case "media": return qsTr("Pictures and videos")
        //: Shared in a conversation: a kind
        case "file": return qsTr("Files")
        //: Shared in a conversation: a kind
        case "voice": return qsTr("Voice messages")
        //: Shared in a conversation: a kind (music and other sound files)
        case "audio": return qsTr("Audio")
        //: Shared in a conversation: a kind
        case "poll": return qsTr("Polls")
        //: Shared in a conversation: a kind
        case "recording": return qsTr("Call recordings")
        //: Shared in a conversation: a kind
        case "location": return qsTr("Places")
        //: Shared in a conversation: a kind (cards from a task board)
        case "deckcard": return qsTr("Cards")
        }
        //: Shared in a conversation: everything else
        return qsTr("Other")
    }

    ParticipantsModel {
        id: participants
        token: page.token
        //: %1 is the HTTP status or the server's error
        onActionFailed: if (action !== "refresh") page.showError(qsTr("That did not work (%1)").arg(detail))
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: page.oneToOne ? null : participants

        PullDownMenu {
            visible: page.loaded
            MenuItem {
                visible: d.canDeleteConversation === true
                //: About a conversation: delete it for everybody
                text: qsTr("Delete conversation")
                onClicked: Remorse.popupAction(page,
                                               //: Remorse while deleting a conversation
                                               qsTr("Deleting the conversation"),
                                               function() { room.remove() })
            }
            MenuItem {
                visible: d.canLeaveConversation === true
                //: About a conversation
                text: qsTr("Leave conversation")
                onClicked: Remorse.popupAction(page,
                                               //: Remorse while leaving a conversation
                                               qsTr("Leaving the conversation"),
                                               function() { room.leave() })
            }
            MenuItem {
                visible: page.feature("archived-conversations-v2")
                text: d.isArchived
                      //: About a conversation: back among the others
                      ? qsTr("Unarchive")
                      //: About a conversation: hide it from the list, kept under Archived
                      : qsTr("Archive")
                onClicked: room.setArchived(!d.isArchived)
            }
            MenuItem {
                visible: page.moderator && page.groupLike && page.feature("room-description")
                //: About a conversation
                text: qsTr("Change the description")
                onClicked: page.askText(qsTr("Description"),
                                        //: Text field label
                                        qsTr("What the conversation is about"),
                                        d.description || "", function(text) { room.setDescription(text) })
            }
            MenuItem {
                visible: page.moderator && page.groupLike
                //: About a conversation: rename it
                text: qsTr("Rename")
                onClicked: page.askText(qsTr("Rename"),
                                        //: Text field label
                                        qsTr("Name of the conversation"),
                                        d.displayName || "", function(text) { room.rename(text) })
            }
        }

        header: Column {
            width: list.width

            PageHeader {
                title: page.loaded ? d.displayName : page.displayName
                description: page.typeText()
            }

            Label {
                visible: text !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                text: d.description || ""
                color: Theme.highlightColor
            }

            Label {
                visible: page.actionError !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                text: page.actionError
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.errorColor
            }

            BusyIndicator {
                visible: running
                running: !page.loaded && room.loading
                anchors.horizontalCenter: parent.horizontalCenter
                size: BusyIndicatorSize.Medium
            }

            ComboBox {
                visible: page.loaded && page.feature("notification-levels")
                //: About a conversation: which messages notify
                label: qsTr("Notifications")
                currentIndex: {
                    var level = d.notificationLevel
                    // 0: the server's default, all for one-to-one and mentions for groups
                    if (level === 0 || level === undefined)
                        level = page.oneToOne ? 1 : 2
                    return level - 1
                }
                menu: ContextMenu {
                    //: Notifications for every message
                    MenuItem { text: qsTr("All messages"); onClicked: room.setNotificationLevel(1) }
                    //: Notifications only when you are mentioned
                    MenuItem { text: qsTr("Only mentions"); onClicked: room.setNotificationLevel(2) }
                    //: No notifications for messages
                    MenuItem { text: qsTr("Off"); onClicked: room.setNotificationLevel(3) }
                }
            }

            TextSwitch {
                visible: page.loaded && page.feature("notification-calls") && account.callsEnabled
                //: About a conversation: notify when a call starts
                text: qsTr("Notify about calls")
                checked: d.notificationCalls === 1
                automaticCheck: false
                onClicked: room.setNotifyCalls(!checked)
            }

            TextSwitch {
                visible: page.loaded && page.feature("favorites")
                //: About a conversation: at the top of the list
                text: qsTr("Favorite")
                checked: d.isFavorite === true
                automaticCheck: false
                onClicked: room.setFavorite(!checked)
            }

            // Moderators of group conversations
            TextSwitch {
                visible: page.loaded && page.moderator && page.groupLike && page.feature("webinary-lobby")
                //: About a conversation: only moderators get in until it is turned off
                text: qsTr("Lobby")
                //: Below the lobby switch
                description: qsTr("Only moderators can take part; the others wait")
                checked: d.lobbyState === 1
                automaticCheck: false
                onClicked: room.setLobby(!checked)
            }

            TextSwitch {
                visible: page.loaded && page.moderator && page.groupLike
                //: About a conversation: people without an account may join by the link
                text: qsTr("Allow guests")
                //: Below the guests switch
                description: qsTr("Anyone with the link can join, also without an account")
                checked: page.type === 3
                automaticCheck: false
                onClicked: room.setGuestsAllowed(!checked)
            }

            ComboBox {
                visible: page.loaded && page.moderator && page.groupLike && page.feature("listable-rooms")
                //: About a conversation: who finds it among open conversations
                label: qsTr("Open conversation")
                currentIndex: Math.max(0, Math.min(2, d.listable || 0))
                menu: ContextMenu {
                    //: Open conversation: only those added can join
                    MenuItem { text: qsTr("No, by invitation"); onClicked: room.setListable(0) }
                    //: Open conversation: users on the server find and join it
                    MenuItem { text: qsTr("For users on the server"); onClicked: room.setListable(1) }
                    //: Open conversation: also guest accounts find it
                    MenuItem { text: qsTr("For everyone, also guest accounts"); onClicked: room.setListable(2) }
                }
            }

            BackgroundItem {
                visible: page.loaded && page.groupLike
                width: parent.width
                onClicked: {
                    Clipboard.text = account.server + "/index.php/call/" + page.token
                    page.actionError = ""
                }
                Label {
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    //: About a conversation: copy its web address
                    text: qsTr("Copy the link")
                    color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                }
            }

            SectionHeader {
                visible: shared.types.length > 0
                //: About a conversation: pictures, files, polls … shared in it
                text: qsTr("Shared in the conversation")
            }

            Flow {
                visible: shared.types.length > 0
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                spacing: Theme.paddingMedium
                Repeater {
                    model: shared.types
                    BackgroundItem {
                        id: box
                        width: boxLabel.implicitWidth + 2 * Theme.paddingLarge
                        height: Theme.itemSizeSmall
                        onClicked: pageStack.push(Qt.resolvedUrl("SharedItemsPage.qml"), {
                            token: page.token, objectType: modelData,
                            title: page.sharedTitle(modelData), moderator: page.moderator
                        })
                        Rectangle {
                            anchors.fill: parent
                            radius: Theme.paddingMedium
                            color: "transparent"
                            border.width: 1
                            border.color: Theme.rgba(Theme.highlightColor, 0.5)
                        }
                        Label {
                            id: boxLabel
                            anchors.centerIn: parent
                            readonly property int n: shared.typeCounts[modelData] || 0
                            text: page.sharedTitle(modelData) + " · "
                                  + (n >= shared.overviewLimit ? n + "+" : n)
                            font.pixelSize: Theme.fontSizeSmall
                            color: box.highlighted ? Theme.highlightColor : Theme.primaryColor
                        }
                    }
                }
            }

            Item {
                visible: shared.types.length > 0
                width: 1
                height: Theme.paddingMedium
            }

            SectionHeader {
                visible: !page.oneToOne && participants.count > 0
                //: About a conversation: %1 is how many
                text: qsTr("Participants (%1)").arg(participants.count)
            }

            BackgroundItem {
                visible: page.loaded && page.moderator && page.groupLike
                width: parent.width
                onClicked: pageStack.push(Qt.resolvedUrl("AddParticipantPage.qml"), { participants: participants })
                Label {
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    //: About a conversation
                    text: qsTr("+ Add participant")
                    color: parent.highlighted ? Theme.highlightColor : Theme.highlightColor
                }
            }
        }

        delegate: ListItem {
            id: person
            contentHeight: Theme.itemSizeSmall
            // Moderators change others; nobody changes the owner
            readonly property bool changeable: page.moderator && !model.isMe && model.participantType !== Room.Owner
            menu: changeable ? personMenu : null
            readonly property int attendee: model.attendeeId
            readonly property bool isModerator: model.participantType === Room.Moderator
                                                || model.participantType === Room.GuestModerator
            readonly property bool canPromote: model.actorType === "users" || model.actorType === "guests"
                                               || model.actorType === "emails"

            RoundAvatar {
                id: personAvatar
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                uid: model.actorType === "users" ? model.actorId : ""
                name: model.displayName
            }
            Label {
                anchors {
                    left: personAvatar.right
                    leftMargin: Theme.paddingMedium
                    right: role.left
                    rightMargin: Theme.paddingSmall
                    verticalCenter: parent.verticalCenter
                }
                text: model.isMe
                      //: The user in the participant list. %1 is their name
                      ? qsTr("%1 (you)").arg(model.displayName)
                      : model.displayName
                truncationMode: TruncationMode.Fade
                color: person.highlighted ? Theme.highlightColor : Theme.primaryColor
            }
            Label {
                id: role
                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                text: page.roleText(model.participantType, model.actorType)
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
            }

            Component {
                id: personMenu
                ContextMenu {
                    MenuItem {
                        visible: person.canPromote && !person.isModerator
                        //: Participant menu
                        text: qsTr("Make moderator")
                        onClicked: participants.setModerator(person.attendee, true)
                    }
                    MenuItem {
                        visible: person.isModerator
                        //: Participant menu
                        text: qsTr("Remove as moderator")
                        onClicked: participants.setModerator(person.attendee, false)
                    }
                    MenuItem {
                        //: Participant menu: take them out of the conversation
                        text: qsTr("Remove from the conversation")
                        onClicked: person.remorseAction(qsTr("Removing"), function() {
                            participants.remove(person.attendee)
                        })
                    }
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
