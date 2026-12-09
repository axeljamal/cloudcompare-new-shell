# Tidy Dialogs Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Every dialog opened from the new shell looks tidy (mockup A), and ten most-used dialogs are re-laid into one aligned column, without touching `.ui` files, tool code or the classic interface.

**Architecture:** A new shell unit, `qCC/ccShellDialogs`, installs one application event filter. On a dialog's first show it applies a generic tidy-up (header, flat sections, spacing, equal field widths, rule above buttons), then, if the dialog's class has a registered recipe, moves the existing widgets into label/value grids. The parity probe is extended to record every dialog's controls so classic and shell can be compared value by value.

**Tech Stack:** C++17, Qt 6 Widgets (Fusion style + `qCC/shell/theme.qss`), CMake/Ninja through pixi, shell + Python 3 test scripts.

**Spec:** `docs/superpowers/specs/2026-12-09-dialogs-design.md`

## Global Constraints

- No edits to any `.ui` file or to dialog/tool `.cpp` files, except removing the existing `ccShell::Enabled()` `adjustSize()` block at `qCC/ccNormalComputationDlg.cpp:73-77` (Task 5).
- All new behaviour is off when `ccShell::Enabled()` is false. Classic mode pictures stay byte-identical.
- No option text is edited. Only a recipe dialog's default button may take the window title, and only when its recipe sets `titleOnDefaultButton`.
- Nothing visible today is hidden. Widgets are moved, never recreated.
- Skipped entirely: `QFileDialog`, `QMessageBox`, `QProgressDialog`, `QColorDialog`, `QInputDialog`, `QErrorMessage`, anything inheriting `ccOverlayDialog`, `ccRasterizeTool`, and any `QDialog` that is not a top-level window.
- Measurements: margins 20 px sides, 16 px top/bottom; row spacing 8 px; 14 px above a section heading; rows at least 32 px; header title 16 px semibold, subtitle 12 px muted.
- Colours come from `ccShell` tokens (`text`, `muted`, `line`, `focus`); no new hard-coded colours. WCAG 2.2 results of commit `64630a3b` must still hold in light and dark.
- Build: `~/.pixi/bin/pixi run -e build cmake --build .build --target CloudCompare`. Run: `./run-new-shell.sh`. Parity: `shell-tests/run.sh` must exit 0 at the end of every task.
- Disk has about 8 GB free: no `cmake --install`, no app bundle, keep pictures under `shell-tests/out/`.
- Commits are local on `new-shell`, one per task, ending with `Co-Authored-By: Claude Fable 5.2 <noreply@anthropic.com>`. Run `/verify` before each commit. No push.

## Review Focus

1. **A dialog object shown more than once** (several are kept and reused): the tidy-up runs once, the header's selection line is refreshed on every show, nothing is doubled. Test in Task 3.
2. **A dialog with a fixed size or no layout** (common in plugins): it must not clip. Fixed-size dialogs grow by the header height; a dialog with no layout is left as is. Test in Task 3.
3. **A control that appears after show** (`autoRadiusToolButton`, `helpTextEdit`): the grid keeps its cell, the window does not jump or clip. Test in Task 5.
4. **Long titles and multi-selection**: a title wider than the dialog is elided, not wrapped over the content; with several entities the subtitle reads "N entities"; with none it is hidden. Test in Task 3.
5. **Theme change while a dialog is open** (system light/dark switch): header and section headings follow, because they are styled by qss tokens, not painted colours. Test in Task 4.

---

## File Structure

- Create `qCC/ccShellDialogs.h`, `qCC/ccShellDialogs.cpp`: event filter, tidy-up, recipe engine.
- Create `qCC/ccShellRecipes.cpp`: recipe tables only (one function per dialog), so adding a batch later touches one file.
- Modify `qCC/ccShell.cpp`, `qCC/ccShell.h`: install the filter; make the screenshot aid work in classic mode.
- Modify `qCC/shell/theme.qss`: rules scoped by `[shellTidy="true"]`.
- Modify `qCC/CMakeLists.txt`: add the three new sources next to `ccShell.cpp`.
- Modify `shell-tests/probe.cpp`, `shell-tests/compare.py`: record and compare dialog controls.
- Create `shell-tests/steps-dialogs.txt`: session that opens the ten dialogs.
- Create `shell-tests/dialogs.txt`, `shell-tests/dialog-shots.sh`, `shell-tests/contact-sheet.py`: pictures and the before/after page.

