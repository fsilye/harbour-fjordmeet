// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// Searching a conversation's messages (0.10): what is on the phone shows
// at once, the server adds older messages. Tap a result to see it in the chat.
Page {
    id: page

    property string token
    property string displayName
    property string searchText
    // Called with the message id of the result tapped
    signal chosen(var messageId)

    allowedOrientations: Orientation.All

    MessageSearchModel {
        id: results
        token: page.token
        term: page.searchText
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: results
        currentIndex: -1

        header: Column {
            width: list.width
            PageHeader {
                //: Title of the message search page
                title: qsTr("Search messages")
                description: page.displayName
            }
            SearchField {
                width: parent.width
                //: Placeholder of the message search field
                placeholderText: qsTr("Search")
                inputMethodHints: Qt.ImhNoPredictiveText
                focus: true
                onTextChanged: page.searchText = text
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: focus = false
            }
            Label {
                visible: results.serverError !== "" && page.searchText.trim().length >= 2
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                //: The server's search failed; %1 is why
                text: qsTr("Only messages on the phone are searched (%1)").arg(results.serverError)
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryHighlightColor
            }
        }

        delegate: BackgroundItem {
            width: list.width
            height: resultColumn.height + 2 * Theme.paddingMedium
            onClicked: {
                page.chosen(model.messageId)
                pageStack.pop()
            }
            Column {
                id: resultColumn
                x: Theme.horizontalPageMargin
                y: Theme.paddingMedium
                width: parent.width - 2 * x
                Label {
                    width: parent.width
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryHighlightColor
                    text: model.actorName + " · " + Format.formatDate(model.timestamp, Formatter.TimepointRelative)
                }
                Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    textFormat: Text.StyledText
                    text: Theme.highlightText(model.text, page.searchText.trim(), Theme.highlightColor)
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.primaryColor
                }
            }
        }

        footer: Item {
            width: list.width
            height: results.loading || results.canFetchMore ? Theme.itemSizeMedium : 0
            BusyIndicator {
                anchors.centerIn: parent
                running: results.loading
                size: BusyIndicatorSize.Small
            }
            Button {
                visible: results.canFetchMore
                anchors.centerIn: parent
                //: Message search: fetch more results from the server
                text: qsTr("More results")
                onClicked: results.fetchMoreFromServer()
            }
        }

        ViewPlaceholder {
            enabled: results.count === 0 && !results.loading && page.searchText.trim().length >= 2
            //: Message search found nothing
            text: qsTr("No messages found")
        }

        VerticalScrollDecorator {}
    }
}
