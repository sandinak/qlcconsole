/*
  Q Light Controller Plus
  safetext_test.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef SAFETEXT_TEST_H
#define SAFETEXT_TEST_H

#include <QObject>

class SafeText_Test final : public QObject
{
    Q_OBJECT

private slots:
    /** Text for a label: a name that names a file is the words themselves. */
    void aNameOpensNoFile();
    void theAppsOwnTextIsLeftAlone();
    /** Tooltips of widgets and rows, whoever set them. */
    void aTooltipOpensNoFile();
};

#endif
