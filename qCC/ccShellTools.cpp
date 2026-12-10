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

#include "ccShellTools.h"

#include "ccShell.h"

// Qt
#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHash>
#include <QLabel>
#include <QLayout>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QStyle>
#include <QTimer>
#include <QToolButton>

namespace
{
	constexpr char c_tool[]    = "shellTool";
	constexpr char c_title[]   = "shellToolTitle";
	constexpr char c_keys[]    = "shellToolKeys";
	constexpr int  c_margin    = 10; // around the tool's own content
	constexpr int  c_headerGap = 6;  // between the heading and the content

	QList<QPointer<QDialog>>& Panels()
	{
		static QList<QPointer<QDialog>> s_panels;
		return s_panels;
	}

	struct Entry
	{
		QString                   title;
		QList<ccShellTools::Key> keys;
	};

	//! Names and keys, by class. The keys are the ones each tool registers itself (addOverriddenShortcut).
	const QHash<QString, Entry>& Table()
	{
		const auto tr = [](const char* text)
		{
			return QCoreApplication::translate("ccShellTools", text);
		};
		static const QHash<QString, Entry> s_table{
		    {QStringLiteral("ccGraphicalSegmentationTool"),
		     {tr("Segment"),
		      {{tr("Space"), tr("Pause (to move the view)")},
		       {tr("Tab"), tr("Rectangle or polygon")},
		       {tr("I"), tr("Keep the points inside")},
		       {tr("O"), tr("Keep the points outside")},
		       {tr("Return"), tr("Confirm")},
		       {tr("Esc"), tr("Cancel")},
		       {tr("Delete"), tr("Confirm and delete the hidden points")},
		       {tr("C"), tr("Set a class on the points inside")},
		       {tr("E"), tr("Export the selection")},
		       {tr("S"), tr("Colours or scalar field")}}}},
		    {QStringLiteral("ccGraphicalTransformationTool"),
		     {tr("Translate/Rotate"),
		      {{tr("Space"), tr("Pause (to move the view)")},
		       {tr("Return"), tr("Confirm")},
		       {tr("Esc"), tr("Cancel")}}}},
		    {QStringLiteral("ccClippingBoxTool"), {tr("Cross Section"), {{tr("Esc"), tr("Close")}}}},
		    {QStringLiteral("ccPointPropertiesDlg"),
		     {tr("Point picking"),
		      {{tr("I"), tr("One point: its properties")},
		       {tr("D"), tr("Two points: distance")},
		       {tr("A"), tr("Three points: angle")},
		       {tr("R"), tr("Rectangle: area label")},
		       {tr("S"), tr("Save the label")},
		       {tr("Esc"), tr("Close")}}}},
		    {QStringLiteral("ccPointListPickingDlg"), {tr("Point list picking"), {{tr("Esc"), tr("Close")}}}},
		    {QStringLiteral("ccPointPairRegistrationDlg"), {tr("Align (point pairs picking)"), {{tr("Esc"), tr("Close")}}}},
		    {QStringLiteral("ccSectionExtractionTool"),
		     {tr("Extract Sections"),
		      {{tr("Space"), tr("Pause (to move the view)")},
		       {tr("Delete"), tr("Delete the selected polyline")},
		       {tr("Esc"), tr("Cancel the polyline being drawn")}}}},
		    {QStringLiteral("ccTracePolylineTool"),
		     {tr("Trace Polyline"),
		      {{tr("Return"), tr("Confirm")},
		       {tr("Esc"), tr("Cancel")}}}},
		    {QStringLiteral("ccCameraParamEditDlg"), {tr("Camera parameters"), {}}},
		};
		return s_table;
	}

	const Entry* EntryOf(const QDialog* panel)
	{
		if (!panel)
		{
			return nullptr;
		}
		auto it = Table().constFind(QString::fromLatin1(panel->metaObject()->className()));
		return it == Table().constEnd() ? nullptr : &it.value();
	}

	//! Height of the heading row
	int HeaderHeight(const QDialog* panel)
	{
		const QLabel* title = panel->findChild<QLabel*>(QLatin1String(c_title), Qt::FindDirectChildrenOnly);
		return title ? qMax(22, title->sizeHint().height()) : 0;
	}

	//! Puts the heading and the keys button in the room kept above the tool's own content
	void PlaceHeader(QDialog* panel)
	{
		QLabel*      title = panel->findChild<QLabel*>(QLatin1String(c_title), Qt::FindDirectChildrenOnly);
		QToolButton* keys  = panel->findChild<QToolButton*>(QLatin1String(c_keys), Qt::FindDirectChildrenOnly);
		if (!title)
		{
			return;
		}
		const int height = HeaderHeight(panel);
		int       right  = panel->width() - c_margin;
		if (keys)
		{
			const QSize size = keys->sizeHint();
			keys->setGeometry(right - size.width(), c_margin + (height - size.height()) / 2, size.width(), size.height());
			right = keys->x() - 8;
			keys->raise();
		}
		const int width = qMax(0, right - c_margin - 2);
		title->setText(title->fontMetrics().elidedText(title->property("fullText").toString(), Qt::ElideRight, width));
		title->setGeometry(c_margin + 2, c_margin, width, height);
	}

