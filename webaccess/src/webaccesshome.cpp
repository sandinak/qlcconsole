/*
  Q Light Controller Plus - qlcconsole
  webaccesshome.cpp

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

#include "webaccesshome.h"

namespace
{
const char kHead[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#101214">
<title>qlcconsole</title>
<style>
:root{--bg:#101214;--card:#1b1f23;--fg:#eceff1;--dim:#9aa6b0;--line:#3a434b}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;background:var(--bg);color:var(--fg);font:18px/1.3 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
body{max-width:640px;margin:0 auto;padding:calc(env(safe-area-inset-top) + 16px) 16px calc(env(safe-area-inset-bottom) + 16px)}
h1{font-size:22px;margin:0 0 14px}
p{margin:0 0 14px;color:var(--dim)}
a.page{display:block;min-height:72px;margin:0 0 12px;padding:12px 16px;border-radius:16px;border:1px solid var(--line);background:var(--card);color:var(--fg);text-decoration:none}
a.page b{display:block;font-size:24px;line-height:1.2}
a.page span{color:var(--dim);font-size:16px}
a.page:active{border-color:var(--fg)}
a.page:focus-visible,a.old:focus-visible{outline:3px solid #7ab8ff;outline-offset:2px}
a.old{display:block;padding:14px 0;color:var(--dim)}
</style></head><body>
)HTML";

QString button(const QString &path, const QString &name, const QString &what)
{
    return QStringLiteral("<a class=\"page\" href=\"%1\"><b>%2</b><span>%3</span></a>\n").arg(path, name, what);
}
}

QString WebAccessHome::html(Visitor who)
{
    QString out = QString::fromUtf8(kHead);
    if (who == FirstAdmin)
    {
        out += QStringLiteral("<h1>Set up who can log in</h1>\n"
                              "<p>Nobody has an account yet, so the pages are closed. Make the first one, "
                              "on this computer, under Users.</p>\n")
             + button(QStringLiteral("/config"), QStringLiteral("Configuration"),
                      QStringLiteral("Users: add one with Everything"));
        return out + QStringLiteral("</body></html>\n");
    }

    out += QStringLiteral("<h1>What are you here to do?</h1>\n");
    if (who == Anyone)
        out += button(QStringLiteral("/run"), QStringLiteral("Run"),
                      QStringLiteral("The cue on now and the next one, with GO, Back and Stop"));
    out += button(QStringLiteral("/crew"), QStringLiteral("Crew"),
                  QStringLiteral("Your station\u2019s standbys and GOs"))
         + button(QStringLiteral("/spotter"), QStringLiteral("Spotter"),
                  QStringLiteral("Watch a laser, flame or fog, and say it is clear"))
         + button(QStringLiteral("/calls"), QStringLiteral("Stage manager"),
                  QStringLiteral("Every call, and who is standing by"));
    if (who == Anyone)
        out += button(QStringLiteral("/focus"), QStringLiteral("Focus"),
                      QStringLiteral("Aim the lights from out in the room"))
             + QStringLiteral("<a class=\"old\" href=\"%1\">Virtual Console, Simple Desk and Configuration "
                              "\u203a</a>\n").arg(oldPagePath());
    return out + QStringLiteral("</body></html>\n");
}
