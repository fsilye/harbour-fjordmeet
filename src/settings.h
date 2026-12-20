// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_SETTINGS_H
#define FJORDMEET_SETTINGS_H

#include <QObject>
#include <QSettings>

// The user's choices in the app, kept with QSettings in the app's own
// config folder (Sailjail allows it). Context property "settings".
class Settings : public QObject
{
    Q_OBJECT
    // Write with the rich text editor (bold, italic, headings, lists, links)
    Q_PROPERTY(bool richTextEditor READ richTextEditor WRITE setRichTextEditor NOTIFY richTextEditorChanged)

public:
    explicit Settings(QObject *parent = nullptr);

    bool richTextEditor() const { return m_richTextEditor; }
    void setRichTextEditor(bool on);

signals:
    void richTextEditorChanged();

private:
    QSettings m_settings;
    bool m_richTextEditor = false;
};

#endif
