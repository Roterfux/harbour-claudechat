#include <QGuiApplication>
#include <QQmlContext>
#include <QQuickView>
#include <QScopedPointer>
#include <sailfishapp.h>

#include "account.h"
#include "appservice.h"
#include "chatclient.h"
#include "codeclient.h"
#include "downloads.h"
#include "notifier.h"
#include "settings.h"

#ifndef APP_VERSION
#define APP_VERSION "unknown"
#endif

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    app->setOrganizationName(QStringLiteral("org.roterfux"));
    app->setApplicationName(QStringLiteral("harbour-claudechat"));
    app->setApplicationVersion(QStringLiteral(APP_VERSION));

    Settings settings;
    Account account(&settings);
    ChatClient chats(&account, &settings);
    CodeClient code(&account, &settings);
    Downloads downloads(&account);
    Notifier notifier;
    AppService service;
    service.registerOnBus();

    QScopedPointer<QQuickView> view(SailfishApp::createView());
    QQmlContext *ctx = view->rootContext();
    ctx->setContextProperty(QStringLiteral("settings"), &settings);
    ctx->setContextProperty(QStringLiteral("account"), &account);
    ctx->setContextProperty(QStringLiteral("chats"), &chats);
    ctx->setContextProperty(QStringLiteral("code"), &code);
    ctx->setContextProperty(QStringLiteral("downloads"), &downloads);
    ctx->setContextProperty(QStringLiteral("notifier"), &notifier);
    ctx->setContextProperty(QStringLiteral("appService"), &service);
    view->setSource(SailfishApp::pathToMainQml());
    view->show();

    account.connectAccount();
    return app->exec();
}
