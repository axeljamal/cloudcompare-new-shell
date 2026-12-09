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

#ifndef CC_SHELL_DIALOGS_HEADER
#define CC_SHELL_DIALOGS_HEADER

class QDialog;
class QWidget;
class ccShell;

//! The new shell's dialog tidy-up
/** The classic dialogs (.ui files, dialog classes) are left as they are: when one of
    them is shown for the first time in the new shell, it is re-dressed on the spot
    (heading, even margins, a rule above its buttons). Nothing happens in classic mode.
    See docs/superpowers/specs/2026-12-09-dialogs-design.md.
**/
namespace ccShellDialogs
{
	//! Installs the application event filter (new shell only). CC_SHELL_NO_TIDY=1 makes it do nothing.
	void Install(ccShell* shell);

	//! Tidies a dialog now; false if it is skipped, not top-level, has no layout, or is already done
	bool Tidy(QDialog* dialog);

	//! Gives the fields (number boxes, drop-downs, text fields) of each column of a container the same width
	/** Their right edges then line up. Item views (tables, lists) are left alone. **/
	void EqualiseFields(QWidget* container);

	//! Whether a dialog is left alone (Qt's standard dialogs, tool panels over the 3D view, interactive tools)
	bool IsSkipped(const QDialog* dialog);
} // namespace ccShellDialogs

#endif // CC_SHELL_DIALOGS_HEADER
