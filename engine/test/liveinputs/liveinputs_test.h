/*
  Q Light Controller Plus - Unit test
  liveinputs_test.h

  Live inputs (docs/design/LIVE_INPUTS.md): reading what a stranger sent
  (OscValues), and the list the show keeps (LiveInputs).

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef LIVEINPUTS_TEST_H
#define LIVEINPUTS_TEST_H

#include <QObject>

class Doc;

class LiveInputs_Test final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    /* Reading a datagram (OscValues). */
    void whatAMessageSays();
    void aBundleIsReadWhole();
    void whatTheMixersAppSends();
    void whatIsNoValueIsLeftOut();
    void everyLengthIsChecked();
    void bundlesInBundlesHaveAnEnd();
    void aPacketHasAMostToSay();
    void aNameIsOnePlainLine();
    void anyBytesAtAll();

    /* The list (LiveInputs). */
    void aRowIsHeardByItsAddress();
    void theSendersOwnNumbers();
    void quietIsNotZero();
    void whatNoRowWantsIsOffered();
    void whatIsKeptHasAnEnd();
    void namesAndAddressesAreOneOfAKind();
    void aNewNameGoesToWhoeverUsesIt();
    void tryingOneIsForDesign();
    void savedWithTheShow();
    void aShowWithoutAnyIsSavedAsBefore();
    void aDamagedFileIsHeldToTheRules();
    void onlyLightsMayFollow();

private:
    Doc *m_doc = nullptr;
};

#endif
