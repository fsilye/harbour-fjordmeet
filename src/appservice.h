// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_APPSERVICE_H
#define FJORDMEET_APPSERVICE_H

#include <QDBusVirtualObject>
#include <QStringList>

// The app on the session bus as io.github.fsilye.harbour-fjordmeet (the
// name Sailjail lets it own), object "/", interface io.github.fsilye.fjordmeet:
//   show()                                  - brings the window up
//   openConversation(token[, mode[, text]]) - from a notification; mode
//                                             "open" or "reply"
//   version()                               - the running app's version (0.11.2)
//   quit()                                  - ends it, for a newer version (0.11.2)
// Any arguments are taken, since the phone may add the text written in a
// notification. Also keeps the app to one instance: a second start asks the
// first to show itself and quits.
class AppService : public QDBusVirtualObject
{
    Q_OBJECT

public:
    explicit AppService(QObject *parent = nullptr);

    // Takes the name; false when another instance has it
    bool registerOnBus();
    // Asks the instance that has the name to show its window
    static bool showOther();
    // The running instance's version; empty if it does not tell (before 0.11.2)
    static QString otherVersion();
    // Asks the running instance to end and waits up to 5 s for it to go
    static bool endOther();

    // From QML: bring the window up (e.g. for something shared to the app)
    Q_INVOKABLE void requestShow() { emit showRequested(); }

    QString introspect(const QString &path) const override;
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override;

signals:
    void showRequested();
    void conversationRequested(const QString &token, const QString &mode, const QString &text);
};

#endif
