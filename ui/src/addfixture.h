/*
  Q Light Controller
  addfixture.h

  Copyright (c) Heikki Junnila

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

#ifndef ADDFIXTURE_H
#define ADDFIXTURE_H

#include <QWidget>
#include <QList>
#include <QSet>

#include "ui_addfixture.h"
#include "fixture.h"

class QLCFixtureDefCache;
class QTreeWidgetItem;
class QLCFixtureMode;
class QLCFixtureDef;
class OutputMap;
class QString;
class Doc;

/** @addtogroup ui_fixtures
 * @{
 */

#define SETTINGS_EXPANDED "addfixture/expanded"

class AddFixture final : public QDialog, public Ui_AddFixture
{
    Q_OBJECT
    Q_DISABLE_COPY(AddFixture)

public:
    /**
     * Create a new dialog for fixture definition selection.
     * If selectManufacturer and selectModel parameters are omitted, the
     * dialog selects "Generic Dimmer".
     *
     * @param parent The parent object that owns the dialog
     * @param doc QLC engine instance
     * @param fxi Fixture to edit (optional)
     */
    AddFixture(QWidget* parent, const Doc* doc, const Fixture* fxi = NULL);

    /** Destructor */
    ~AddFixture();

    /*********************************************************************
     * Value getters
     *********************************************************************/
public:
    /** Get the selected QLCFixtureDef */
    QLCFixtureDef *fixtureDef() const;

    /** Get the selected QLCFixtureMode */
    QLCFixtureMode* mode() const;

    /** Get the assigned friendly name */
    QString name() const;

    /** Get the assigned DMX address */
    quint32 address() const;

    /** Get the assigned DMX universe */
    quint32 universe() const;

    /** Pre-select a universe (e.g. the one the user right-clicked in) and move
     *  the default address into it. Call after construction, before exec(). */
    void preselectUniverse(quint32 universe);

    /** Start from @p like's definition and mode -- adding more of a model
     *  that is already in the show (right-click its Inventory folder). A
     *  generic dimmer starts on Generic. Call after construction, before exec(). */
    void preselectLike(const Fixture *like);

    /** Start on @p manufacturer's models, none picked (its Inventory folder). */
    void preselectManufacturer(const QString &manufacturer);

    /** Get the number of similar fixtures to add */
    int amount() const;

    /** Get the number of channels to leave between two fixtures */
    quint32 gap() const;

    /** Get the number of channels to use (ONLY for generic dimmers) */
    quint32 channels() const;

    /** Get if the entered address is valid or not */
    bool invalidAddress();

    /** Inventory mode: the fixture is being staged, not patched. Hides the
     *  universe/address/gap controls and makes address validity moot -- the
     *  fixture gets a real universe and address later, from the Patch view.
     *  Call after construction, before exec(). */
    void setInventoryMode(bool inventory);
    bool inventoryMode() const { return m_inventoryMode; }

    /** How the fixture is fed (DMX through a node, or natively over the
     *  network) and, for a network fixture, its unicast IP. */
    Fixture::Connection connection() const;
    /** Art-Net or WLED -- for a Network fixture. */
    Fixture::Transport transport() const;
    /** The connection combo's data for @p c sent by @p t. */
    static int connectionKey(Fixture::Connection c, Fixture::Transport t);
    QString ipAddress() const;

    /** A WLED patched as its LEDs (the "Pixels (Multi RGB)" mode offered for
     *  a WLED definition on Network (ArtNet/sACN)): how many LEDs, each a
     *  head of its own; 0 for any other mode. mode() is then a preview of
     *  that many -- FixtureCreator makes each fixture its own
     *  (WledFixture::applyPixels()). */
    int pixelLeds() const;
    /** Whether that pixel mode has a white channel per LED (Multi RGBW). */
    bool pixelRgbw() const;

protected:
    const Doc* m_doc;
    QLCFixtureDef* m_fixtureDef;
    QLCFixtureMode* m_mode;
    quint32 m_fixtureID;

