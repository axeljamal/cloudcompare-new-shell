#!/usr/bin/env python3
"""Compares the probe results of the original build, the classic mode and the new shell.

Checks, per pair (original is the reference when it exists, else classic):
  commands   every command of the reference exists, with the same text, shortcut,
             enabled / ticked state, at every 'dump' point of the script
  reachable  every command the reference shows (menu or visible button) can still be
             reached in the other build (menu, visible button, or the command search)
  shortcuts  a command with a shortcut is still attached to something visible, or to a
             menu, otherwise the shortcut would be dead
  session    every scripted step gives the same dialogs, scene list, properties and
             console output
  controls   every dialog met on the way has the same named controls, with the same
             values and enabled / visible states (a tidied dialog must not lose or change one)
  tidy       the new shell tidies every dialog but those in NOT_TIDIED, once, and nothing is cut off
Exit code 1 if anything differs.
"""
import json, os, re, sys

out = sys.argv[1]
runs = {n: json.load(open(os.path.join(out, n + '.json'))) for n in ('original', 'classic', 'shell')
        if os.path.exists(os.path.join(out, n + '.json'))}

# differences that are intended; each needs a reason
ALLOWED_EXTRA = {
    'actionShellClassicInterface': 'new: switch back to the classic interface',
    'actionShellSearch': 'new: the command search',
    'actionShellThemeSystem': 'new: theme choice (follow the system)',
    'actionShellThemeLight': 'new: theme choice (always light)',
    'actionShellThemeDark': 'new: theme choice (always dark)',
    'actionShellBinPutBack': 'new: puts the last deleted item back (Delete moves items to a bin in the new shell)',
    'actionShellBinEmpty': 'new: deletes the items in the bin for good',
    # plugins this fork builds and the original build does not
    'Plugins > AutoSeg': 'new plugin: qMasonry, automatic stone segmentation',
    'Plugins > ManualSeg': 'new plugin: qMasonry, manual stone segmentation',
    'Plugins > Json RPC (Standard Plugin)': 'new plugin: remote control over a local socket',
    'Plugins > Export figure...': 'new plugin: qFigureExport',
}
# console lines that only say one of those plugins was found
ADDED_PLUGIN_FILES = ('libQAUTO_SEG_PLUGIN', 'libQMANUAL_SEG_PLUGIN', 'libQJSON_RPC_PLUGIN', 'libQFIGURE_EXPORT_PLUGIN')
# (command, field) -> reason
ALLOWED_CHANGE = {
    ('actionConsole', 'checked'): 'the console starts folded into one line in the new shell',
}
# the standard views live on the classic View tool bar, which the shell hides; the shell lists
# all eight under Display > Standard views (the view chips offer only four, and drawn in QML)
for _view in ('Top', 'Bottom', 'Front', 'Back', 'Left', 'Right', 'Iso1', 'Iso2'):
    ALLOWED_CHANGE[('actionSetView' + _view, 'path')] = 'listed under Display > Standard views in the new shell'
# commands whose state depends on the machine, not on the build
ENVIRONMENT = {
    'actionPasteCloudFromClipboard': 'enabled only when the clipboard holds text',
}
# dialogs the new shell does not tidy (qCC/ccShellDialogs.cpp), each with its reason
NOT_TIDIED = {
    'QInputDialog': 'a Qt standard dialog',
    'ccRasterizeTool': 'interactive tool with its own preview, left for a later stage',
    'ccClippingBoxTool': 'tool panel over the 3D view (ccOverlayDialog)',
    'ccGraphicalSegmentationTool': 'tool panel over the 3D view (ccOverlayDialog)',
    'ccGraphicalTransformationTool': 'tool panel over the 3D view (ccOverlayDialog)',
    'ccPointPropertiesDlg': 'tool panel over the 3D view (ccOverlayDialog)',
}
# dialogs the new shell re-lays in one aligned column (recipes in qCC/ccShellRecipes.cpp)
RECIPES = {
    'ccNormalComputationDlg',
    'ccSubsamplingDlg', 'ccSORFilterDlg', 'ccNoiseFilterDlg', 'ccScaleDlg', 'ccComputeOctreeDlg',
    'ccComparisonDlg', 'ccRegistrationDlg', 'ccApplyTransformationDlg',
    'AsciiOpenDlg',
}
# steps whose numbers come from random sampling (they differ from run to run in the same build)
RANDOM_STEPS = ('run actionRegister',)

def plain(text):
    return text.replace('&', '').strip().rstrip('.…').strip().lower()

