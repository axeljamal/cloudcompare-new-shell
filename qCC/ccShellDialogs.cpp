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

#include "ccShellDialogs.h"

// Local
#include "ccShell.h"
#include "mainwindow.h"

// qCC_db
#include <ccHObject.h>
#include <ccLog.h>

#include <cstdio>

// Qt
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QBoxLayout>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QErrorMessage>
#include <QEvent>
#include <QFileDialog>
#include <QFontDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHash>
#include <QInputDialog>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QStackedWidget>
#include <QStyle>
#include <QTabBar>
#include <QTabWidget>
#include <QTextEdit>

namespace
{
	// measurements (docs/superpowers/specs/2026-12-09-dialogs-design.md)
	constexpr int c_sideMargin  = 20;
	constexpr int c_edgeMargin  = 16; // top and bottom
	constexpr int c_rowSpacing  = 8;
	constexpr int c_sectionSpacing = 14;
	constexpr int c_headerGap   = 10; // between the heading and the first row
	constexpr char c_tidy[]     = "shellTidy";
	constexpr char c_title[]    = "shellDialogTitle";
	constexpr char c_subtitle[] = "shellDialogSubtitle";
	constexpr char c_rule[]     = "shellDialogRule";

	//! Interactive tools that are not plain dialogs: left for a later stage
	const QSet<QString>& LeftAlone()
	{
		static const QSet<QString> s_classes{QStringLiteral("ccRasterizeTool")};
		return s_classes;
	}

	//! Dialogs that work on the selected entities: only these name the selection under their heading
	/** (the selection has nothing to do with "About" or the display settings) **/
	const QSet<QString>& WorksOnSelection()
	{
		static const QSet<QString> s_classes{
		    QStringLiteral("ccNormalComputationDlg"),
		    QStringLiteral("ccSubsamplingDlg"),
		    QStringLiteral("ccSORFilterDlg"),
		    QStringLiteral("ccNoiseFilterDlg"),
		    QStringLiteral("ccComparisonDlg"),
		    QStringLiteral("ccRegistrationDlg"),
		    QStringLiteral("ccApplyTransformationDlg"),
		    QStringLiteral("ccScaleDlg"),
		    QStringLiteral("ccComputeOctreeDlg"),
		};
		return s_classes;
	}

	//! "hill - Cloud", "3 entities" or nothing
	QString SelectionText()
	{
		MainWindow* window = MainWindow::TheInstance();
		if (!window)
		{
			return {};
		}
		const ccHObject::Container& selection = window->getSelectedEntities();
		if (selection.size() == 1 && selection.front())
		{
			return selection.front()->getName();
		}
		return selection.size() > 1 ? QObject::tr("%1 entities").arg(selection.size()) : QString();
	}

	//! Whether a layout item only holds push buttons (and spacers): the bottom row of most dialogs
	bool IsButtonRow(QLayoutItem* item)
	{
		if (!item)
		{
			return false;
		}
		if (QWidget* widget = item->widget())
		{
			if (qobject_cast<QDialogButtonBox*>(widget))
			{
				return true;
			}
			if (qobject_cast<QPushButton*>(widget))
			{
				return true;
			}
			// a plain frame or widget with nothing but buttons in it
			if (!widget->layout() || widget->inherits("QAbstractButton"))
			{
				return false;
			}
			return IsButtonRow(widget->layout());
		}
		if (QLayout* layout = item->layout())
		{
			int buttons = 0;
			for (int i = 0; i < layout->count(); ++i)
			{
				QLayoutItem* child = layout->itemAt(i);
				if (child->spacerItem())
				{
					continue;
				}
				if (!IsButtonRow(child))
				{
					return false;
				}
				++buttons;
			}
			return buttons > 0;
		}
		return false;
	}

	//! The item at the bottom of the dialog, if it is its button row
	QLayoutItem* BottomButtonRow(QLayout* layout, int* index = nullptr)
	{
		for (int i = layout->count() - 1; i >= 0; --i)
		{
			QLayoutItem* item = layout->itemAt(i);
			if (item->spacerItem() || (item->widget() && !item->widget()->isVisibleTo(layout->parentWidget()) && !qobject_cast<QDialogButtonBox*>(item->widget())))
			{
				continue;
			}
			if (index)
			{
				*index = i;
			}
			return IsButtonRow(item) ? item : nullptr;
		}
		return nullptr;
	}

