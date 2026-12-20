// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "voicerecorder.h"

#include <QAudioEncoderSettings>
#include <QAudioRecorder>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QUrl>

Q_LOGGING_CATEGORY(lcVoice, "fjordmeet.voice", QtInfoMsg)

VoiceRecorder::VoiceRecorder(QObject *parent)
    : QObject(parent)
{
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, [this]() {
        ++m_seconds;
        emit secondsChanged();
    });
}

VoiceRecorder::~VoiceRecorder()
{
    cancel();
}

bool VoiceRecorder::recording() const
{
    return m_recorder && m_recorder->state() == QMediaRecorder::RecordingState;
}

void VoiceRecorder::start(const QString &path)
{
    cancel();
    m_error.clear();
    emit errorChanged();
    m_path = path;
    m_recorder = new QAudioRecorder(this);
    QAudioEncoderSettings settings;
    // Speech: Vorbis in Ogg plays in every browser and on the phone
    const QStringList codecs = m_recorder->supportedAudioCodecs();
    qCInfo(lcVoice) << "codecs" << codecs << "containers" << m_recorder->supportedContainers();
    for (const QString &codec : { QStringLiteral("audio/vorbis"), QStringLiteral("audio/x-vorbis") }) {
        if (codecs.contains(codec)) {
            settings.setCodec(codec);
            break;
        }
    }
    settings.setQuality(QMultimedia::NormalQuality);
    settings.setChannelCount(1);
    QString container;
    for (const QString &c : { QStringLiteral("audio/ogg"), QStringLiteral("ogg") }) {
        if (m_recorder->supportedContainers().contains(c)) {
            container = c;
            break;
        }
    }
    m_recorder->setEncodingSettings(settings, QVideoEncoderSettings(), container);
    m_recorder->setOutputLocation(QUrl::fromLocalFile(path));
    connect(m_recorder, &QMediaRecorder::stateChanged, this, &VoiceRecorder::recordingChanged);
    connect(m_recorder, static_cast<void (QMediaRecorder::*)(QMediaRecorder::Error)>(&QMediaRecorder::error),
            this, [this]() {
        m_error = m_recorder->errorString();
        qCInfo(lcVoice) << "error" << m_error;
        emit errorChanged();
    });
    m_seconds = 0;
    emit secondsChanged();
    m_recorder->record();
    m_tick.start();
    emit recordingChanged();
}

void VoiceRecorder::stop()
{
    if (!m_recorder || m_stopping)
        return;
    m_tick.stop();
    m_stopping = true;
    if (m_recorder->state() == QMediaRecorder::StoppedState) {
        finish();
        return;
    }
    // The file is complete once the recorder says it has stopped
    connect(m_recorder, &QMediaRecorder::stateChanged, this, [this](QMediaRecorder::State state) {
        if (state == QMediaRecorder::StoppedState && m_stopping)
            finish();
    });
    m_recorder->stop();
    // Should the recorder never say so: finish anyway
    QTimer::singleShot(3000, this, [this]() {
        if (m_stopping && m_recorder)
            finish();
    });
}

void VoiceRecorder::finish()
{
    m_stopping = false;
    QString file = m_recorder->actualLocation().toLocalFile();
    if (file.isEmpty())
        file = m_path;
    m_recorder->deleteLater();
    m_recorder = nullptr;
    emit recordingChanged();
    if (m_seconds < 1 || !QFileInfo(file).isFile() || QFileInfo(file).size() == 0) {
        QFile::remove(file);
        emit recorded(QString());
        return;
    }
    qCInfo(lcVoice) << "recorded" << m_seconds << "s to" << file;
    emit recorded(file);
}

void VoiceRecorder::cancel()
{
    if (!m_recorder)
        return;
    m_tick.stop();
    m_stopping = false;
    m_recorder->disconnect(this);
    m_recorder->stop();
    const QString file = m_recorder->actualLocation().toLocalFile();
    m_recorder->deleteLater();
    m_recorder = nullptr;
    QFile::remove(file.isEmpty() ? m_path : file);
    emit recordingChanged();
}
