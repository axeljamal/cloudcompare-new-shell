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

// Qt
#include <QAbstractItemView>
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
#include <QInputDialog>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QStackedWidget>
#include <QStyle>
#include <QTabBar>
#include <QTabWidget>

namespace
{
	// measurements (docs/superpowers/specs/2026-12-09-dialogs-design.md)
	constexpr int c_sideMargin  = 20;
	constexpr int c_edgeMargin  = 16; // top and bottom
	constexpr int c_rowSpacing  = 8;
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
	layout->setSpacing(c_rowSpacing);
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
			dialog->resize(QSize(sizeBefore.width(), sizeBefore.height() + grow).expandedTo(hintAfter));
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