	//! Places the heading (and the rule of a dialog whose layout is not a simple column)
	void PlaceHeader(QDialog* dialog)
	{
		QLabel* title    = dialog->findChild<QLabel*>(QLatin1String(c_title), Qt::FindDirectChildrenOnly);
		QLabel* subtitle = dialog->findChild<QLabel*>(QLatin1String(c_subtitle), Qt::FindDirectChildrenOnly);
		if (!title || !subtitle)
		{
			return;
		}
		const int width = qMax(0, dialog->width() - 2 * c_sideMargin);
		// (a title wider than the dialog is cut with "...", it never wraps over the content)
		title->setText(title->fontMetrics().elidedText(dialog->windowTitle(), Qt::ElideRight, width));
		title->setGeometry(c_sideMargin, c_edgeMargin, width, title->sizeHint().height());
		const QString selection = subtitle->property("fullText").toString();
		subtitle->setText(subtitle->fontMetrics().elidedText(selection, Qt::ElideMiddle, width));
		subtitle->setGeometry(c_sideMargin, title->geometry().bottom() + 3, width, subtitle->sizeHint().height());

		// a rule that could not be inserted in the layout sits in the gap above the button row
		QFrame* rule = dialog->findChild<QFrame*>(QLatin1String(c_rule), Qt::FindDirectChildrenOnly);
		if (rule && rule->property("floating").toBool() && dialog->layout())
		{
			if (QLayoutItem* row = BottomButtonRow(dialog->layout()))
			{
				rule->setGeometry(c_sideMargin, row->geometry().top() - c_rowSpacing / 2 - 1, width, 1);
			}
		}
	}

	//! Height the heading takes at the top of the dialog
	int HeaderHeight(QDialog* dialog)
	{
		QLabel* title    = dialog->findChild<QLabel*>(QLatin1String(c_title), Qt::FindDirectChildrenOnly);
		QLabel* subtitle = dialog->findChild<QLabel*>(QLatin1String(c_subtitle), Qt::FindDirectChildrenOnly);
		int     height   = title ? title->sizeHint().height() : 0;
		if (subtitle && !subtitle->isHidden())
		{
			height += 3 + subtitle->sizeHint().height();
		}
		return height + c_headerGap;
	}

	//! Updates the line that names the selection (a dialog can be shown again later, for other entities)
	/** \return the change of the heading's height **/
	int RefreshHeader(QDialog* dialog)
	{
		QLabel* subtitle = dialog->findChild<QLabel*>(QLatin1String(c_subtitle), Qt::FindDirectChildrenOnly);
		if (!subtitle || !dialog->layout())
		{
			return 0;
		}
		const int     before = HeaderHeight(dialog);
		const QString text   = WorksOnSelection().contains(QString::fromLatin1(dialog->metaObject()->className())) ? SelectionText() : QString();
		subtitle->setProperty("fullText", text);
		subtitle->setText(text);
		subtitle->setHidden(text.isEmpty());
		const int after = HeaderHeight(dialog);
		QMargins  margins = dialog->layout()->contentsMargins();
		margins.setTop(c_edgeMargin + after);
		dialog->layout()->setContentsMargins(margins);
		PlaceHeader(dialog);
		return after - before;
	}

	//! Section titles (group boxes) as small headings
	/** The fonts come from the style sheet (theme.qss), so that they survive a theme change; a font is
	    inherited, so the content of a section is marked to get the plain one back, unless it has its own. **/
	void StyleSections(QDialog* dialog)
	{
		for (QGroupBox* box : dialog->findChildren<QGroupBox*>())
		{
			const QList<QWidget*> children = box->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
			for (QWidget* child : children)
			{
				if (!child->testAttribute(Qt::WA_SetFont) && !qobject_cast<QGroupBox*>(child))
				{
					child->setProperty("shellPlain", true);
				}
			}
		}
	}

	//! Watches every dialog of the application
	class Tidier : public QObject
	{
	  public:
		using QObject::QObject;

