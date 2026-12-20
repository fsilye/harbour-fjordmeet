// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// One kind of what has been shared in a conversation (0.10, mockup E),
// newest first: tap a picture or file to open it, a poll to vote; the
// menu shows the message in the chat.
Page {
    id: page

    property string token
    property string objectType
    property string title
    property bool moderator: false
    property string fileError

    // Back to this conversation's chat, at the message
    function showInChat(messageId) {
        var chatPage = pageStack.find(function(p) {
            return p.hasOwnProperty("isChatPage") && p.token === page.token
        })
        if (chatPage) {
            pageStack.pop(chatPage)
            chatPage.showMessage(messageId)
        }
    }

    allowedOrientations: Orientation.All

    SharedItemsModel {
        id: shared
        token: page.token
        objectType: page.objectType
    }

    Connections {
        target: files
        onDownloadFailed: page.fileError = detail
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: shared

        header: Column {
            width: list.width
            PageHeader {
                title: page.title
            }
            Label {
                visible: page.fileError !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                //: %1 is the HTTP status or the network's error
                text: qsTr("Could not open the file (%1)").arg(page.fileError)
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.errorColor
            }
        }

        delegate: ListItem {
            id: entry
            contentHeight: Math.max(Theme.itemSizeMedium, texts.height + 2 * Theme.paddingSmall)
            readonly property bool picture: model.kind === "file" && model.file.preview === true
            property real downloadProgress: -1

            Connections {
                target: model.kind === "file" ? files : null
                onProgress: if (fileId === model.file.id) entry.downloadProgress = fraction
                onDownloaded: if (fileId === model.file.id) entry.downloadProgress = -1
                onDownloadFailed: if (fileId === model.file.id) entry.downloadProgress = -1
            }

            onClicked: {
                if (model.kind === "file") {
                    page.fileError = ""
                    entry.downloadProgress = 0
                    files.open(model.file.id, model.file.path, model.file.name, model.file.size)
                } else if (model.kind === "poll") {
                    pageStack.push(Qt.resolvedUrl("PollPage.qml"),
                                   { token: page.token, pollId: model.pollId, moderator: page.moderator })
                } else if (model.link) {
                    Qt.openUrlExternally(model.link)
                } else {
                    page.showInChat(model.messageId)
                }
            }

            menu: ContextMenu {
                MenuItem {
                    //: Shared items: go to the message in the chat
                    text: qsTr("Show in the chat")
                    onClicked: page.showInChat(model.messageId)
                }
                MenuItem {
                    visible: model.kind === "file"
                    //: Download the shared file to Downloads/FjordMeet
                    text: qsTr("Save the file")
                    onClicked: files.save(model.file.id, model.file.path, model.file.name, model.file.size)
                }
            }

            Item {
                id: thumb
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.itemSizeMedium - Theme.paddingSmall
                height: width
                Rectangle {
                    anchors.fill: parent
                    radius: Theme.paddingSmall
                    color: Theme.rgba(Theme.primaryColor, 0.08)
                }
                Image {
                    anchors.fill: parent
                    visible: entry.picture
                    asynchronous: true
                    fillMode: Image.PreserveAspectCrop
                    clip: true
                    sourceSize.width: 128
                    sourceSize.height: 128
                    source: entry.picture && account.server !== ""
                            ? account.server + "/index.php/core/preview?fileId=" + model.file.id + "&x=128&y=128&a=0"
                            : ""
                }
                Label {
                    visible: !entry.picture
                    anchors.centerIn: parent
                    font.pixelSize: Theme.fontSizeLarge
                    text: {
                        switch (model.kind) {
                        case "poll": return "📊"
                        case "location": return "📍"
                        case "deckcard": return "🗂"
                        case "file":
                            if (page.objectType === "voice" || page.objectType === "audio"
                                    || page.objectType === "recording")
                                return "🎵"
                            return "📎"
                        }
                        return "💬"
                    }
                }
                ProgressCircle {
                    visible: entry.downloadProgress >= 0
                    anchors.centerIn: parent
                    width: parent.width / 2
                    height: width
                    value: entry.downloadProgress
                }
            }

            Column {
                id: texts
                anchors {
                    left: thumb.right
                    leftMargin: Theme.paddingMedium
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    text: model.name !== undefined && model.name !== "" ? model.name : model.text
                    truncationMode: TruncationMode.Fade
                    color: entry.highlighted ? Theme.highlightColor : Theme.primaryColor
                }
                Label {
                    width: parent.width
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                    text: {
                        var parts = [model.actorName, Format.formatDate(model.timestamp, Formatter.DurationElapsed)]
                        if (model.kind === "file" && model.file.size > 0)
                            parts.push(Format.formatFileSize(model.file.size))
                        return parts.filter(function(s) { return s }).join(" · ")
                    }
                }
            }
        }

        onAtYEndChanged: if (atYEnd && shared.count > 0) shared.fetchMore()

        footer: Item {
            width: list.width
            height: shared.loading && shared.count > 0 ? Theme.itemSizeMedium : 0
            BusyIndicator {
                anchors.centerIn: parent
                running: parent.height > 0
                size: BusyIndicatorSize.Small
            }
        }

        BusyIndicator {
            anchors.centerIn: parent
            running: shared.loading && shared.count === 0
            size: BusyIndicatorSize.Large
        }

        ViewPlaceholder {
            enabled: !shared.loading && shared.count === 0
            text: shared.error !== ""
                  //: Shared items could not be fetched
                  ? qsTr("Could not fetch what is shared")
                  //: Nothing of this kind has been shared
                  : qsTr("Nothing shared yet")
            hintText: shared.error
        }

        VerticalScrollDecorator {}
    }
}
