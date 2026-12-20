// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// Every feature the server's Talk reports (0.12.4), from the account page
Page {
    allowedOrientations: Orientation.All

    SilicaListView {
        anchors.fill: parent
        model: account.talkFeatures.slice().sort()
        header: PageHeader {
            //: Title of the list of the server's Talk features
            title: qsTr("Talk features")
            description: "Talk " + account.talkVersion
        }
        delegate: Label {
            x: Theme.horizontalPageMargin
            width: ListView.view.width - 2 * x
            height: Theme.itemSizeExtraSmall
            verticalAlignment: Text.AlignVCenter
            truncationMode: TruncationMode.Fade
            text: modelData
            font.pixelSize: Theme.fontSizeSmall
        }
        VerticalScrollDecorator {}
    }
}
