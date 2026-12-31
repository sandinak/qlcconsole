/*
  Q Light Controller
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
#include <QMetaType>
#include <QtGlobal>
#include <QVariant>
#include <QLocale>
#include <QString>
#include <QObject>
#include <QDebug>
#include <QTimer>
#include <QHash>
#include <QDir>
#include <QFileInfo>

#include "qlcconfig.h"
#include "qlci18n.h"
#include "qlcfile.h"

#if defined(WIN32) || defined(__APPLE__)
  #include "debugbox.h"
#endif

#include "virtualconsole.h"
#include "simpledesk.h"
#include <QHostAddress>
#include <cstdio>

#include "webaccess.h"
#include "webaccesscontroller.h"
#include "webaccessauth.h"
#include "helpshots.h"
#include "showreviewcli.h"
#ifdef QLC_AI_ASSIST
#include "mcpbridge.h"
#endif
#include "connectionstree.h"
#include "apputil.h"
#include "app.h"
#include "doc.h"

/* Use this namespace for command-line arguments so that we don't pollute
   the global namespace. */
namespace QLCArgs
{
    /**
     * If true, switch to operate mode after ALL initialization is done.
     */
    bool operate = false;

    /**
     * Specifies a workspace file name to load after all initialization
     * has been done, but before switching to operate mode (if applicable)
     */
    QString workspace;

    /** If true, enables kiosk-mode (Operate mode locked, only virtual console) */
    bool kioskMode = false;

    /** If true, opens the application in full screen mode (-f, as QLC+ 4) */
    bool fullScreen = false;

    /** If true, adjusts the main window geometry instead of instructing the windowing system to "maximize" */
    bool fullScreenResize = false;

    /** If true, create and run a class to enable a web server for remote controlling */
    bool enableWebAccess = false;

    /** Number of a specific port to use for webaccess */
    int webAccessPort = 0;

    /** If true, the authentication feature of the web interface will be enabled */
    bool enableWebAuth = false;

    /** Path to passwords file for web access basic authentication */
    QString webAccessPasswordFile;

    /** Where web access listens (--web-bind): this computer only unless told */
    QHostAddress webAccessBindAddress;

    /** If true, enable a 5% of overscan when in fullscreen mode (Raspberry Only) */
    bool enableOverscan = false;

    /** If true, the application will add extra controls to close windows */
    bool noWindowManager = false;

    /** If true, hides the GUI to 1x1 pixel outside the screen */
    bool noGui = false;

    /** If not null, defines the place for a close button that in virtual console */
    QRect closeButtonRect = QRect();

    /** Debug output level */
    QtMsgType debugLevel = QtCriticalMsg;

    /** Log to file flag */
    bool logToFile = false;

    QFile logFile;

#if defined(WIN32) || defined(__APPLE__)
    /** The debug windows for Windows and OSX */
    DebugBox *dbgBox = NULL;
#endif
}

/**
 * Suppresses debug messages
 */
void qlcMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    Q_UNUSED(context)

    // Level first: a message below it is dropped, and converting it anyway
    // was an allocation per message -- many per tick, on the DMX threads.
    if (type < QLCArgs::debugLevel)
        return;

    QByteArray localMsg = msg.toLocal8Bit();
    if (QLCArgs::logToFile == true && QLCArgs::logFile.isOpen())
    {
        QLCArgs::logFile.write(localMsg);
        QLCArgs::logFile.write((char *)"\n");
        QLCArgs::logFile.flush();
    }
    fprintf(stderr, "%s\n", localMsg.constData());
    fflush(stderr);
}

#define endl Qt::endl

/**
 * Prints the application version
 */
