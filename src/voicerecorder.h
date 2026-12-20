// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_VOICERECORDER_H
#define FJORDMEET_VOICERECORDER_H

#include <QObject>
#include <QTimer>

class QAudioRecorder;

// Records a voice message to a file (Ogg Vorbis, or what the phone offers):
// start(path), then stop() to keep it (recorded() follows when the file is
// complete) or cancel() to throw it away.
class VoiceRecorder : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool recording READ recording NOTIFY recordingChanged)
    Q_PROPERTY(int seconds READ seconds NOTIFY secondsChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit VoiceRecorder(QObject *parent = nullptr);
    ~VoiceRecorder();

    bool recording() const;
    int seconds() const { return m_seconds; }
    QString error() const { return m_error; }

    Q_INVOKABLE void start(const QString &path);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void cancel();

signals:
    void recordingChanged();
    void secondsChanged();
    void errorChanged();
    // The file is complete; path is empty when the recording was too short
    void recorded(const QString &path);

private:
    QAudioRecorder *m_recorder = nullptr;
    QString m_path;
    QTimer m_tick;
    int m_seconds = 0;
    bool m_stopping = false;
    void finish();
    QString m_error;
};

#endif