---

### Task 1: Pictures in classic mode, and the baseline

**Files:**
- Modify: `qCC/ccShell.cpp:651-830` (`AfterShow`), `qCC/ccShell.h:164`
- Create: `shell-tests/dialogs.txt`, `shell-tests/dialog-shots.sh`

**Interfaces:**
- Produces: `shell-tests/dialog-shots.sh <mode> <theme> <outdir>` where mode is `classic`, `shell` or `shell-plain` (shell with `CC_SHELL_NO_TIDY=1`, used from Task 3 on) and theme is `light` or `dark`. Writes `<outdir>/<name>.png` per line of `dialogs.txt`, exits 1 if any picture is missing.
- Produces: `shell-tests/dialogs.txt`, one dialog per line: `name|action|select count|input` (`input` is `bin` or `text`).

- [ ] **Step 1: Write `dialogs.txt`** with these lines:

```
normals|actionComputeNormals|1|bin
subsample|actionSubsample|1|bin
sor|actionSORFilter|1|bin
noise|actionNoiseFilter|1|bin
distance-c2c|actionCloudCloudDist|2|bin
register|actionRegister|2|bin
transform|actionApplyTransformation|1|bin
scale|actionScale|1|bin
octree|actionComputeOctree|1|bin
ascii-open||0|text
```

Check each action name with `grep -n 'name="<action>"' qCC/ui_templates/mainWindow.ui` and correct any that differ. Two-cloud lines need two files loaded: the script passes `samples/hill.bin` twice.

- [ ] **Step 2: Write `dialog-shots.sh`** from the interface above, using `CC_SHELL_SHOT`, `CC_SHELL_SHOT_SELECT`, `CC_SHELL_SHOT_ACTION`, `CC_SHELL_THEME`. For `text` input reuse the `hill.asc` that `run.sh` makes in `shell-tests/out/`.

- [ ] **Step 3: Run it in classic mode to see it fail**

Run: `shell-tests/dialog-shots.sh classic light shell-tests/out/dialogs/classic-before`
Expected: exit 1, no pictures (the aid returns early without a shell instance).

- [ ] **Step 4: Make the aid mode-independent.** Split the `CC_SHELL_SHOT*` block out of `ccShell::AfterShow()` into `static void ccShell::RunShotAid(QMainWindow* window)`, using `window` instead of `shell->m_window`; shell-only parts (`CC_SHELL_SHOT_TAB`, `CC_SHELL_SHOT_PALETTE`) stay guarded by `s_instance`. Call it from `AfterShow()` before the `s_instance` early return, with `MainWindow::TheInstance()`.

- [ ] **Step 5: Run and prove the pictures are repeatable**

Run the Step 3 command twice, into `classic-before` and `classic-before-2`, then `cmp` each pair of pictures.
Expected: ten pictures each, `cmp` silent. If a dialog is not repeatable (a blinking caret), clear keyboard focus in `RunShotAid` just before the grab and re-run; mark any dialog that still differs in `dialogs.txt` with a trailing `|unstable` and compare it by the Task 2 dump instead.

- [ ] **Step 6: Parity and commit**

Run: `shell-tests/run.sh` → exit 0. Commit `Shell tests: dialog pictures in classic mode, baseline for stage 3`.

---

### Task 2: The probe records every dialog's controls

**Files:**
- Modify: `shell-tests/probe.cpp:269-320` (the accept-dialog function), `shell-tests/compare.py`
- Create: `shell-tests/steps-dialogs.txt`

