// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// Open conversations on the server that the user can join (0.9).
Page {
    id: page

    property string actionError

    allowedOrientations: Orientation.All

    OpenConversationsModel {
        id: open
    }

    Room {
        id: joiner
        property string name
        onActionDone: if (action === "join") pageStack.replace(Qt.resolvedUrl("ChatPage.qml"),
                                                                { token: token, displayName: name })
        //: Joining failed. %1 is the HTTP status or the server's error
        onActionFailed: if (action === "join") page.actionError = qsTr("Could not join (%1)").arg(detail)
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: open
        currentIndex: -1

        header: Column {
            width: list.width
            PageHeader {
                //: Title: conversations anyone on the server may join
                title: qsTr("Open conversations")
            }
            SearchField {
                width: parent.width
                //: Search among open conversations
                placeholderText: qsTr("Search")
                onTextChanged: open.search = text
            }
            Label {
                visible: text !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                text: page.actionError !== "" ? page.actionError : open.error
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.errorColor
            }
        }

        delegate: ListItem {
            contentHeight: Math.max(Theme.itemSizeMedium, texts.height + 2 * Theme.paddingMedium)
            onClicked: {
                page.actionError = ""
                joiner.name = model.displayName
                joiner.token = model.token
                joiner.join()
            }
            ConversationAvatar {
                id: avatar
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                token: model.token
                type: model.type
                name: model.name
                displayName: model.displayName
                avatarVersion: model.avatarVersion
            }
            Column {
                id: texts
                anchors {
                    left: avatar.right
                    leftMargin: Theme.paddingLarge
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    text: model.displayName
                    truncationMode: TruncationMode.Fade
                }
                Label {
                    visible: text !== ""
                    width: parent.width
                    text: model.description
                    maximumLineCount: 2
                    wrapMode: Text.Wrap
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
            }
        }

        ViewPlaceholder {
            enabled: list.count === 0 && !open.loading && open.error === ""
            //: No open conversations on the server
            text: qsTr("No open conversations")
        }

        BusyIndicator {
            anchors.centerIn: parent
            size: BusyIndicatorSize.Large
            running: list.count === 0 && open.loading
        }

        VerticalScrollDecorator {}
    }
}
