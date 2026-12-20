// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// Forwarding a message (0.10): pick the conversation. Text goes through
// the outbox; a shared file is shared again to the conversation chosen,
// with the message's text as its caption.
Page {
    id: page

    property string text
    property string filePath
    property string fileName
    // Called with the conversation's name after sending
    signal forwarded(string displayName)

    function forwardTo(token, displayName) {
        if (filePath !== "")
            files.forwardFile(token, filePath, text !== fileName ? text : "")
        else if (text.trim() !== "")
            outbox.sendText(token, text)
        forwarded(displayName)
        pageStack.pop()
    }

    allowedOrientations: Orientation.All

    SilicaListView {
        id: list
        anchors.fill: parent
        model: conversations

        header: Column {
            width: list.width
            PageHeader {
                //: Title when forwarding a message: choose where it goes
                title: qsTr("Forward to")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                text: page.filePath !== "" ? "📎 " + page.fileName : page.text
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
            }
            Item { width: 1; height: Theme.paddingLarge }
        }

        delegate: ConversationItem {
            enabled: !model.readOnly
            opacity: enabled ? 1 : Theme.opacityLow
            onClicked: page.forwardTo(model.token, model.displayName)
        }

        VerticalScrollDecorator {}
    }
}
