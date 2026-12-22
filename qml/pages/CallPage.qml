// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.WebView 1.0
import Sailfish.WebView.Popups 1.0
import QtMultimedia 5.6
import Nemo.KeepAlive 1.2
import FjordMeet 1.0

// A call (way A, 0.11 test page; real calls since 0.12, video in 0.13):
// the server's own call page in the Sailfish web view (Gecko). FjordMeet
// answers the page's request for microphone and camera itself, for its
// own server: microphone and the camera chosen in Settings. An audio call
// (0.14.2) asks Talk's page itself to start with the camera off, as Talk
// does when the user turns it off there: the page keeps that per
// conversation in its own storage ("videoDisabled_<token>", read when the
// call is joined). Refusing the camera instead left audio calls without a
// connection. A call we start rings (ring-back tone) until someone else is
// in it. Talk's page doesn't join a call by itself: FjordMeet presses its
// join button, and the one in its media settings window, until the server
// says we are in the call (0.14.3). A bar at the top shows who, how long, and
// Leave; with testBar the measurements of stop point 4 instead. The first
// time, log in to the server in the web view; it remembers the login.
WebViewPage {
    id: page

    property string token
    property string displayName
    // Start with the camera (a video call) or without (an audio call)
    property bool video: true
    // The measuring bar of stop point 4 (the test page in the chat pulley)
    property bool testBar: true
    // A call we start: the ring-back tone plays until someone else joins
    property bool ringBack: false
    readonly property bool ringing: ringBack && !answered && ringTimer.running
    property bool answered: false

    property int seconds: 0

    allowedOrientations: Orientation.All
    // Swiping back would end the call by mistake: Leave does it
    backNavigation: testBar

    function leave() {
        var below = pageStack.previousPage(page)
        if (below)
            pageStack.pop(below)
        else
            pageStack.pop()
    }

    function host(url) {
        return String(url).replace(/^[a-z]+:\/\//, "").replace(/[\/:].*$/, "").toLowerCase()
    }

    // The index of the wanted camera: Gecko names the front camera
    // "secondary" and the rear one "primary"
    function cameraIndex(names) {
        var wanted = settings.callCamera === "rear" ? "primary" : "secondary"
        for (var i = 0; i < names.length; i++)
            if (String(names[i]).indexOf(wanted) >= 0)
                return i
        return 0
    }

    // The page asks for media devices (Sailfish.WebView's webrtc request)
    function answerDevices(request) {
        var devices = request.devices || {}
        var origin = page.host(request.origin)
        if (origin === "" || origin !== page.host(account.server)) {
            console.log("call: devices refused for", request.origin)
            request.rejected()
            return
        }
        var choices = {}
        if ("microphone" in devices)
            choices.microphone = 0
        // Also in an audio call: Talk asks for both, and keeps the camera
        // off itself (setVideoChoice)
        if ("camera" in devices)
            choices.camera = page.cameraIndex(devices.camera)
        console.log("call: devices", JSON.stringify(devices), "->", JSON.stringify(choices))
        if (Object.keys(choices).length === 0) {
            request.rejected()
            return
        }
        request.choices = choices
        request.accepted()
    }

    // Talk's page reads this when the call is joined: an audio call starts
    // with the camera off, a video call with it on. The key is the page's
    // storage name ("talk" scope, persistent) in the two forms it has had
    function setVideoChoice() {
        var script = "(function(token, off) {"
                + " var keys = ['nextcloud_per_' + btoa('talk') + '_videoDisabled_' + token,"
                + " 'nextcloud_per_talk_videoDisabled_' + token];"
                + " for (var i = 0; i < keys.length; i++) {"
                + " if (off) localStorage.setItem(keys[i], 'true'); else localStorage.removeItem(keys[i]); }"
                + " return off; })(" + JSON.stringify(page.token) + ", " + (page.video ? "false" : "true") + ")"
        web.runJavaScript(script, function(result) {
            console.log("call: camera off at the start:", result)
        }, function(error) {
            console.log("call: could not set the camera choice:", error)
        })
    }

    // Who is in the call: me (joining) and the others (ringing)
    ParticipantsModel {
        id: participants
        token: page.testBar ? "" : page.token
        onCountChanged: {
            if (othersInCall > 0)
                page.answered = true
            if (meInCall && page.joining) {
                console.log("call: in the call")
                page.joining = false
            }
        }
    }

    Timer {
        interval: page.joining ? 2000 : 3000
        repeat: true
        running: page.ringing || page.joining
        onTriggered: participants.refresh()
    }

    // Pressing Talk's join buttons: from the page being loaded until we
    // are in the call, at most a minute. The buttons are found by their
    // class names in the page ("join-call", in the top bar and in the
    // media settings window); "none" means the page has none now (still
    // loading, or the login page)
    property bool joining: false
    property int joinTries: 0
    property real lastTopClick: 0
    function pressJoin() {
        var script = "(function() {"
                + " function usable(b) { return b && b.tagName === 'BUTTON' && !b.disabled && b.offsetParent !== null; }"
                + " var m = document.querySelector('.media-settings button.join-call');"
                + " if (usable(m)) { m.click(); return 'media'; }"
                + " var all = document.querySelectorAll('button.join-call, .join-call-actions--split button');"
                + " for (var i = 0; i < all.length; i++) {"
                + " if (all[i].closest && all[i].closest('.media-settings')) continue;"
                + " if (usable(all[i])) return 'top'; }"
                + " return 'none'; })()"
        web.runJavaScript(script, function(result) {
            if (result === "top") {
                var now = Date.now()
                if (now - page.lastTopClick < 5000)
                    return // the media settings window may be on its way
                page.lastTopClick = now
                web.runJavaScript("(function() {"
                        + " var all = document.querySelectorAll('button.join-call, .join-call-actions--split button');"
                        + " for (var i = 0; i < all.length; i++) {"
                        + " var b = all[i];"
                        + " if (b.closest && b.closest('.media-settings')) continue;"
                        + " if (!b.disabled && b.offsetParent !== null) { b.click(); return true; } }"
                        + " return false; })()")
            }
            if (result !== "none" || page.joinTries % 10 === 0)
                console.log("call: join button", result, "try", page.joinTries)
        }, function(error) {
            console.log("call: could not look for the join button:", error)
        })
    }

    Timer {
        interval: 1000
        repeat: true
        running: page.joining
        onTriggered: {
            if (++page.joinTries > 60) {
                console.log("call: not in the call after a minute; join in the page")
                page.joining = false
                return
            }
            page.pressJoin()
        }
    }

    // Nobody answers: the tone stops after a minute, the call stays open
    Timer {
        id: ringTimer
        interval: 60000
        running: page.ringBack
    }

    SoundEffect {
        id: ringTone
        source: Qt.resolvedUrl("../sounds/ringback.wav")
        loops: SoundEffect.Infinite
        volume: 0.6
    }

    onRingingChanged: {
        if (ringing)
            ringTone.play()
        else
            ringTone.stop()
    }

    CallMeter {
        id: meter
        Component.onCompleted: if (page.testBar) checkServer(page.token)
    }

    Timer {
        interval: 1000
        repeat: true
        running: !page.testBar
        onTriggered: page.seconds++
    }

    // The call is open: no ringing for it; the cover shows it
    Component.onCompleted: {
        notifier.callStarted(page.token, page.displayName, page.video)
        if (page.ringing)
            ringTone.play()
    }
    Component.onDestruction: {
        ringTone.stop()
        notifier.callEnded(page.token)
    }

    Connections {
        target: notifier
        onHangupRequested: page.leave()
    }

    DisplayBlanking {
        preventBlanking: page.status === PageStatus.Active && (meter.running || !page.testBar)
    }

    function duration(s) {
        var h = Math.floor(s / 3600)
        var m = Math.floor(s / 60) % 60
        var r = s % 60
        return (h > 0 ? h + ":" + (m < 10 ? "0" : "") : "") + m + ":" + (r < 10 ? "0" : "") + r
    }

    // The call bar: who, how long, Leave
    Rectangle {
        id: callBar
        visible: !page.testBar
        width: parent.width
        height: visible ? Theme.itemSizeSmall : 0
        color: Theme.rgba(Theme.highlightDimmerColor, 0.9)
        z: 1

        Label {
            anchors {
                left: parent.left
                leftMargin: Theme.horizontalPageMargin
                right: leaveButton.left
                rightMargin: Theme.paddingMedium
                verticalCenter: parent.verticalCenter
            }
            truncationMode: TruncationMode.Fade
            font.pixelSize: Theme.fontSizeSmall
            color: Theme.highlightColor
            text: (page.video ? "🎥 " : "📞 ") + page.displayName + " · " + page.duration(page.seconds)
        }

        BackgroundItem {
            id: leaveButton
            anchors {
                right: parent.right
                rightMargin: Theme.horizontalPageMargin - Theme.paddingMedium
                verticalCenter: parent.verticalCenter
            }
            width: leaveLabel.implicitWidth + 2 * Theme.paddingLarge
            height: Theme.itemSizeExtraSmall
            onClicked: page.leave()
            Rectangle {
                anchors.fill: parent
                radius: height / 2
                color: parent.down ? "#a83232" : "#d64545"
            }
            Label {
                id: leaveLabel
                anchors.centerIn: parent
                //: Call bar: leave the call and close the call page
                text: qsTr("Leave")
                font.pixelSize: Theme.fontSizeSmall
                font.bold: true
                color: "white"
            }
        }
    }

    // The measuring bar of stop point 4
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

    // Answers the page's camera and microphone request without a dialog
    Component {
        id: devicesRequest
        Item {
            id: request
            // As Sailfish.WebView's WebrtcPermissionInterface
            property string origin
            property var devices
            property bool rememberValue: false
            property var choices: ({})
            signal accepted()
            signal rejected()
            visible: false
            // After PopupOpener has connected to accepted / rejected
            Timer {
                interval: 0
                running: true
                onTriggered: page.answerDevices(request)
            }
        }
    }

    WebView {
        id: web
        anchors {
            top: page.testBar ? bar.bottom : callBar.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        url: account.server + "/index.php/call/" + page.token
        onLoadedChanged: {
            if (!loaded)
                return
            page.setVideoChoice()
            if (!page.testBar && !participants.meInCall) {
                page.joinTries = 0
                page.joining = true
            }
        }
        popupProvider: PopupProvider {
            webrtcPermissionPopup: devicesRequest
        }
    }
}
