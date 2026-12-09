#pragma once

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

// Icon set of the new shell: one-weight line icons drawn on a 24 x 24 grid,
// painted in the theme's text colour.
//
// The classic icons (":/CC/images/<name>.png") are referenced from ~180 .ui
// files and from plugins. Rather than editing all of those, the shell swaps
// icons when a widget is shown: a classic icon is recognised by its pixels
// and replaced by the line icon of the same name. Icons without a line
// version are left as they are, and the classic interface is not affected.

#include <QByteArray>
#include <QColor>
#include <QIcon>
#include <QString>
#include <QStringList>

namespace ccShellIcons
{
	//! Starts the icon swap (call once, new shell only)
	void Install();

	//! Sets the colours the icons are painted with, then repaints
	void SetColours(const QColor& normal, const QColor& disabled);

	//! Names of all the line icons (classic file names without extension, e.g. "dbCloudSymbol")
	QStringList Names();

	//! Whole SVG document of an icon in the given colour (empty if unknown)
	QByteArray Svg(const QString& name, const QColor& colour);

	//! Line icon by name (null icon if unknown)
	QIcon Icon(const QString& name);

	//! Returns the line version of a classic icon, or the icon itself if there is none (or if the shell is off)
	QIcon Themed(const QIcon& classic);
} // namespace ccShellIcons
