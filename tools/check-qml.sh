#!/bin/sh
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Checks the QML with Qt 5.6 and Silica from the Sailfish SDK image, since
# the SDK has no qmllint. Usage: tools/check-qml.sh <empty work dir>
set -e
WORK=${1:?usage: tools/check-qml.sh <empty work dir>}
. "$(dirname "$0")/../versions.env"
mkdir -p "$WORK"
git ls-files -co --exclude-standard | grep -v '^docs/\|^\.claude/' | rsync -a --files-from=- . "$WORK/app"
cp tools/qmlcheck.cpp "$WORK/"
chmod -R a+rwX "$WORK"
docker run --rm -v "$WORK":/home/mersdk/t coderus/sailfishos-platform-sdk:$SAILFISH_SDK bash -c '
X="sb2 -t SailfishOS-'"$SAILFISH_SDK"'-i486"
$X -m sdk-install -R zypper --non-interactive in qt5-qtdeclarative-devel qt5-qtsql-devel libsailfishsecrets-devel sailfishsilica-qt5 qt5-qtmultimedia-devel qt5-qtdeclarative-import-multimedia sailfish-components-pickers-qt5 sailfishshare-components qt5-qtwebsockets-devel qt5-qtconcurrent-devel zlib-devel libkeepalive-devel nemo-qml-plugin-notifications-qt5-devel nemo-qml-plugin-notifications-qt5 sailfish-components-webview-qt5 sailfish-components-webview-qt5-popups sailfish-components-webview-qt5-pickers >/dev/null 2>&1
cd ~/t
SRC=$(ls app/src/*.cpp 2>/dev/null | grep -v main.cpp || true)
for h in app/src/*.h; do
    [ -f "$h" ] && grep -q Q_OBJECT "$h" && $X /usr/lib/qt5/bin/moc "$h" -o "moc_$(basename "$h" .h).cpp"
done
$X g++ -std=c++17 -fPIC -DQT_NO_CAST_FROM_ASCII -Iapp/src $SRC $(ls moc_*.cpp 2>/dev/null) qmlcheck.cpp -o qmlcheck \
    $($X pkg-config --cflags --libs Qt5Quick Qt5Qml Qt5Network Qt5DBus Qt5Gui Qt5Sql Qt5Multimedia Qt5WebSockets Qt5Concurrent zlib keepalive nemonotifications-qt5 sailfishsecrets)
QT_QPA_PLATFORM=minimal $X ./qmlcheck app/qml 2>&1 | grep -v "^QStandardPaths\|XDG_RUNTIME"
'
# Enums of the app's C++ types (Account.Restoring) need "import FjordMeet 1.0":
# without it the function stops with a ReferenceError at run time, which the
# compile above does not see (the notification bug of 0.12.2)
for f in $(grep -rlE "\b(Account|SyncEngine|ConversationsModel|ChatModel|Room|Poll|Signaling)\.[A-Z][a-zA-Z]+" qml); do
    grep -q "import FjordMeet" "$f" || { echo "error: $f uses FjordMeet enums without import FjordMeet 1.0"; exit 1; }
done
