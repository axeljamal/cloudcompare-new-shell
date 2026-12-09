# New Shell, stage 3: tidy dialogs

Date: 2026-12-09. Branch: `new-shell`. Status: waiting for approval.

## Intent

The new shell gave CloudCompare a new main window, colours and icons. Its dialogs
already take the theme, but Axelle says they "still look clunky": boxes inside
boxes, ragged columns, controls of uneven width, a bare "OK". This stage makes
every dialog look like it belongs to the new shell, with the most-used ones
fully re-laid.

Axelle chose the look from three mockups of Compute normals
(`.superpowers/brainstorm/59856-1796840235/content/normals-options.html`):
**option A, "Tidy window"**, and asked to **keep CloudCompare's own terms**.

## Goals

- Every dialog opened from the new shell (main app, libraries, plugins) gets
  the tidy look without anyone touching it by hand.
- The ten most-used dialogs (list below) match mockup A: one column, labels on
  the left, values on the right in one aligned column, section headings in
  place of boxes.
- Every option stays present, reachable by keyboard, and hands the tool the
  same values as before.

## Non-goals

- Side panels or small cards (mockup options B and C). Dialogs stay windows in
  front of the app.
- New wording for options. Labels, section names and drop-down entries keep
  the text CloudCompare ships.
- Folding "rare" options away. Nothing is hidden that is visible today.
- The big interactive tools that are not plain dialogs (segmentation tool bar,
  point picking, clipping box, Rasterize with its preview). They come later.
- File choosers, message boxes, progress boxes, colour pickers.

## Anti-goals

- A dialog that looks tidy but lost an option, or sends a different value.
- Any change to how the classic interface (`CC_CLASSIC_UI=1`) looks or behaves.
- Edits to upstream `.ui` files or new edits to dialog code. They would
  conflict with every CloudCompare update. (One exists already:
  `qCC/ccNormalComputationDlg.cpp:73-77` calls `adjustSize()` when the shell is
  on. It runs before the tidy-up, so the tidy-up resizes again; the old call
  can then be removed.)

## Constraints

- The shell wraps the classic code; tools are not modified (project rule).
- `shell-tests/run.sh` must still pass. It runs the same session in the
  untouched original, classic mode and the new shell and compares them.
  Intended differences go in the allow lists in `shell-tests/compare.py` with
  a reason.
- The accessibility pass (WCAG 2.2: 4.5:1 text, 2 px focus ring, whole-control
  focus on tick boxes) must keep holding in light and dark themes.
- Qt Widgets with the Fusion style, palette and `qCC/shell/theme.qss`. No new
  dependency.
- Disk is nearly full (about 8 GB free). No new bundles; build in place.

## Approaches considered

1. **Automatic tidy-up only.** One piece of shell code restyles each dialog as
   it opens. Covers all 144 templates at once, but cannot rearrange a dialog
   into an aligned single column, so it gives half of A.
2. **Redraw each `.ui` template.** Exact, but changes classic mode, conflicts
   with upstream, and is 144 files by hand.
3. **Automatic tidy-up for all, plus a recipe per most-used dialog.** Chosen.
   The tidy-up fixes most of the look everywhere at once; recipes give the
   dialogs opened most the full A layout; templates and tool code stay
   untouched. (Claude's call; Axelle left the how to Claude.)

## Design

New files `qCC/ccShellDialogs.{h,cpp}`, owned by `ccShell`. Active only when the
new shell is on.

### 1. Catching dialogs

One application-wide event filter. When a top-level `QDialog` is about to be
shown for the first time, it is tidied once (marked with a dynamic property so
it is never done twice). Skipped: `QFileDialog`, `QMessageBox`,
`QProgressDialog`, `QColorDialog`, `QInputDialog`, `QErrorMessage`, everything
derived from `ccOverlayDialog` (the frameless tool panels; 12 classes across
qCC, libs and plugins), and any class on a small "leave alone" list in the
code (Rasterize to start with).

### 2. The tidy-up (every dialog)

- **Header.** The window title is repeated inside the dialog as a 16 px
  semibold heading, with one muted line under it naming the selected entity
  (or "N entities"). It is drawn in extra top margin so it works with any
  layout type.
- **Flat sections.** `QGroupBox` is styled application-wide today
  (`theme.qss:59-60`), so flattening is scoped: the tidy-up sets a dynamic
  property on the dialog and the new rules select on it. Docked panels and
  skipped tools keep their boxes. Inside a tidied dialog every `QGroupBox`
  loses its border and becomes a section:
  its title is a small muted semibold heading, flush left, its contents
  directly below. A checkable group box keeps its tick box in the heading.
  Nested group boxes indent one step instead of drawing a second box.
- **Spacing.** Outer margins 20 px sides, 16 px top and bottom; 8 px between
  rows; 14 px above a section heading. Rows at least 32 px high.
- **Fields.** Number boxes, drop-downs and text fields in the same column get
  the same width (the widest one's size hint), so right edges line up.
- **Buttons.** A hairline rule above the bottom button row, whether it is a
  standard button box or plain buttons (Distance computation has
  Compute / OK / Cancel; Open ASCII file has Apply / Apply all / Cancel).
  No button is renamed by the tidy-up. Only in a recipe dialog that has a
  standard button box does the default button take the dialog's title
  ("Compute normals" instead of "OK"), and only when the recipe says so.
  This is the one piece of text that changes; it comes from mockup A.
  (Claude's call that this does not break "keep the terms", which was about
  option wording. Easy to switch off if Axelle disagrees.)

### 3. Recipes (most-used dialogs)

A recipe is a small table in `ccShellDialogs.cpp` keyed by the dialog's class
name. It lists sections, and under each section rows of
`{label widget, control widgets}` by object name. Applying it takes those
existing widgets out of their current layouts and places them in one new grid:
labels in column 0, controls right-aligned in column 1. Rules:

- Widgets are moved, never recreated, so the dialog's own code (signals,
  enable/disable, show/hide) keeps working unchanged.
- Label text is not edited.
- A container the dialog's code shows or hides as a whole (a frame, a group
  box) is moved as one unit. So is anything that is not label-and-value by
  nature: an X/Y/Z or matrix grid, a table, a preview.
