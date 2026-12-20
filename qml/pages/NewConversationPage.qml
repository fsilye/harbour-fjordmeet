// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// A new conversation (mockup F): a person gives a private conversation, a
// group or team a group conversation with its members; or a new group
// conversation with a name, or an open conversation to join.
Page {
    id: page

    property string searchText
    property string actionError

    allowedOrientations: Orientation.All

    function openChat(token, displayName) {
        pageStack.replace(Qt.resolvedUrl("ChatPage.qml"), { token: token, displayName: displayName })
    }

    PeopleModel {
        id: people
        search: page.searchText
    }

    Room {
        id: creator
        onCreated: page.openChat(token, displayName)
        //: Making a conversation failed. %1 is the HTTP status or the server's error
        onActionFailed: page.actionError = qsTr("Could not start the conversation (%1)").arg(detail)
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: people
        currentIndex: -1

        header: Column {
            width: list.width

            PageHeader {
                //: Title of the page for starting a conversation
                title: qsTr("New conversation")
            }

            SearchField {
                width: parent.width
                //: Search field for people, groups and teams
                placeholderText: qsTr("Search for a person or group")
                onTextChanged: page.searchText = text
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

            BackgroundItem {
                visible: account.canCreateConversations
                width: parent.width
                height: Theme.itemSizeMedium
                onClicked: {
                    var dialog = pageStack.push(Qt.resolvedUrl("TextInputDialog.qml"), {
                        //: Dialog title: a new group conversation
                        title: qsTr("New group conversation"),
                        //: Text field label
                        label: qsTr("Name of the conversation")
                    })
                    dialog.accepted.connect(function() { creator.createGroup(dialog.text) })
                }
                Image {
                    id: groupIcon
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    source: "image://theme/icon-m-users"
                }
                Label {
                    anchors {
                        left: groupIcon.right
                        leftMargin: Theme.paddingLarge
                        verticalCenter: parent.verticalCenter
                    }
                    //: New conversation page
                    text: qsTr("New group conversation")
                    color: Theme.highlightColor
                }
            }

            BackgroundItem {
                visible: account.hasFeature("listable-rooms")
                width: parent.width
                height: Theme.itemSizeMedium
                onClicked: pageStack.push(Qt.resolvedUrl("OpenConversationsPage.qml"))
                Image {
                    id: openIcon
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    source: "image://theme/icon-m-chat"
                }
                Label {
                    anchors {
                        left: openIcon.right
                        leftMargin: Theme.paddingLarge
                        verticalCenter: parent.verticalCenter
                    }
                    //: New conversation page: conversations anyone on the server may join
                    text: qsTr("Open conversations")
                    color: Theme.highlightColor
                }
            }
        }

        section.property: "section"
        section.delegate: SectionHeader {
            text: section === "people"
                  //: Search results: users
                  ? qsTr("People")
                  //: Search results: groups and teams
                  : qsTr("Groups and teams")
        }

        delegate: PersonItem {
            // One person: a private conversation (the existing one, if any)
            onClicked: {
                page.actionError = ""
                if (model.source === "users")
                    creator.createOneToOne(model.id)
                else
                    creator.createGroup(model.label, model.id, model.source)
            }
        }

        ViewPlaceholder {
            enabled: list.count === 0 && !people.loading && page.searchText.trim() !== ""
            //: Nobody matches the search
            text: qsTr("Nobody found")
        }

        VerticalScrollDecorator {}
    }
}