**Interfaces:**
- Produces: in each step's JSON, next to the existing dialog description, `"controls": [{"name", "class", "value", "enabled", "visible"}]`, sorted by `name`, for the `QDialog` being accepted. Only widgets with a non-empty object name not starting with `qt_`, of class `QAbstractSpinBox`, `QComboBox`, `QAbstractButton` (checkable ones only), `QLineEdit`, `QAbstractSlider`, `QPlainTextEdit`, `QTextEdit`. `value` is a string: spin box `text()`, combo `currentText()`, button `isChecked()` as `true`/`false`, line edit `text()`, slider `value()`, text edits `toPlainText()`.
- Produces: `compare.py` problem class `controls`: for each step, the list must be equal between reference and the other run; a difference prints step, control name, field, both values. A step that recorded a `QDialog` but has no `controls` key is a problem.

- [ ] **Step 1: Write `steps-dialogs.txt`**: `select 0.0`, `run actionClone`, `snap cloned` (to read the clone's scene path), then for each single-cloud action of `dialogs.txt` a `select 0.0` + `run <action>`, then select the two clouds + `run actionCloudCloudDist`, select both + `run actionRegister`. End with `snap end`.

- [ ] **Step 2: Add the `controls` comparison to `compare.py`** and run `shell-tests/run.sh shell-tests/steps-dialogs.txt`.
Expected: FAIL with `controls` problems (key missing in every run).

- [ ] **Step 3: Record the controls in the probe**, just before it accepts a `QDialog`, per the interface above.

- [ ] **Step 4: Run again.** Expected: exit 0; the shell run's JSON holds more than 60 control records in total; the text-input session (`steps-text.txt`) shows controls for `AsciiOpenDlg`.

- [ ] **Step 5: Prove it catches a change.** Copy `shell-tests/out/steps-dialogs` to a scratch folder, change one `value` in its `shell.json`, run `python3 shell-tests/compare.py <scratch folder>` → exit 1 naming that control.

- [ ] **Step 6: Full parity, commit** `Shell tests: compare every dialog's controls between builds`.

---

### Task 3: Catch dialogs; header, margins, rule above buttons

**Files:**
- Create: `qCC/ccShellDialogs.h`, `qCC/ccShellDialogs.cpp`
- Modify: `qCC/ccShell.cpp` (constructor: call `ccShellDialogs::Install`), `qCC/CMakeLists.txt`, `qCC/shell/theme.qss`, `shell-tests/probe.cpp`, `shell-tests/compare.py`, `shell-tests/steps-dialogs.txt`

**Interfaces:**
- Produces:

```cpp
namespace ccShellDialogs
{
	//! Installs the application event filter (new shell only). CC_SHELL_NO_TIDY=1 makes it do nothing.
	void Install(ccShell* shell);
	//! Tidies a dialog now; false if it is skipped, not top-level, has no layout, or is already done
	bool Tidy(QDialog* dialog);
	//! True for the classes and bases listed in Global Constraints
	bool IsSkipped(const QDialog* dialog);
}
```

- Produces: dynamic property `shellTidy` = `true` on a tidied dialog; child `QLabel`s named `shellDialogTitle` and `shellDialogSubtitle`; a `QFrame` named `shellDialogRule` above the bottom button row.
- Produces (probe): per recorded dialog, `"tidy"` (the `shellTidy` property as a bool), `"titles"` (count of children named `shellDialogTitle`), `"clipped"` (true if any visible child's geometry extends outside the dialog's `rect()`); new step verb `again` (run the previous action once more).
- Consumes: `ccShell::Enabled()`, shell colour tokens via `theme.qss` (`@text`, `@muted`, `@line`).

- [ ] **Step 1: Write the failing check.** Add the three probe fields and `again`. In `compare.py` add a set `NOT_TIDIED` (class → reason, like the other allow lists) and these rules: in the `shell` run every recorded `QDialog` not in `NOT_TIDIED` has `tidy` true and `titles` 1; in `classic` and `original` `tidy` is false; `clipped` is false in every run. In `steps-dialogs.txt` add `again` after `run actionComputeNormals`, plus `run actionAbout` and one plugin dialog that calls `setFixedSize` (find one with `grep -rl setFixedSize plugins/core/Standard/*/src`, name its menu path in the steps file).
Run `shell-tests/run.sh shell-tests/steps-dialogs.txt` → FAIL, "not tidied: ccNormalComputationDlg…".

- [ ] **Step 2: Implement `Install`, `IsSkipped`, `Tidy`.** Filter on `QEvent::Show` for `QDialog` with `isWindow()`. `ccOverlayDialog` is tested with `inherits("ccOverlayDialog")`. In `Tidy`:
  - no layout → change nothing, return false;
  - set outer margins and spacing from Global Constraints on the top-level layout;
  - header: title and subtitle labels as children of the dialog, positioned in extra top contents margin (title height + subtitle height + 10 px), re-positioned on resize; title elided with `Qt::ElideRight` to the dialog's width;
  - subtitle text from the main window's selection: the entity name for one, `"%1 entities"` for several, hidden for none; refreshed on every show;
  - bottom button row = the last item of the top-level layout if it is a `QDialogButtonBox` or a layout/widget containing only `QPushButton`s and spacers; insert `shellDialogRule` (1 px, `@line`) above it;
  - a dialog with `minimumSize() == maximumSize()` has both raised by the added header height;
  - finish with `adjustSize()` unless the dialog has a fixed size.

- [ ] **Step 3: Style** `QLabel#shellDialogTitle`, `QLabel#shellDialogSubtitle`, `QFrame#shellDialogRule` in `theme.qss` with the sizes in Global Constraints.

- [ ] **Step 4: Run the Step 1 check** → exit 0. `ccRasterizeTool` and overlay classes the run reports go in `NOT_TIDIED` with their reason; anything else reported is a bug to fix.

- [ ] **Step 5: Multi-selection picture.** `CC_SHELL_SHOT_SELECT=2` with `actionSubsample` and two files loaded: the subtitle reads "2 entities". With a 300 px wide dialog and a long title (`actionComputeStatParams`), the title ends in "…" and does not overlap the first row.

- [ ] **Step 6: Pictures.** `shell-tests/dialog-shots.sh shell dark shell-tests/out/dialogs/task3-dark` and the same for `light`; look at three: heading present, no clipped text, rule above buttons. Classic check: `dialog-shots.sh classic light shell-tests/out/dialogs/classic-now`, then `cmp` each against `classic-before` → silent.

- [ ] **Step 7: Full parity, commit** `Shell: dialogs get a heading, even margins and a rule above the buttons`.

---

### Task 4: Flat sections and equal field widths

**Files:**
- Modify: `qCC/ccShellDialogs.h`, `qCC/ccShellDialogs.cpp`, `qCC/shell/theme.qss` (add scoped rules below lines 59-60; do not change those), `qCC/ccShell.cpp` (`RunShotAid`), `shell-tests/probe.cpp`, `shell-tests/compare.py`

**Interfaces:**
- Consumes: `shellTidy` property from Task 3.
- Produces: `void ccShellDialogs::EqualiseFields(QWidget* container)`: within each layout column of `container`, sets the same minimum width (the widest size hint) on spin boxes, combo boxes and line edits. Called by `Tidy` for the dialog and each tab page, and reused by the recipe engine (Task 5).
- Produces (probe): per dialog `"boxes"`: number of visible `QGroupBox` descendants that draw a frame, measured by rendering the group box to a `QImage` and testing whether the pixel at (width/2, height-1) differs from the pixel at (width/2, height/2).
- Produces (shot aid): `CC_SHELL_SHOT_FLIP=1` switches the shell to the opposite theme 2 s before the grab.

- [ ] **Step 1: Failing check.** Add `boxes` to the probe; `compare.py` (shell only): `boxes == 0` for dialogs with `tidy` true. Take a picture of the main window now (`CC_SHELL_SHOT=shell-tests/out/dialogs/main-before.png ./run-new-shell.sh samples/hill.bin`) for Step 4. Run → FAIL on `ccNormalComputationDlg` (3 boxes).

- [ ] **Step 2: qss.** Add `QDialog[shellTidy="true"] QGroupBox { border: none; margin-top: 22px; padding: 0; }`, its `::title` (left 0, `@muted`, weight 600, 12 px), and `margin-left: 12px` for a group box nested in a group box. Because the property is set after construction, `Tidy` re-polishes the dialog and its group boxes.

- [ ] **Step 3: Implement `EqualiseFields`** and call it from `Tidy`.

- [ ] **Step 4: Run the Step 1 check** → exit 0. Main window unchanged: take the picture again and `cmp` with `main-before.png` → silent.

- [ ] **Step 5: Theme switch while open.** Implement `CC_SHELL_SHOT_FLIP`. Picture of Compute normals started `dark` with `CC_SHELL_SHOT_FLIP=1 CC_SHELL_SHOT_DELAY=6000` must `cmp` equal to one started with `CC_SHELL_THEME=light`.

- [ ] **Step 6: Pictures light + dark, classic `cmp`, full parity, commit** `Shell: dialog sections without boxes, fields of equal width`.

---

### Task 5: Recipe engine, with Compute normals

**Files:**
- Modify: `qCC/ccShellDialogs.h`, `qCC/ccShellDialogs.cpp`, `qCC/ccNormalComputationDlg.cpp:73-77` (remove the shell `adjustSize()` block), `shell-tests/probe.cpp`, `shell-tests/compare.py`
- Create: `qCC/ccShellRecipes.cpp`

**Interfaces:**
- Produces:

```cpp
namespace ccShellDialogs
{
	struct Row
	{
		QString     label;        //!< object name of the label widget, or empty (the control carries its own text, e.g. a tick box)
		QStringList controls;     //!< object names, placed left to right in the value column
		bool        unit = false; //!< controls[0] is a container moved whole (grid, table, frame the code shows/hides)
	};
	struct Block
	{
		QString    container; //!< object name of the group box / tab page / frame whose layout is replaced; empty = the dialog
		QList<Row> rows;
	};
	struct Recipe
	{
		QList<Block> blocks;
		bool         titleOnDefaultButton = false;
	};
	void Register(const char* className, const Recipe& recipe);
	//! Applies the registered recipe; false (and one ccLog::Warning line) if it refuses
	bool ApplyRecipe(QDialog* dialog);
	void RegisterAllRecipes(); //!< defined in ccShellRecipes.cpp, called by Install
}
```

- Engine rules: each block's old layout is deleted and replaced by a `QGridLayout` (column 0 labels, left-aligned; column 1 a right-aligned `QHBoxLayout` of the controls; column 1 stretches). A row with an empty `label` and one control spans both columns. A hidden control keeps its place (`QSizePolicy::setRetainSizeWhenHidden(true)`). Tab order is set row by row. `EqualiseFields` runs on each block. On success the dialog gets the dynamic property `shellRecipe` = true.
- Refusal: before changing anything, collect every named input control (same class list as the probe in Task 2) under the dialog; each must be named in a row, or be a descendant of a `unit` container or of the button row; otherwise warn `"[Shell] %1: layout recipe skipped, control '%2' is not listed"` and return false. A name in the recipe that does not exist also refuses. Test hook: `CC_SHELL_RECIPE_OMIT=<objectName>` makes the engine treat that name as unlisted.
- `titleOnDefaultButton`: if the dialog has a `QDialogButtonBox` with an OK button, its text becomes `windowTitle()`.
- Produces (probe): per dialog `"recipe"` (the `shellRecipe` property as a bool).

- [ ] **Step 1: Failing check.** Probe field `recipe`; `compare.py`: a set `RECIPES = {'ccNormalComputationDlg'}`; in the shell run each has `recipe` true. Run → FAIL.

- [ ] **Step 2: Implement the engine** per the rules above.

- [ ] **Step 3: Write the Compute normals recipe** in `ccShellRecipes.cpp`. Read `qCC/ui_templates/normalComputationDlg.ui` for the object names. Blocks: the three group boxes. Rows, in this order: local model label + its combo box; scan-grid tick box, min angle label and spin box on one row; octree label, radius label, `radiusDoubleSpinBox`, `autoRadiusToolButton` on one row; in Orientation: the two tick boxes one per row, preferred-orientation radio + its combo, MST radio + its knn spin box. `titleOnDefaultButton = true`. Remove the `adjustSize()` block from `ccNormalComputationDlg.cpp`.

- [ ] **Step 4: Run.** Step 1 check passes; the `controls` comparison still passes (same names, values and enabled states as classic); `clipped` false.

- [ ] **Step 5: Refusal test.** `CC_SHELL_RECIPE_OMIT=radiusDoubleSpinBox CC_SHELL_SHOT=shell-tests/out/dialogs/omit.png CC_SHELL_SHOT_SELECT=1 CC_SHELL_SHOT_ACTION=actionComputeNormals ./run-new-shell.sh samples/hill.bin 2>&1 | grep -c 'layout recipe skipped'` → `1`; the picture shows the Task 4 look with all controls present.

- [ ] **Step 6: A control that appears later.** Read `ccNormalComputationDlg.cpp:41,133` for when `autoRadiusToolButton` is shown. Take one picture in each state. The radius field's right edge is at the same x in both; `clipped` false in both.

- [ ] **Step 7: Compare with the mockup.** Pictures dark + light beside option A of `.superpowers/brainstorm/59856-1796840235/content/normals-options.html`: one column, labels left, values right-aligned, headings not boxes, button reads "Compute normals". Labels are CloudCompare's (the mockup's reworded labels are not used). Keyboard: `CC_SHELL_SHOT_FOCUS=n` for n = 1 to 8: focus moves top to bottom.

