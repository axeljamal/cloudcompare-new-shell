# Technical UI, part A (repairs, tool panels, status strip) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The in-view tools (segment, translate/rotate, cross section, point picking and the rest) look and behave like part of the new shell, the status bar says what is selected and which keys the active tool takes, and three gaps of the shell are closed.

**Architecture:** One new file pair, `qCC/ccShellTools.{h,cpp}`, owns everything about in-view tool panels: dressing a `ccOverlayDialog` as a card, the per-tool key table, the keys popover, and the list of visible panels that `ccShell::layoutOverlays()` reads to keep the view chips clear. A second pair, `qCC/ccShellStatus.{h,cpp}`, fills the classic `QStatusBar` with a key legend (left) and a selection readout (right), driven by `ccDBRoot::selectionChanged`. Everything is Qt Widgets; classic tool code is not edited except two guarded lines in `mainwindow.cpp`.

**Tech Stack:** C++17, Qt 6 Widgets (Fusion style, palette, `qCC/shell/theme.qss`), one QML file touched (`ToolList.qml`). Build: `~/.pixi/bin/pixi run -e build cmake --build .build --target CloudCompare`.

**Spec:** `~/reports/CloudCompare new shell technical UI.md` (steps 0 to 2 of its table). Steps 3 to 7 (scalar field section, reasons on disabled tools, recycle bin, jobs strip, docked parameter panels) get their own plans, parts B and C.

## Global Constraints

- Nothing changes in classic mode (`CC_CLASSIC_UI=1`): every new code path is behind `ccShell::Enabled()`.
- Tools keep their own widgets, object names, signals and keys. Widgets are restyled or wrapped, never recreated.
- `shell-tests/run.sh` must still pass; intended differences go in the allow lists in `shell-tests/compare.py` with a reason.
- Plugins keep working: `registerOverlayDialog`, `freezeUI` and the corner placement stay as they are.
- WCAG 2.2 as in the theme: 4.5:1 text, 2 px focus ring, every new control reachable by keyboard.
- CloudCompare's own terms are kept for tool names and buttons.
- No new dependency. Disk: about 12 GB free, build in place, no new bundle.

## Review Focus

- A tool panel shown, hidden and shown again (every tool is reused): the card and heading must not be added twice. Test: Task 2 shot run opens Segment twice.
- A plugin's overlay panel the key table does not know (qCompass, qBroom): it gets the card and heading, no keys button, no warning. Test: Task 2, open Compass.
- A panel wider than the room left of it (Segmentation is about 850 px): the view chips move below it, never under it. Test: Task 3 shot at 1100 px window width.
- Theme switched while a panel is open: card colours follow. Test: Task 1 switch + Task 2 shot with `CC_SHELL_SHOT_FLIP`.
- Nothing selected, or 2+ entities, or an entity with no scalar field: the status readout says so, never shows stale values. Test: Task 4 shots for 0, 1, 2 selected.

---

### Task 1: Repairs

**Files:**
- Modify: `qCC/shell/ToolList.qml` (keyboard), `qCC/ccShell.{h,cpp}` (theme choice, scalar field buttons), `qCC/shell/theme.qss`

**Interfaces:**
- Produces: `QSettings` key `Shell/theme` = `system` | `light` | `dark`; menu `menuShellTheme` under Display with actions `actionShellThemeSystem`, `actionShellThemeLight`, `actionShellThemeDark`; widget `shellSfBar` (a row of `QToolButton`s on the eight `toolBarSFTools` actions) under the Properties card title.

- [ ] **Step 1:** `ToolList.qml`: the list is a tab stop; Up/Down move a highlighted row, Return/Enter/Space run it, Down in the filter enters the list; the highlighted row shows a 2 px focus ring.
- [ ] **Step 2:** `ccShell::applyTheme()` reads `Shell/theme` (the `CC_SHELL_THEME` variable still wins); add the three checkable actions in an exclusive group in the Display menu; choosing one saves the key and re-applies at once.
- [ ] **Step 3:** `ccShell::buildCards()`: add `shellSfBar` below the Properties title: one `QToolButton` per action of `toolBarSFTools`, `setDefaultAction`, auto-raise, 28 px.
- [ ] **Step 4:** Build; shots: Tools tab with focus on a row, dark theme through the setting, Properties with the bar. Run `shell-tests/run.sh`.

### Task 2: Tool panels

