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

#ifndef CC_SHELL_TOOLS_HEADER
#define CC_SHELL_TOOLS_HEADER

#include <QList>
#include <QObject>
#include <QString>

class QDialog;
class QWidget;

//! Tells when a tool panel is shown, hidden, moved or resized
class ccShellToolsNotifier : public QObject
{
	Q_OBJECT

  public:
	using QObject::QObject;

  Q_SIGNALS:
	void panelsChanged();

  protected:
	bool eventFilter(QObject* watched, QEvent* event) override;
};

//! The new shell's dress for the tool panels that float over the 3D view
/** Segment, Translate/Rotate, Cross Section, Point picking... are ccOverlayDialog panels the
    main window pins to a corner of the 3D view. They keep their own buttons, keys and code:
    the shell gives them the card look, a heading with the tool's name, and a "Keys" button
    that lists the single keys the tool takes (nothing on screen said so before).
    See docs/superpowers/plans/2026-12-10-technical-ui-a.md.
**/
namespace ccShellTools
{
	//! One key of a tool and what it does
	struct Key
	{
		QString keys;
		QString what;
	};

	//! Dresses a tool panel (once; new shell only). Called by MainWindow::registerOverlayDialog.
	void Dress(QDialog* panel);

	//! The tool's name, as CloudCompare's menus call it
	QString TitleOf(const QDialog* panel);

	//! The single keys the tool takes while it runs (empty for a tool the table does not know)
	QList<Key> KeysOf(const QDialog* panel);

	//! The dressed panels that are on screen
	QList<QWidget*> VisiblePanels();

	//! The tool in use (the first panel on screen that has keys or a name), or null
	QDialog* ActivePanel();

	//! Emits panelsChanged()
	ccShellToolsNotifier* Notifier();
} // namespace ccShellTools

#endif // CC_SHELL_TOOLS_HEADER