- [ ] **Step 8: Classic `cmp`, full parity, commit** `Shell: layout recipes for dialogs, Compute normals first`.

---

### Task 6: Recipes for the five simple dialogs

**Files:**
- Modify: `qCC/ccShellRecipes.cpp`, `shell-tests/compare.py` (`RECIPES`)

**Interfaces:**
- Consumes: `Register`, `Row`, `Block`, `Recipe` from Task 5.

For each of `subsamplingDlg`, `sorFilterDlg`, `noiseFilterDlg`, `scaleDlg`, `computeOctreeDlg` (take the class name from the matching header in `qCC/`):

- [ ] **Step 1:** add the class to `RECIPES`; run `shell-tests/run.sh shell-tests/steps-dialogs.txt` → FAIL for that class.
- [ ] **Step 2:** write its recipe from its `.ui` file: one row per option, in the template's visual order; a radio button and its dependent field share a row; the Sub sampling slider with its "large"/"small" labels is one `unit` row; Scale's X/Y/Z fields are three rows. `titleOnDefaultButton = true`, except `false` for Statistical Outlier Removal and Scale / multiply, whose titles are not action phrases.
- [ ] **Step 3:** run → that class passes, `controls` equal, `clipped` false.
- [ ] **Step 4:** pictures dark + light; look for ragged right edges and clipped text.

