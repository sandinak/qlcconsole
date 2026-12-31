/*
  Q Light Controller Plus
  rdmmanager_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef RDMMANAGER_TEST_H
#define RDMMANAGER_TEST_H

#include <QObject>

class RdmManager_Test final : public QObject
{
    Q_OBJECT

private slots:
    void theSearchFindsEveryDevice();
    /** Something on the line that isn't RDM answers everything with noise. */
    void theSearchEndsWhateverAnswers();
};

#endif
