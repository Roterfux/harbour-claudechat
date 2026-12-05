TARGET = harbour-claudechat

CONFIG += sailfishapp sailfishapp_i18n link_pkgconfig
QT += network dbus sql
PKGCONFIG += sailfishapp nemonotifications-qt5

# App version = Version: in the spec (shown in Settings).
APP_VERSION = $$system(sed -n 's/^Version:[[:space:]]*//p' $$PWD/rpm/harbour-claudechat.spec)
isEmpty(APP_VERSION): APP_VERSION = unknown
DEFINES += APP_VERSION=\\\"$$APP_VERSION\\\"

HEADERS += \
    src/account.h \
    src/appservice.h \
    src/chatclient.h \
    src/codeclient.h \
    src/downloads.h \
    src/listmodel.h \
    src/notifier.h \
    src/settings.h \
    src/util.h

SOURCES += \
    src/account.cpp \
    src/appservice.cpp \
    src/chatclient.cpp \
    src/codeclient.cpp \
    src/downloads.cpp \
    src/listmodel.cpp \
    src/main.cpp \
    src/notifier.cpp \
    src/settings.cpp \
    src/util.cpp

# D-Bus activation: tapping a notification opens the chat/session (and
# starts the app if needed).
dbus.files = org.roterfux.harbour-claudechat.service
dbus.path = /usr/share/dbus-1/services
INSTALLS += dbus

TRANSLATIONS += translations/harbour-claudechat-de.ts

DISTFILES += \
    harbour-claudechat.desktop \
    org.roterfux.harbour-claudechat.service \
    qml/harbour-claudechat.qml \
    qml/components/*.qml \
    qml/cover/*.qml \
    qml/pages/*.qml \
    qml/js/*.js \
    rpm/harbour-claudechat.spec \
    translations/*.ts

icons86.files = icons/86x86/harbour-claudechat.png
icons86.path = /usr/share/icons/hicolor/86x86/apps
icons108.files = icons/108x108/harbour-claudechat.png
icons108.path = /usr/share/icons/hicolor/108x108/apps
icons128.files = icons/128x128/harbour-claudechat.png
icons128.path = /usr/share/icons/hicolor/128x128/apps
icons172.files = icons/172x172/harbour-claudechat.png
icons172.path = /usr/share/icons/hicolor/172x172/apps
INSTALLS += icons86 icons108 icons128 icons172