def norm(line):
    line = re.sub(r'^\[\d\d:\d\d:\d\d\] ?', '', line)
    line = re.sub(r'\d+(\.\d+)? ?(s\b|sec\b|secs\b|ms\b|seconds\b)', '<time>', line)
    line = re.sub(r'(steps[-\w]*/)?home-(original|classic|shell)-\d+', 'home', line)
    line = line.replace('cloudcompare-orig', 'cloudcompare')
    line = re.sub(r'/[^ \']*/shell-tests/out', '<out>', line)
    return line

def compare(ref_name, new_name):
    ref, new = runs[ref_name], runs[new_name]
    notes = []
    problems = {'commands': [], 'reachable': [], 'shortcuts': [], 'search': [], 'session': [], 'controls': [], 'tidy': []}
    shell = new_name == 'shell'

    for label, ref_dump in ref['dumps'].items():
        new_dump = new['dumps'].get(label, {})
        # commands tied to the active 3D view are greyed out while the app is in the background:
        # their state can only be compared when both runs were in front (or both behind)
        same_focus = ref.get('active', {}).get(label) == new.get('active', {}).get(label)
        if not same_focus:
            notes.append(f'{label}: one run was in the background, enabled / ticked states not compared')
        for key, a in sorted(ref_dump.items()):
            b = new_dump.get(key)
            if b is None:
                problems['commands'].append(f'{label}: {key} ({a["text"]}) is missing')
                continue
            for field in ('text', 'shortcut', 'enabled', 'checkable', 'checked', 'path'):
                if field in ('enabled', 'checked') and not same_focus:
                    continue
                if key in ENVIRONMENT and field == 'enabled':
                    continue
                if a[field] != b[field] and not (shell and (key, field) in ALLOWED_CHANGE):
                    problems['commands'].append(f'{label}: {key} {field}: {a[field]!r} -> {b[field]!r}')
            if (a['inMenu'] or a['onWidget']) and a['visible'] and not (b['inMenu'] or b['onWidget']):
                problems['reachable'].append(f'{label}: {key} ({a["text"]}) was on {", ".join(a["widgets"])}; now on nothing visible and in no menu')
            if a['shortcut'] and not (b['inMenu'] or b['onWidget']):
                problems['shortcuts'].append(f'{label}: {key} ({a["text"]}) shortcut {a["shortcut"]} is dead')
        for key in sorted(set(new_dump) - set(ref_dump)):
            if key not in ALLOWED_EXTRA:
                problems['commands'].append(f'{label}: {key} ({new_dump[key]["text"]}) is new')

    if shell:
        found = {plain(t) for t in new.get('search', [])}
        first = next(iter(ref['dumps'].values()))
        for key, a in sorted(first.items()):
            if a['visible'] and (a['inMenu'] or a['onWidget']) and plain(a['text']) not in found and not plain(a['text']).startswith('action'):
                problems['search'].append(f'{key} ({a["text"]}) is not in the command search')

    if len(ref['steps']) != len(new['steps']):
        problems['session'].append(f'{len(ref["steps"])} steps -> {len(new["steps"])} steps')
    for a, b in zip(ref['steps'], new['steps']):
        for field in ('note', 'dialogs', 'tree', 'selected', 'properties', 'console', 'openTools'):
            x, y = a.get(field), b.get(field)
            if field == 'console':
                continue  # (compared as one stream below: the console is refreshed on a timer, so a line can land one step later)
            if a['step'] in RANDOM_STEPS and field == 'dialogs':
                x, y = [l.split(' / ')[0] for l in x], [l.split(' / ')[0] for l in y]
            if field == 'tree':
                x, y = [norm(l) for l in x], [norm(l) for l in y]
            if x != y:
                if isinstance(x, list):
                    only_a = [l for l in x if l not in y][:3]
                    only_b = [l for l in y if l not in x][:3]
                    problems['session'].append(f'"{a["step"]}" {field}: {ref_name} only {only_a} / {new_name} only {only_b}')
                else:
                    problems['session'].append(f'"{a["step"]}" {field}: {x!r} -> {y!r}')
    # dialogs: same named controls, same values and states
    for a, b in zip(ref['steps'], new['steps']):
        if 'dialogInfo' not in a or 'dialogInfo' not in b:
            problems['controls'].append(f'"{a["step"]}": controls not recorded (old probe?)')
            break
        da, db = a['dialogInfo'], b['dialogInfo']
        if [d['class'] for d in da] != [d['class'] for d in db]:
            continue  # (a different set of dialogs is already reported under 'session')
        for x, y in zip(da, db):
            # the tidy-up: on in the new shell (once), off elsewhere, and nothing may end up cut off
            want = shell and x['class'] not in NOT_TIDIED
            if y.get('tidy') != want:
                problems['tidy'].append(f'"{a["step"]}" {x["class"]}: {"not tidied" if want else "tidied, but should be left alone"}')
            elif want and y.get('titles') != 1:
                problems['tidy'].append(f'"{a["step"]}" {x["class"]}: {y.get("titles")} headings instead of 1')
            if shell and x['class'] in RECIPES and not y.get('recipe'):
                problems['tidy'].append(f'"{a["step"]}" {x["class"]}: its layout recipe was not applied')
            if want and y.get('boxes'):
                problems['tidy'].append(f'"{a["step"]}" {x["class"]}: {y["boxes"]} section(s) still drawn as a box')
            if want and y.get('tabsCut'):
                problems['tidy'].append(f'"{a["step"]}" {x["class"]}: not all tabs fit')
            if y.get('clipped') and not x.get('clipped'):
                problems['tidy'].append(f'"{a["step"]}" {x["class"]}: {y["clipped"]} sticks out of the dialog')
            if x.get('tab', -1) != y.get('tab', -1):
                problems['controls'].append(f'"{a["step"]}" {x["class"]}: opens on tab {y.get("tab")} instead of {x.get("tab")}')
            cx = {c['name']: c for c in x['controls']}
            cy = {c['name']: c for c in y['controls']}
            for name in sorted(set(cx) | set(cy)):
                if name not in cx or name not in cy:
                    problems['controls'].append(f'"{a["step"]}" {x["class"]}: control {name} only in {ref_name if name in cx else new_name}')
                    continue
                for field in ('class', 'value', 'enabled', 'visible'):
                    u, v = cx[name][field], cy[name][field]
                    if field == 'value':
                        u, v = norm(u), norm(v)
                    if u != v:
                        problems['controls'].append(f'"{a["step"]}" {x["class"]}: {name} {field}: {u!r} -> {v!r}')
    def stream(run):
        lines = []
        for s in run['steps']:
            for l in s['console']:
                l = norm(l)
                if 'Plugin found' in l and any(name in l for name in ADDED_PLUGIN_FILES):
                    continue
                lines.append(re.sub(r'-?\d+(\.\d+)?', '#', l) if s['step'] in RANDOM_STEPS or 'RMS' in l or l.count('.') > 8 else l)
        return lines
    x, y = stream(ref), stream(new)
    if x != y:
        import difflib
        diff = [l for l in difflib.unified_diff(x, y, ref_name, new_name, lineterm='', n=0) if not l.startswith(('---', '+++', '@@'))]
        problems['session'].append(f'console: {len(diff)} differing lines, e.g. {diff[:4]}')
    return problems, notes