void printVersion()
{
    QTextStream cout(stdout, QIODevice::WriteOnly);

    cout << endl;
    cout << APPNAME << " " << QLCCONSOLE_VERSION << " (build " << APPVERSION
         << ", " << QLCCONSOLE_GITREV << ")" << endl;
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
    cout << "  qlcconsole [options] [workspace.qlcc|.qxw]" << endl;
    cout << "Options:" << endl;
    cout << "  -c or --closebutton <x,y,w,h>\tPlace a close button in virtual console (only when -k is specified)" << endl;
    cout << "  -d or --debug <level>\t\tSet debug output level (0-3, see QtMsgType)" << endl;
    cout << "  -f or --fullscreen [resize]\tStart the application in full screen ('resize': fill the first screen by size)" << endl;
    cout << "  -g or --log\t\t\tLog debug messages to a file" << endl;
    cout << "  -h or --help\t\t\tPrint this help" << endl;
    cout << "  -k or --kiosk\t\t\tEnable kiosk mode (only virtual console in forced operate mode)" << endl;
    cout << "  -l or --locale <locale>\tForce a locale for translation" << endl;
    cout << "  -m or --nowm\t\t\tInform the application that the system doesn't provide a window manager" << endl;
    cout << "  -n or --nogui\t\t\tStart the application with the GUI hidden (requires --nowm)" << endl;
    cout << "  -o or --open <file>\t\tOpen the specified workspace file" << endl;
#ifdef QLC_AI_ASSIST
    cout << "  --mcp\t\t\t\tFor an MCP client (Claude Code, Claude Desktop): talk to the running qlcconsole" << endl;
    cout << "\t\t\t\tover stdio (Settings > AI Assist > MCP server; this computer only)" << endl;
#endif
    cout << "  -p or --operate\t\tStart in operate mode" << endl;
    cout << "  --review <file>\t\tShow Review with no window: list the show's design problems and exit" << endl;
    cout << "\t\t\t\t(0 clean, 1 warnings, 2 blockers, 3 unreadable; --review <file> --help for more)" << endl;
    cout << "  -v or --version\t\tPrint version information" << endl;
    cout << "  -w or --web\t\t\tEnable remote web access" << endl;
    cout << "  -wp or --web-port <port>\t\tSet the port to use for web access" << endl;
    cout << "  -wb or --web-bind <address>\tListen for web access on <address> (default 127.0.0.1, this computer only;" << endl;
    cout << "\t\t\t\t0.0.0.0 for every network). Others can change the show only with -wa" << endl;
    cout << "  -wa or --web-auth\t\tEnable remote web access with users authentication" << endl;
    cout << "  -a or --web-auth-file <file>\tSpecify a file where to store web access basic authentication credentials" << endl;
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
static bool isWorkspaceFile(const QString &arg)
{
    if (arg.startsWith(QLatin1Char('-')))
        return false;
    if (arg.endsWith(KExtWorkspace, Qt::CaseInsensitive) == false &&
        arg.endsWith(KExtWorkspaceConsole, Qt::CaseInsensitive) == false)
        return false;
    return QFileInfo(arg).isFile();
}

bool parseArgs()
{
    QStringListIterator it(QCoreApplication::arguments());
    while (it.hasNext() == true)
    {
        QString arg(it.next());

        if ((arg == "-c" || arg == "--closebutton") && it.hasNext() == true)
        {
            QString str(it.next());
            QStringList parts = str.split(",");
            if (parts.size() == 4)
            {
                QRect rect(parts[0].toInt(), parts[1].toInt(),
                           parts[2].toInt(), parts[3].toInt());
                if (rect.isValid() == true)
                    QLCArgs::closeButtonRect = rect;
            }
        }
        else if (arg == "-d" || arg == "--debug")
        {
            if (it.hasNext() == true)
                QLCArgs::debugLevel = QtMsgType(it.peekNext().toInt());
            else
                QLCArgs::debugLevel = QtMsgType(0);
        }
        else if (arg == "-g" || arg == "--log")
        {
            QLCArgs::logToFile = true;
            QString logFilename = QDir::homePath() + QDir::separator() + "qlcconsole.log";
            QLCArgs::logFile.setFileName(logFilename);
            if (!QLCArgs::logFile.open(QIODevice::Append))
            {
                qWarning() << "Could not open log file!";
                return false;
            }
        }
        else if (arg == "-f" || arg == "--fullscreen")
        {
            QLCArgs::fullScreen = true;
            if (it.hasNext() == true && it.peekNext() == "resize")
            {
                QLCArgs::fullScreenResize = true;
                it.next();
            }
            else if (it.hasNext() == true && it.peekNext() == "normal")
                it.next();
        }
        else if (arg == "-r" || arg == "--overscan")
        {
            QLCArgs::enableOverscan = true;
        }
        else if (arg == "-h" || arg == "--help")
        {
            printUsage();
            return false;
        }
        else if (arg == "-k" || arg == "--kiosk")
        {
            QLCArgs::kioskMode = true;
        }
        else if (arg == "-l" || arg == "--locale")
        {
            if (it.hasNext() == true)
                QLCi18n::setDefaultLocale(it.next());
        }
        else if (arg == "-o" || arg == "--open")
        {
            if (it.hasNext() == true)
                QLCArgs::workspace = it.next();
        }
        else if (arg == "-m" || arg == "--nowm")
        {
            QLCArgs::noWindowManager = true;
        }
        else if (arg == "-n" || arg == "--nogui")
        {
            QLCArgs::noGui = true;
        }
        else if (arg == "-p" || arg == "--operate")
        {
            QLCArgs::operate = true;
        }
        else if (arg == "-w" || arg == "--web")
        {
            QLCArgs::enableWebAccess = true;
        }
        else if (arg == "-wp" || arg == "--web-port")
        {
            if (it.hasNext() == true)
                QLCArgs::webAccessPort = it.next().toInt();
        }
        else if (arg == "-wb" || arg == "--web-bind")
        {
            if (it.hasNext())
            {
                const QString addr = it.next();
                QHostAddress bind;
                if (addr == "any" || addr == "*")
                    bind = QHostAddress(QHostAddress::AnyIPv4);
                else if (addr == "localhost")
                    bind = QHostAddress(QHostAddress::LocalHost);
                else
                    bind = QHostAddress(addr);
                if (bind.isNull())
                    fprintf(stderr, "Ignoring --web-bind %s: not an IP address. "
                                    "Web access stays on this computer only.\n", qPrintable(addr));
                else
                    QLCArgs::webAccessBindAddress = bind;
            }
        }
        else if (arg == "-wa" || arg == "--web-auth")
        {
            QLCArgs::enableWebAccess = true;
            QLCArgs::enableWebAuth = true;
        }
        else if (arg == "-a" || arg == "--web-auth-file")
        {
            if (it.hasNext())
                QLCArgs::webAccessPasswordFile = it.next();
        }
        else if (arg == "-v" || arg == "--version")
        {
            /* Don't print anything, since version is always
               printed before anything else. Just make the app
               exit by returning false. */
            return false;
        }
        else if (QLCArgs::workspace.isEmpty() && isWorkspaceFile(arg))
        {
            /* A workspace on its own, the way a file manager passes it
               (the Linux .desktop file's Exec=qlcconsole %f). Only an
               existing .qlcc/.qxw: anything else stays ignored. */
            QLCArgs::workspace = arg;
        }
    }

    return true;
}

/**
 * THE entry point for the application
 *
 * @param argc Number of arguments in array argv
 * @param argv Arguments array
 */
int main(int argc, char** argv)
{
    /* The info-only flags answer before any Qt GUI object exists: with no
       display (ssh, a headless Pi) QApplication aborts in the platform
       plugin. Same output as before: the version banner, then the usage. */
    for (int i = 1; i < argc; i++)
    {
        const QByteArray arg(argv[i]);
        if (arg == "-v" || arg == "--version")
        {
            printVersion();
            return 0;
        }
        if (arg == "-h" || arg == "--help")
        {
            printVersion();
            printUsage();
            return 0;
        }
    }

#ifdef QLC_AI_ASSIST
    /* --mcp: an MCP client started us to reach the running qlcconsole
       (AI Assist P3). No window, no show, no settings: stdin/stdout to the
       app's local socket. */
    if (McpBridge::wanted(argc, argv))
        return McpBridge::cliMain(argc, argv);
#endif

    // Before anything reads a setting: the help's pictures start from the
    // default layout and leave the user's own settings alone.
    HelpShots::isolateSettings();

    /* --review show.qlcc: Show Review with no window (CI, a teacher's folder
       of hand-ins); before the QApplication, so no window ever opens. */
    if (ShowReviewCli::wanted(argc, argv))
        return ShowReviewCli::cliMain(argc, argv);

#if !defined(Q_OS_MACOS)
    /* Asked for a style by name (-style / QT_STYLE_OVERRIDE)? Looked for
       before QApplication strips the argument out of argv. */
    bool styleRequested = qEnvironmentVariableIsEmpty("QT_STYLE_OVERRIDE") == false;
    for (int i = 1; i < argc; i++)
    {
        const QByteArray arg(argv[i]);
        if (arg == "-style" || arg == "--style" || arg.startsWith("-style=") || arg.startsWith("--style="))
            styleRequested = true;
    }
#endif

    /* Create the Qt core application object */
    QApplication qapp(argc, argv);

    /* Which .desktop entry this is, and the window icon at every size */
    AppUtil::setApplicationIdentity("qlcconsole");

#if !defined(Q_OS_MACOS)
    /* Fusion everywhere but macOS. The themes (App::applyTheme()) work by
       swapping the application QPalette, and the native Windows styles
       (windowsvista, windows11) draw push buttons, tool buttons, combo and
       spin boxes with the system's own light theme, ignoring the palette's
       Button colour but not its ButtonText -- so on a dark theme every one of
       them came out pale grey with pale text on it, unreadable. Fusion draws
       every control from the palette, so a theme looks the same on Windows
       and Linux as it does in the offscreen renders. macOS keeps its native
       style. */
    if (styleRequested == false)
        QApplication::setStyle(QStringLiteral("Fusion"));
#endif

    /* At least MIDI plugin requires this so best to declare it here for everyone */
    qRegisterMetaType<QVariant>("QVariant");

#if defined(__APPLE__) || defined(Q_OS_MAC)
    /* Load plugins from within the bundle ONLY */
    QDir dir(QApplication::applicationDirPath());
    dir.cdUp();
    dir.cd("plugins");
    QApplication::setLibraryPaths(QStringList(dir.absolutePath()));
#endif

    QLCi18n::init();

    /* Let the world know... */
    printVersion();

    /* Parse command-line arguments */
    if (parseArgs() == false)
        return 0;

    /* Load translation for main application */
    QLCi18n::installPlurals();              // "8 fixtures", not "8 fixture(s)"
    QLCi18n::loadTranslation("qlcconsole");

    /* Handle debug messages */
    qInstallMessageHandler(qlcMessageHandler);

    /* Create and initialize the QLC application object */
    App app;

    if (QLCArgs::enableOverscan == true)
        app.enableOverscan();

    if (QLCArgs::noWindowManager == true)
        QLCFile::setHasWindowManager(false);

    if (QLCArgs::noGui == true)
        app.disableGUI();

    // A -o/--open workspace loads here too, under the same StartupWindow as
    // the rest of boot, so the main window only ever appears once fully
    // ready -- see App::startup()'s doc comment.
    // A Connections tab the show reopens on is shown here, before anyone
    // chose it: it must not poll the network by itself (an Art-Net rescan
    // broadcasts ArtPoll on every interface, patched or not). The operator's
    // own arrival at the tab polls, once the event loop runs -- except
    // headless, where nobody arrives anywhere (pb3).
    ConnectionsTree::setArrivalScanEnabled(false);
    app.startup(QLCArgs::workspace);
    app.show();
    {
        const QString platform = QGuiApplication::platformName();
        if (platform != QLatin1String("offscreen") && platform != QLatin1String("minimal"))
            QTimer::singleShot(0, []() { ConnectionsTree::setArrivalScanEnabled(true); });
    }

    if (QLCArgs::operate == true)
        app.startInOperate();

    // Automated UI-screenshot hook (offscreen grabs); no-op unless QLC_SHOT_DIR set.
    app.captureScenarioIfRequested();
    // The help's pictures (tools/help-shots.sh); no-op unless QLC_HELP_SHOTS set.
    HelpShots::runIfRequested(&app);
    if (QLCArgs::kioskMode == true)
        app.enableKioskMode();
    if (QLCArgs::fullScreen == true)
        app.slotControlFullScreen(QLCArgs::fullScreenResize);
    if (QLCArgs::kioskMode == true && QLCArgs::closeButtonRect.isValid() == true)
        app.createKioskCloseButton(QLCArgs::closeButtonRect);

    /* Web access: the show's own setting (Connections ▸ Show control &
       sync ▸ Web access), or -w / -wa, which win for the whole session.
       Nothing listens while neither asks for it. */
    WebAccessController *webAccess = new WebAccessController(app.doc(), VirtualConsole::instance(),
                                                             SimpleDesk::instance());
    QObject::connect(webAccess, SIGNAL(toggleDocMode()),
            &app, SLOT(slotModeToggleFromWeb()));
    QObject::connect(webAccess, SIGNAL(loadProject(QString)),
            &app, SLOT(slotLoadDocFromMemory(QString)));
    QObject::connect(webAccess, SIGNAL(storeAutostartProject(QString)),
            &app, SLOT(slotSaveAutostart(QString)));

    if (QLCArgs::enableWebAccess == true)
    {
        webAccess->setCommandLine(QLCArgs::webAccessPort, QLCArgs::enableWebAuth, QLCArgs::webAccessPasswordFile,
                                  QLCArgs::webAccessBindAddress);
        WebAccess *server = webAccess->server();
        if (server == nullptr)
        {
            fprintf(stderr, "Web access could not start: the address or port is in use, "
                            "or not this computer's.\n");
        }
        else
        {
            fprintf(stdout, "Web access: %s\n", qPrintable(server->url()));
            if (server->listenAddress().isLoopback() == false)
            {
                fprintf(stderr, "WARNING: web access is reachable from the network (%s).\n",
                        qPrintable(server->listenAddress().toString()));
                if (QLCArgs::enableWebAuth == false)
                    fprintf(stderr, "         Without -wa, other devices can look but not change the show.\n");
            }
            fflush(stdout);
        }
    }

    /* kill -USR1 saves, kill -USR2 saves and quits, from another computer.
       Only now: until the show is open there is nothing to save, and a
       signal ends the app as it always did. */
    app.listenForSignals();

    const int rc = qapp.exec();
    /* Web access goes before the App and its Doc: its network thread
       answers a phone's beat, lift and KILL straight into the Doc's
       output rule keeper, so the thread is joined while that still exists. */
    delete webAccess;
    return rc;
}
