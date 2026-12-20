# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: GPL-3.0-or-later

Name:       harbour-fjordmeet

Summary:    Chat and calls with Talk on your Nextcloud server
Version:    0.2.1
Release:    1
License:    GPL-3.0-or-later
URL:        https://github.com/fsilye/harbour-fjordmeet
Source0:    %{name}-%{version}.tar.bz2
Requires:   sailfishsilica-qt5
# The daemon and the encrypted storage that keep the app password
Requires:   sailfishsecretsdaemon-secretsplugins-default
BuildRequires:  pkgconfig(sailfishapp)
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5DBus)
BuildRequires:  pkgconfig(Qt5Gui)
BuildRequires:  pkgconfig(Qt5Network)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  pkgconfig(sailfishsecrets)
BuildRequires:  qt5-qttools-linguist
BuildRequires:  desktop-file-utils
BuildRequires:  cmake

%description
FjordMeet is a client for the Talk app on Nextcloud servers: conversations,
chat, files, notifications, and audio and video calls.

This early version logs in to your server and checks that it has Talk.
The conversations come in the next version.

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

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