- [ ] **Step 5 (after all five): classic `cmp`, full parity, commit** `Shell: layout recipes for Sub sampling, SOR, Filter noise, Scale, Octree`.

---

### Task 7: Recipes for the three tabbed dialogs

**Files:**
- Modify: `qCC/ccShellRecipes.cpp`, `qCC/ccShell.cpp` (`RunShotAid`), `shell-tests/compare.py`, `shell-tests/probe.cpp`, `shell-tests/steps-dialogs.txt`, `shell-tests/dialogs.txt`, `shell-tests/dialog-shots.sh`

**Interfaces:**
- Consumes: Task 5 engine. A block's `container` may be a tab page's object name; the `QTabWidget` itself is never a block and is never moved.
- Produces (probe): per dialog `"tab"`: current index of its first `QTabWidget`, or -1.
- Produces (shot aid): `CC_SHELL_SHOT_DIALOG_TAB=<n>` selects page n of the front dialog's first `QTabWidget` before the grab; `dialogs.txt` gains an optional fifth field with that index.

- [ ] **Step 1:** add `ccComparisonDlg`, `ccRegistrationDlg`, `ccApplyTransformationDlg` to `RECIPES`; add the `tab` field and comparison (equal across runs); add to `steps-dialogs.txt` a cloud-to-mesh distance run (make a mesh first with `run actionComputeMeshAA`, then select cloud + mesh, `run actionCloudMeshDist`) and `again` after `run actionApplyTransformation`; add `distance-c2m` and one line per tab to `dialogs.txt`. Run → FAIL for the three classes.
- [ ] **Step 2: Distance computation.** One block per tab page. The results area and the approximate-results frame are `unit` rows. The bottom row is plain buttons (`computeButton`, `okButton`, `cancelButton`): in no block, not renamed, `titleOnDefaultButton = false`. Both C2C and C2M pass; `okButton` is still disabled before Compute (visible in `controls`).
- [ ] **Step 3: Clouds registration.** One block per tab page, plus one for the role area above the tabs (the two cloud names with the swap button are one `unit` row). `titleOnDefaultButton = false`.
- [ ] **Step 4: Apply transformation.** One block per tab page; each matrix, axis-angle and Euler grid and the help text edit are `unit` rows; only the loose options around them become label/value rows. `titleOnDefaultButton = true`. The `tab` value on the `again` run equals classic's.
- [ ] **Step 5:** pictures of every tab, dark + light. Look for clipped matrices and uneven field widths.
- [ ] **Step 6: classic `cmp`, full parity, commit** `Shell: layout recipes inside the tabs of Distance, Registration, Apply transformation`.

