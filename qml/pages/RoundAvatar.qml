// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// A user's picture from the server as a circle, with the first letter of
// the name until it has loaded. The ring keeps overlapping faces apart.
Item {
    id: avatar

    property string uid
    property string name
    property int size: Theme.iconSizeSmallPlus
    property color ringColor: Theme.rgba(Theme.highlightDimmerColor, 1.0)

    width: size
    height: size

    Rectangle {
        anchors.centerIn: parent
        width: parent.width + 4
        height: width
        radius: width / 2
        color: avatar.ringColor
    }

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: Theme.rgba(Theme.highlightBackgroundColor, 0.5)
        Label {
            visible: picture.status !== Image.Ready
            anchors.centerIn: parent
            text: (avatar.name || avatar.uid).charAt(0).toUpperCase()
            font.pixelSize: Math.max(Theme.fontSizeTiny, avatar.size / 2)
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
        // Nextcloud serves square pictures; the login is added by the app's network factory
        source: avatar.uid !== "" && account.server !== ""
                ? account.server + "/index.php/avatar/" + encodeURIComponent(avatar.uid) + (avatar.size > 64 ? "/256" : "/64")
                : ""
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
}
