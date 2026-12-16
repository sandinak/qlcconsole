/*
  Q Light Controller Plus
  rdmdevicesdialog.h

  Licensed under the Apache License Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing software
  distributed under the License is distributed on an "AS IS" BASIS
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#ifndef RDMDEVICESDIALOG_H
#define RDMDEVICESDIALOG_H

#include <QDialog>
#include <QList>

#include "rdmsession.h"
#include "qlcui_export.h"

class QTreeWidgetItem;
class QTreeWidget;
class QPushButton;
class QLineEdit;
class QComboBox;
class QSpinBox;
class QLabel;
class Doc;

/**
 * Find RDM devices on a node's ports or a wired line, and set them up:
 * address, mode, label, identify; overlaps shown. Opened from Connections
 * (a node, port or universe row). docs/design/RDM_DISCOVERY.md §3-4.
 */
class QLC_UI_EXPORT RdmDevicesDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit RdmDevicesDialog(Doc *doc, QWidget *parent = nullptr);
    ~RdmDevicesDialog();

    /** A port of an Art-Net node (patched or not). Returns its index. */
    int addNodePort(QLCIOPlugin *plugin, quint32 line, const QString &nodeAddress,
                    const QString &nodeName, int portNumber, quint32 portAddress,
                    qint64 patchedUniverse = -1);

    /** A wired line (or any RDM output), reached through @a universe */
    int addUniversePort(QLCIOPlugin *plugin, quint32 line, quint32 universe,
                        const QString &name);

    void selectPort(int index);
    int portCount() const { return m_ports.count(); }

    /** The session for port @a index (made on first use). For tests: a
     *  sender set on it before Find is used instead of the plugin. */
    RdmSession *session(int index);

    /** Start a search on the selected port */
    void findDevices();

    /** Is editing allowed now (Design mode)? */
    bool editable() const;

    /** How a device stands against the show's patch (§5) */
    struct Match
    {
        enum Kind { NotPatched, Matched, ByAddress, Moved };
        Kind kind = NotPatched;
        quint32 fixtureId = 0;
        QString text;
    };
    Match matchOf(const RdmDevice &dev, qint64 universe) const;

protected:
    void done(int r) override;

private slots:
    void slotPortChanged();
    void slotDeviceSelectionChanged();
    void slotSessionChanged();
    void slotApply();
    void slotIdentifyToggled(bool on);
    void slotLayOut();
    void slotIdentifyAllOff();
    void slotProblem(const QString &message);
    void slotRemember();
    void slotToPatch();

private:
    struct Port
    {
        RdmPortRef ref;
        QString label;
        bool wired = false;
        qint64 universe = -1;   //!< the QLC+ universe patched there, or -1
        RdmSession *session = nullptr;
        QTreeWidgetItem *item = nullptr;
    };

    RdmSession *currentSession() const;
    QStringList selectedUids() const;
    void rebuildTable();
    void updateDetail();
    void updateButtons();
    QString stateText(const RdmDevice &dev) const;
    void releaseSessions();

private:
    Doc *m_doc;
    QList<Port> m_ports;
    int m_current = -1;

    QTreeWidget *m_portTree;
    QTreeWidget *m_table;
    QLabel *m_status;
    QLabel *m_note;
    QPushButton *m_find;
    QPushButton *m_allOff;

    QLabel *m_detailTitle;
    QLineEdit *m_label;
    QSpinBox *m_address;
    QComboBox *m_mode;
    QPushButton *m_identify;
    QPushButton *m_apply;
    QPushButton *m_refresh;
    QSpinBox *m_layoutStart;
    QPushButton *m_layout;
    QPushButton *m_remember;
    QPushButton *m_toPatch;

    bool m_updating = false;
};

#endif