		bool eventFilter(QObject* watched, QEvent* event) override
		{
			if (event->type() == QEvent::Show || event->type() == QEvent::Resize)
			{
				QDialog* dialog = qobject_cast<QDialog*>(watched);
				if (dialog && dialog->isWindow())
				{
					if (!dialog->property(c_tidy).toBool())
					{
						if (event->type() == QEvent::Show)
						{
							ccShellDialogs::Tidy(dialog);
						}
					}
					else if (event->type() == QEvent::Show)
					{
						RefreshHeader(dialog);
					}
					else
					{
						PlaceHeader(dialog);
					}
				}
			}
			return QObject::eventFilter(watched, event);
		}
	};
} // namespace

void ccShellDialogs::Install(ccShell* shell)
{
	if (!shell || !ccShell::Enabled() || qEnvironmentVariableIsSet("CC_SHELL_NO_TIDY"))
	{
		return;
	}
	RegisterAllRecipes();
	qApp->installEventFilter(new Tidier(shell));
}

bool ccShellDialogs::IsSkipped(const QDialog* dialog)
{
	if (!dialog)
	{
		return true;
	}
	// Qt's own dialogs
	if (qobject_cast<const QFileDialog*>(dialog) || qobject_cast<const QMessageBox*>(dialog) || qobject_cast<const QProgressDialog*>(dialog)
	    || qobject_cast<const QColorDialog*>(dialog) || qobject_cast<const QInputDialog*>(dialog) || qobject_cast<const QErrorMessage*>(dialog)
	    || qobject_cast<const QFontDialog*>(dialog))
	{
		return true;
	}
	// tool panels that float over the 3D view (segmentation, point picking, clipping box...)
	if (dialog->inherits("ccOverlayDialog"))
	{
		return true;
	}
	return LeftAlone().contains(QString::fromLatin1(dialog->metaObject()->className()));
}

namespace
{
	//! Whether a widget is a field whose width is evened out
	bool IsField(const QWidget* widget)
	{
		return widget && (qobject_cast<const QAbstractSpinBox*>(widget) || qobject_cast<const QComboBox*>(widget) || qobject_cast<const QLineEdit*>(widget))
		       && !(widget->parentWidget() && (qobject_cast<const QAbstractSpinBox*>(widget->parentWidget()) || qobject_cast<const QComboBox*>(widget->parentWidget())));
	}

	//! The field at the right end of a row (a widget, or a horizontal layout of widgets)
	QWidget* LastField(QLayoutItem* item)
	{
		if (!item)
		{
			return nullptr;
		}
		if (QWidget* widget = item->widget())
		{
			return IsField(widget) ? widget : nullptr;
		}
		if (QBoxLayout* row = qobject_cast<QBoxLayout*>(item->layout()); row && row->direction() == QBoxLayout::LeftToRight)
		{
			for (int i = row->count() - 1; i >= 0; --i)
			{
				if (row->itemAt(i)->spacerItem())
				{
					continue;
				}
				return LastField(row->itemAt(i));
			}
		}
		return nullptr;
	}

	void SameWidth(const QList<QWidget*>& fields)
	{
		if (fields.size() < 2)
		{
			return;
		}
		int width = 0;
		for (const QWidget* field : fields)
		{
			width = qMax(width, qMax(field->sizeHint().width(), field->minimumWidth()));
		}
		for (QWidget* field : fields)
		{
			if (field->maximumWidth() >= width)
			{
				field->setMinimumWidth(width);
			}
		}
	}

