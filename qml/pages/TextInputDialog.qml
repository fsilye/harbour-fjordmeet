// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// Asks for one text: a conversation's name or description (0.9).
Dialog {
    id: dialog

    property string title
    property string label
    property alias text: field.text
    // An empty text is allowed (e.g. no description)
    property bool allowEmpty: false

    allowedOrientations: Orientation.All
    canAccept: allowEmpty || field.text.trim().length > 0

    Column {
        width: parent.width

        DialogHeader {
            title: dialog.title
        }

        TextArea {
            id: field
            width: parent.width
            focus: true
            label: dialog.label
            placeholderText: dialog.label
        }
    }
}
