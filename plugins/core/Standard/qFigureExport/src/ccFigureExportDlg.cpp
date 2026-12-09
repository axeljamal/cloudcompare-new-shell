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

#include "ccFigureExportDlg.h"

// Qt
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

ccFigureExportDlg::ccFigureExportDlg(const QSize& viewSize, const qFigureExport::Options& defaults, QWidget* parent)
    : QDialog(parent)
    , m_titleEdit(new QLineEdit(defaults.title, this))
    , m_captionEdit(new QLineEdit(defaults.caption, this))
    , m_sizeCombo(new QComboBox(this))
    , m_pageCombo(new QComboBox(this))
    , m_overlayCheckBox(new QCheckBox(tr("Scale bar, colour legend and axes"), this))
{
	setWindowTitle(tr("Export figure"));

	m_titleEdit->setAccessibleName(tr("Title"));
	m_captionEdit->setAccessibleName(tr("Caption"));
	m_titleEdit->setMinimumWidth(360);

	// (the size is given as the result in pixels: a zoom factor alone says little)
	for (int zoom : {1, 2, 3, 4})
	{
		m_sizeCombo->addItem(tr("%1 x %2 pixels (%3x the view)").arg(viewSize.width() * zoom).arg(viewSize.height() * zoom).arg(zoom), zoom);
	}
	m_sizeCombo->setCurrentIndex(std::max(0, m_sizeCombo->findData(static_cast<int>(defaults.zoom))));
	m_sizeCombo->setAccessibleName(tr("Size of the view in the figure"));

	m_pageCombo->addItem(tr("White, for print"), true);
	m_pageCombo->addItem(tr("Same as the view"), false);
	m_pageCombo->setCurrentIndex(defaults.whitePage ? 0 : 1);
	m_pageCombo->setAccessibleName(tr("Page colour"));

	m_overlayCheckBox->setChecked(defaults.overlayItems);

	QFormLayout* form = new QFormLayout;
	form->addRow(tr("Title"), m_titleEdit);
	form->addRow(tr("Caption"), m_captionEdit);
	form->addRow(tr("Size"), m_sizeCombo);
	form->addRow(tr("Page"), m_pageCombo);
	form->addRow(tr("Show"), m_overlayCheckBox);

	QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
	buttons->button(QDialogButtonBox::Save)->setText(tr("Save as..."));
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	QVBoxLayout* layout = new QVBoxLayout(this);
	layout->addLayout(form);
	layout->addWidget(buttons);
}

qFigureExport::Options ccFigureExportDlg::options() const
{
	qFigureExport::Options options;
	options.title        = m_titleEdit->text().trimmed();
	options.caption      = m_captionEdit->text().trimmed();
	options.zoom         = static_cast<float>(m_sizeCombo->currentData().toInt());
	options.whitePage    = m_pageCombo->currentData().toBool();
	options.overlayItems = m_overlayCheckBox->isChecked();
	return options;
}
