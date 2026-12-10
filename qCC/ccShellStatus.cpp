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

#include "ccShellStatus.h"

#include "ccShell.h"
#include "ccShellTools.h"
#include "db_tree/ccDBRoot.h"
#include "mainwindow.h"

// qCC_db
#include <ccGenericMesh.h>
#include <ccGenericPointCloud.h>
#include <ccHObjectCaster.h>
#include <ccPointCloud.h>
#include <ccScalarField.h>

// Qt
#include <QCoreApplication>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMainWindow>
#include <QStatusBar>

namespace
{
	QString Tr(const char* text)
	{
		return QCoreApplication::translate("ccShellStatus", text);
	}

	//! "Space Pause   Tab Rectangle or polygon ..." for the tool in use
	QString KeysText()
	{
		const QDialog* panel = ccShellTools::ActivePanel();
		if (!panel)
		{
			return {};
		}
		QStringList parts;
		const QList<ccShellTools::Key> keys = ccShellTools::KeysOf(panel);
		for (int i = 0; i < keys.size() && i < 6; ++i)
		{
			// (the short form: without the remark in brackets)
			parts << QStringLiteral("<b>%1</b>&nbsp;%2").arg(keys[i].keys.toHtmlEscaped(), keys[i].what.section(QStringLiteral(" ("), 0, 0).toHtmlEscaped().replace(' ', QStringLiteral("&nbsp;")));
		}
		const QString name = ccShellTools::TitleOf(panel).toHtmlEscaped();
		if (parts.isEmpty())
		{
			return name;
		}
		return name + QStringLiteral(": &nbsp;") + parts.join(QStringLiteral(" &nbsp;&nbsp; "));
	}

	struct Readout
	{
		QString name;
		QString count;
		QString sf;
		QString shift;
		QString shiftTip;
	};

	Readout Selection()
	{
		Readout     readout;
		MainWindow* window = MainWindow::TheInstance();
		if (!window)
		{
			return readout;
		}
		const ccHObject::Container& selection = window->getSelectedEntities();
		const QLocale               locale;
		if (selection.empty())
		{
			readout.name = Tr("Nothing selected");
			return readout;
		}

		qulonglong points    = 0;
		qulonglong triangles = 0;
		for (ccHObject* entity : selection)
		{
			if (!entity)
			{
				continue;
			}
			if (entity->isKindOf(CC_TYPES::MESH))
			{
				if (ccGenericMesh* mesh = ccHObjectCaster::ToGenericMesh(entity))
				{
					triangles += mesh->size();
				}
			}
			else if (ccGenericPointCloud* cloud = ccHObjectCaster::ToGenericPointCloud(entity))
			{
				points += cloud->size();
			}
		}
		QStringList counts;
		if (points)
		{
			counts << Tr("%1 points").arg(locale.toString(points));
		}
		if (triangles)
		{
			counts << Tr("%1 triangles").arg(locale.toString(triangles));
		}
		readout.count = counts.join(QStringLiteral(", "));

		if (selection.size() > 1)
		{
			readout.name = Tr("%1 entities").arg(selection.size());
			return readout;
		}

		ccHObject* entity = selection.front();
		readout.name      = entity ? entity->getName() : QString();
		if (ccPointCloud* cloud = ccHObjectCaster::ToPointCloud(entity))
		{
			// what colours the points
			ccScalarField::Shared field = cloud->getCurrentDisplayedScalarField();
			if (cloud->sfShown() && field)
			{
				readout.sf = Tr("Scalar field: %1").arg(QString::fromStdString(field->getName()));
			}
			else if (cloud->getNumberOfScalarFields() == 0)
			{
				readout.sf = Tr("No scalar field");
			}
			else
			{
				readout.sf = Tr("Scalar field not shown");
			}
		}
		if (ccShiftedObject* shifted = ccHObjectCaster::ToShifted(entity))
		{
			if (shifted->isShifted())
			{
				const CCVector3d& shift = shifted->getGlobalShift();
				readout.shift           = Tr("Shifted");
				readout.shiftTip        = Tr("This entity was moved close to the origin when it was loaded, so that its coordinates stay precise.\n"
				                             "Shift: %1, %2, %3. Scale: %4.\n"
				                             "The original coordinates are put back when it is saved.")
				                              .arg(shift.x, 0, 'f', 2)
				                              .arg(shift.y, 0, 'f', 2)
				                              .arg(shift.z, 0, 'f', 2)
				                              .arg(shifted->getGlobalScale(), 0, 'g', 6);
			}
		}
		return readout;
	}
} // namespace

void ccShellStatus::Install(QMainWindow* window)
{
	MainWindow* mainWindow = MainWindow::TheInstance();
	if (!window || !mainWindow || !ccShell::Enabled() || window->findChild<QWidget*>("shellStatusSelection"))
	{
		return;
	}
	QStatusBar* bar = window->statusBar();
	bar->setSizeGripEnabled(false);

	// left: the keys of the tool in use
	QLabel* keys = new QLabel(bar);
	keys->setObjectName("shellStatusKeys");
	keys->setTextFormat(Qt::RichText);
	bar->addWidget(keys, 1);

	// right: the selection
	QWidget* box = new QWidget(bar);
	box->setObjectName("shellStatusSelection");
	QHBoxLayout* row = new QHBoxLayout(box);
	row->setContentsMargins(0, 0, 8, 0);
	row->setSpacing(14);
	QLabel* name  = new QLabel(box);
	QLabel* count = new QLabel(box);
	QLabel* sf    = new QLabel(box);
	QLabel* shift = new QLabel(box);
	name->setObjectName("shellStatusName");
	count->setObjectName("shellStatusCount");
	sf->setObjectName("shellStatusSf");
	shift->setObjectName("shellStatusShift");
	for (QLabel* label : {name, count, sf, shift})
	{
		row->addWidget(label);
	}
	bar->addPermanentWidget(box);

	const auto refreshKeys = [keys]()
	{
		const QString text = KeysText();
		keys->setText(text);
		keys->setVisible(!text.isEmpty());
	};
	const auto refreshSelection = [name, count, sf, shift]()
	{
		const Readout readout = Selection();
		name->setText(name->fontMetrics().elidedText(readout.name, Qt::ElideMiddle, 260));
		name->setToolTip(readout.name);
		count->setText(readout.count);
		count->setVisible(!readout.count.isEmpty());
		sf->setText(sf->fontMetrics().elidedText(readout.sf, Qt::ElideRight, 260));
		sf->setVisible(!readout.sf.isEmpty());
		shift->setText(readout.shift);
		shift->setToolTip(readout.shiftTip);
		shift->setVisible(!readout.shift.isEmpty());
	};

	QObject::connect(ccShellTools::Notifier(), &ccShellToolsNotifier::panelsChanged, keys, refreshKeys);
	if (ccDBRoot* db = mainWindow->db())
	{
		// (queued: the main window updates its own list of selected entities on the same signal)
		QObject::connect(db, &ccDBRoot::selectionChanged, box, refreshSelection, Qt::QueuedConnection);
		QObject::connect(db, &ccDBRoot::dbIsEmpty, box, refreshSelection, Qt::QueuedConnection);
		QObject::connect(db, &ccDBRoot::dbIsNotEmptyAnymore, box, refreshSelection, Qt::QueuedConnection);
	}
	refreshKeys();
	refreshSelection();
}
