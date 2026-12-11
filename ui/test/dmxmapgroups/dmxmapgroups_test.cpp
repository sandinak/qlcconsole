/*
  Q Light Controller Plus - Test Unit
  dmxmapgroups_test.cpp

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

#include <QApplication>
#include <QImage>
#include <QMouseEvent>
#include <QDir>
#include <QPalette>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#include "universeoutputview.h"
#undef private
#include "dmxmapgroups_test.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "doc.h"

void DmxMapGroups_Test::init()
{
    m_doc = new Doc(this);
}

void DmxMapGroups_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

static Fixture *plain(Doc *doc, const QString &name, quint32 address, quint32 channels)
{
    Fixture *fx = new Fixture(doc);
    fx->setName(name);
    fx->setChannels(channels);
    fx->setUniverse(0);
    fx->setAddress(address);
    if (!doc->addFixture(fx))
    {
        delete fx;
        return nullptr;
    }
    return fx;
}

/* A fixture with a real definition: red, green, blue, a dimmer, pan, tilt. */
static Fixture *colourHead(Doc *doc, const QString &name, quint32 address, int heads = 1)
{
    static int n = 0;
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Map");
    def->setModel(QString("Group %1").arg(++n));
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("Basic");
    const struct { const char *name; QLCChannel::Preset preset; } ch[] = {
        { "Dimmer", QLCChannel::IntensityDimmer }, { "Red", QLCChannel::IntensityRed },
        { "Green", QLCChannel::IntensityGreen }, { "Blue", QLCChannel::IntensityBlue },
        { "Pan", QLCChannel::PositionPan }, { "Tilt", QLCChannel::PositionTilt } };
    int idx = 0;
    for (int h = 0; h < heads; ++h)
        for (int i = 0; i < 6; ++i)
        {
            QLCChannel *c = new QLCChannel();
            c->setName(ch[i].name);
            c->setPreset(ch[i].preset);
            def->addChannel(c);
            mode->insertChannel(c, idx++);
        }
    def->addMode(mode);
    if (!doc->fixtureDefCache()->addFixtureDef(def))
    {
        delete def;
        return nullptr;
    }
    Fixture *f = new Fixture(doc);
    f->setName(name);
    f->setFixtureDefinition(def, mode);
    f->setUniverse(0);
    f->setAddress(address);
    if (!doc->addFixture(f))
    {
        delete f;
        return nullptr;
    }
    return f;
}

static UniverseOutputView *viewOf(Doc *doc, int columns = 16)
{
    UniverseOutputView *v = new UniverseOutputView(doc);
    v->setUniverse(0);
    v->fitWidth(UniverseOutputView::widthFor(columns));
    v->resize(v->sizeHint());
    v->show();
    return v;
}

