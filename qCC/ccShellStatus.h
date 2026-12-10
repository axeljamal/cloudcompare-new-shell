// ##########################################################################
// #                                                                        #
// #                              CLOUDCOMPARE                              #
// #                                                                        #
// #  This program is free software; you can redistribute it and/or modify  #
// #  it under the terms of the GNU General Public License as published by  #
// #  the Free Software Foundation; version 2 or later of the License.      #
// #                                                                        #
// #  This program is distributed in the hope that it will be useful,       #
// #  but WITHOUT ANY WARRANTY; without even the implied warranty of        #
// #  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the          #
// #  GNU General Public License for more details.                          #
// #                                                                        #
// ##########################################################################

#ifndef CC_SHELL_STATUS_HEADER
#define CC_SHELL_STATUS_HEADER

class QMainWindow;

//! The new shell's status strip (the classic status bar, filled in)
/** Left: the keys of the tool in use (see ccShellTools). Right: what is selected, how many
    points, which scalar field is shown, and whether the entity carries a global shift.
    The classic temporary messages ("3 file(s) loaded") still show.
    See docs/superpowers/plans/2026-12-10-technical-ui-a.md.
**/
namespace ccShellStatus
{
	//! Call once the main window exists (new shell only)
	void Install(QMainWindow* window);
} // namespace ccShellStatus

#endif // CC_SHELL_STATUS_HEADER
