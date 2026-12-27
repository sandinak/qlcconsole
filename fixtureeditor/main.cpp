/*
  Q Light Controller - Fixture Definition Editor
  main.cpp

  Copyright (C) Heikki Junnila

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
#include <QTextStream>
#include <QTranslator>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLocale>
#include <QString>
#include <QDebug>
#include <QDir>

#include "qlcconfig.h"
#include "qlcfile.h"
#include "apputil.h"
#include "app.h"
#include "fixtureeditorlink.h"
#include "windowlistserver.h"

// Single-instance handoff: qlcconsole's "Edit Fixture Definition..." launches
// this binary fresh every time (QProcess::startDetached(), see
// AppUtil::launchFixtureEditor() in ui/src/apputil.cpp) -- with the editor
// already open, right-clicking a different fixture used to pop up a whole
// separate app window instead of adding another tab to the one already
// there. A fixed QLocalServer name lets a second launch detect the first,
// hand it the path to open, and exit immediately instead of ever
// constructing its own App.
static const char *KSingleInstanceServerName = "qlcconsole-fixtureeditor-instance";

/* Use this namespace for command-line arguments so that we don't pollute
   the global namespace. */
namespace FXEDArgs
{
/**
 * Specifies a fixture file name to load after all initialization
 * has been done
 */
QString fixture;

/** Opened by qlcconsole for that one file: quit when it is closed. */
bool closeWhenDone = false;

/**
 * Specifies a locale for forced translation
 */
QString locale;
}

#define endl Qt::endl

/**
 * Prints the application version
 */
void printVersion()
{
    QTextStream cout(stdout, QIODevice::WriteOnly);

    cout << endl;
    cout << App::longName() << " " << App::version() << endl;
    cout << "This program is licensed under the terms of the ";
    cout << "Apache 2.0 license." << endl;
    cout << "By Branson Matheson" << endl;
    cout << "Based on QLC+ 4.14.4 and the work of Heikki Junnila and Massimo Callegari" << endl;
    cout << endl;
}

/**
 * Prints possible command-line options
 */
void printUsage()
{
    QTextStream cout(stdout, QIODevice::WriteOnly);

    cout << "Usage:";
    cout << "  qlcconsole-fixtureeditor [options]" << endl;
    cout << "Options:" << endl;
    cout << "  -o or --open <file>\t\tOpen the specified fixture definition file" << endl;
    cout << "  --close-when-done\t\tQuit once that file is closed (when opened by qlcconsole)" << endl;
    cout << "  -l or --locale <locale>\tForce a locale for translation" << endl;
    cout << "  -h or --help\t\t\tPrint this help" << endl;
    cout << "  -v or --version\t\tPrint version information" << endl;
    cout << endl;
}

/**
 * Parse command line arguments
 *
 * @param argc Number of arguments in array argv
 * @param argv Arguments array
 *
 * @return true to continue with application launch; otherwise false
 */
bool parseArgs()
{
    QStringListIterator it(QCoreApplication::arguments());
    while (it.hasNext() == true)
    {
        QString arg(it.next());

        if (arg == "-v" || arg == "--version")
        {
            /* Don't print anything, since version is always
               printed before anything else. Just make the app
               exit by returning false. */
            return false;
        }
        else if (arg == "-h" || arg == "--help")
        {
            printUsage();
            return false;
        }
        else if (arg == "-o" || arg == "--open")
        {
            if (it.hasNext() == true)
                FXEDArgs::fixture = it.next();
        }
        else if (arg == "--close-when-done")
        {
            FXEDArgs::closeWhenDone = true;
        }
        else if (arg == "-l" || arg == "--locale")
        {
            if (it.hasNext() == true)
                FXEDArgs::locale = it.next();
        }
    }

    return true;
}

void loadTranslation(const QString& locale, QApplication& app)
{
    QString lc;
    if (FXEDArgs::locale.isEmpty() == true)
        lc = locale;
    else
        lc = FXEDArgs::locale;
    QString file(QString("qlcconsole_%1").arg(lc));

    QString path = QLCFile::systemDirectory(TRANSLATIONDIR).path();
    QTranslator* translator = new QTranslator(&app);
    if (translator->load(file, path) == true)
    {
        qDebug() << "Using translation for" << lc;
        QCoreApplication::installTranslator(translator);
    }
    else
    {
        qDebug() << "Unable to find translation for" << lc;
    }
}

/**
 * THE entry point for the application
 *
 * @param argc Number of arguments in array argv
 * @param argv Arguments array
 */
int main(int argc, char** argv)
{
    /* Create the Qt core application object */
    QApplication qapp(argc, argv);

    /* Which .desktop entry this is, and the window icon at every size */
    AppUtil::setApplicationIdentity("qlcconsole-fixtureeditor");

#if defined(__APPLE__) || defined(Q_OS_MAC)
    /* Load plugins from within the bundle ONLY */
    QDir dir(QApplication::applicationDirPath());
    dir.cdUp();
    dir.cd("plugins");
    QApplication::setLibraryPaths(QStringList(dir.absolutePath()));
#endif

    /* Let te world know... */
    printVersion();

    /* Parse command-line arguments */
    if (parseArgs() == false)
        return 0;

    /* Load translation for current locale */
    loadTranslation(QLocale::system().name(), qapp);

    /* Single-instance handoff: if another Fixture Editor is already
       running, hand it our file (if any) over the local socket and exit
       immediately -- never construct our own App/window at all. */
    {
        QLocalSocket socket;
        socket.connectToServer(KSingleInstanceServerName);
        if (socket.waitForConnected(200) == true)
        {
            if (FXEDArgs::fixture.isEmpty() == false)
            {
                socket.write(FXEDArgs::fixture.toUtf8());
                socket.waitForBytesWritten(1000);
            }
            socket.disconnectFromServer();
            return 0;
        }
    }

    /* We're the first instance -- listen for later launches to hand files
       to. removeServer() first: a crashed previous instance can leave a
       stale local socket file behind on Unix, which would otherwise make
       listen() fail here even though nothing is actually listening. */
    QLocalServer::removeServer(KSingleInstanceServerName);
    QLocalServer *instanceServer = new QLocalServer(&qapp);
    instanceServer->listen(KSingleInstanceServerName);

    /* Create and initialize the Fixture Editor application object */
    App app;

    QObject::connect(instanceServer, &QLocalServer::newConnection, &app, [instanceServer, &app]() {
        QLocalSocket *client = instanceServer->nextPendingConnection();
        if (client == NULL)
            return;
        QObject::connect(client, &QLocalSocket::readyRead, &app, [client, &app]() {
            const QString path = QString::fromUtf8(client->readAll()).trimmed();
            if (path.isEmpty() == false)
                app.loadFixtureDefinition(path);
            app.raise();
            app.activateWindow();
        });
        QObject::connect(client, &QLocalSocket::disconnected, client, &QLocalSocket::deleteLater);
    });

    /* qlcconsole's Window menu lists what is open here. */
    WindowListServer windowList([&app]() { return app.openDefinitions(); },
                                [&app](int id) { app.showDefinition(id); });
    windowList.listen(FixtureEditorLink::defaultServerName());

    if (FXEDArgs::fixture.isEmpty() == false)
    {
        app.setCloseWhenDone(FXEDArgs::closeWhenDone);
        app.loadFixtureDefinition(FXEDArgs::fixture);
        // Repair cancelled, or nothing loaded: there is nothing to stay open for.
        app.quitIfDone();
    }

    /* Show and execute the application */
    app.show();
    return qapp.exec();
}
