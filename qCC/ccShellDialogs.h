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

#include <QList>
#include <QString>
#include <QStringList>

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

	//! One line of a re-laid dialog: what stands on the left, what stands on the right
	struct Row
	{
		QString     label;        //!< object name of the widget on the left (a label, or a tick box / radio button that carries the text); may be empty
		QStringList controls;     //!< object names of the widgets on the right, placed left to right
		bool        unit = false; //!< the widgets are containers moved whole (a frame the dialog's code enables or hides, a grid, a table)
		                          //   (a row with neither label nor controls is a little air between two groups of rows)
	};

	//! The rows of one container
	struct Block
	{
		QString    container; //!< object name of the group box / tab page / frame whose layout is replaced; empty = the dialog itself
		QList<Row> rows;
	};

	//! How to re-lay the most-used dialogs in one aligned column (labels left, values right)
	/** The existing widgets are moved, never recreated, and their texts are not edited:
	    the dialog's own code keeps working on them. **/
	struct Recipe
	{
		QList<Block> blocks;
		bool         titleOnDefaultButton = false; //!< the OK button of a standard button box reads as the dialog's title ("Compute normals")
		bool         wide                 = false; //!< a wide dialog around a table: it keeps its size, the table takes the spare height, and values stand next to their labels (not at the right edge)
	};

	//! Registers the recipe of a dialog class
	void Register(const char* className, const Recipe& recipe);

	//! Applies the recipe registered for this dialog's class
	/** 
eturn false if there is none, or if it refuses: a named input control of the dialog that the
	    recipe does not list (or a listed widget that does not exist) means the dialog has changed
	    since the recipe was written; it is then left as it is, and a warning is logged. **/
	bool ApplyRecipe(QDialog* dialog);

	//! Registers every recipe (ccShellRecipes.cpp)
	void RegisterAllRecipes();

	//! Whether a dialog is left alone (Qt's standard dialogs, tool panels over the 3D view, interactive tools)
	bool IsSkipped(const QDialog* dialog);
} // namespace ccShellDialogs

#endif // CC_SHELL_DIALOGS_HEADER
