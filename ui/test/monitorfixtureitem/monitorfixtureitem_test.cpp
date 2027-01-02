/*
  Q Light Controller Plus
  monitorfixtureitem_test.cpp

  Copyright (C) Jano Svitok

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#include <QLabel>
#include "../common/fixtureeditor.h"
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QApplication>
#include <QInputDialog>
#include <QTimer>
#include <QtTest>
#include <QImage>
#include <QPainter>
#include <QTemporaryDir>
#include <QStyleOptionGraphicsItem>

#include "../../../engine/test/common/stdprelude.h"
#define protected public
#define private public
#include "monitorfixtureitem.h"
#undef protected
#undef private

#include "monitorfixtureitem_test.h"
#include "monitorgraphicsview.h"
#include "lengthinputdialog.h"
#include "lengthspinbox.h"
#include "measurementunits.h"
#include "../common/shotdark.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturedef.h"
#include "qlcfile.h"
#include "qlcmacros.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcphysical.h"
#include "qlcchannel.h"
#include "qlccapability.h"
#include "monitorproperties.h"
#include "programmercontroller.h"
#include "venuecorrections.h"
#include "truss.h"
#include "doc.h"
#include "teachingsettings.h"

#include "../../../engine/test/common/resource_paths.h"

void MonitorFixtureItem_Test::initTestCase()
{
    m_doc = new Doc(this);

    QDir dir(INTERNAL_FIXTUREDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtFixture));
    QVERIFY(m_doc->fixtureDefCache()->loadMap(dir) == true);
}

void MonitorFixtureItem_Test::cleanupTestCase()
{
    delete m_doc;
    m_doc = NULL;
}

void MonitorFixtureItem_Test::cleanup()
{
    m_doc->clearContents();
}

void MonitorFixtureItem_Test::computeAlpha()
{
    QFETCH(QString, manufacturer);
    QFETCH(QString, model);
    QFETCH(QString, mode);
    QFETCH(quint32, masterDimmer);
    QFETCH(quint32, head1Dimmer);
    QFETCH(quint32, head2Dimmer);

    Fixture* fxi = new Fixture(m_doc);
    fxi->setName("Test Fixture");

    QLCFixtureDef* def = m_doc->fixtureDefCache()->fixtureDef(manufacturer, model);
    QVERIFY(def != NULL);
    QVERIFY(def != NULL);
    QVERIFY(def->channels().size() > 0);
    QLCFixtureMode* m = def->mode(mode);
    QVERIFY(m != NULL);

    fxi->setFixtureDefinition(def, m);
    fxi->setUniverse(0);
    fxi->setAddress(0);
    m_doc->addFixture(fxi);

    MonitorFixtureItem* mfi = new MonitorFixtureItem(m_doc, fxi->id());
    const FixtureHead* h1 = mfi->m_heads.at(0);
    const FixtureHead* h2 = mfi->m_heads.at(1);

    QVERIFY(h1 != NULL);
    QVERIFY(h2 != NULL);

    if (masterDimmer != QLCChannel::invalid())
    {
        QCOMPARE(h1->m_masterDimmer, masterDimmer);
        QCOMPARE(h2->m_masterDimmer, masterDimmer);
    }
    else
    {
        QCOMPARE(h1->m_masterDimmer, QLCChannel::invalid());
        QCOMPARE(h2->m_masterDimmer, QLCChannel::invalid());
    }

    if (head1Dimmer != QLCChannel::invalid())
    {
        QCOMPARE(h1->m_dimmer, head1Dimmer);
    }
    else
    {
        QCOMPARE(h1->m_dimmer, QLCChannel::invalid());
    }

    if (head2Dimmer != QLCChannel::invalid())
    {
        QCOMPARE(h2->m_dimmer, head2Dimmer);
    }
    else
    {
        QCOMPARE(h2->m_dimmer, QLCChannel::invalid());
    }

    if (masterDimmer == QLCChannel::invalid() && head1Dimmer == QLCChannel::invalid())
    {
       {
           QByteArray values(fxi->channels(), (char)255);
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)255u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)255u);
       }

       {
           QByteArray values(fxi->channels(), 127);
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)255u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)255u);
       }

       {
           QByteArray values(fxi->channels(), 0);
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)255u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)255u);
       }
    }
    else if (masterDimmer != QLCChannel::invalid() && head1Dimmer == QLCChannel::invalid())
    {
       {
           QByteArray values(fxi->channels(), (char)255);
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)255u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)255u);
       }

       {
           QByteArray values(fxi->channels(), 127);
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)127u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)127u);
       }

       {
           QByteArray values(fxi->channels(), 0);
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)0u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)0u);
       }
    }
    else if (masterDimmer == QLCChannel::invalid() && head1Dimmer != QLCChannel::invalid())
    {
       {
           QByteArray values(fxi->channels(), (char)255);
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)255u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)255u);
       }

       {
           QByteArray values(fxi->channels(), 127);
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)127u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)127u);
       }

       {
           QByteArray values(fxi->channels(), 0);
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)0u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)0u);
       }
    }
    else // masterDimmer != QLCChannel::invalid() && head1Dimmer != QLCChannel::invalid()
    {
       // change both master & head dimmer

       {
           QByteArray values(fxi->channels(), (char)255);
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)255u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)255u);
       }

       {
           QByteArray values(fxi->channels(), 127);
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)63u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)63u);
       }

       {
           QByteArray values(fxi->channels(), 0);
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)0u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)0u);
       }

       // change only master dimmer

       {
           QByteArray values(fxi->channels(), (char)255);
           values[masterDimmer] = 127;
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)127u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)127u);
       }

       {
           QByteArray values(fxi->channels(), (char)255);
           values[masterDimmer] = 0;
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)0u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)0u);
       }

       // change only head dimmer

       {
           QByteArray values(fxi->channels(), (char)255);
           values[head1Dimmer] = 100;
           values[head2Dimmer] = (char)200;
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)100u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)200u);
       }

       {
           QByteArray values(fxi->channels(), (char)255);
           values[head1Dimmer] = 0;
           values[head2Dimmer] = 0;
           QCOMPARE(mfi->computeAlpha(h1, values), (uchar)0u);
           QCOMPARE(mfi->computeAlpha(h2, values), (uchar)0u);
       }
    }
}

void MonitorFixtureItem_Test::computeAlpha_data()
{
    QTest::addColumn<QString>("manufacturer");
    QTest::addColumn<QString>("model");
    QTest::addColumn<QString>("mode");
    QTest::addColumn<quint32>("masterDimmer");
    QTest::addColumn<quint32>("head1Dimmer");
    QTest::addColumn<quint32>("head2Dimmer");

    QTest::newRow("5 heads with dimmer")
        << "Showtec"
        << "Sunstrip Active"
        << "5 Channels Mode"
        << QLCChannel::invalid()
        << 0u
        << 1u;

    QTest::newRow("4 heads with dimmer and RGB")
        << "American DJ"
        << "Quad Scan LED"
        << "28 Channels mode"
        << QLCChannel::invalid()
        << 5u
        << 12u;

    QTest::newRow("Master dimmer and 4 heads with dimmer")
        << "American DJ"
        << "Event Bar LED"
        << "25 Channel Mode"
        << 24u
        << 4u
        << 9u;

    QTest::newRow("Master dimmer and 3 heads with RGB")
        << "American DJ"
        << "Mega Bar LED"
        << "11 Channels"
        << 10u
        << QLCChannel::invalid()
        << QLCChannel::invalid();

    QTest::newRow("Master dimmer and 4 heads with dimmer and RGB")
        << "ADB"
        << "ALC4"
        << "Extended 21 Channels (CT Linear)"
        << 0u
        << 1u
        << 6u;

     QTest::newRow("4 RGB heads")
        << "American DJ"
        << "Dotz Bar 1.4"
        << "12 Channel"
        << QLCChannel::invalid()
        << QLCChannel::invalid()
        << QLCChannel::invalid();
}

/* Scramble practice: "the views draw where the scrambled lights land
   (practiceViewProps())". The 2D plot's own item draws a moving head's
   pan and tilt gauges from its DMX with the calibration taken out; in a
   practice that is the light's RIGHT calibration (where it really points),
   not the scrambled one applied -- so the gauges look as they did before
   the practice, and as they do after it. Drawn from the scrambled offsets
   they would look different. */
