# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: GPL-3.0-or-later

Name:       harbour-fjordmeet

Summary:    Chat and calls with Talk on your Nextcloud server
Version:    0.14.3
Release:    1
License:    GPL-3.0-or-later
URL:        https://github.com/fsilye/harbour-fjordmeet
Source0:    %{name}-%{version}.tar.bz2
Requires:   sailfishsilica-qt5
# The daemon and the encrypted storage that keep the app password
Requires:   sailfishsecretsdaemon-secretsplugins-default
# The local database
Requires:   qt5-plugin-sqldriver-sqlite
# Conversation pictures that the server sends as SVG
Requires:   qt5-qtsvg-plugin-imageformat-svg
# Voice messages: recording and playing (Ogg Vorbis)
Requires:   qt5-qtmultimedia
Requires:   qt5-qtdeclarative-import-multimedia
Requires:   gstreamer1.0-plugins-base
# Choosing a file to send, and receiving files shared from other apps
Requires:   sailfish-components-pickers-qt5
Requires:   sailfishshare-components
# Notifications: push from the server, the system's heartbeat, notifications
Requires:   qt5-qtwebsockets
Requires:   nemo-qml-plugin-notifications-qt5
Requires:   sailjail
# Stop point 4 (0.11): the server's call page in the Sailfish web view
Requires:   sailfish-components-webview-qt5
Requires:   sailfish-components-webview-qt5-popups
Requires:   sailfish-components-webview-qt5-pickers
BuildRequires:  pkgconfig(sailfishapp)
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5DBus)
BuildRequires:  pkgconfig(Qt5Gui)
BuildRequires:  pkgconfig(Qt5Network)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  pkgconfig(Qt5Sql)
BuildRequires:  pkgconfig(Qt5Multimedia)
BuildRequires:  pkgconfig(Qt5WebSockets)
BuildRequires:  pkgconfig(Qt5Concurrent)
BuildRequires:  pkgconfig(zlib)
BuildRequires:  pkgconfig(keepalive)
BuildRequires:  pkgconfig(nemonotifications-qt5)
BuildRequires:  pkgconfig(sailfishsecrets)
BuildRequires:  qt5-qttools-linguist
BuildRequires:  desktop-file-utils
BuildRequires:  cmake

%description
FjordMeet is a client for the Talk app on Nextcloud servers: conversations,
chat, files, notifications, and audio and video calls.

This early version shows your conversations, lets you read them as new
messages come in, and write: also offline, with the messages sent when
the network is back. Pictures, files and voice messages can be sent and
opened, and you can share to a conversation from Gallery, Files and Camera.
Notifications come also while the app is closed, with Reply.

FjordMeet is not made by or affiliated with Nextcloud GmbH.

%prep
%setup -q -n %{name}-%{version}

%build
%cmake -DAPP_VERSION=%{version}
%make_build

%install
%make_install

desktop-file-install --delete-original \
    --dir %{buildroot}%{_datadir}/applications \
    %{buildroot}%{_datadir}/applications/*.desktop

# Started with the user session, for notifications (it quits if they are off)
mkdir -p %{buildroot}%{_userunitdir}/post-user-session.target.wants
ln -s ../%{name}.service %{buildroot}%{_userunitdir}/post-user-session.target.wants/%{name}.service

%post
# Upgraded: a running FjordMeet still has the old program in memory, and
# a new start would only bring up its window. End it, and start the
# background instance again (it quits at once if turned off in Settings).
if [ "$1" -gt 1 ]; then
    systemctl-user stop %{name}.service >/dev/null 2>&1 || :
    pkill -f /usr/bin/%{name} >/dev/null 2>&1 || :
    systemctl-user start %{name}.service >/dev/null 2>&1 || :
fi

%preun
# Removed, not upgraded: stop the background instance
if [ "$1" = "0" ]; then
    systemctl-user stop %{name}.service >/dev/null 2>&1 || :
fi

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
%{_userunitdir}/%{name}.service
%{_userunitdir}/post-user-session.target.wants/%{name}.service
