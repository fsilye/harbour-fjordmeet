// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "settings.h"

namespace {
const QString RichTextEditorKey = QStringLiteral("settings/richTextEditor");
}

Settings::Settings(QObject *parent)
    : QObject(parent)
    , m_richTextEditor(m_settings.value(RichTextEditorKey, false).toBool())
{
}

void Settings::setRichTextEditor(bool on)
{
    if (on == m_richTextEditor)
        return;
    m_richTextEditor = on;
    m_settings.setValue(RichTextEditorKey, on);
    emit richTextEditorChanged();
}