void DmxMapGroups_Test::runsAreComputedPerFixtureWithWrapAndOverlap()
{
    Fixture *a = plain(m_doc, "Wash A", 10, 12);         // 11-22: wraps at 16
    Fixture *b = plain(m_doc, "Spot B", 40, 4);          // 41-44
    // Doc refuses an overlap when adding, but a patch edited later can make one.
    Fixture *c = plain(m_doc, "Spot C", 60, 4);
    QVERIFY(a != nullptr && b != nullptr && c != nullptr);
    c->setAddress(42);                                   // 43-46, on B's 43-44
    QScopedPointer<UniverseOutputView> v(viewOf(m_doc));

    const QVector<UniverseOutputView::Run> &runs = v->runs();
    QCOMPARE(runs.size(), 3);
    QCOMPARE(runs.at(0).fixtureId, a->id());
    QCOMPARE(runs.at(0).first, 10);
    QCOMPARE(runs.at(0).last, 21);
    QVERIFY(!runs.at(0).overlaps);
    QCOMPARE(runs.at(1).first, 40);
    QCOMPARE(runs.at(1).last, 43);
    QVERIFY(runs.at(1).overlaps);
    QVERIFY(runs.at(2).overlaps);

    // Channels: free, in a run, the later fixture owns the shared ones.
    QCOMPARE(v->runAt(0), -1);
    QCOMPARE(v->runAt(9), -1);
    QCOMPARE(v->runAt(10), 0);
    QCOMPARE(v->runAt(21), 0);
    QCOMPARE(v->runAt(22), -1);
    QCOMPARE(v->runAt(41), 1);
    QCOMPARE(v->runAt(42), 2);
    QVERIFY(!v->overlapsAt(41));
    QVERIFY(v->overlapsAt(42));
    QVERIFY(v->overlapsAt(43));
    QVERIFY(!v->overlapsAt(44));
    QVERIFY(v->describe(42).contains("OVERLAPS Spot B"));

    // The wrap: row 0 holds 11-16 and is open at its right, row 1 17-22 open at its left.
    bool openL = true, openR = false;
    const QRect r0 = v->segmentRect(0, 0, &openL, &openR);
    QVERIFY(!openL && openR);
    QCOMPARE(r0.left(), v->cellRect(10).left());
    QCOMPARE(r0.right(), v->cellRect(15).right());
    const QRect r1 = v->segmentRect(0, 1, &openL, &openR);
    QVERIFY(openL && !openR);
    QCOMPARE(r1.left(), v->cellRect(16).left());
    QCOMPARE(r1.right(), v->cellRect(21).right());
    QVERIFY(v->segmentRect(0, 2).isEmpty());
    // Overlaps are red; the others are not.
    QCOMPARE(v->outlineColour(1), QColor(235, 60, 60));
    QVERIFY(v->outlineColour(0) != QColor(235, 60, 60));

    // A patch change is picked up (the runs are cached, not stale).
    a->setAddress(100);
    QCOMPARE(v->runs().first().first, 40);        // sorted again: B first
    QCOMPARE(v->runAt(10), -1);
    QCOMPARE(v->runAt(100), 2);
}

void DmxMapGroups_Test::theLabelShowsWhenItFits()
{
    Fixture *wide = plain(m_doc, "Wash", 0, 8);                   // 8 cells wide
    Fixture *thin = plain(m_doc, "A very long fixture name", 20, 1);
    Fixture *mid = plain(m_doc, "Moving Head Left", 30, 3);       // 3 cells: cut short
    QVERIFY(wide && thin && mid);
    QScopedPointer<UniverseOutputView> v(viewOf(m_doc));
    const QVector<UniverseOutputView::Run> &runs = v->runs();
    QCOMPARE(runs.at(0).label, QString("Wash"));
    // One cell holds no whole name: a cut one ends in an ellipsis, or the id, or nothing.
    const QString t = runs.at(1).label;
    QVERIFY2(t.isEmpty() || t == QString("#%1").arg(thin->id()) || t.endsWith(QChar(0x2026)), qPrintable(t));
    QVERIFY(t != thin->name());
    // Three cells: the name is cut short with an ellipsis, or whole if it fits.
    const QString m = runs.at(2).label;
    QVERIFY2(m == "Moving Head Left" || (m.endsWith(QChar(0x2026)) && m.size() >= 4), qPrintable(m));
    QVERIFY(m.size() <= QString("Moving Head Left").size());
}

