#!/bin/sh
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Runs the tests in tests/ with Qt 5.6 and SQLite from the Sailfish SDK
# image (i486 target). Usage: tools/run-tests.sh <empty work dir>
set -e
WORK=${1:?usage: tools/run-tests.sh <empty work dir>}
. "$(dirname "$0")/../versions.env"
mkdir -p "$WORK"
cp src/store.h src/store.cpp src/messageformat.h src/messageformat.cpp src/filenames.h src/filenames.cpp src/ocs.h src/ocsform.cpp src/sharedformat.h src/sharedformat.cpp src/signalingformat.h src/signalingformat.cpp src/meterformat.h src/meterformat.cpp src/twemoji.h src/twemoji.cpp src/statusformat.h src/statusformat.cpp src/calendarformat.h src/calendarformat.cpp src/loginlink.h src/loginlink.cpp src/qrdecoder.h src/qrdecoder.cpp tests/*.cpp "$WORK/"
cp -r tests/qr "$WORK/qr"
chmod -R a+rwX "$WORK"
docker run --rm -v "$WORK":/home/mersdk/t coderus/sailfishos-platform-sdk:$SAILFISH_SDK bash -c '
X="sb2 -t SailfishOS-'"$SAILFISH_SDK"'-i486"
$X -m sdk-install -R zypper --non-interactive in qt5-qtsql-devel qt5-plugin-sqldriver-sqlite \
    qt5-qtgui-devel qt5-qtdeclarative-devel qt5-qtconcurrent-devel zlib-devel >/dev/null 2>&1
cd ~/t
F="-std=c++17 -fPIC -DQT_NO_CAST_FROM_ASCII"
$X g++ $F store.cpp store_test.cpp -o store_test $($X pkg-config --cflags --libs Qt5Sql Qt5Gui Qt5Core)
$X g++ $F messageformat.cpp messageformat_test.cpp -o messageformat_test $($X pkg-config --cflags --libs Qt5Core)
rc=0
XDG_DATA_HOME=/home/mersdk/t/data $X ./store_test || rc=1
$X g++ $F filenames.cpp filenames_test.cpp -o filenames_test $($X pkg-config --cflags --libs Qt5Core)
$X ./messageformat_test || rc=1
$X g++ $F ocsform.cpp ocsform_test.cpp -o ocsform_test $($X pkg-config --cflags --libs Qt5Core)
$X ./filenames_test || rc=1
$X ./ocsform_test || rc=1
$X g++ $F store.cpp sharedformat.cpp sharedformat_test.cpp -o sharedformat_test $($X pkg-config --cflags --libs Qt5Sql Qt5Gui Qt5Core)
$X ./sharedformat_test || rc=1
$X g++ $F signalingformat.cpp meterformat.cpp signalingformat_test.cpp -o signalingformat_test $($X pkg-config --cflags --libs Qt5Core)
$X ./signalingformat_test || rc=1
$X /usr/lib/qt5/bin/moc twemoji.h -o moc_twemoji.cpp
$X g++ $F twemoji.cpp moc_twemoji.cpp twemoji_test.cpp -o twemoji_test $($X pkg-config --cflags --libs Qt5Quick Qt5Network Qt5Concurrent Qt5Core zlib)
$X ./twemoji_test || rc=1
$X g++ $F statusformat.cpp statusformat_test.cpp -o statusformat_test $($X pkg-config --cflags --libs Qt5Core)
$X ./statusformat_test || rc=1
$X g++ $F calendarformat.cpp calendarformat_test.cpp -o calendarformat_test $($X pkg-config --cflags --libs Qt5Core)
$X ./calendarformat_test || rc=1
$X g++ $F loginlink.cpp loginlink_test.cpp -o loginlink_test $($X pkg-config --cflags --libs Qt5Core)
$X ./loginlink_test || rc=1
$X g++ $F -O2 qrdecoder.cpp qrdecoder_test.cpp -o qrdecoder_test $($X pkg-config --cflags --libs Qt5Gui Qt5Core)
$X ./qrdecoder_test qr | tail -2
$X ./qrdecoder_test qr >/dev/null || rc=1
exit $rc
'
