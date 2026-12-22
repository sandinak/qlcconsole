/* PR 55 hardware check (WIP, not for merge). Settings go to an INI file in a
   scratch folder, never the user's own; the saved show and a summary go to
   ~/gates/usbprobe-out/ on the Mac that runs it. */
#include <QtTest>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QXmlStreamWriter>
#include "doc.h"
#include "ioplugincache.h"
#include "inputoutputmap.h"
#include "qlcioplugin.h"

class UsbProbe_Test : public QObject
{
    Q_OBJECT
private slots:
    void aBoardKeepsItsUsbId();
};

void UsbProbe_Test::aBoardKeepsItsUsbId()
{
#ifndef USBPROBE_MIDI
    QSKIP("no MIDI plugin built");
#else
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, scratch.path());
    QDir plugDir(scratch.filePath(QStringLiteral("plug")));
    QVERIFY(plugDir.mkpath(QStringLiteral(".")));
    const QString lib = QStringLiteral(USBPROBE_MIDI);
    QVERIFY(QFile::copy(lib, plugDir.filePath(QFileInfo(lib).fileName())));

    const QString outDir = QStringLiteral("/tmp/usbprobe-out");   // the gate gives tests a HOME of their own
    QDir().mkpath(outDir);
    QFile sum(QDir(outDir).filePath(QStringLiteral("summary.txt")));
    QVERIFY(sum.open(QIODevice::WriteOnly | QIODevice::Text));
    QTextStream out(&sum);

    Doc doc(nullptr);
    doc.ioPluginCache()->load(plugDir);
    QLCIOPlugin *midi = doc.ioPluginCache()->plugin(QStringLiteral("MIDI"));
    QVERIFY(midi != nullptr);
    QString want = qEnvironmentVariable("USBPROBE_BOARD");
    if (want.isEmpty())
        want = QStringLiteral("Launchkey");
    const QStringList ins = midi->inputs();
    int line = -1;
    for (int i = 0; i < ins.size(); ++i)
    {
        const QString id = midi->inputUsbId(quint32(i));
        out << "input " << i << ": \"" << ins.at(i) << "\" usbId \"" << id << "\"\n";
        qInfo().noquote() << "[usbprobe] input" << i << ins.at(i) << "usbId" << id;
        if (line < 0 && ins.at(i).contains(want, Qt::CaseInsensitive))
            line = i;
    }
    if (line < 0)
    {
        out << "no input named like " << want << "\n";
        QFAIL("no such board plugged in here (the probe reports, it never skips)");
    }
    QVERIFY(doc.inputOutputMap()->setInputPatch(0, midi->name(), QString(), quint32(line)));

    QFile f(QDir(outDir).filePath(QStringLiteral("usbprobe.qxw")));
    QVERIFY(f.open(QIODevice::WriteOnly));
    QXmlStreamWriter w(&f);
    w.setAutoFormatting(true);
    w.writeStartDocument();
    w.writeStartElement(QStringLiteral("Workspace"));
    QVERIFY(doc.saveXML(&w));
    w.writeEndElement();
    w.writeEndDocument();
    f.close();
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray xml = f.readAll();
    const bool has = xml.contains("UsbId=\"");
    out << "patched universe 1 to input " << line << "; saved show has UsbId: " << (has ? "yes" : "NO") << "\n";
    out.flush();
    QVERIFY2(!midi->inputUsbId(quint32(line)).isEmpty(), qPrintable(ins.at(line)));
    QVERIFY(has);
#endif
}

QTEST_MAIN(UsbProbe_Test)
#include "usbprobe_test.moc"
