// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later
// First written by the same author for FjordTalk; licensed for FjordMeet
// under GPL-3.0-or-later by its copyright holder.

// Asks for a web address, and the text to show for it, for the link
// button of the rich text editor.
import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog

    property alias url: urlField.text
    property alias linkText: textField.text

    allowedOrientations: Orientation.All
    canAccept: urlField.text.trim().length > 0

    Column {
        width: parent.width

        DialogHeader {
            acceptText: qsTr("Insert")
            title: qsTr("Link")
        }

        TextField {
            id: urlField

            width: parent.width
            focus: true
            label: qsTr("Web address")
            placeholderText: "https://"
            inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
                              | Qt.ImhNoPredictiveText
            EnterKey.iconSource: "image://theme/icon-m-enter-next"
            EnterKey.onClicked: textField.forceActiveFocus()
        }

        TextField {
            id: textField

            width: parent.width
            label: qsTr("Text to show (optional)")
            placeholderText: label
            EnterKey.enabled: dialog.canAccept
            EnterKey.iconSource: "image://theme/icon-m-enter-accept"
            EnterKey.onClicked: dialog.accept()
        }
    }
}