	void EqualiseLayout(QLayout* layout)
	{
		if (!layout)
		{
			return;
		}
		if (QGridLayout* grid = qobject_cast<QGridLayout*>(layout))
		{
			for (int column = 0; column < grid->columnCount(); ++column)
			{
				QList<QWidget*> fields;
				for (int row = 0; row < grid->rowCount(); ++row)
				{
					QLayoutItem* item = grid->itemAtPosition(row, column);
					// (a cell that spans several columns is not part of this column)
					if (item && item->widget() && IsField(item->widget()) && !fields.contains(item->widget()))
					{
						int r = 0, c = 0, rowSpan = 1, columnSpan = 1;
						grid->getItemPosition(grid->indexOf(item->widget()), &r, &c, &rowSpan, &columnSpan);
						if (columnSpan == 1)
						{
							fields.append(item->widget());
						}
					}
				}
				SameWidth(fields);
			}
		}
		else if (QFormLayout* form = qobject_cast<QFormLayout*>(layout))
		{
			QList<QWidget*> fields;
			for (int row = 0; row < form->rowCount(); ++row)
			{
				if (QWidget* field = LastField(form->itemAt(row, QFormLayout::FieldRole)))
				{
					fields.append(field);
				}
			}
			SameWidth(fields);
		}
		else if (QBoxLayout* box = qobject_cast<QBoxLayout*>(layout); box && box->direction() == QBoxLayout::TopToBottom)
		{
			QList<QWidget*> fields;
			for (int i = 0; i < box->count(); ++i)
			{
				if (QWidget* field = LastField(box->itemAt(i)))
				{
					fields.append(field);
				}
			}
			SameWidth(fields);
		}
		// nested layouts and containers
		for (int i = 0; i < layout->count(); ++i)
		{
			QLayoutItem* item = layout->itemAt(i);
			if (item->layout())
			{
				EqualiseLayout(item->layout());
			}
			else if (QWidget* widget = item->widget())
			{
				ccShellDialogs::EqualiseFields(widget);
			}
		}
	}
} // namespace

void ccShellDialogs::EqualiseFields(QWidget* container)
{
	if (!container || qobject_cast<QAbstractItemView*>(container) || IsField(container))
	{
		return;
	}
	if (QTabWidget* tabs = qobject_cast<QTabWidget*>(container))
	{
		for (int i = 0; i < tabs->count(); ++i)
		{
			EqualiseFields(tabs->widget(i));
		}
		return;
	}
	if (QStackedWidget* stack = qobject_cast<QStackedWidget*>(container))
	{
		for (int i = 0; i < stack->count(); ++i)
		{
			EqualiseFields(stack->widget(i));
		}
		return;
	}
	if (QAbstractScrollArea* area = qobject_cast<QAbstractScrollArea*>(container))
	{
		if (QScrollArea* scroll = qobject_cast<QScrollArea*>(area))
		{
			EqualiseFields(scroll->widget());
		}
		return;
	}
	EqualiseLayout(container->layout());
}

// ---- recipes ---------------------------------------------------------------

namespace
{
	constexpr char c_recipe[]  = "shellRecipe";
	constexpr char c_recipeWide[] = "shellRecipeWide";
	constexpr int  c_rowHeight = 32;

	QHash<QString, ccShellDialogs::Recipe>& Recipes()
	{
		static QHash<QString, ccShellDialogs::Recipe> s_recipes;
		return s_recipes;
	}

	//! The controls a recipe must account for (the same kinds as shell-tests/probe.cpp records)
	bool IsInput(const QWidget* widget)
	{
		if (widget->objectName().isEmpty() || widget->objectName().startsWith(QLatin1String("qt_")))
		{
			return false;
		}
		if (const QAbstractButton* button = qobject_cast<const QAbstractButton*>(widget))
		{
			return button->isCheckable();
		}
		return qobject_cast<const QAbstractSpinBox*>(widget) || qobject_cast<const QComboBox*>(widget) || qobject_cast<const QLineEdit*>(widget)
		       || qobject_cast<const QAbstractSlider*>(widget) || qobject_cast<const QPlainTextEdit*>(widget) || qobject_cast<const QTextEdit*>(widget);
	}

	//! Every widget a layout manages, in order (nested layouts included, not the content of the widgets)
	void ManagedWidgets(QLayout* layout, QList<QWidget*>& out)
	{
		for (int i = 0; layout && i < layout->count(); ++i)
		{
			QLayoutItem* item = layout->itemAt(i);
			if (item->widget())
			{
				out.append(item->widget());
			}
			else if (item->layout())
			{
				ManagedWidgets(item->layout(), out);
			}
		}
	}

	bool IsInside(const QWidget* widget, const QWidget* ancestor)
	{
		for (const QWidget* up = widget->parentWidget(); up; up = up->parentWidget())
		{
			if (up == ancestor)
			{
				return true;
			}
		}
		return false;
	}