ok = True

# command-line mode: the same processing must write the same bytes
import hashlib
def digests(folder):
    found = {}
    for name in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
        if name != 'hill.bin' and os.path.isfile(os.path.join(folder, name)):
            data = open(os.path.join(folder, name), 'rb').read()
            data = re.sub(rb'# Created \d{4}-[^\n]*\n', b'', data, count=1)  # (OBJ files carry the time they were written)
            found[name] = hashlib.sha256(data).hexdigest()[:16]
    return found
a, b = digests(os.path.join(out, 'batch-original')), digests(os.path.join(out, 'batch-fork'))
if a or b:
    same = a == b and len(a) > 0
    print(f'command line: {len(a)} result files from the original, {len(b)} from this fork: {"PASS (identical bytes)" if same else "FAIL"}')
    if not same:
        ok = False
        for name in sorted(set(a) | set(b)):
            if a.get(name) != b.get(name):
                print(f'      {name}: {a.get(name)} -> {b.get(name)}')
names = list(runs)
if len(names) < 2:
    sys.exit('need at least two results in ' + out)
ref = names[0]
ran = sum(1 for s in runs[ref]['steps'] if s['step'].startswith('run ') and s['note'] == 'ran')
skipped = [s['step'] + ' (' + s['note'] + ')' for s in runs[ref]['steps'] if s['step'].split()[0] in ('run', 'click', 'select', 'pick') and s['note'] not in ('ran', 'clicked', 'ok')]
print(f'reference: {ref}   commands known: {len(next(iter(runs[ref]["dumps"].values())))}   steps: {len(runs[ref]["steps"])}   commands run: {ran}')
if skipped:
    print('not run in the reference: ' + '; '.join(skipped))
for other in names[1:]:
    problems, notes = compare(ref, other)
    print(f'\n== {ref} vs {other} ==')
    for note in notes:
        print('  note: ' + note)
    for check, found in problems.items():
        print(f'  {check:10} {"PASS" if not found else "FAIL (" + str(len(found)) + ")"}')
        for line in found[:int(os.environ.get("SHOW", "12"))]:
            print('      ' + line)
        if len(found) > int(os.environ.get("SHOW", "12")):
            print(f'      ... {len(found) - int(os.environ.get("SHOW", "12"))} more')
        ok &= not found
sys.exit(0 if ok else 1)
