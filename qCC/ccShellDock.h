#pragma once

// New shell: where the windows of a command open.
// - A parameter dialog opens docked against the right edge of the main window (over the Properties
//   card) so the 3D view stays in sight. It is still the classic modal dialog: the command waits for it.
// - A progress window opens as a job card at the bottom right, and when it closes the status strip
//   says what ran and for how long.
// Nothing here changes what a command does.

class QMainWindow;

namespace ccShellDock
{
	//! Starts watching the windows of the application (new shell only, once)
	void Install(QMainWindow* window);
} // namespace ccShellDock
