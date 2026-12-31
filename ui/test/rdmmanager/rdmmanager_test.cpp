/*
  Q Light Controller Plus
  rdmmanager_test.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <QSet>
#include <functional>

#include "rdmmanager_test.h"
#include "../../../engine/test/common/stdprelude.h"
#define private public
#include "rdmmanager.h"
#undef private
#include "doc.h"

namespace
{
/* Answers the search of @p worker until it ends, @p reply saying what the
   line does for a range; how many answers it took, or -1 past 100,000. */
int search(RDMWorker &worker, const std::function<QVariantMap(qulonglong, qulonglong)> &reply)
{
    DiscoveryInfo all;
    all.startUID = 0;
    all.endUID = Q_UINT64_C(0xFFFFFFFFFFFF);
    worker.m_discoveryList = { all };
    worker.m_splits = 0;
    worker.m_requestState = RDMWorker::StateWait;
    for (int asked = 1; asked <= 100000; ++asked)
    {
        const DiscoveryInfo range = worker.m_discoveryList.first();
        worker.slotRDMDataReady(0, 0, reply(range.startUID, range.endUID));
        if (worker.m_requestState == RDMWorker::StateDiscoveryEnd || worker.m_discoveryList.isEmpty())
            return asked;
    }
    return -1;
}
}

void RdmManager_Test::theSearchFindsEveryDevice()
{
    Doc doc(this);
    RDMWorker worker(&doc);
    QSet<qulonglong> devices;
    for (qulonglong i = 0; i < 120; ++i)
        devices << Q_UINT64_C(0x454E00001000) + i;          // a truck of one kind
    for (qulonglong i = 0; i < 20; ++i)
        devices << Q_UINT64_C(0x08D000000001) + i * 7919;
    QSet<qulonglong> found;
    const int asked = search(worker, [&](qulonglong from, qulonglong to) {
        QList<qulonglong> in;
        for (qulonglong d : std::as_const(devices))
            if (d >= from && d <= to)
                in << d;
        if (in.isEmpty())
            return QVariantMap{ { "DISCOVERY_NO_REPLY", true } };
        if (in.size() > 1)
            return QVariantMap{ { "DISCOVERY_ERRORS", 1 } };
        found << in.first();
        return QVariantMap{ { "DISCOVERY_COUNT", 0 } };     // (its details aren't asked here)
    });
    QVERIFY2(asked > 0 && asked < 2000, qPrintable(QString::number(asked)));
    QCOMPARE(found, devices);
}

void RdmManager_Test::theSearchEndsWhateverAnswers()
{
    Doc doc(this);
    RDMWorker worker(&doc);
    const int asked = search(worker, [](qulonglong, qulonglong) { return QVariantMap{ { "DISCOVERY_ERRORS", 1 } }; });
    QVERIFY2(asked > 0 && asked < 10000, qPrintable(QString::number(asked)));
    // An answer after the end, or of another line's search.
    worker.slotRDMDataReady(0, 0, { { "DISCOVERY_NO_REPLY", true } });
    worker.slotRDMDataReady(0, 0, { { "DISCOVERY_ERRORS", 1 } });
    worker.slotRDMDataReady(0, 0, { { "DISCOVERY_COUNT", 0 } });
    QVERIFY(worker.m_discoveryList.isEmpty());
}

QTEST_MAIN(RdmManager_Test)
