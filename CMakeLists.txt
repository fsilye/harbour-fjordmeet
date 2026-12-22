# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.5)
project(harbour-fjordmeet CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# Passed by the RPM spec (-DAPP_VERSION=%{version})
set(APP_VERSION "dev" CACHE STRING "Application version shown in the app")

find_package(Qt5 COMPONENTS Core DBus Gui Network Qml Quick Sql Multimedia WebSockets Concurrent LinguistTools REQUIRED)
include(FindPkgConfig)
pkg_search_module(SAILFISH sailfishapp REQUIRED)
pkg_search_module(SECRETS sailfishsecrets REQUIRED)
pkg_search_module(KEEPALIVE keepalive REQUIRED)
pkg_search_module(NOTIFICATIONS nemonotifications-qt5 REQUIRED)
pkg_search_module(ZLIB zlib REQUIRED)

add_executable(harbour-fjordmeet
    src/main.cpp
    src/account.cpp
    src/account.h
    src/appservice.cpp
    src/appservice.h
    src/authnetwork.cpp
    src/authnetwork.h
    src/chatmodel.cpp
    src/chatmodel.h
    src/conversationsmodel.cpp
    src/conversationsmodel.h
    src/callmeter.cpp
    src/callmeter.h
    src/filenames.cpp
    src/filenames.h
    src/files.cpp
    src/files.h
    src/framemeter.cpp
    src/framemeter.h
    src/mentionsmodel.cpp
    src/mentionsmodel.h
    src/messageformat.cpp
    src/messageformat.h
    src/notifier.cpp
    src/ocs.cpp
    src/ocsform.cpp
    src/ocs.h
    src/meterformat.cpp
    src/meterformat.h
    src/messagesearchmodel.cpp
    src/messagesearchmodel.h
    src/myaccount.cpp
    src/myaccount.h
    src/openconversationsmodel.cpp
    src/openconversationsmodel.h
    src/participantsmodel.cpp
    src/participantsmodel.h
    src/calendars.h
    src/calendarformat.h
    src/peoplemodel.cpp
    src/poll.cpp
    src/poll.h
    src/peoplemodel.h
    src/notifier.h
    src/outbox.cpp
    src/outbox.h
    src/richtexthelper.cpp
    src/ringer.cpp
    src/ringer.h
    src/room.cpp
    src/calendars.cpp
    src/calendarformat.cpp
    src/sharedformat.cpp
    src/signaling.cpp
    src/signaling.h
    src/signalingformat.cpp
    src/signalingformat.h
    src/sharedformat.h
    src/statusformat.cpp
    src/statusformat.h
    src/loginlink.cpp
    src/loginlink.h
    src/qrdecoder.cpp
    src/qrdecoder.h
    src/qrscanner.cpp
    src/qrscanner.h
    src/shareditemsmodel.cpp
    src/shareditemsmodel.h
    src/room.h
    src/richtexthelper.h
    src/secretstore.cpp
    src/secretstore.h
    src/settings.cpp
    src/settings.h
    src/store.cpp
    src/store.h
    src/syncengine.cpp
    src/syncengine.h
    src/twemoji.cpp
    src/twemoji.h
    src/voicerecorder.cpp
    src/voicerecorder.h
)
target_include_directories(harbour-fjordmeet PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${SAILFISH_INCLUDE_DIRS}
    ${SECRETS_INCLUDE_DIRS}
    ${KEEPALIVE_INCLUDE_DIRS}
    ${NOTIFICATIONS_INCLUDE_DIRS}
    ${ZLIB_INCLUDE_DIRS}
)
target_compile_definitions(harbour-fjordmeet PRIVATE
    APP_VERSION="${APP_VERSION}"
    QT_NO_CAST_FROM_ASCII
)
target_link_libraries(harbour-fjordmeet Qt5::DBus Qt5::Gui Qt5::Network Qt5::Qml Qt5::Quick Qt5::Sql Qt5::Multimedia Qt5::WebSockets Qt5::Concurrent
    ${SAILFISH_LDFLAGS} ${SECRETS_LDFLAGS} ${KEEPALIVE_LDFLAGS} ${NOTIFICATIONS_LDFLAGS} ${ZLIB_LDFLAGS})

# Translations: translations/harbour-fjordmeet-<lang>.ts -> .qm
file(GLOB TsFiles "translations/*.ts")
qt5_add_translation(QmFiles ${TsFiles})
add_custom_target(translations ALL DEPENDS ${QmFiles})

install(TARGETS harbour-fjordmeet RUNTIME DESTINATION bin)
install(DIRECTORY qml DESTINATION share/harbour-fjordmeet)
install(FILES LICENSE NOTICE DESTINATION share/harbour-fjordmeet)
install(FILES ${QmFiles} DESTINATION share/harbour-fjordmeet/translations)
install(FILES harbour-fjordmeet.desktop DESTINATION share/applications)
install(FILES systemd/harbour-fjordmeet.service DESTINATION lib/systemd/user)
foreach(size 86x86 108x108 128x128 172x172)
    install(FILES icons/${size}/harbour-fjordmeet.png DESTINATION share/icons/hicolor/${size}/apps)
endforeach()