	//! The list of keys, shown under the "Keys" button
	void ShowKeys(QDialog* panel, QWidget* anchor)
	{
		const QList<ccShellTools::Key> keys = ccShellTools::KeysOf(panel);
		if (keys.isEmpty())
		{
			return;
		}
		QFrame* popup = new QFrame(panel, Qt::Popup | Qt::FramelessWindowHint);
		popup->setAttribute(Qt::WA_DeleteOnClose);
		popup->setAttribute(Qt::WA_TranslucentBackground);
		popup->setObjectName("shellToolKeysPopup");
		popup->installEventFilter(ccShellTools::Notifier()); // (paints the card: the window is see-through)
		QGridLayout* grid = new QGridLayout(popup);
		grid->setContentsMargins(14, 12, 14, 12);
		grid->setHorizontalSpacing(12);
		grid->setVerticalSpacing(6);
		grid->setColumnStretch(1, 1);
		QLabel* heading = new QLabel(QCoreApplication::translate("ccShellTools", "Keys while the pointer is over the 3D view"), popup);
		heading->setObjectName("shellToolKeysHeading");
		grid->addWidget(heading, 0, 0, 1, 2);
		int row = 1;
		for (const ccShellTools::Key& key : keys)
		{
			QLabel* cap = new QLabel(key.keys, popup);
			cap->setObjectName("shellKeyCap");
			cap->setAlignment(Qt::AlignCenter);
			grid->addWidget(cap, row, 0, Qt::AlignLeft);
			grid->addWidget(new QLabel(key.what, popup), row, 1);
			++row;
		}
		popup->adjustSize();
		// below the panel, their right edges in line (the tool's own buttons stay in sight)
		Q_UNUSED(anchor);
		popup->move(panel->mapToGlobal(QPoint(panel->width() - popup->width(), panel->height() + 6)));
		popup->show();
	}
} // namespace

bool ccShellToolsNotifier::eventFilter(QObject* watched, QEvent* event)
{
	switch (event->type())
	{
	case QEvent::Paint:
		// the card: the window is see-through (round corners), so its ground is painted here
		if (QWidget* panel = qobject_cast<QWidget*>(watched))
		{
			QPainter painter(panel);
			painter.setRenderHint(QPainter::Antialiasing);
			painter.setPen(QPen(panel->palette().color(QPalette::Mid), 1));
			painter.setBrush(panel->palette().color(QPalette::Window));
			painter.drawRoundedRect(QRectF(panel->rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
		}
		break;
	case QEvent::Resize:
		if (QDialog* panel = qobject_cast<QDialog*>(watched))
		{
			PlaceHeader(panel);
		}
		Q_FALLTHROUGH();
	case QEvent::Show:
	case QEvent::Hide:
	case QEvent::Move:
		// (later: the panel is not placed yet when it is shown)
		QTimer::singleShot(0, this, &ccShellToolsNotifier::panelsChanged);
		break;
	default:
		break;
	}
	return QObject::eventFilter(watched, event);
}

ccShellToolsNotifier* ccShellTools::Notifier()
{
	static ccShellToolsNotifier* s_notifier = new ccShellToolsNotifier(qApp);
	return s_notifier;
}

QString ccShellTools::TitleOf(const QDialog* panel)
{
	if (const Entry* entry = EntryOf(panel))
	{
		return entry->title;
	}
	return panel ? panel->windowTitle() : QString();
}

QList<ccShellTools::Key> ccShellTools::KeysOf(const QDialog* panel)
{
	const Entry* entry = EntryOf(panel);
	return entry ? entry->keys : QList<Key>();
}

QList<QWidget*> ccShellTools::VisiblePanels()
{
	QList<QWidget*> visible;
	for (const QPointer<QDialog>& panel : Panels())
	{
		if (panel && panel->isVisible())
		{
			visible.push_back(panel);
		}
	}
	return visible;
}

QDialog* ccShellTools::ActivePanel()
{
	QDialog* fallback = nullptr;
	for (const QPointer<QDialog>& panel : Panels())
	{
		if (panel && panel->isVisible())
		{
			if (!KeysOf(panel).isEmpty())
			{
				return panel;
			}
			if (!fallback)
			{
				fallback = panel;
			}
		}
	}
	return fallback;
}

void ccShellTools::Dress(QDialog* panel)
{
	if (!panel || !ccShell::Enabled() || panel->property(c_tool).toBool())
	{
		return;
	}
	panel->setProperty(c_tool, true);
	Panels().push_back(panel);

	// a card with round corners: the window itself must be see-through around them
	panel->setAttribute(Qt::WA_TranslucentBackground);
	panel->setAttribute(Qt::WA_StyledBackground);

	// heading: the tool's name; "Keys" lists the single keys the tool takes
	const QString name = TitleOf(panel);
	if (!name.isEmpty())
	{
		QLabel* title = new QLabel(panel);
		title->setObjectName(QLatin1String(c_title));
		title->setProperty("fullText", name);
		title->setText(name);
		title->show(); // (the panel may be on screen already)

		if (!KeysOf(panel).isEmpty())
		{
			QToolButton* keys = new QToolButton(panel);
			keys->setObjectName(QLatin1String(c_keys));
			keys->setText(QCoreApplication::translate("ccShellTools", "Keys"));
			keys->setToolTip(QCoreApplication::translate("ccShellTools", "The keys this tool takes"));
			keys->setCursor(Qt::PointingHandCursor);
			keys->setFocusPolicy(Qt::TabFocus);
			keys->show();
			QObject::connect(keys, &QToolButton::clicked, panel, [panel, keys]()
			                 { ShowKeys(panel, keys); });
		}
	}

	// room for the heading above the tool's own content, and even margins around it
	if (QLayout* layout = panel->layout())
	{
		const QMargins own    = layout->contentsMargins();
		const int      header = HeaderHeight(panel);
		layout->setContentsMargins(qMax(own.left(), c_margin), c_margin + header + (header ? c_headerGap : 0), qMax(own.right(), c_margin), qMax(own.bottom(), c_margin));
	}

	panel->installEventFilter(Notifier());
	// (the style sheet rules that select on the property are applied to the panel and what is in it)
	panel->setStyleSheet(QStringLiteral("/* shell tool */"));
	PlaceHeader(panel);
}
