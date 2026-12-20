// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import "pages"

ApplicationWindow {
    initialPage: Component { ConversationsPage {} }
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    allowedOrientations: defaultAllowedOrientations

    // Logging in: the server's login page opens in the browser
    Connections {
        target: account
        onOpenBrowser: Qt.openUrlExternally(url)
    }

    // Back to the front after a while: fetch what has changed
    Connections {
        target: Qt.application
        onStateChanged: if (Qt.application.state === Qt.ApplicationActive) sync.syncIfStale()
    }
}