---

### Task 8: Recipe for Open ASCII file

**Files:**
- Modify: `qCC/ccShellRecipes.cpp`, `shell-tests/compare.py`

- [ ] **Step 1:** add `AsciiOpenDlg` to `RECIPES`; run `shell-tests/run.sh shell-tests/steps-text.txt` → FAIL.
- [ ] **Step 2:** recipe from `libs/qCC_io/ui/openAsciiFileDlg.ui`: the file name line and the preview table with its run-time column drop-downs (`libs/qCC_io/src/AsciiOpenDlg.cpp:693,729`) are `unit` rows; separator, skip lines, max points and the remaining options become label/value rows. Bottom row Apply / Apply all / Cancel: untouched, `titleOnDefaultButton = false`.
- [ ] **Step 3:** run → passes; the loaded cloud has the same point count and fields as in classic (already compared by the session check).
- [ ] **Step 4:** picture dark + light with `hill.asc`; the table is at least as tall as in `classic-before/ascii-open.png`.
- [ ] **Step 5: classic `cmp`, full parity, commit** `Shell: layout recipe for Open ASCII file`.

---

### Task 9: Contact sheet and wrap-up

**Files:**
- Create: `shell-tests/contact-sheet.py`
- Modify: `shell-tests/dialog-shots.sh` (mode argument `all` as a fourth parameter: every action that opens a dialog), `docs/superpowers/specs/2026-12-09-dialogs-design.md` (Status line)

