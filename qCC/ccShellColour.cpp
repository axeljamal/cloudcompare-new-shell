#include "ccShellColour.h"

#include "db_tree/ccDBRoot.h"
#include "mainwindow.h"

#include <ccHObject.h>
#include <ccHObjectCaster.h>
#include <ccPointCloud.h>
#include <ccScalarField.h>

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

namespace
{
	enum Mode
	{
		Plain = 0,
		OwnColours,
		Field
	};

	//! The scalar field an item shows (a mesh shows the one of its vertices)
	ccScalarField* ShownField(ccHObject* entity)
	{
		ccPointCloud* cloud = entity && entity->sfShown() ? ccHObjectCaster::ToPointCloud(entity) : nullptr;
		return cloud ? cloud->getCurrentDisplayedScalarField().get() : nullptr;
	}

	void Redraw()
	{
		MainWindow::RefreshAllGLWindow(false);
		if (MainWindow* window = MainWindow::TheInstance())
		{
			if (window->db())
			{
				window->db()->updatePropertiesView();
			}
		}
		MainWindow::UpdateUI();
	}
} // namespace

QWidget* ccShellColour::Create(QWidget* parent)
{
	MainWindow* window = MainWindow::TheInstance();

	QWidget* box = new QWidget(parent);
	box->setObjectName("shellColourBox");
	QVBoxLayout* column = new QVBoxLayout(box);
	column->setContentsMargins(0, 0, 0, 0);
	column->setSpacing(0);

	// shown while nothing is selected
	QLabel* nothing = new QLabel(QObject::tr("Select an item in the Scene list to see its properties."), box);
	nothing->setObjectName("shellPropsEmpty");
	nothing->setWordWrap(true);
	column->addWidget(nothing);

	QWidget* bar = new QWidget(box);
	bar->setObjectName("shellColourBar");
	QHBoxLayout* row = new QHBoxLayout(bar);
	row->setContentsMargins(10, 0, 10, 6);
	row->setSpacing(4);
	QLabel* caption = new QLabel(QObject::tr("Colour by"), bar);
	caption->setObjectName("shellSfBarCaption");
	row->addWidget(caption);
	row->addSpacing(6);

	QButtonGroup*    group = new QButtonGroup(bar);
	const QString    names[] = {QObject::tr("None"), QObject::tr("Colours"), QObject::tr("Scalar field")};
	const QString    tips[]  = {QObject::tr("One plain colour"), QObject::tr("The colours stored with the points (RGB)"), QObject::tr("The values of the active scalar field, through the colour scale")};
	QToolButton*     buttons[3];
	for (int mode = Plain; mode <= Field; ++mode)
	{
		QToolButton* button = new QToolButton(bar);
		button->setObjectName("shellColourChip");
		button->setText(names[mode]);
		button->setToolTip(tips[mode]);
		button->setCheckable(true);
		button->setFocusPolicy(Qt::TabFocus);
		group->addButton(button, mode);
		row->addWidget(button);
		buttons[mode] = button;
	}
	row->addStretch(1);
	QToolButton* fit = new QToolButton(bar);
	fit->setObjectName("shellColourFit");
	fit->setText(QObject::tr("Fit to data"));
	fit->setToolTip(QObject::tr("Spread the colour scale over the full range of values of the scalar field"));
	fit->setFocusPolicy(Qt::TabFocus);
	row->addWidget(fit);
	column->addWidget(bar);

	QToolButton* plain = buttons[Plain];
	QToolButton* own   = buttons[OwnColours];
	QToolButton* field = buttons[Field];

	const auto refresh = [nothing, bar, group, plain, own, field, fit]()
	{
		MainWindow* window = MainWindow::TheInstance();
		if (!window)
		{
			return;
		}
		const ccHObject::Container& selection = window->getSelectedEntities();
		nothing->setVisible(selection.empty());
		bar->setVisible(!selection.empty());
		if (selection.empty())
		{
			return;
		}
		bool anyColours = false;
		bool anyField   = false;
		bool anyShown   = false;
		for (ccHObject* entity : selection)
		{
			anyColours |= entity->hasColors();
			anyField |= entity->hasScalarFields();
			anyShown |= (ShownField(entity) != nullptr);
		}
		own->setEnabled(anyColours);
		field->setEnabled(anyField);
		fit->setEnabled(anyShown);

		// the state of the first selected item
		ccHObject* first = selection.front();
		QToolButton* current = first->sfShown() && first->hasScalarFields() ? field : (first->colorsShown() && first->hasColors() ? own : plain);
		const bool   blocked = group->blockSignals(true);
		current->setChecked(true);
		group->blockSignals(blocked);
	};

	QObject::connect(group, &QButtonGroup::idClicked, bar, [refresh](int mode)
	                 {
		                 MainWindow* window = MainWindow::TheInstance();
		                 if (!window)
		                 {
			                 return;
		                 }
		                 for (ccHObject* entity : window->getSelectedEntities())
		                 {
			                 entity->showColors(mode == OwnColours && entity->hasColors());
			                 entity->showSF(mode == Field && entity->hasScalarFields());
			                 entity->prepareDisplayForRefresh();
		                 }
		                 Redraw();
		                 refresh(); });

	QObject::connect(fit, &QToolButton::clicked, bar, [refresh]()
	                 {
		                 MainWindow* window = MainWindow::TheInstance();
		                 if (!window)
		                 {
			                 return;
		                 }
		                 for (ccHObject* entity : window->getSelectedEntities())
		                 {
			                 if (ccScalarField* shown = ShownField(entity))
			                 {
				                 shown->computeMinAndMax();
				                 shown->setMinDisplayed(shown->displayRange().min());
				                 shown->setMaxDisplayed(shown->displayRange().max());
				                 shown->setSaturationStart(shown->saturationRange().min());
				                 shown->setSaturationStop(shown->saturationRange().max());
				                 entity->prepareDisplayForRefresh();
			                 }
		                 }
		                 Redraw();
		                 refresh(); });

	if (window && window->db())
	{
		// (queued: the main window updates its own list of selected entities on the same signal)
		QObject::connect(window->db(), &ccDBRoot::selectionChanged, box, refresh, Qt::QueuedConnection);
		QObject::connect(window->db(), &ccDBRoot::dbIsEmpty, box, refresh, Qt::QueuedConnection);
	}
	refresh();
	return box;
}