void MonitorFixtureItem_Test::aPracticeDrawsTheGaugesWhereTheLightPoints()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    VenueCorrections *venues = m_doc->programmer()->venueCorrections();
    venues->setShowFile(dir.filePath("Tour.qlcc"), false);
    auto noShow = qScopeGuard([venues]() { venues->setShowFile(QString(), false); });

    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Practice Spot");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("3ch");
    const QLCChannel::Group groups[] = { QLCChannel::Pan, QLCChannel::Tilt, QLCChannel::Intensity };
    const char *names[] = { "Pan", "Tilt", "Dimmer" };
    QLCFixtureHead head;
    for (int k = 0; k < 3; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(names[k]);
        ch->setGroup(groups[k]);
        ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, k);
        head.addChannel(k);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(540);
    ph.setFocusTiltMax(270);
    mode->setPhysical(ph);
    mode->insertHead(-1, head);
    def->addMode(mode);
    // The fixture does not own its definition; like the other tests, it outlives the Doc.

    Fixture *fxi = new Fixture(m_doc);
    fxi->setName("Practised");
    fxi->setFixtureDefinition(def, mode);
    fxi->setUniverse(0);
    fxi->setAddress(0);
    QVERIFY(m_doc->addFixture(fxi));
    const quint32 fid = fxi->id();
    MonitorProperties *props = m_doc->monitorProperties();
    props->setFixturePosition(fid, 0, 0, QVector3D(3000, 2000, 5));
    FixtureRigProps right = props->fixtureRigProps(fid);
    right.panOffsetDeg = 0.0f;
    right.tiltOffsetDeg = 0.0f;
    props->setFixtureRigProps(fid, right);

    QScopedPointer<MonitorFixtureItem> mfi(new MonitorFixtureItem(m_doc, fid));
    mfi->setSize(QSize(40, 40));
    QVERIFY(!mfi->m_heads.isEmpty());
    FixtureHead *h = mfi->m_heads.first();
    QVERIFY(h->m_panChannel != UINT_MAX && h->m_tiltChannel != UINT_MAX);
    // The head pointed well off centre, so the gauges' arcs are long.
    h->m_panDegrees = 120.0;
    h->m_tiltDegrees = 60.0;

    // Drawn ten times up, so a few degrees of arc are many pixels.
    auto render = [&]() {
        QImage img(800, 800, QImage::Format_ARGB32);
        img.fill(Qt::black);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.translate(200, 200);
        p.scale(10.0, 10.0);
        QStyleOptionGraphicsItem opt;
        mfi->paint(&p, &opt, nullptr);
        p.end();
        return img;
    };
    const QImage before = render();

    QString why;
    m_doc->teachingSettings()->setEnabled(true);
    QVERIFY2(!venues->startPractice({ fid }, 7, 8.0f, 12.0f, &why).isEmpty(), qPrintable(why));
    QVERIFY(venues->isPracticeActive());
    const FixtureRigProps scrambled = props->fixtureRigProps(fid);
    QVERIFY(qAbs(scrambled.panOffsetDeg) >= 7.9f && qAbs(scrambled.tiltOffsetDeg) >= 7.9f);
    const QImage during = render();
    QVERIFY2(during == before, "in practice the gauges are drawn from the scrambled calibration");

    QVERIFY(venues->endPractice());
    QVERIFY(!venues->isPracticeActive());
    QVERIFY(render() == before);

    // The same head with the scrambled offsets applied for real (no practice):
    // its gauges are drawn differently, so the comparison above can tell.
    props->setFixtureRigProps(fid, scrambled);
    QVERIFY2(render() != before, "the gauges do not show the calibration at all");
    mfi.reset();
    m_doc->deleteFixture(fid);
}

