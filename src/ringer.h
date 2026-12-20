// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_RINGER_H
#define FJORDMEET_RINGER_H

#include <QObject>

// The ringtone of an incoming call (0.12), as Sailfish plays it for VoIP
// calls: ngfd's event voip_ringtone over the system bus, with the sound,
// vibration and volume of the user's profile (silent and meeting
// respected). Only one at a time.
class Ringer : public QObject
{
    Q_OBJECT
public:
    explicit Ringer(QObject *parent = nullptr);
    ~Ringer();

    bool ringing() const { return m_id != 0; }
    void start();
    void stop();

private:
    quint32 m_id = 0;
};

#endif
