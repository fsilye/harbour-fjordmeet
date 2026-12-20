# Rules for this project

## Facts

- **What:** FjordMeet (`harbour-fjordmeet`), a native Sailfish OS client for Nextcloud Talk (the spreed app on Nextcloud servers): conversations, chat, files, notifications, audio and video calls. Plan: `docs/PLAN.md` (Norwegian), mockups in `docs/mockups/`. Built like FjordBoard (`~/Github/harbour-fjordboard`): reuse its account, database and Markdown code.
- **Licence:** GPL-3.0-or-later. Every source file starts with the copyright line and the SPDX line. Keep `NOTICE` and the About page complete; every third-party library goes into `NOTICE` with its licence.
- **Clean of AGPL:** talk to the server only through Talk's documented APIs (`docs/` in nextcloud/spreed) and Nextcloud's own APIs. Never copy code, CSS, texts, icons or other artwork from Talk/spreed (AGPL-3.0), Talk Desktop (AGPL-3.0) or Nextcloud, and never bundle Talk's web JavaScript in the app (that would make the app AGPL); showing the server's own pages in a WebView is fine. Nextcloud Talk for Android (GPL-3.0-or-later) may be used; code taken from it is credited in `NOTICE`. Keep blizzz/harbour-nextcloud-talk out until its licence has been checked.
- **Names:** never "Nextcloud" or "Talk" in the app's name, icon or package. Use them only to say what the app works with, with the line "not made by or affiliated with Nextcloud GmbH".
- **Look:** as native as possible: Silica components and patterns, the system's icons. No background of our own: the user's Ambience shows.
- **Icon:** proposal D (A + B: two speech bubbles, a video camera in the front one), chosen by the user 20 Dec 2026; see `docs/design/icon-proposals-2.png`. Drawn by `tools/render-icon.py` (`CHOSEN = "D"`); change the shapes there, never the PNGs by hand.
- **Toolchain:** Qt 5.6, C++17, Silica, CMake. No `QStringView`, `QRandomGenerator` or `QOverload`. Qt 5.6 can't show Markdown. No `Text.topPadding`/`bottomPadding`, no `FontMetrics` with `import QtQuick 2.0`.
- **Check the QML:** the SDK has no qmllint. `tools/check-qml.sh <empty dir>` compiles every QML file against Qt 5.6 and Silica; register new C++ types in `tools/qmlcheck.cpp` too. It only compiles: to see a page run (e.g. a delegate with a `ListModel` of test data), create it with `QQmlComponent` under `QT_QPA_PLATFORM=minimal` and set `QT_LOGGING_TO_CONSOLE=1`, or `console.warn` goes to the journal.
- **Tests:** `tools/run-tests.sh <empty dir>` runs `tests/store_test.cpp` (database and message text) and `tests/messageformat_test.cpp` with Qt 5.6 and SQLite from the SDK.
- **Qt 5.6 network:** `sendCustomRequest` takes a body only as a `QIODevice` (a `QBuffer`). Build form bodies with `QUrl::toPercentEncoding`, not `QUrlQuery` (it leaves `+` and `&` in values).
- **Long chats:** keep `MessageItem.qml` light (no Loaders, no JavaScript per message); format text in C++ (`messageformat`). The About page pulley has a scroll test with 5000 messages and a frame meter.
- **Platform:** Sailfish OS 5.0 or newer (`versions.env`), aarch64 and armv7hl.
- **Versions:** plan stage N is version 0.N, fixes are 0.N.1, 0.N.2. Each updates `Version:` in `rpm/harbour-fjordmeet.spec` and adds an entry at the top of `rpm/harbour-fjordmeet.changes`.
- **Texts:** English with `qsTr()` and a `//:` comment for translators; Norwegian Bokmål now, Finnish, Swedish and German later (stage 17). Files in `translations/`, and a `Comment[xx]` line for each language in the `.desktop` file.
- **Sailjail:** ask only for permissions that are used. The app writes only to its own folders (`io.github.fsilye/harbour-fjordmeet`).
- **Git:** commit locally; the user pushes (GitHub Desktop). GitHub Actions builds the RPMs.

## Layout

| Path | Contents |
|---|---|
| `src/` | The app's C++: `account` (login, capabilities), `secretstore`, `authnetwork` (login for pictures QML loads), `store` (SQLite), `syncengine` (fetches from the server, log category `fjordmeet.sync`), `conversationsmodel`, `chatmodel` (one conversation's messages, log category `fjordmeet.chat`), `messageformat` (Markdown and placeholders to `Text.StyledText`, once per message), `framemeter` (scroll test), `outbox` (sends in order, also what was written offline; a lost answer is checked by referenceId before sending again, log category `fjordmeet.outbox`), `mentionsmodel` (@ suggestions), `files` (download, upload to the Talk folder by WebDAV and share to the conversation, log category `fjordmeet.files`), `filenames` (safe and numbered names, tested), `voicerecorder` (voice messages, Qt Multimedia), `richtexthelper` (rich text editor, first written for FjordTalk by the same author, GPL here), `settings` (QSettings), `notifier` (Nemo notifications from the server's notifications API, notify_push websocket or keepalive polling, log category `fjordmeet.notify`), `appservice` (D-Bus service io.github.fsilye.harbour-fjordmeet: one instance, notification actions), `ocs` (OCS calls with the account; `ocsform.cpp` form bodies, tested), `room` (one conversation's settings and actions, creating conversations, log category `fjordmeet.room`), `participantsmodel`, `peoplemodel` (autocomplete for people, groups, teams), `openconversationsmodel` (listed rooms), `poll` (one poll: read, vote, close), `shareditemsmodel` (what is shared, by kind), `messagesearchmodel` (search on the phone, then the server, log category `fjordmeet.search`), `sharedformat` (reading shared items and search results, tested), `signaling` ("is typing" over the signaling server HPB, log category `fjordmeet.signaling`), `signalingformat` (its messages, tested), `callmeter` and `meterformat` (measurements for stop point 4, tested), `ringer` (ngfd voip_ringtone over the system bus; the ringing logic is in `notifier`) |
| `qml/` | `pages/`, `cover/`, `js/` |
| `systemd/` | The user service that starts the app without a window at boot (`--background`), for notifications |
| `tests/` | `store_test.cpp`, `messageformat_test.cpp` |
| `icons/` | `harbour-fjordmeet.svg` and the PNGs drawn from it by `tools/render-icon.py` |
| `docs/` | Plan, mockups and icon proposals |
| `tools/` | `render-icon.py`, `check-qml.sh`, `run-tests.sh` |