    QString m_nameValue;

    quint32 m_addressValue;
    quint32 m_universeValue;
    int m_amountValue;
    quint32 m_gapValue;
    quint32 m_channelsValue;
    bool m_invalidAddressFlag;
    bool m_inventoryMode;
    class QComboBox *m_connectionCombo = nullptr;
    class QLineEdit *m_ipEdit;
    class QLabel *m_ipRangeLabel = nullptr;     ///< "One each: .60 to .63"
    void updateIpRange();
    /** A WLED by its own API gets a universe of its own (FixtureCreator):
     *  the universe and address fields don't apply, and this says so. */
    class QLabel *m_ownUniverseLabel = nullptr;
    /** Adding or patching a WLED by its own API (not staging it). */
    bool ownUniverse() const;
public:
    /** An Art-Net/sACN network fixture whose IP the picked universe doesn't
     *  reach (UX-67): FixtureCreator puts it on a universe that does, at
     *  the address given, and the dialog says so where the universe is. */
    bool routesElsewhere() const;
private:
    /** Universe, address and gap on or off for what is picked. */
    void updateAddressFields();

    /** The pixel mode: its LED count (read from the device, or typed), the
     *  definition it previews (this dialog's), and what the device said. */
    class QLabel *m_ledsLabel = nullptr;
    class QSpinBox *m_ledsSpin = nullptr;
    class QPushButton *m_ledsReadButton = nullptr;
    class QLabel *m_ledsInfoLabel = nullptr;
    /** The same device already in the show the other way (its API vs
     *  Art-Net/sACN): both can't drive it at once. */
    class QLabel *m_ipConflictLabel = nullptr;
    QLCFixtureDef *m_pixelDef = nullptr;
    class QNetworkAccessManager *m_nam = nullptr;
    QString m_ledsAskedIp;          ///< the IP last asked for its LED count
    class QTimer *m_ledsReadTimer = nullptr;    ///< asks once the IP stops changing
    /** Whether the mode combo's current entry is a pixel mode (and which). */
    bool pixelModePicked(bool *rgbw = nullptr) const;
    /** Make the preview of the pixel mode for the count now in the spin. */
    void buildPixelPreview();
    /** Ask the WLED at the IP how many LEDs it drives (/json/info). */
    void readLedsFromDevice();
    /** The pixel rows shown for a pixel mode only. */
    void updatePixelRows();
    void updateIpConflict();

    /*********************************************************************
     * Fillers
     *********************************************************************/
protected:
    /** Fill all known fixture definitions to the tree view. Select the
        given model from the given manufacturer. */
    void fillTree(const QString& selectManufacturer,
                  const QString& selectModel);

    /** Every word typed in the search box is in "manufacturer model", in any
     *  order ("american mega"); an empty search matches all. */
    bool matchesSearch(const QString &manufacturer, const QString &model) const;

    /** Return in the search box: pick the first match when none is picked. */
    bool eventFilter(QObject *watched, QEvent *event) override;

    /** The model picked before the search hid it, and its mode. */
    QString m_pickedManuf, m_pickedModel, m_pickedMode;

    /** Fill all modes of the current fixture to the mode combo */
    void fillModeCombo(const QString& text = QString());

    /** Find the next free address space for current fixture selection,
        amount and address gap. Sets the address to address spin. */
    void findAddress();

    /**
     * Attempt to find the next contiguous free address space for the given
     * number of channels. The address will not span multiple universes.
     * If a suitable address space cannot be found, QLCChannel::invalid() is
     * returned
     *
     * @param numChannels Number of channels in the address space
     * @return The address or QLCChannel::invalid() if not found
     */
    static quint32 findAddress(quint32 numChannels, QList<Fixture*> const& fixtures,
                               quint32 maxUniverses);

