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
cp src/store.h src/store.cpp tests/store_test.cpp "$WORK/"
chmod -R a+rwX "$WORK"
docker run --rm -v "$WORK":/home/mersdk/t coderus/sailfishos-platform-sdk:$SAILFISH_SDK bash -c '
X="sb2 -t SailfishOS-'"$SAILFISH_SDK"'-i486"
$X -m sdk-install -R zypper --non-interactive in qt5-qtsql-devel qt5-plugin-sqldriver-sqlite \
    qt5-qtgui-devel >/dev/null 2>&1
cd ~/t
$X g++ -std=c++17 -fPIC -DQT_NO_CAST_FROM_ASCII store.cpp store_test.cpp -o store_test \
    $($X pkg-config --cflags --libs Qt5Sql Qt5Gui Qt5Core)
XDG_DATA_HOME=/home/mersdk/t/data $X ./store_test
'
