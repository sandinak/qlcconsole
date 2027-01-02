/*
  Q Light Controller Plus
  effectscripteditor.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QLabel>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QMessageBox>

#include "effectscripteditor.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "doc.h"
#include "qlcfile.h"

EffectScriptEditor::EffectScriptEditor(const QString &filePath, Doc *doc, QWidget *parent)
    : QDialog(parent)
    , m_doc(doc)
    , m_path(filePath)
{
    setWindowTitle(tr("Effect Script — %1").arg(QFileInfo(filePath).fileName()));
    resize(760, 620);

    QVBoxLayout *lay = new QVBoxLayout(this);

    m_edit = new QPlainTextEdit(this);
    m_edit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_edit->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_edit->setTabStopDistance(4 * m_edit->fontMetrics().horizontalAdvance(' '));
    lay->addWidget(m_edit, 1);

    QHBoxLayout *row = new QHBoxLayout();
    m_status = new QLabel(this);
    m_status->setStyleSheet("color: gray;");
    row->addWidget(m_status, 1);

    QPushButton *reload = new QPushButton(tr("Reload"), this);
    reload->setToolTip(tr("Discard changes and reload the file from disk"));
    connect(reload, &QPushButton::clicked, this, &EffectScriptEditor::reloadFromDisk);
    row->addWidget(reload);

    m_save = new QPushButton(tr("Save"), this);
    m_save->setDefault(true);
    m_save->setToolTip(tr("Write the file and rescan effect scripts so the change takes effect"));
    connect(m_save, &QPushButton::clicked, this, &EffectScriptEditor::save);
    row->addWidget(m_save);

    QPushButton *closeBtn = new QPushButton(tr("Close"), this);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    row->addWidget(closeBtn);

    lay->addLayout(row);

    loadFile();
}

void EffectScriptEditor::loadFile()
{
    const QString text = EffectScriptCache::source(m_path);
    // Nothing read is nothing to save: an empty page would replace the file.
    const bool read = !text.isNull();
    m_edit->setPlainText(text);
    m_edit->setEnabled(read);
    m_save->setEnabled(read);
    m_status->setText(read ? tr("Loaded %1").arg(m_path) : tr("Could not read %1").arg(m_path));
}

void EffectScriptEditor::reloadFromDisk()
{
    loadFile();
}

void EffectScriptEditor::save()
{
    QString why;
    if (QLCFile::writeWhole(m_path, m_edit->toPlainText().toUtf8(), &why) != QFile::NoError)
    {
        QMessageBox::warning(this, tr("Save"),
            tr("Could not write \"%1\": %2. The script on disk is as it was.").arg(m_path, why));
        return;
    }

    // Rescan so the picker + running effects pick up the edited script.
    if (m_doc != nullptr && m_doc->effectScriptRunner() != nullptr
            && m_doc->effectScriptRunner()->cache() != nullptr)
        m_doc->effectScriptRunner()->cache()->rescan();

    m_status->setText(tr("Saved + rescanned."));
}