**Interfaces:**
- Produces: `python3 shell-tests/contact-sheet.py shell-tests/out/dialogs` writes `shell-tests/out/dialogs/sheet.html`: one row per dialog, columns before (`shell-plain`) and after (`shell`), a dark/light switch, the ten recipe dialogs first, then the rest by name.

- [ ] **Step 1:** in `all` mode take the action list from the commands in `shell-tests/out/shell.json`, run each with one cloud selected and `CC_SHELL_SHOT_DELAY=1500`. An action that opens no dialog gives a picture the size of the main window: drop it. Skip actions that act without a dialog or leave the app (`actionDelete`, `actionCloseAll`, `actionQuit`, `actionSave*`, `actionOpen`); keep the skip list in the script with a reason each.
- [ ] **Step 2:** run the four sets (`shell-plain`/`shell` × `light`/`dark`), build the sheet, open it. Fix in the tidy-up only these fault classes: clipped text, overlapping controls, a control outside the window, a heading colliding with content. A dialog that cannot be fixed generically goes on the leave-alone list in `IsSkipped` and in `NOT_TIDIED`, with a reason.
- [ ] **Step 3: final gates.** `shell-tests/run.sh` exit 0; classic `cmp` against `classic-before` silent for all ten; contrast and focus checks as done for commit `64630a3b`, on the ten dialogs in both themes.
- [ ] **Step 4:** set the spec's Status line to "built" with the commit range; commit `Shell tests: before/after contact sheet for dialogs`. No push; no `.app` rebuild (disk).