void MonitorFixtureItem_Test::mountingHeightIsInTheShowsUnits()
{
    /* "The base setting for this tool is inches and feet. ANY measurement
       MUST follow the settings": Settings > Units, never the grid's unit. */
    MonitorProperties *props = m_doc->monitorProperties();
    const MonitorProperties::GridUnits before = props->gridUnits();
    const MeasurementUnits::LengthUnit was = MeasurementUnits::preferredLength();
    const quint32 fid = 4242;
    props->setFixturePosition(fid, 0, 0, QVector3D(1000.0f, 2000.0f, 3048.0f));

    // Answers the dialog: what it asked and showed, then what is typed.
    QString asked, shown;
    bool lengthField = false;
    auto answerWith = [&](const QString &typed) {
        QTimer::singleShot(0, [&asked, &shown, &lengthField, typed]() {
            QDialog *d = qobject_cast<QDialog *>(modalOrFixtureEditor());
            if (d == nullptr)
                return;
            QLabel *l = d->findChild<QLabel *>();
            asked = l != nullptr ? l->text() : QString();
            QDoubleSpinBox *f = d->findChild<QDoubleSpinBox *>(LengthInputDialog::fieldName());
            lengthField = dynamic_cast<LengthSpinBox *>(f) != nullptr;
            if (f == nullptr)
                return;
            shown = f->text();
            f->findChild<QLineEdit *>()->setText(typed);
            d->accept();
        });
    };

    // Feet and inches -- even on a metric grid: 3048 mm is 10'; 12' 6" typed.
    MeasurementUnits::setPreferredLength(MeasurementUnits::Feet);
    props->setGridUnits(MonitorProperties::Meters);
    QCOMPARE(MonitorFixtureItem::mountingHeightText(props, fid), QString("Set Mounting Height… (10')"));
    answerWith("12' 6\"");
    QVERIFY(MonitorFixtureItem::askMountingHeight(nullptr, props, fid));
    QVERIFY(lengthField);
    QCOMPARE(asked, QString("Height above the stage deck:"));
    QCOMPARE(shown, QString("10'"));
    QCOMPARE(qRound(props->fixturePosition(fid, 0, 0).z()), qRound(150 * 25.4));
    // Where it is on the floor is left alone.
    QCOMPARE(props->fixturePosition(fid, 0, 0).x(), 1000.0f);
    // A metric length typed works too.
    answerWith("3.8 m");
    QVERIFY(MonitorFixtureItem::askMountingHeight(nullptr, props, fid));
    QCOMPARE(qRound(props->fixturePosition(fid, 0, 0).z()), 3800);

    // Metres -- even on a feet grid.
    MeasurementUnits::setPreferredLength(MeasurementUnits::Metres);
    props->setGridUnits(MonitorProperties::Feet);
    props->setFixturePosition(fid, 0, 0, QVector3D(1000.0f, 2000.0f, 2500.0f));
    QCOMPARE(MonitorFixtureItem::mountingHeightText(props, fid), QString("Set Mounting Height… (2.5 m)"));
    answerWith("4");
    QVERIFY(MonitorFixtureItem::askMountingHeight(nullptr, props, fid));
    QCOMPARE(shown, QString("2.5 m"));
    QCOMPARE(qRound(props->fixturePosition(fid, 0, 0).z()), 4000);

    // Millimetres: what the file keeps, shown as such.
    MeasurementUnits::setPreferredLength(MeasurementUnits::Millimetres);
    QCOMPARE(MonitorFixtureItem::mountingHeightText(props, fid), QString("Set Mounting Height… (4000 mm)"));

    props->removeFixture(fid);
    props->setGridUnits(before);
    MeasurementUnits::setPreferredLength(was);
}

