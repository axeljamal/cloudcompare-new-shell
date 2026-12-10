#include "ccShellBin.h"

#include "ccShell.h"
#include "db_tree/ccDBRoot.h"
#include "mainwindow.h"

#include <ccGLWindowInterface.h>
#include <ccHObject.h>
#include <ccLog.h>

#include <QAction>
#include <QMainWindow>
#include <QMenu>
#include <QStatusBar>
#include <QToolButton>

namespace
{
	//! Deletions the bin keeps (the items stay in memory)
	constexpr int c_keep = 12;

	ccShellBin* s_bin = nullptr;
} // namespace

ccShellBin::ccShellBin(QObject* parent)
    : QObject(parent)
{
}

ccShellBin::~ccShellBin()
{
	// (quitting: no message, no redraw)
	for (const Item& item : m_items)
	{
		delete item.object;
	}
	m_items.clear();
	if (s_bin == this)
	{
		s_bin = nullptr;
	}
}

void ccShellBin::Install(QMainWindow* window)
{
	MainWindow* mainWindow = MainWindow::TheInstance();
	if (!window || !mainWindow || !mainWindow->db() || !ccShell::Enabled() || s_bin)
	{
		return;
	}
	// (a child of the Scene list's model: it goes when the list goes)
	s_bin = new ccShellBin(mainWindow->db());

	QAction* putBack = new QAction(tr("Put back the last deleted item"), s_bin);
	putBack->setObjectName("actionShellBinPutBack");
	putBack->setShortcut(QKeySequence::Undo);
	putBack->setStatusTip(tr("Delete moves items to the bin: this puts the last one back in the Scene list"));
	connect(putBack, &QAction::triggered, s_bin, &ccShellBin::putBackLast);

	QAction* empty = new QAction(tr("Empty the bin"), s_bin);
	empty->setObjectName("actionShellBinEmpty");
	empty->setStatusTip(tr("Deletes the items in the bin for good, and frees their memory"));
	connect(empty, &QAction::triggered, s_bin, &ccShellBin::empty);

	if (QMenu* edit = window->findChild<QMenu*>("menuEdit"))
	{
		QAction* classicDelete = window->findChild<QAction*>("actionDelete");
		QAction* before        = nullptr;
		if (classicDelete)
		{
			// right after the classic Delete command
			const QList<QAction*> actions = edit->actions();
			const int             at      = static_cast<int>(actions.indexOf(classicDelete));
			if (at >= 0 && at + 1 < actions.size())
			{
				before = actions[at + 1];
			}
		}
		edit->insertAction(before, putBack);
		edit->insertAction(before, empty);
	}
	else
	{
		window->addAction(putBack);
		window->addAction(empty);
	}

	// status strip: a button that shows only while the bin holds something
	QToolButton* button = new QToolButton(window->statusBar());
	button->setObjectName("shellStatusBin");
	button->setPopupMode(QToolButton::InstantPopup);
	button->setAutoRaise(true);
	QMenu* menu = new QMenu(button);
	button->setMenu(menu);
	window->statusBar()->insertPermanentWidget(0, button);

	const auto refresh = [button, menu, putBack, empty]()
	{
		const int count = s_bin ? s_bin->count() : 0;
		putBack->setEnabled(count > 0);
		empty->setEnabled(count > 0);
		button->setVisible(count > 0);
		button->setText(tr("Bin: %1").arg(count));
		button->setToolTip(tr("Deleted items wait here (they still use memory). The bin keeps the last %1 deletions.").arg(c_keep));

		menu->clear();
		if (!s_bin)
		{
			return;
		}
		// the latest deletion first
		for (int row = count - 1; row >= 0; --row)
		{
			ccHObject* object = s_bin->m_items[row].object;
			QAction*   item   = menu->addAction(tr("Put back \"%1\"").arg(object->getName()));
			connect(item, &QAction::triggered, s_bin, [object]()
			        {
				        // (by object: rows move as the bin changes)
				        for (int at = 0; s_bin && at < s_bin->count(); ++at)
				        {
					        if (s_bin->m_items[at].object == object)
					        {
						        s_bin->putBack(at);
						        break;
					        }
				        } });
		}
		menu->addSeparator();
		menu->addAction(empty);
	};
	connect(s_bin, &ccShellBin::changed, button, refresh);
	refresh();
}

bool ccShellBin::Take(ccHObject* object)
{
	MainWindow* mainWindow = MainWindow::TheInstance();
	if (!s_bin || !mainWindow || !object || !object->getParent() || !ccShell::Enabled())
	{
		return false;
	}

	Item item;
	item.object   = object;
	item.parentId = static_cast<int>(object->getParent()->getUniqueID());

	// no 3D view keeps drawing it (and its graphics memory is released while the views are still there)
	std::vector<ccGLWindowInterface*> views;
	MainWindow::GetGLWindows(views);
	for (ccGLWindowInterface* view : views)
	{
		object->removeFromDisplay_recursive(view);
	}

	// the classic way to take an item out of the Scene list without deleting it
	const ccMainAppInterface::ccHObjectContext context = mainWindow->removeObjectTemporarilyFromDBTree(object);
	item.parent                                        = context.parent;
	item.childFlags                                    = context.childFlags;
	item.parentFlags                                   = context.parentFlags;
	s_bin->m_items.append(item);

	// the oldest deletions go for good
	while (s_bin->m_items.size() > c_keep)
	{
		s_bin->destroy(s_bin->m_items.takeFirst());
	}

	ccLog::Print(tr("\"%1\" is in the bin: Edit > Put back the last deleted item (%2) brings it back").arg(object->getName(), QKeySequence(QKeySequence::Undo).toString(QKeySequence::NativeText)));
	Q_EMIT s_bin->changed();
	return true;
}

void ccShellBin::putBackLast()
{
	if (!m_items.isEmpty())
	{
		putBack(static_cast<int>(m_items.size()) - 1);
	}
}

void ccShellBin::putBack(int row)
{
	MainWindow* mainWindow = MainWindow::TheInstance();
	if (row < 0 || row >= m_items.size() || !mainWindow || !mainWindow->db())
	{
		return;
	}
	const Item item = m_items.takeAt(row);

	item.object->setDisplay_recursive(MainWindow::GetActiveGLWindow());

	// back under its parent if that is still in the Scene list, else at the top level
	ccHObject* parent = mainWindow->db()->find(item.parentId);
	if (parent && parent == item.parent)
	{
		ccMainAppInterface::ccHObjectContext context;
		context.parent      = item.parent;
		context.childFlags  = item.childFlags;
		context.parentFlags = item.parentFlags;
		mainWindow->putObjectBackIntoDBTree(item.object, context);
	}
	else
	{
		mainWindow->addToDB(item.object);
	}
	item.object->prepareDisplayForRefresh_recursive();
	MainWindow::RefreshAllGLWindow(false);

	ccLog::Print(tr("\"%1\" is back in the Scene list").arg(item.object->getName()));
	Q_EMIT changed();
}

void ccShellBin::empty()
{
	if (m_items.isEmpty())
	{
		return;
	}
	const int count = static_cast<int>(m_items.size());
	while (!m_items.isEmpty())
	{
		destroy(m_items.takeLast());
	}
	ccLog::Print(tr("Bin emptied (%1 deleted for good)").arg(count));
	Q_EMIT changed();
}

void ccShellBin::destroy(const Item& item)
{
	delete item.object;
}