	//! A recipe resolved against a dialog: the widgets behind the names
	struct PlacedRow
	{
		QWidget*        label = nullptr;
		QList<QWidget*> controls;
		bool            unit = false;
	};
	struct PlacedBlock
	{
		QWidget*         container = nullptr;
		QList<PlacedRow> rows;
	};

	//! Finds the widgets of a recipe; empty (and 'problem' set) if it does not fit this dialog
	QList<PlacedBlock> Resolve(QDialog* dialog, const ccShellDialogs::Recipe& recipe, QString& problem)
	{
		QList<PlacedBlock> blocks;
		QSet<QWidget*>     listed;
		QList<QWidget*>    units;
		const QString      omit = qEnvironmentVariable("CC_SHELL_RECIPE_OMIT"); // (test: pretend this control is not listed)
		const auto         find = [&](const QString& name) -> QWidget*
		{
			QWidget* widget = dialog->findChild<QWidget*>(name);
			if (!widget)
			{
				problem = QObject::tr("there is no '%1'").arg(name);
			}
			return widget;
		};
		for (const ccShellDialogs::Block& block : recipe.blocks)
		{
			PlacedBlock placed;
			placed.container = block.container.isEmpty() ? dialog : find(block.container);
			if (!placed.container)
			{
				return {};
			}
			if (!placed.container->layout())
			{
				problem = QObject::tr("'%1' has no layout").arg(block.container);
				return {};
			}
			for (const ccShellDialogs::Row& row : block.rows)
			{
				PlacedRow placedRow;
				placedRow.unit = row.unit;
				if (!row.label.isEmpty())
				{
					placedRow.label = find(row.label);
					if (!placedRow.label)
					{
						return {};
					}
					listed.insert(placedRow.label);
				}
				for (const QString& name : row.controls)
				{
					QWidget* control = find(name);
					if (!control)
					{
						return {};
					}
					placedRow.controls.append(control);
					if (name != omit)
					{
						listed.insert(control);
					}
					if (row.unit)
					{
						units.append(control);
					}
				}
				placed.rows.append(placedRow);
			}
			blocks.append(placed);
		}

		// every named input control of the dialog must be accounted for: listed, inside a container
		// that is moved whole, or outside the re-laid containers (e.g. the button row, another tab)
		const QList<QWidget*> all = dialog->findChildren<QWidget*>();
		for (QWidget* widget : all)
		{
			if (!IsInput(widget) || listed.contains(widget))
			{
				continue;
			}
			bool covered = false;
			for (const QWidget* unit : units)
			{
				covered = covered || IsInside(widget, unit);
			}
			if (covered && widget->objectName() != omit)
			{
				continue;
			}
			bool inBlock = false;
			for (const PlacedBlock& block : blocks)
			{
				// (managed by the layout that is about to be replaced, directly or in a plain frame)
				QList<QWidget*> managed;
				ManagedWidgets(block.container->layout(), managed);
				for (const QWidget* top : managed)
				{
					inBlock = inBlock || top == widget || (IsInside(widget, top) && !qobject_cast<const QDialogButtonBox*>(top));
				}
			}
			if (inBlock)
			{
				problem = QObject::tr("control '%1' is not listed").arg(widget->objectName());
				return {};
			}
		}
		return blocks;
	}

