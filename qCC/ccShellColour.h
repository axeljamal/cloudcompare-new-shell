#pragma once

// New shell: the "Colour by" row of the Properties card.
// One click chooses how the selected items are coloured (plain, their own colours, their scalar field),
// "Fit to data" shows the full range of values of the scalar field, and a line of text says what to do
// while nothing is selected. Every button does what the classic Properties rows do.

class QWidget;

namespace ccShellColour
{
	//! Creates the row (and the "nothing selected" line) for the Properties card
	QWidget* Create(QWidget* parent);
} // namespace ccShellColour
