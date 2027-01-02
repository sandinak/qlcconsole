/*
  Q Light Controller Plus - Unit test
  effectfile_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef EFFECTFILE_TEST_H
#define EFFECTFILE_TEST_H

#include <QObject>
#include <QTemporaryDir>

class Doc;
class EffectPresetCache;
class EffectScriptCache;
class QLCPalette;

class EffectFile_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void everySettingTravels();
    void aFileOfSixStillReads();
    void whatItCantReadItSays_data();
    void whatItCantReadItSays();
    void aScriptForANewerAppIsRefused();
    void twoScriptsWithOneName();
    void theAppsOwnIsNeverCopied();
    void anRgbMatrixScriptTravels();
    void aNameIsNeverAPath();
    void aCopyWithTheSameNameHidesNothing();
    void aScriptOnlyTheShowHas();
    void aCopyToEdit();

    void whatIsReleasedStays();
    void aScriptSaysTheApiItUses();

private:
    EffectScriptCache *scripts() const;
    EffectPresetCache *presets() const;
    QString userScript(const QString &file) const;
    QStringList userScripts() const;
    void put(const QString &path, const QByteArray &bytes);
    QByteArray get(const QString &path) const;
    QStringList lines(const QString &path) const;
    QLCPalette *effect(const QString &scriptPath, const QString &name);

    QTemporaryDir *m_home = nullptr;
    Doc *m_doc = nullptr;
};

#endif
