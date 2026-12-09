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
#include <QApplication>
#include <QBoxLayout>
#include <QColorDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QErrorMessage>
#include <QEvent>
#include <QFileDialog>
#include <QFontDialog>
#include <QFrame>
#include <QInputDialog>
#include <QLabel>
#include <QLayout>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QSet>
#include <QStyle>
#include <QTabBar>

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
