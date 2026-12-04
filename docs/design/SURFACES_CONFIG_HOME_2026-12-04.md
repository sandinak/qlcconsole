# Where a board is set up: File ▸ Control Surfaces… (refines Q417, 2026-12-04)

**Decision (the user, 2026-12-04, after seeing the window on 053zp):** "I would
have expected setup to look more like the click on the surface in the footer.
We can probably move all that to the new menu for workflow purposes vs in
connections. I am fine leaving the info in connections in HID and universe
mapping as appropriate, but the surface config of what does what, applying
layouts, etc should be in the new menu."

This supersedes the part of Q417 A that left the mappings (what each control
does) in Connections ▸ Devices ▸ Control surfaces.

## What moved

| Was | Now |
|---|---|
| Connections ▸ Control surfaces ▸ **Map** (each board drawn) | File ▸ Control Surfaces… ▸ **Boards**, the right side for the board picked on the left. The same view the footer chip's click opens (title, map, jobs table, Controller Setup…, Lamp Test…, Board Log…, pages, Shift guard), under the board's layout, Set Up, Remove and Never for This Board |
| Connections ▸ Control surfaces ▸ **Triggers and Jobs** | File ▸ Control Surfaces… ▸ **Triggers and Jobs** |
| Connections ▸ Control surfaces ▸ **Board Options** | File ▸ Control Surfaces… ▸ **Board Options** |
| Learn… (desk roles) from a map | unchanged: opens the Desk Roles or Hazards tab of the same window |

## What stays in Connections ▸ Devices

The devices: the MIDI and HID inputs plugged in, the universe or port a board
is patched to and its profile, the game pads and other devices waiting for a
set-up (the Game pads and Other connected devices lines, which are device
information and are also in Board Options), Stop needs Shift on a board's
universe, . The Control surfaces page is a line,
*Set up what this board does in File ▸ Control Surfaces…*, with a
**Control Surfaces…** button; the line names the board picked in the tree.

## How

* `ControlSurfacesPanel` has three layouts: **Full** (the old page, used by
  tests), **Window** (its pages become tabs of the window, its map page goes to
  the Boards tab) and **Pointer** (Connections: the line, the button; the other rows stay built but hidden so the summary still reads
  the show).
* `ControlSurfaceBoards` is a list and a stack of per-board pages, and takes the
  map as its detail. `SurfaceMaps::setBoardPicker` makes it show one board
  without an All Boards button and without ending the filter on a tab change.
* The footer chip's click, the new-board window, Learn… in a map and
  Connections' button all call `ControlSurfacesWindow::open` / `openBoard`; a
  call from inside the window raises it, never a second one.
* No menu item is added (levels: the File item from Q420 is the only one).

## The Control Map moved too (same day, the user)

The Control Map table is "what does what", so it is in the window as its own
**Control Map** tab: one `ControlMapPanel`, no copy, with Assign to Control…,
Learn… and Emergency Stop… working there. Connections' Show control & sync has
no Control Map row or group; Set Up… for the map, the stop and the encoder bank
opens that tab (`ControlSurfacesWindow::openControlMap`). Web access and the
patch lines still go to Connections. Stop needs Shift stays as it is (Q392).

UX review (same day): the Boards pane fits the window and wraps (a flow layout for the option, page and legend rows, the drawing shrinks to the pane); Controller Setup and Game pads / Other connected devices have one place each, Board Options; with no board the Boards tab's two lines sit together.
