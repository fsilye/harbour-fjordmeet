// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.WebView 1.0
import Nemo.KeepAlive 1.2
import FjordMeet 1.0

// Stop point 4, way A (0.11): the server's own call page in the Sailfish
// web view (Gecko), with microphone and camera, and the measurements on a
// bar at the top. The first time, log in to the server in the web view;
// it remembers the login. Only a test: the decision between ways A, B and
// C is written down in docs/STOPPUNKT4.md.
WebViewPage {
    id: page

    property string token
    property string displayName
    // The measuring bar of stop point 4; off for calls from Call / Answer (0.12)
    property bool testBar: true

    allowedOrientations: Orientation.All

    CallMeter {
        id: meter
        Component.onCompleted: checkServer(page.token)
    }

    // The call is open: no more ringing for it
    Component.onCompleted: if (notifier.ringingToken === page.token) notifier.stopRinging()

    DisplayBlanking {
        preventBlanking: page.status === PageStatus.Active && (meter.running || !page.testBar)
    }

    function duration(s) {
        var m = Math.floor(s / 60)
        var r = s % 60
        return m + ":" + (r < 10 ? "0" : "") + r
    }

    Rectangle {
        id: bar
        visible: page.testBar
        width: parent.width
        height: visible ? Theme.itemSizeSmall : 0
        color: Theme.rgba(Theme.highlightDimmerColor, 0.9)
        z: 1

        IconButton {
            id: measureButton
            anchors.verticalCenter: parent.verticalCenter
            x: Theme.paddingSmall
            icon.source: meter.running ? "image://theme/icon-m-pause" : "image://theme/icon-m-play"
            onClicked: meter.running = !meter.running
        }

        BackgroundItem {
            anchors {
                left: measureButton.right
                right: parent.right
                top: parent.top
                bottom: parent.bottom
            }
            onClicked: pageStack.push(Qt.resolvedUrl("CallMeterPage.qml"), { meter: meter, displayName: page.displayName })
            Label {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - Theme.paddingMedium
                truncationMode: TruncationMode.Fade
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.highlightColor
                text: meter.seconds === 0 && !meter.running
                      //: Call test bar before measuring: tap play to start
                      ? qsTr("Tap ▶ to measure · tap here for the results")
                      //: Call test bar: duration, app CPU, traffic in and out, battery. Keep it short
                      : qsTr("%1 · CPU %2 % · ↓%3 ↑%4 kbit/s · 🔋%5 %")
                        .arg(page.duration(meter.seconds))
                        .arg(Math.round(meter.appCpu))
                        .arg(Math.round(meter.receiveKbps))
                        .arg(Math.round(meter.sendKbps))
                        .arg(meter.batteryNow < 0 ? "?" : meter.batteryNow)
            }
        }
    }

    WebView {
        id: web
        anchors {
            top: bar.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        url: account.server + "/index.php/call/" + page.token
    }
}