    /**
     * Try to find the next free address from the given universe for
     * the given number of channels. QLCChannel::invalid() is returned if
     * an adequate address range cannot be found.
     *
     * @param universe The universe to search from
     * @param numChannels Number of free channels required
     * @param fixtures Current fixtures
     * @param currentFixture ID of current fixture, that will be ignored
     * @return An address or QLCChannel::invalid() if address space not available
     */
    static quint32 findAddress(quint32 universe, quint32 numChannels,
                               QList<Fixture*> const& fixtures, quint32 currentFixture = Fixture::invalidId());

    /** Update the maximum amount of fixtures for the universe */
    void updateMaximumAmount();

    /** Check if an address is available for contiguous channels.
     *  Note that value is an absolute address.
     */
    bool checkAddressAvailability(int value, int channels);

protected:
    int m_fxiCount;

    /*********************************************************************
     * Slots
     *********************************************************************/
protected slots:
    /** Callback for mode selection changes */
    void slotModeActivated(int modeIndex);

    /** Callback for universe combo activations */
    void slotUniverseActivated(int universe);

    /** Callback for address spin changes */
    void slotAddressChanged(int value);

    /** Callback for channels spin value changes */
    void slotChannelsChanged(int value);

    /** Callback for tree view selection changes */
    void slotSelectionChanged();

    /** Callback for tree double clicks (same as select + OK) */
    void slotTreeDoubleClicked(QTreeWidgetItem* item);

    /** Callback for friendly name editing */
    void slotNameEdited(const QString &text);

    /** Callback for fixture amount value changes */
    void slotAmountSpinChanged(int value);

    /** Callback for address gap value changes */
    void slotGapSpinChanged(int value);

    /** Callback for fixture search filter changes */
    void slotSearchFilterChanged(QString filter);

    /** Callback for button to open the Address Tool */
    void slotDiptoolButtonClicked();

protected:
    /** Does the whole block (amount x channels, the gap between) fit from
     *  the address shown? No: with @p mayMove, adding, the address goes to
     *  the next gap on this universe that takes it, and says so; else (or
     *  with no such gap) the address is marked wrong. */
    void checkOverlapping(bool mayMove = false);
    /** The block fits from @p address (0-based) on the universe shown:
     *  inside its 512 and on no channel a fixture or the venue holds. */
    bool blockFits(int address);
    /** The first address at or above @p from where the block fits, else
     *  the first from the start of the universe; -1: nowhere on it. */
    int nextFittingAddress(int from);

    /** Names of all fixtures already in the doc, excluding the one being
     *  edited (m_fixtureID). Used for prepopulation and conflict checks. */
    QSet<QString> existingFixtureNames() const;

    /** Show/hide the name-conflict warning. A single add uses the typed name
     *  verbatim, so it warns when that name is taken; a multi add auto-numbers
     *  to avoid collisions, so the warning stays hidden. */
    void checkNameConflict();

    /*********************************************************************
     * Search online (docs/features/fixture-library.md)
     *********************************************************************/
public:
    /** The "Search online" box under the search field. */
    class QCheckBox *onlineCheck() const { return m_onlineCheck; }

protected:
    /** The online results for the search text, under "Online" at the end
     *  of the tree: only what this computer doesn't have already. */
    void fillOnline();
    /** Put the count/status line back: fixtures found, or online status. */
    void updateStatusLine();

protected slots:
    void slotOnlineToggled(bool on);
    void slotOnlineIndexReady();
    void slotOnlineIndexFailed(const QString &reason);
    void slotOnlineInstalled(class QLCFixtureDef *def);
    void slotOnlineFailed(const QString &reason);

protected:
    class QCheckBox *m_onlineCheck = nullptr;
    QString m_onlineStatus;            ///< "Getting ...", a failure; empty = count
    QString m_countText;               ///< "Fixtures found: N"
    bool m_onlineError = false;
};

/** @} */

#endif
