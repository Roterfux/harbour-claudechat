Name:       harbour-claudechat
Version:    0.21.0
Release:    1
Summary:    Native Claude chat for claude.ai accounts
License:    BSD
URL:        https://github.com/Roterfux/harbour-claudechat
Source0:    %{name}-%{version}.tar.bz2
Requires:   sailfishsilica-qt5 >= 0.10.9
Requires:   sailfish-components-pickers-qt5
Requires:   sailfish-components-webview-qt5
Requires:   qt5-plugin-sqldriver-sqlite
BuildRequires: pkgconfig(sailfishapp) >= 1.0.2
BuildRequires: pkgconfig(Qt5Core)
BuildRequires: pkgconfig(Qt5Qml)
BuildRequires: pkgconfig(Qt5Quick)
BuildRequires: pkgconfig(Qt5Network)
BuildRequires: pkgconfig(Qt5DBus)
BuildRequires: pkgconfig(Qt5Sql)
BuildRequires: pkgconfig(nemonotifications-qt5)
BuildRequires: qt5-qttools-linguist
BuildRequires: desktop-file-utils

%description
Unofficial native Sailfish OS client for claude.ai chats and Claude Code
sessions. Uses the session cookie of a claude.ai login, no API key.

%prep
%autosetup

%build
%qmake5 %{name}.pro
%make_build

%install
%qmake5_install
desktop-file-install --delete-original \
    --dir %{buildroot}%{_datadir}/applications \
    %{buildroot}%{_datadir}/applications/*.desktop

%files
%{_bindir}/%{name}
%{_datadir}/%{name}/
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
%{_datadir}/dbus-1/services/org.roterfux.harbour-claudechat.service
