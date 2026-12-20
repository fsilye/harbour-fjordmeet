// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// A conversation's picture as a circle: the one the server makes for the
// conversation (Talk 17 and newer), else the other user's picture in a
// one-to-one conversation, else the first letter of the name. A dot shows
// the other user's status, or a call in progress.
Item {
    id: avatar

    property string token
    property int type
    property string name          // one-to-one: the other user's id
    property string displayName
    property string avatarVersion
    property string status        // online, away, dnd, offline
    property bool hasCall
    property int size: Theme.iconSizeMedium

    width: size
    height: size

    readonly property bool serverAvatars: account.talkFeatures.indexOf("avatar") >= 0
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: Theme.rgba(Theme.highlightBackgroundColor, 0.5)
        Label {
            visible: picture.status !== Image.Ready
            anchors.centerIn: parent
            text: avatar.displayName.charAt(0).toUpperCase()
            font.pixelSize: avatar.size / 2
            font.bold: true
        }
    }

    Image {
        id: picture
        anchors.fill: parent
        visible: false
        asynchronous: true
        fillMode: Image.PreserveAspectCrop
        sourceSize.width: 2 * avatar.size
        sourceSize.height: 2 * avatar.size
        // The login is added by the app's network factory
        source: {
            if (account.server === "" || avatar.token === "")
                return ""
            if (avatar.serverAvatars)
                return account.server + "/ocs/v2.php/apps/spreed/api/v1/room/" + avatar.token
                        + "/avatar" + (avatar.dark ? "/dark" : "")
                        + "?v=" + encodeURIComponent(avatar.avatarVersion)
            if (avatar.type === 1 && avatar.name !== "")
                return account.server + "/index.php/avatar/" + encodeURIComponent(avatar.name) + "/128"
            return ""
        }
    }

    ShaderEffect {
        anchors.fill: parent
        visible: picture.status === Image.Ready
        property variant source: picture
        fragmentShader: "
            varying highp vec2 qt_TexCoord0;
            uniform sampler2D source;
            uniform lowp float qt_Opacity;
            void main() {
                highp float d = distance(qt_TexCoord0, vec2(0.5));
                gl_FragColor = texture2D(source, qt_TexCoord0) * qt_Opacity * (1.0 - smoothstep(0.47, 0.5, d));
            }"
    }

    // Status or call: a dot at the lower right, with a ring against the picture
    Rectangle {
        readonly property color dotColor: {
            if (avatar.hasCall) return "#3fb950"
            switch (avatar.status) {
            case "online": return "#3fb950"
            case "away": return "#e3a008"
            case "dnd": return "#e5484d"
            default: return "transparent"
            }
        }
        visible: dotColor != "transparent"
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        width: Math.round(avatar.size * (avatar.hasCall ? 0.36 : 0.28))
        height: width
        radius: width / 2
        color: dotColor
        border.width: Math.max(2, Math.round(avatar.size / 24))
        border.color: Theme.rgba(Theme.highlightDimmerColor, 1.0)
    }
}