- Tabs stay tabs. Three first-batch dialogs are tabbed (Distance computation 3
  pages, Clouds registration 2, Apply transformation 4) and their code saves,
  restores or enables pages by index. The recipe re-lays the inside of each
  page and leaves the `QTabWidget` alone. (Claude's call; the mockup showed
  only an untabbed dialog. Axelle sees the result on the contact sheet.)
- Controls the dialog hides one at a time (for example `autoRadiusToolButton`)
  keep their cell; the grid must not jump when they appear.
- Any named input control the recipe does not mention makes the recipe refuse
  to apply (the dialog then gets only the tidy-up) and logs one console line
  naming it. This is the guard against losing an option after an upstream
  change. Not counted: descendants of a widget moved as a unit, and unnamed
  or Qt-internal children (Open ASCII file creates its column drop-downs at
  run time without names, inside a unit).
- `ccComparisonDlg` serves both cloud-to-cloud and cloud-to-mesh distance; its
  one recipe must be checked in both.
- Tab order is reset to top-to-bottom reading order.

First batch, in order (Claude's pick of "most used"; reorder freely):

1. Compute normals (`normalComputationDlg`)
2. Cloud sub sampling (`subsamplingDlg`)
3. Statistical Outlier Removal (`sorFilterDlg`)
4. Filter noise (`noiseFilterDlg`)
5. Distance computation, cloud to cloud (`comparisonDlg`)
6. Clouds registration, ICP (`registrationDlg`)
7. Apply transformation (`applyTransformationDlg`)
8. Scale / multiply (`scaleDlg`)
9. Compute Octree (`computeOctreeDlg`)
10. Open ASCII file (`libs/qCC_io/ui/openAsciiFileDlg.ui`)

### 4. Checking

- **Parity.** `shell-tests/run.sh` passes with no new allow-list entry (the
  probe records a dialog's class and title, not its button text).
- **Same values.** Parity accepts dialogs at their defaults without reading
  the controls, so it would not notice a changed value. New check: for each
  first-batch dialog the probe dumps every named input control with its value
  and enabled state, once in classic mode and once in the new shell, opened
  the same way. The two dumps must match.
- **Classic untouched.** The screenshot aid lives in `ccShell::AfterShow()` and
  does nothing without a shell, so step one of the work is to make it usable
  with `CC_CLASSIC_UI=1` and save classic pictures of the first-batch dialogs
  before any tidy code exists. The same pictures taken at the end must be
  byte-identical.
- **Contact sheet.** A script (in `shell-tests/`) opens every dialog it can
  reach through `CC_SHELL_SHOT_ACTION` in light and dark, and lays the
  pictures out before/after on one page for Axelle to look over. Faults to
  look for: clipped text, overlapping controls, a lost control, ragged right
  edges.
- **No lost controls.** Covered by the same dump: the set of visible named
  input controls must be the same in classic and in the shell, taken in the
  same state.
- **Keyboard.** Tab walks every control in reading order; focus ring visible
  (existing `CC_SHELL_SHOT_FOCUS` aid).

## Left to the builder

- Exact way to draw the header in the top margin, and the heading font sizes
  within one point of the mockup.
- How the selected-entity line gets its text (the shell already knows the
  selection).
- Recipe table format, as long as the "unmentioned widget means refuse" rule
  holds.
- Order of work inside the tidy-up; contact-sheet layout.

## After this stage

More recipes in batches of ten, chosen from the contact sheet (worst-looking
first); then the interactive tools listed under Non-goals.