**Files:**
- Create: `qCC/ccShellTools.h`, `qCC/ccShellTools.cpp`
- Modify: `qCC/CMakeLists.txt` (sources), `qCC/mainwindow.cpp` (`registerOverlayDialog`, `repositionOverlayDialog`), `qCC/shell/theme.qss`, `qCC/ccShell.cpp` (shot aid: `CC_SHELL_SHOT_WINDOW`)

**Interfaces:**
- Produces:
  - `namespace ccShellTools { void Dress(QDialog* panel); QList<QWidget*> VisiblePanels(); struct Key { QString keys; QString what; }; QList<Key> KeysOf(const QDialog* panel); QString TitleOf(const QDialog* panel); QDialog* ActivePanel(); QObject* Notifier(); }`
  - `Notifier()` emits `panelsChanged()` when a panel is shown, hidden, moved or resized.
  - dynamic property `shellTool=true` on a dressed panel; child widgets `shellToolTitle` (QLabel), `shellToolKeys` (QToolButton).
  - `MainWindow::repositionOverlayDialog` margin: 12 px in the shell, 5 px classic.

- [ ] **Step 1:** `Dress()`: once per panel (guarded by the property). Sets `WA_TranslucentBackground`, grows the top margin of the panel's own layout by the header height and places the header (title left, keys button right) in it, the way `ccShellDialogs` places its heading. No button is renamed or moved.
- [ ] **Step 2:** Title table by class name (CloudCompare's own tool names: "Segment", "Translate/Rotate", "Cross Section", "Point picking", "Point list picking", "Align (point pairs picking)", "Extract Sections", "Trace Polyline", "Camera parameters"); unknown class: the panel's `windowTitle()`.
- [ ] **Step 3:** Key table by class name, from the tools' own `addOverriddenShortcut` calls (segmentation: Space pause, Tab rectangle/polygon, I in, O out, C classify, E export, S colours, Return apply, Delete apply and delete, Esc cancel; translate/rotate: Space, Return, Esc; point picking: I, D, A, R, S, Esc; section extraction: Space, Delete, Esc; trace polyline: Return, Esc). The keys button opens a small popup listing them; panels with no entry get no button.
- [ ] **Step 4:** `theme.qss`: `QDialog[shellTool="true"]` card (panel colour, 1 px line, 12 px radius), flat sections as in tidied dialogs, and the default button drawn as a plain button (the tools' "default" is an accident of `autoDefault`).
- [ ] **Step 5:** `MainWindow::registerOverlayDialog`: call `ccShellTools::Dress(dlg)` when the shell is on. Shot aid: `CC_SHELL_SHOT_WINDOW=1` saves the main window with the panel drawn at its place.
- [ ] **Step 6:** Build; shots of Segment (opened twice), Translate/Rotate, Cross Section, Point picking, Compass, light and dark, and with `CC_SHELL_SHOT_FLIP`. Run `shell-tests/run.sh`.

### Task 3: View edges layout

**Files:**
- Modify: `qCC/ccShell.cpp` (`layoutOverlays`)

**Interfaces:**
- Consumes: `ccShellTools::VisiblePanels()`, `ccShellTools::Notifier()`.

- [ ] **Step 1:** `layoutOverlays()`: with a visible panel whose rectangle (mapped into the view area) meets the chips' row: centre the chips in the room left of the panel when they fit there, else place them 8 px below the panel. Re-run on `panelsChanged()`.
- [ ] **Step 2:** Build; shots at 1100 and 1700 px width with Segment and with Translate/Rotate.

### Task 4: Status strip

**Files:**
- Create: `qCC/ccShellStatus.h`, `qCC/ccShellStatus.cpp`
- Modify: `qCC/CMakeLists.txt`, `qCC/ccShell.cpp` (install), `qCC/shell/theme.qss`

**Interfaces:**
- Consumes: `ccShellTools::ActivePanel()`, `KeysOf()`, `Notifier()`; `MainWindow::db()` (`ccDBRoot::selectionChanged`), `MainWindow::getSelectedEntities()`.
- Produces: `namespace ccShellStatus { void Install(QMainWindow* window); }`; widgets `shellStatusKeys` (left), `shellStatusSelection` (permanent, right).

- [ ] **Step 1:** Left: while a tool panel is active, up to six of its keys as "Key  what" pairs; none otherwise (the classic temporary messages still show).
- [ ] **Step 2:** Right: nothing selected: "Nothing selected"; one entity: its name, "N points" or "N triangles", "SF: name" or "No scalar field", and "Shifted" when its global shift is not zero (tooltip: the shift vector and scale, in plain words); several: "N entities" and the total point count.
- [ ] **Step 3:** Build; shots for 0, 1, 2 selected and with Segment active. Run `shell-tests/run.sh`.
