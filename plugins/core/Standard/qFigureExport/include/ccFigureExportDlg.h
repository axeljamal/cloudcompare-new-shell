// ##########################################################################
// #                                                                        #
// #                 CLOUDCOMPARE PLUGIN: qFigureExport                     #
// #                                                                        #
// #  This program is free software; you can redistribute it and/or modify  #
// #  it under the terms of the GNU General Public License as published by  #
// #  the Free Software Foundation; version 2 of the License.               #
// #                                                                        #
// #  This program is distributed in the hope that it will be useful,       #
// #  but WITHOUT ANY WARRANTY; without even the implied warranty of        #
// #  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         #
// #  GNU General Public License for more details.                          #
// #                                                                        #
// #                       COPYRIGHT: Marea Dvipa                           #
// #                                                                        #
// ##########################################################################

#ifndef CC_FIGURE_EXPORT_DLG_HEADER
#define CC_FIGURE_EXPORT_DLG_HEADER

#include "qFigureExport.h"

// Qt
#include <QDialog>
#include <QSize>

class QCheckBox;
class QComboBox;
class QLineEdit;

//! Dialog of the qFigureExport plugin: title, caption, size and page of the figure
class ccFigureExportDlg : public QDialog
{
	Q_OBJECT

  public:
	//! Default constructor
	/** \param viewSize size of the 3D view on screen, in pixels (to show the size of the result)
	    \param defaults values the dialog opens with
	    \param parent parent widget
	**/
	ccFigureExportDlg(const QSize& viewSize, const qFigureExport::Options& defaults, QWidget* parent = nullptr);

	//! Returns the options as set by the user
	qFigureExport::Options options() const;

  private:
	QLineEdit* m_titleEdit;
	QLineEdit* m_captionEdit;
	QComboBox* m_sizeCombo;
	QComboBox* m_pageCombo;
	QCheckBox* m_overlayCheckBox;
};

#endif // CC_FIGURE_EXPORT_DLG_HEADER