QTEST_MAIN(MonitorFixtureItem_Test)

/* A moving head whose definition says 0 for its lens and its pan/tilt range
   (what the Fixture Editor's defaults give). */
static Fixture *zeroLensMoverTip(Doc *doc, const QString &name, quint32 address)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Cheapo");
    def->setModel("Mini Spot 10W");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("3ch");
    const char *nm[] = { "Pan", "Tilt", "Dimmer" };
    const QLCChannel::Group gp[] = { QLCChannel::Pan, QLCChannel::Tilt, QLCChannel::Intensity };
    QLCFixtureHead hd;
    for (int k = 0; k < 3; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(nm[k]);
        ch->setGroup(gp[k]);
        if (k < 2)
            ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
        hd.addChannel(quint32(k));
    }
    QLCPhysical ph;
    ph.setWidth(200); ph.setHeight(300); ph.setDepth(200);
    mode->setPhysical(ph);
    mode->insertHead(-1, hd);
    def->addMode(mode);
    Fixture *f = new Fixture(doc);
    f->setName(name);
    f->setFixtureDefinition(def, mode);
    f->setAddress(address);
    return doc->addFixture(f) ? f : nullptr;
}

void MonitorFixtureItem_Test::aZeroLensFixtureSaysItsBeamIsAssumed()
{
    Fixture *f = zeroLensMoverTip(m_doc, "Mini 1", 0);
    QVERIFY(f != nullptr);
    MonitorFixtureItem item(m_doc, f->id());
    const QString tip = item.baseToolTip();
    QVERIFY2(tip.contains("Beam angle: 15° (assumed: the definition says 0)"), qPrintable(tip));
    QVERIFY2(tip.contains("Pan/tilt: 540° (assumed: the definition says 0) × 270° (assumed: the definition says 0)"),
             qPrintable(tip));
    // A declared definition adds nothing.
    QLCFixtureDef *def = m_doc->fixtureDefCache()->fixtureDef("Martin", "MAC250+");
    QVERIFY(def != nullptr);
    Fixture *real = new Fixture(m_doc);
    real->setName("Real");
    real->setFixtureDefinition(def, def->modes().at(1));
    real->setAddress(100);
    QVERIFY(m_doc->addFixture(real));
    MonitorFixtureItem realItem(m_doc, real->id());
    QVERIFY(!realItem.baseToolTip().contains("assumed"));

    const QString dir = qEnvironmentVariable("QLC_ZEROLENS_SHOTS");
    if (!dir.isEmpty())
    {
        QDir().mkpath(dir);
        // The hover text on a tooltip-styled label.
        shotUseDarkTheme();
        QLabel label(tip);
        label.setObjectName("QTipLabel");
        label.setMargin(6);
        QPalette tp = label.palette();
        tp.setColor(QPalette::Window, tp.color(QPalette::ToolTipBase));
        tp.setColor(QPalette::WindowText, tp.color(QPalette::ToolTipText));
        label.setPalette(tp);
        label.setAutoFillBackground(true);
        label.ensurePolished();
        label.resize(label.sizeHint());
        QVERIFY(label.grab().save(QStringLiteral("%1/after-tooltip.png").arg(dir)));
    }
}

