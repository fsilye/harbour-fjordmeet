// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// The measurements of a test call (stop point 4, 0.11), with notes, to copy
// into docs/STOPPUNKT4.md.
Page {
    id: page

    property CallMeter meter
    property string displayName

    allowedOrientations: Orientation.All

    function duration(s) {
        var m = Math.floor(s / 60)
        var r = s % 60
        return m + " min " + (r < 10 ? "0" : "") + r + " s"
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                //: Call test: forget the measurements and start again
                text: qsTr("Start again")
                onClicked: page.meter.reset()
            }
            MenuItem {
                //: Call test: copy the measurements and notes as text
                text: qsTr("Copy the results")
                onClicked: {
                    Clipboard.text = page.meter.report(notes.text)
                    //: After copying the call test's results
                    copied.text = qsTr("Copied. Paste it into docs/STOPPUNKT4.md or a message.")
                }
            }
        }

        Column {
            id: column
            width: parent.width

            PageHeader {
                //: Title of the call test's results
                title: qsTr("Call measurements")
                description: page.displayName
            }

            DetailItem {
                //: Call test: how long it has measured
                label: qsTr("Duration")
                value: page.duration(page.meter.seconds) + (page.meter.running ? " ▶" : "")
            }
            DetailItem {
                //: Call test: whether the server has a signaling server (HPB)
                label: qsTr("Signaling server (HPB)")
                value: page.meter.signalingMode === "external"
                       //: Call test: there is a signaling server
                       ? qsTr("Yes")
                       : page.meter.signalingMode === "internal"
                         //: Call test: no signaling server
                         ? qsTr("No")
                         : "?"
            }
            DetailItem {
                //: Call test: how many STUN and TURN servers the server gives
                label: qsTr("STUN / TURN")
                value: page.meter.stunServers + " / " + page.meter.turnServers
            }
            DetailItem {
                //: Call test: the app's processor use
                label: qsTr("App CPU")
                //: Call test: %1 now, %2 on average, in per cent of one core; %3 cores
                value: qsTr("%1 % (average %2 %) of one of %3 cores")
                       .arg(Math.round(page.meter.appCpu)).arg(Math.round(page.meter.appCpuAverage)).arg(page.meter.cores)
            }
            DetailItem {
                //: Call test: the whole phone's processor use
                label: qsTr("Phone CPU")
                //: Call test: %1 now, %2 on average
                value: qsTr("%1 % (average %2 %)").arg(Math.round(page.meter.phoneCpu)).arg(Math.round(page.meter.phoneCpuAverage))
            }
            DetailItem {
                //: Call test: the app's memory
                label: qsTr("Memory")
                //: Call test: %1 now, %2 the most, in megabytes
                value: qsTr("%1 MB (peak %2 MB)").arg(page.meter.memoryMb).arg(page.meter.memoryPeakMb)
            }
            DetailItem {
                //: Call test: the network interface with the traffic (wlan0 is wifi, rmnet… mobile)
                label: qsTr("Network")
                value: page.meter.interfaceName || "–"
            }
            DetailItem {
                //: Call test: traffic now
                label: qsTr("Now")
                value: "↓ " + Math.round(page.meter.receiveKbps) + "  ↑ " + Math.round(page.meter.sendKbps) + " kbit/s"
            }
            DetailItem {
                //: Call test: all traffic while measuring
                label: qsTr("In all")
                value: "↓ " + page.meter.receivedMb.toFixed(1) + "  ↑ " + page.meter.sentMb.toFixed(1) + " MB"
            }
            DetailItem {
                //: Call test: battery at the start and now
                label: qsTr("Battery")
                value: (page.meter.batteryStart < 0 ? "?" : page.meter.batteryStart) + " % → "
                       + (page.meter.batteryNow < 0 ? "?" : page.meter.batteryNow) + " %"
            }

            TextArea {
                id: notes
                width: parent.width
                //: Call test: what the user notes about the call
                label: qsTr("Notes")
                //: Call test: placeholder of the notes
                placeholderText: qsTr("Wifi or mobile, one-to-one or group, sound and picture quality, breaks…")
            }

            Label {
                id: copied
                visible: text !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
            }
        }

        VerticalScrollDecorator {}
    }
}
