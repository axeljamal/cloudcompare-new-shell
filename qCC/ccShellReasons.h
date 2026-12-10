#pragma once

// New shell: why a command is greyed out.
// In plain words, what must be selected for a classic command to be available. The table
// (ccShellReasons.inc) is written by shell-tests/reasons.py from MainWindow::enableUIItems.

#include <QString>

class QAction;

namespace ccShellReasons
{
	//! What the command needs, if it is greyed out and the shell knows its rule (else an empty string)
	QString Why(const QAction* action);
} // namespace ccShellReasons
