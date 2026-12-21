# FjordMeet

FjordMeet is a client for [Nextcloud Talk](https://github.com/nextcloud/spreed)
for Sailfish OS: conversations, chat, files, notifications, and audio and video
calls with the people on your own Nextcloud server. It is a native Silica app
that talks to the server through Talk's documented APIs.

**Early work.** Version 0.14.1 shows your conversations, lets you read them as new
messages come in and write, also offline: messages wait in an outbox. Pictures, files and
voice messages can be sent and opened, and other apps can share to a conversation.
Notifications come also while the app is closed (push with notify_push, else polling).
New conversations, participants and roles, archive, leave and delete. Polls, what is
shared in a conversation, message search and forwarding. "Is typing" with the
server's signaling server, and a test of calls in the web view
([docs/STOPPUNKT4.md](docs/STOPPUNKT4.md)). Incoming calls ring, with Answer and
Decline. Video and audio calls run in the server's call page in a web
view, with the camera and microphone given to your own server only. You can
log in with the QR code of an app password made on your server, scanned with
the camera (FjordMeet's own QR code reader). Emoji can be shown as
Twemoji pictures, with an emoji picker in the text editor: they are downloaded
only when turned on in Settings (CC-BY 4.0, not part of the package). My Account
shows your status and status message, which can be changed, and the space used. The plan
(in Norwegian) is in [docs/PLAN.md](docs/PLAN.md), and the mockups are in
[docs/mockups](docs/mockups).

FjordMeet is not made by or affiliated with Nextcloud GmbH. Nextcloud and
Nextcloud Talk are trademarks of Nextcloud GmbH.

## Requirements

Sailfish OS 5.0 or newer, and a Nextcloud server with the Talk app.

## Building

GitHub Actions builds the RPMs (aarch64 and armv7hl) on every push to `master`;
they are in the run's artifacts. Pushing a tag `vX.Y` also publishes them as a
release. The tag must match `Version` in `rpm/harbour-fjordmeet.spec`.

Locally, with the Sailfish SDK:

```
mb2 -t SailfishOS-5.0.0.43-aarch64 build
```

## Licence

GPL-3.0-or-later. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