/* A one-colour-mixer light: @p before channels of nothing, then a dimmer,
   red, green and blue for each head. */
static QLCFixtureMode *mixerMode(QLCFixtureDef *def, const QString &name, int before, int heads)
{
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(name);
    int at = 0;
    const auto add = [&](const QString &what, QLCChannel::Preset preset) {
        QLCChannel *ch = def->channel(what);
        if (ch == nullptr)
        {
            ch = new QLCChannel();
            ch->setName(what);
            if (preset == QLCChannel::Custom)
                ch->setGroup(QLCChannel::Maintenance);
            else
                ch->setPreset(preset);
            def->addChannel(ch);
        }
        mode->insertChannel(ch, at++);
    };
    for (int i = 0; i < before; ++i)
        add(QStringLiteral("Spare %1").arg(i + 1), QLCChannel::Custom);
    for (int h = 0; h < heads; ++h)
    {
        const QString n = QString::number(h + 1);
        QLCFixtureHead head;
        for (int c = 0; c < 4; ++c)
            head.addChannel(at + c);
        add("Dimmer " + n, QLCChannel::IntensityDimmer);
        add("Red " + n, QLCChannel::IntensityRed);
        add("Green " + n, QLCChannel::IntensityGreen);
        add("Blue " + n, QLCChannel::IntensityBlue);
        mode->insertHead(-1, head);
    }
    mode->cacheHeads();
    def->addMode(mode);
    return mode;
}