void DmxMapGroups_Test::hoveringOneChannelLightsTheWholeFixture()
{
    plain(m_doc, "Front Wash", 4, 8);                // 5-12
    plain(m_doc, "Back Wash", 12, 6);                // 13-18, next to it
    QScopedPointer<UniverseOutputView> v(viewOf(m_doc));
    QVERIFY(QTest::qWaitForWindowExposed(v.data()));
    QCOMPARE(v->hoveredRun(), -1);
    QVERIFY(!v->isHighlighted(0));

    auto move = [&v](int ch) {
        const QPoint at = v->cellRect(ch).center();
        QMouseEvent e(QEvent::MouseMove, QPointF(at), v->mapToGlobal(QPointF(at)),
                      Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(v.data(), &e);
    };
    // The left gutter pixel of the first run, mid-height of its cell.
    const QRect seg = v->segmentRect(0, 0);
    const QPoint edge(seg.left() - 1, seg.center().y());
    const QColor resting = v->grab().toImage().pixelColor(edge);
    QCOMPARE(resting, v->outlineColour(0));

    move(8);                                        // the middle of Front Wash
    QCOMPARE(v->hoveredRun(), 0);
    QVERIFY(v->isHighlighted(0));
    QVERIFY(!v->isHighlighted(1));                  // its neighbour stays as it was
    const QColor lit = v->grab().toImage().pixelColor(edge);
    QVERIFY2(lit != resting, "the run's outline did not change when it was hovered");
    QVERIFY(lit.lightness() >= 160);

    move(14);                                       // a channel of the other
    QVERIFY(!v->isHighlighted(0));
    QVERIFY(v->isHighlighted(1));
    move(0);                                        // a free channel lights nothing
    QCOMPARE(v->hoveredRun(), -1);
    QCOMPARE(v->grab().toImage().pixelColor(edge), resting);

    // A click selects the fixture; the light stays when the pointer goes.
    const QPoint at = v->cellRect(6).center();
    QTest::mouseClick(v.data(), Qt::LeftButton, Qt::NoModifier, at);
    QCOMPARE(v->selectedRun(), 0);
    QVERIFY(v->isHighlighted(0));
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(v.data(), &leave);
    QVERIFY(v->isHighlighted(0));
    QTest::mouseClick(v.data(), Qt::LeftButton, Qt::NoModifier, at);   // again lets go
    QCOMPARE(v->selectedRun(), -1);
}

/* Shots (QLC_SHOT_DIR), written with the API that exists before and after. */
void DmxMapGroups_Test::shots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    // A rig: a row of heads, a few wide ones that wrap, a pair on one address, gaps.
    quint32 at = 0;
    for (int i = 1; i <= 6; ++i)
    {
        colourHead(m_doc, QString("Front Wash %1").arg(i), at);
        at += 6;
    }
    at += 10;
    colourHead(m_doc, "Moving Bar", at, 4);                // 24 channels, wraps
    at += 24;
    colourHead(m_doc, "Spot", at);
    // Doc refuses an overlap when adding; a patch edited later makes one.
    if (Fixture *twin = colourHead(m_doc, "Spot Twin", at + 20))
        twin->setAddress(at + 3);                           // overlaps the Spot
    at += 12;
    for (int i = 1; i <= 8; ++i)
    {
        plain(m_doc, QString("Dim %1").arg(i), at, 1);
        at += 1;
    }
    plain(m_doc, "Smoke", at + 4, 2);
    const QSize sizes[] = { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    const QPalette original = QApplication::palette();
    for (int theme = 0; theme < 2; ++theme)
    {
        if (theme == 1)
        {
            QPalette light;
            light.setColor(QPalette::Window, QColor(240, 240, 240));
            light.setColor(QPalette::WindowText, QColor(20, 20, 20));
            light.setColor(QPalette::Base, Qt::white);
            light.setColor(QPalette::Highlight, QColor(40, 100, 200));
            QApplication::setPalette(light);
        }
        for (const QSize &s : sizes)
        {
            UniverseOutputView v(m_doc);
            v.setUniverse(0);
            v.fitWidth(s.width() / 2);
            v.resize(v.sizeHint());
            v.show();
            QVERIFY(QTest::qWaitForWindowExposed(&v));
            const QPoint pt = v.cellRect(8).center();
            QMouseEvent e(QEvent::MouseMove, QPointF(pt), v.mapToGlobal(QPointF(pt)),
                          Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(&v, &e);
            QVERIFY(v.grab().save(QString("%1/dmxmap-%2-%3x%4.png").arg(dir, theme ? "light" : "dark")
                                      .arg(s.width()).arg(s.height())));
        }
    }
    QApplication::setPalette(original);
}

QTEST_MAIN(DmxMapGroups_Test)
