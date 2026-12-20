// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Share 1.0
import FjordMeet 1.0
import "pages"

ApplicationWindow {
    id: app

    initialPage: Component { ConversationsPage {} }
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    allowedOrientations: defaultAllowedOrientations

    // Logging in: the server's login page opens in the browser
    Connections {
        target: account
        onOpenBrowser: Qt.openUrlExternally(url)
    }

    // Shared from Gallery, Files, Camera etc. (the .desktop file's
    // X-Share-Methods): choose the conversation
    ShareProvider {
        method: "fjordmeet"
        registerName: true
        capabilities: ["*"]
        onTriggered: {
            appService.requestShow()
            activate()
            pageStack.push(Qt.resolvedUrl("pages/SharePage.qml"), { resources: resources },
                           PageStackAction.Immediate)
        }
    }

    // From a notification (main.cpp): the conversation on top of the list;
    // reply: with the text field ready. Waits for the stored account.
    property var pending: null
    function openConversation(token, reply) {
        if (account.state === Account.Restoring) {
            pending = { token: token, reply: reply }
            return
        }
        pending = null
        if (!account.loggedIn)
            return
        var current = pageStack.currentPage
        if (current && current.token === token && current.hasOwnProperty("canWrite")) {
            if (reply)
                current.focusInput()
            return
        }
        var list = pageStack.find(function(page) { return page.hasOwnProperty("isConversationList") })
        if (list)
            pageStack.pop(list, PageStackAction.Immediate)
        var c = conversations.find(token)
        pageStack.push(Qt.resolvedUrl("pages/ChatPage.qml"),
                       { token: token, displayName: c.displayName, readOnly: c.readOnly,
                         focusOnOpen: reply }, PageStackAction.Immediate)
    }
    // Answer on an incoming call (0.12): its chat, and the call on top
    function openCall(token) {
        if (account.state === Account.Restoring) {
            pending = { token: token, reply: false, call: true }
            return
        }
        openConversation(token, false)
        var current = pageStack.currentPage
        if (current && current.hasOwnProperty("isChatPage"))
            current.openCall()
    }
    Connections {
        target: account
        onStateChanged: {
            if (app.pending && account.state !== Account.Restoring) {
                if (app.pending.call)
                    app.openCall(app.pending.token)
                else
                    app.openConversation(app.pending.token, app.pending.reply)
            }
        }
    }

    // Back to the front after a while: fetch what has changed
    Connections {
        target: Qt.application
        onStateChanged: if (Qt.application.state === Qt.ApplicationActive) sync.syncIfStale()
    }
}
