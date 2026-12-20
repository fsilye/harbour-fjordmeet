// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// Something shared to FjordMeet from another app (Gallery, Files, Camera,
// the browser): pick the conversation; files wait in the chat above the
// text field, to be sent with a message (0.11.3), and text goes through
// the outbox. Opens the chat afterwards.
Page {
    id: page

    // From ShareProvider.triggered: files (filePath) or text (data)
    property var resources: []

    readonly property int fileCount: {
        var n = 0
        for (var i = 0; i < resources.length; ++i)
            if (pathOf(resources[i]) !== "")
                ++n
        return n
    }

    function pathOf(resource) {
        if (typeof resource === "string")
            return resource.indexOf("/") === 0 || resource.indexOf("file://") === 0 ? resource : ""
        return resource && resource.filePath ? String(resource.filePath) : ""
    }
    function textOf(resource) {
        if (typeof resource === "string")
            return pathOf(resource) === "" ? resource : ""
        if (!resource || pathOf(resource) !== "")
            return ""
        var data = resource.data
        return data !== undefined && data !== null ? String(data) : ""
    }

    function shareTo(token, displayName) {
        for (var i = 0; i < resources.length; ++i) {
            var path = pathOf(resources[i])
            if (path !== "") {
                files.stage(token, path)
            } else {
                var text = textOf(resources[i])
                if (text.trim() !== "")
                    outbox.sendText(token, text)
            }
        }
        pageStack.replace(Qt.resolvedUrl("ChatPage.qml"), { token: token, displayName: displayName })
    }

    allowedOrientations: Orientation.All

    SilicaListView {
        id: list
        anchors.fill: parent
        model: account.state === Account.LoggedIn ? conversations : null

        header: PageHeader {
            //: Title when something is shared to the app: choose where it goes
            title: qsTr("Send to")
            description: page.fileCount > 0
                         //: Below "Send to": how many files are shared
                         ? qsTr("%n file(s)", "", page.fileCount)
                         //: Below "Send to": text is shared
                         : qsTr("Text")
        }

        delegate: ConversationItem {
            enabled: !model.readOnly
            opacity: enabled ? 1 : Theme.opacityLow
            onClicked: page.shareTo(model.token, model.displayName)
        }

        ViewPlaceholder {
            enabled: account.state !== Account.LoggedIn && account.state !== Account.Restoring
            //: Something was shared to the app before logging in
            text: qsTr("Log in to send")
            //: Something was shared to the app before logging in
            hintText: qsTr("Open FjordMeet and log in to your server first")
        }

        VerticalScrollDecorator {}
    }
}