	//! Whether a widget is a plain frame with nothing left in it but other such frames
	bool IsHollow(const QWidget* widget)
	{
		const QString kind = QString::fromLatin1(widget->metaObject()->className());
		if (kind != QLatin1String("QFrame") && kind != QLatin1String("QWidget"))
		{
			return false;
		}
		for (const QWidget* child : widget->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly))
		{
			if (!IsHollow(child))
			{
				return false;
			}
		}
		return true;
	}

	//! One line of a re-laid container: it takes no room while everything it holds is hidden
	/** (a grid gives an empty nested layout its strut and margins all the same) **/
	class RowBox : public QHBoxLayout
	{
	public:
		QSize minimumSize() const override { return isEmpty() ? QSize(0, 0) : QHBoxLayout::minimumSize(); }
		QSize sizeHint() const override { return isEmpty() ? QSize(0, 0) : QHBoxLayout::sizeHint(); }
		QSize maximumSize() const override { return isEmpty() ? QSize(QLAYOUTSIZE_MAX, 0) : QHBoxLayout::maximumSize(); }
	};

	//! Replaces the layout of a container by the aligned grid of its rows
	void LayOut(const PlacedBlock& block, bool wideDialog, QList<QWidget*>& lastFields, QWidget*& lastInTabOrder)
	{
		QWidget* container = block.container;
		// what the old layout held, in order: anything the rows do not take is kept, below them
		QList<QWidget*> before;
		ManagedWidgets(container->layout(), before);
		// (a section's rows start under its heading; a tab page or a frame keeps its own margins)
		const QMargins margins = qobject_cast<QGroupBox*>(container) ? QMargins(0, 4, 0, 0) : container->layout()->contentsMargins();
		delete container->layout(); // (deletes its nested layouts and spacers, never the widgets)

		QGridLayout* grid = new QGridLayout(container);
		grid->setContentsMargins(margins);
		grid->setHorizontalSpacing(12);
		grid->setVerticalSpacing(0);
		grid->setColumnStretch(1, 1);

		QSet<QWidget*> placed;
		const auto     chain = [&](QWidget* widget)
		{
			if (widget->focusPolicy() & Qt::TabFocus)
			{
				if (lastInTabOrder)
				{
					QWidget::setTabOrder(lastInTabOrder, widget);
				}
				lastInTabOrder = widget;
			}
		};
		// (a section that can be ticked comes before its rows)
		if (qobject_cast<QGroupBox*>(container))
		{
			chain(container);
		}
		const auto adopt = [&](QWidget* widget, bool unit, bool keepPlace)
		{
			if (widget->parentWidget() != container)
			{
				// (it sat in a plain frame of the old layout; it keeps its visibility)
				const bool hidden = widget->isHidden();
				widget->setParent(container);
				widget->setHidden(hidden);
			}
			if (unit && widget->layout() && !qobject_cast<QGroupBox*>(widget))
			{
				widget->layout()->setContentsMargins(0, 0, 0, 0);
			}
			if (keepPlace)
			{
				// a control the dialog shows later keeps its place: its neighbours must not jump
				QSizePolicy policy = widget->sizePolicy();
				policy.setRetainSizeWhenHidden(true);
				widget->setSizePolicy(policy);
			}
			placed.insert(widget);
			chain(widget);
			for (QWidget* inner : widget->findChildren<QWidget*>())
			{
				placed.insert(inner);
				if (unit)
				{
					chain(inner); // (the keyboard goes through a container in its own order)
				}
			}
		};
		// (a line is at least c_rowHeight high, and takes no room when all it holds is hidden)
		const auto lineBox = [&]()
		{
			QHBoxLayout* box = new RowBox;
			box->setContentsMargins(0, 0, 0, 0);
			box->setSpacing(6);
			box->addStrut(c_rowHeight);
			return box;
		};

		int  line      = 0;
		bool stretched = false; // (a row took the spare height)
		for (const PlacedRow& row : block.rows)
		{
			if (!row.label && row.controls.isEmpty())
			{
				grid->setRowMinimumHeight(line++, 12); // (air between two groups of rows)
				continue;
			}
			// (alone on its line, a container or a control that stretches, e.g. a slider, takes the whole width)
			const bool wide = !row.label && row.controls.size() == 1 && (row.unit || (row.controls.first()->sizePolicy().horizontalPolicy() & QSizePolicy::ExpandFlag));
			QHBoxLayout* left = nullptr;
			if (row.label)
			{
				adopt(row.label, false, false);
				left = lineBox();
				left->setContentsMargins(0, 3, 0, 3); // (air between two labels of several lines)
				left->addWidget(row.label, 0, Qt::AlignLeft | Qt::AlignVCenter);
			}
			QHBoxLayout* values = nullptr;
			if (!row.controls.isEmpty())
			{
				values = lineBox();
				for (QWidget* control : row.controls)
				{
					adopt(control, row.unit, row.label || row.controls.size() > 1);
					values->addWidget(control, wide ? 1 : 0);
				}
				if (wide && (row.controls.first()->sizePolicy().verticalPolicy() & QSizePolicy::ExpandFlag))
				{
					grid->setRowStretch(line, 1); // (a table: the spare height is its own)
					stretched = true;
				}
			}
			if (left && values && wideDialog)
			{
				// values stand next to their labels; a single field that stretches (a file name) takes the width
				grid->addLayout(left, line, 0);
				if (row.controls.size() == 1 && (row.controls.first()->sizePolicy().horizontalPolicy() & QSizePolicy::ExpandFlag))
				{
					values->setStretch(0, 1);
				}
				else
				{
					values->addStretch(1);
				}
				grid->addLayout(values, line, 1);
			}
			else if (left && values)
			{
				grid->addLayout(left, line, 0);
				values->insertStretch(0, 1); // (values stand on the right)
				grid->addLayout(values, line, 1);
				if (IsField(row.controls.last()))
				{
					lastFields.append(row.controls.last());
				}
			}
			else if (left)
			{
				grid->addLayout(left, line, 0, 1, 2);
			}
			else if (values)
			{
				if (!wide)
				{
					values->addStretch(1);
				}
				grid->addLayout(values, line, 0, 1, 2);
			}
			++line;
		}
		// (spare height goes below the rows, not between them)
		if (!stretched)
		{
			if (qobject_cast<QDialog*>(container))
			{
				grid->setRowMinimumHeight(line, 12); // (air above the button row)
			}
			grid->setRowStretch(line, 1);
		}
		++line;
		// anything else the old layout held (a note, the button row, a frame the recipe did not need to name) stays, below
		for (QWidget* widget : before)
		{
			if (placed.contains(widget))
			{
				continue;
			}
			if (IsHollow(widget))
			{
				// a plain frame that only grouped widgets which now stand in the rows (or that was empty): nothing to show
				widget->hide();
				continue;
			}
			if (widget->parentWidget() == container)
			{
				grid->addWidget(widget, line++, 0, 1, 2);
				placed.insert(widget);
			}
		}
	}
} // namespace

