/*
  Q Light Controller Plus
  surfaceratings.cpp

  Copyright (C) Branson Matheson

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

#include "surfaceratings.h"

QList<SurfaceRatings::Feature> SurfaceRatings::features() { return {}; }
QList<SurfaceRatings::Board> SurfaceRatings::all() { return {}; }
SurfaceRatings::Board SurfaceRatings::forProfile(const QString &) { return Board(); }
QString SurfaceRatings::goodFor(const Board &) { return QString(); }
QString SurfaceRatings::notFor(const Board &) { return QString(); }
QString SurfaceRatings::tooltip(const Board &) { return QString(); }
QString SurfaceRatings::markdownTable() { return QString(); }