void MonitorFixtureItem_Test::aNewModeIsDrawnByItsOwnChannels()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Mode Changer");
    QLCFixtureMode *wide = mixerMode(def, "Wide", 6, 2);     // colours at 7-9 and 11-13
    QLCFixtureMode *narrow = mixerMode(def, "Narrow", 0, 1); // colours at 1-3
    QVERIFY(m_doc->fixtureDefCache()->addFixtureDef(def));

    Fixture *fx = new Fixture(m_doc);
    fx->setFixtureDefinition(def, wide);
    QVERIFY(m_doc->addFixture(fx));
    MonitorGraphicsView view(m_doc);
    view.addFixture(fx->id(), QPointF(1000, 1000));
    MonitorFixtureItem *item = view.fixtureItemForId(fx->id());
    QVERIFY(item != nullptr);
    item->setSelected(true);
    QCOMPARE(item->headsCount(), 2);
    connect(m_doc, &Doc::fixtureChanged, &view, &MonitorGraphicsView::updateFixture);

    /* As the output reaches it before anything has heard of the new mode
       (its change is said last), and after. */
    fx->blockSignals(true);
    fx->setFixtureDefinition(def, narrow);
    fx->blockSignals(false);
    const QByteArray red("\xff\xff\x00\x00", 4);
    fx->setChannelValues(red);
    fx->setFixtureDefinition(def, narrow);
    fx->setChannelValues(QByteArray(4, 0));
    fx->setChannelValues(red);

    QCOMPARE(view.fixtureItemForId(fx->id()), item);         // the same light, still picked
    QVERIFY(item->isSelected());
    QCOMPARE(item->headsCount(), 1);
    QCOMPARE(item->m_heads.first()->m_item->brush().color(), QColor(255, 0, 0));

    // And back: two heads, by their own channels.
    fx->setFixtureDefinition(def, wide);
    QCOMPARE(item->headsCount(), 2);
    QByteArray blue(14, 0);
    blue[10] = blue[13] = char(255);                          // the second head's dimmer and blue
    fx->setChannelValues(blue);
    QCOMPARE(item->m_heads.at(1)->m_item->brush().color(), QColor(0, 0, 255));
    QCOMPARE(item->m_heads.at(0)->m_item->brush().color().alpha(), 0);
}

void MonitorFixtureItem_Test::aShutterWithValuesLeftOut()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Gappy Shutter");
    QLCChannel *dimmer = new QLCChannel();
    dimmer->setName("Dimmer");
    dimmer->setPreset(QLCChannel::IntensityDimmer);
    QLCChannel *shutter = new QLCChannel();
    shutter->setName("Shutter");
    shutter->setGroup(QLCChannel::Shutter);
    const auto cap = [shutter](uchar from, uchar to, QLCCapability::Preset preset) {
        QLCCapability *c = new QLCCapability(from, to, QStringLiteral("%1").arg(from));
        c->setPreset(preset);
        QVERIFY(shutter->addCapability(c));
    };
    cap(0, 9, QLCCapability::ShutterClose);
    cap(100, 109, QLCCapability::ShutterClose);               // 10-99 and 110-255: nothing said
    def->addChannel(dimmer);
    def->addChannel(shutter);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("2 channels");
    mode->insertChannel(dimmer, 0);
    mode->insertChannel(shutter, 1);
    def->addMode(mode);
    QVERIFY(m_doc->fixtureDefCache()->addFixtureDef(def));

    Fixture *fx = new Fixture(m_doc);
    fx->setFixtureDefinition(def, mode);
    QVERIFY(m_doc->addFixture(fx));
    MonitorFixtureItem item(m_doc, fx->id());
    QCOMPARE(item.m_heads.size(), 1);
    const auto alphaAt = [&](uchar value) {
        fx->setChannelValues(QByteArray(1, char(255)) + char(value));
        return item.m_heads.first()->m_item->brush().color().alpha();
    };
    QCOMPARE(alphaAt(5), 0);
    QCOMPARE(alphaAt(50), 255);
    QCOMPARE(alphaAt(105), 0);
    QCOMPARE(alphaAt(250), 255);
}
