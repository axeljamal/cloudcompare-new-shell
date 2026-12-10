#!/usr/bin/env python3
"""Writes qCC/ccShellReasons.inc: for each classic command, in plain words, what must be selected
for it to be available. The rules are read from MainWindow::enableUIItems (qCC/mainwindow.cpp), so
the table cannot drift from the code: a rule this script does not know stops it with an error.
  shell-tests/reasons.py          rewrite the table
  shell-tests/reasons.py --check  exit 1 if the table on disk is out of date"""
import os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
THING = "something in the Scene list"
WORDS = {
    "atLeastOneCloud": "Select a point cloud",
    "atLeastOneEntity": "Select " + THING,
    "atLeastOneEntity && activeWindow": "Select " + THING + " (a 3D view must be open)",
    "atLeastOneEntity && QApplication::activeModalWidget() == nullptr": "Select " + THING,
    "atLeastOneSF": "Select a cloud or mesh that has a scalar field",
    "atLeastOneMesh": "Select a mesh",
    "atLeastOneCloud || atLeastOneMesh": "Select a point cloud or a mesh",
    "atLeastOneMesh || atLeastOneCloud": "Select a point cloud or a mesh",
    "atLeastOneColor": "Select something that has colours",
    "atLeastOneEntity && atLeastOneColor": "Select something that has colours",
    "exactlyOneCloud || exactlyOneMesh": "Select exactly one point cloud or one mesh",
    "atLeastOneNormal": "Select something that has normals",
    "atLeastOneGBLSensor": "Select a ground-based laser scanner sensor",
    "false": "Not available in this version of CloudCompare",
    "atLeastOneCloud && atLeastOneNormal": "Select a point cloud that has normals",
    "atLeastOnePolyline": "Select a polyline",
    "exactlyOneSensor": "Select exactly one sensor",
    "exactlyOneCloud": "Select exactly one point cloud",
    "atLeastTwoEntities": "Select two or more things in the Scene list",
    "!dbIsEmpty": "Open a file first",
    "atLeastOneCloud || atLeastOneMesh || atLeastOnePolyline": "Select a point cloud, a mesh or a polyline",
    "atLeastOneGrid": "Select a cloud that has a scan grid",
    "exactlyOneCameraSensor": "Select exactly one camera sensor",
    "exactlyTwoEntities": "Select exactly two things in the Scene list",
    "exactlyTwoClouds": "Select exactly two point clouds",
    "atLeastOneSF && (atLeastOneCloud || atLeastOneMesh || atLeastOnePolyline)": "Select a cloud, mesh or polyline that has a scalar field",
    "atLeastOneSF && atLeastOneMesh": "Select a mesh that has a scalar field",
    "atLeastOnePolyline || exactlyOneGroup": "Select polylines, or one group of polylines",
    "selInfo.selCount == 2 && selInfo.polylineCount == 2": "Select exactly two polylines",
    "m_ui->actionMeshTwoPolylines->isEnabled()": "Select exactly two polylines",
    "atLeastOneCameraSensor || atLeastOneGBLSensor": "Select a sensor",
    "selInfo.selCount <= 1": "Select one thing at most",
    "exactlyOneEntity": "Select exactly one thing in the Scene list",
    "exactlyOneEntity && exactlyOneSF": "Select exactly one cloud or mesh, with one scalar field",
    "exactlyOneEntity && atLeastOneSF": "Select exactly one cloud or mesh that has a scalar field",
    "(exactlyOneCloud || exactlyOneMesh) && selInfo.sfCount > 0": "Select exactly one cloud or mesh that has a scalar field",
    "selInfo.planeCount == 1": "Select exactly one plane",
    "selInfo.planeCount != 0": "Select a plane",
    "selInfo.planeCount == 2": "Select exactly two planes",
    "(selInfo.selCount == 1) && (selInfo.circleCount == 1)": "Select exactly one circle",
    "atLeastOneCloud || atLeastOneMesh || (selInfo.groupCount != 0)": "Select a point cloud, a mesh or a group",
    "selInfo.cloudCount == selInfo.selCount && selInfo.cloudCount >= 1 && selInfo.cloudCount <= 2": "Select one or two point clouds, and nothing else",
    "exactlyTwoEntities && atLeastOneColor": "Select exactly two things, one of them with colours",
    "exactlyTwoEntities && atLeastOneMesh": "Select exactly two things, one of them a mesh",
    "atLeastOneCloud && (atLeastOnePrimitive || atLeastOnePolyline)": "Select a point cloud together with a primitive shape or a polyline",
}

def table():
    src = open(os.path.join(ROOT, "qCC", "mainwindow.cpp"), encoding="utf-8").read()
    start = src.index("void MainWindow::enableUIItems")
    body = src[start:src.index("\n}\n", start)]
    rows, unknown = [], []
    for m in re.finditer(r"^\s*m_ui->(\w+)->setEnabled\((.*)\);", body, re.M):
        rule = re.sub(r"/\*.*?\*/", "", m.group(2)).strip()
        if rule in WORDS:
            rows.append((m.group(1), WORDS[rule]))
        else:
            unknown.append(m.group(1) + ": " + rule)
    if unknown:
        sys.exit("reasons.py: no words for these rules (add them to WORDS):\n  " + "\n  ".join(unknown))
    out = ["// Written by shell-tests/reasons.py from MainWindow::enableUIItems: do not edit by hand.\n"]
    out += ['{"%s", QT_TRANSLATE_NOOP("ccShellReasons", "%s")},\n' % row for row in sorted(rows)]
    return "".join(out)

if __name__ == "__main__":
    path = os.path.join(ROOT, "qCC", "ccShellReasons.inc")
    text = table()
    if "--check" in sys.argv:
        same = os.path.exists(path) and open(path, encoding="utf-8").read() == text
        print("reasons table: " + ("up to date" if same else "OUT OF DATE (run shell-tests/reasons.py)"))
        sys.exit(0 if same else 1)
    open(path, "w", encoding="utf-8").write(text)
    print("wrote %s (%d commands)" % (path, text.count("\n") - 1))