void ccShellDialogs::Register(const char* className, const Recipe& recipe)
{
	Recipes().insert(QString::fromLatin1(className), recipe);
}

bool ccShellDialogs::ApplyRecipe(QDialog* dialog)
{
	if (!dialog || dialog->property(c_recipe).toBool())
	{
		return false;
	}
	const QString className = QString::fromLatin1(dialog->metaObject()->className());
	const auto    it        = Recipes().constFind(className);
	if (it == Recipes().constEnd())
	{
		return false;
	}
	QString                  problem;
	const QList<PlacedBlock> blocks = Resolve(dialog, it.value(), problem);
	if (blocks.isEmpty())
	{
		const QString message = QStringLiteral("[Shell] %1: layout recipe skipped, %2").arg(className, problem);
		ccLog::Warning(message);
		if (qEnvironmentVariableIsSet("CC_SHELL_RECIPE_OMIT"))
		{
			fprintf(stderr, "%s\n", qPrintable(message)); // (the test reads it there)
		}
		return false;
	}

	QWidget* lastInTabOrder = nullptr;
	QList<QWidget*> lastFields; // (the fields at the right end of the rows, over the whole dialog)
	for (const PlacedBlock& block : blocks)
	{
		LayOut(block, it.value().wide, lastFields, lastInTabOrder);
	}
	SameWidth(lastFields);
	if (QDialogButtonBox* buttons = dialog->findChild<QDialogButtonBox*>())
	{
		if (lastInTabOrder)
		{
			QWidget::setTabOrder(lastInTabOrder, buttons);
		}
		if (it.value().titleOnDefaultButton && buttons->button(QDialogButtonBox::Ok))
		{
			// the button says what it does ("Compute normals"); the only text that changes
			buttons->button(QDialogButtonBox::Ok)->setText(dialog->windowTitle());
		}
	}
	dialog->setProperty(c_recipe, true);
	dialog->setProperty(c_recipeWide, it.value().wide);
	return true;
}

bool ccShellDialogs::Tidy(QDialog* dialog)
{
	if (!dialog || !dialog->isWindow() || dialog->property(c_tidy).toBool() || IsSkipped(dialog))
	{
		return false;
	}
	QLayout* layout = dialog->layout();
	if (!layout)
	{
		// (widgets placed by hand: there is no safe way to make room for a heading)
		return false;
	}

	const QSize   sizeBefore    = dialog->size();
	const QSize   hintBefore    = dialog->sizeHint();
	const bool    fixedSize     = dialog->minimumSize() == dialog->maximumSize();
	const bool    fixedByLayout = layout->sizeConstraint() == QLayout::SetFixedSize;

	dialog->setProperty(c_tidy, true);

	// the most-used dialogs are first re-laid in one aligned column (their recipe)
	ApplyRecipe(dialog);
	layout = dialog->layout(); // (a recipe may have replaced it)

	// heading: the window title again, in the dialog, and the selection under it
	QLabel* title = new QLabel(dialog->windowTitle(), dialog);
	title->setObjectName(QLatin1String(c_title));
	title->setTextFormat(Qt::PlainText);
	QLabel* subtitle = new QLabel(dialog);
	subtitle->setObjectName(QLatin1String(c_subtitle));
	subtitle->setTextFormat(Qt::PlainText);
	// (the style sheet rules of these names apply from now on)
	title->ensurePolished();
	subtitle->ensurePolished();

	// even margins and spacing
	layout->setContentsMargins(c_sideMargin, c_edgeMargin, c_sideMargin, c_edgeMargin);
	// (a re-laid dialog is a stack of sections: more air above each heading)
	if (!qobject_cast<QGridLayout*>(layout) || !dialog->property(c_recipe).toBool()) // (the grid of a recipe keeps its own spacing)
	{
		layout->setSpacing(dialog->property(c_recipe).toBool() ? c_sectionSpacing : c_rowSpacing);
	}
	RefreshHeader(dialog);
	title->show();

	StyleSections(dialog);
	// sections instead of boxes: the style sheet drops the frames (rules on [shellTidy="true"]);
	// the property was set after the widgets were created, so have the style sheet look again
	const QList<QWidget*> restyle = dialog->findChildren<QWidget*>();
	dialog->style()->unpolish(dialog);
	dialog->style()->polish(dialog);
	for (QWidget* widget : restyle)
	{
		if (qobject_cast<QGroupBox*>(widget) || widget->property("shellPlain").toBool())
		{
			widget->style()->unpolish(widget);
			widget->style()->polish(widget);
		}
	}
	EqualiseFields(dialog);

	// a rule above the bottom button row
	int index = -1;
	if (BottomButtonRow(layout, &index))
	{
		QFrame* rule = new QFrame(dialog);
		rule->setObjectName(QLatin1String(c_rule));
		rule->setFixedHeight(1);
		if (QBoxLayout* box = qobject_cast<QBoxLayout*>(layout); box && box->direction() == QBoxLayout::TopToBottom)
		{
			box->insertWidget(index, rule);
		}
		else
		{
			rule->setProperty("floating", true); // (placed by PlaceHeader)
			rule->show();
		}
	}

	// room for what was added
	if (!fixedByLayout)
	{
		const QSize hintAfter = dialog->sizeHint();
		const int   grow      = qMax(0, hintAfter.height() - hintBefore.height());
		if (fixedSize)
		{
			dialog->setFixedSize(sizeBefore.width(), sizeBefore.height() + grow);
		}
		else
		{
			// (a re-laid dialog takes the size its new layout asks for: the designer's size no longer applies)
			// (but not a wide one around a table: its hint says nothing about the table)
			dialog->resize(dialog->property(c_recipe).toBool() && !dialog->property(c_recipeWide).toBool() ? hintAfter.expandedTo(QSize(qMin(sizeBefore.width(), 420), 0))
			                                                   : QSize(sizeBefore.width(), sizeBefore.height() + grow).expandedTo(hintAfter));
		}
	}
	// wide enough for all its tabs (a few classic dialogs scroll their last tab out of sight)
	if (!fixedSize && !fixedByLayout)
	{
		layout->activate();
		int missing = 0;
		for (QTabBar* bar : dialog->findChildren<QTabBar*>())
		{
			if (bar->parentWidget() && !bar->isHidden())
			{
				missing = qMax(missing, bar->sizeHint().width() - bar->parentWidget()->width());
			}
		}
		if (missing > 0)
		{
			dialog->resize(dialog->width() + missing, dialog->height());
		}
	}
	PlaceHeader(dialog);
	return true;
}
