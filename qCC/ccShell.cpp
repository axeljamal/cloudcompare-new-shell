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

#include "ccShell.h"

// System
#include <cstdlib>

// Local
#include "ccShellDialogs.h"
#include "ccShellIcons.h"
#include "mainwindow.h"
#include "ccShellBin.h"
#include "ccShellColour.h"
#include "ccShellDock.h"
#include "ccShellReasons.h"
#include "ccShellStatus.h"
#include "ccShellTools.h"

// qCC_glWindow
#include <ccGuiParameters.h>

// CCAppCommon / qCC_db
#include <ccLog.h>
#include <ccPersistentSettings.h>

// Qt
#include <QAction>
#include <ccProgressDialog.h>

#include <QActionGroup>
#include <QApplication>
#include <QButtonGroup>
#include <QCursor>
#include <QDockWidget>
#include <QFile>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPalette>
#include <QPushButton>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlError>
#include <QQuickImageProvider>
#include <QQuickWidget>
#include <QQuickWindow>
#include <QSet>
#include <QSettings>
#include <QStackedWidget>
#include <QStyleFactory>
#include <QStyleHints>
#include <QSvgRenderer>
#include <QTabWidget>
#include <QTimer>
#include <QAbstractItemView>
#include <QHelpEvent>
#include <QHeaderView>
#include <QTreeView>
#include <QComboBox>
#include <QDialog>
#include <QKeyEvent>
#include <QScrollBar>
#include <QToolBar>
#include <QWidgetAction>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>

namespace
{
	const char* c_settingsGroup = "Shell";

	//! One colour set per theme (light first, dark second)
	struct Token
	{
		const char* name;
		const char* light;
		const char* dark;
	};

	const Token c_tokens[] = {
	    {"canvas", "#F0EEE6", "#1A1918"},
	    {"panel", "#FAF9F5", "#262624"},
	    {"field", "#F0EEE6", "#1F1E1D"},
	    {"text", "#141413", "#FAF9F5"},
	    {"muted", "#5E5D59", "#B4B2A8"},
	    {"line", "#E3E0D5", "#3D3C38"},
	    {"sel", "#F3E3DB", "#4A3229"},
	    {"accent", "#B5532F", "#B5532F"},
	    // accessibility (WCAG 2.2): the outline of a control and the focus ring need 3:1 against
	    // what is around them (1.4.11, 2.4.13), link text needs 4.5:1 (1.4.3)
	    {"edge", "#86847C", "#7F7D75"},
	    {"focus", "#B5532F", "#E58C66"},
	    {"link", "#B5532F", "#EE9A78"},
	};

	class ShellIconProvider : public QQuickImageProvider
	{
	  public:
		ShellIconProvider()
		    : QQuickImageProvider(QQuickImageProvider::Image)
		{
		}

		// id = "<icon name>/<RRGGBB>"
		QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override
		{
			const QStringList parts = id.split('/');
			const int         side  = requestedSize.width() > 0 ? requestedSize.width() : 48;
			const QByteArray  svg   = ccShellIcons::Svg(parts.value(0), QColor(QLatin1Char('#') + parts.value(1, QStringLiteral("808080"))));

			QImage image(side, side, QImage::Format_ARGB32_Premultiplied);
			image.fill(Qt::transparent);
			QSvgRenderer renderer(svg);
			QPainter     painter(&image);
			painter.setRenderHint(QPainter::Antialiasing);
			renderer.render(&painter);
			painter.end();

			if (size)
			{
				*size = image.size();
			}
			return image;
		}
	};

	//! Keeps the value column of Properties as wide as the room left by the name column
	/** The header's own stretch modes do not hold here: the columns are reset to their
	    default widths each time the list is refilled (see ccDBRoot::showPropertiesView). **/
	class ValueColumnFitter : public QObject
	{
	  public:
		explicit ValueColumnFitter(QTreeView* view)
		    : QObject(view)
		    , m_view(view)
		{
		}

		static void Fit(QTreeView* view)
		{
			QHeaderView* header = view->header();
			if (header->count() > 1)
			{
				header->setStretchLastSection(false);
				header->setSectionResizeMode(1, QHeaderView::Fixed);
				header->resizeSection(1, std::max(60, view->viewport()->width() - header->sectionSize(0)));
			}
		}

	  protected:
		bool eventFilter(QObject* watched, QEvent* event) override
		{
			if (event->type() == QEvent::Resize)
			{
				Fit(m_view);
			}
			return QObject::eventFilter(watched, event);
		}

	  private:
		QTreeView* m_view;
	};

	//! Shows the whole text of a cell that is cut off (Properties, scene list)
	class FullTextTip : public QObject
	{
	  public:
		explicit FullTextTip(QAbstractItemView* view)
		    : QObject(view)
		    , m_view(view)
		{
			view->viewport()->installEventFilter(this);
		}

	  protected:
		bool eventFilter(QObject* watched, QEvent* event) override
		{
			if (event->type() == QEvent::ToolTip)
			{
				const QHelpEvent* help  = static_cast<QHelpEvent*>(event);
				const QModelIndex index = m_view->indexAt(help->pos());
				const QString     text  = index.data().toString();
				if (!text.isEmpty() && index.data(Qt::ToolTipRole).toString().isEmpty())
				{
					int widest = 0;
					for (const QString& line : text.split('\n'))
					{
						widest = std::max(widest, m_view->fontMetrics().horizontalAdvance(line));
					}
					if (widest + 8 > m_view->visualRect(index).width())
					{
						QToolTip::showText(help->globalPos(), text, m_view);
						return true;
					}
				}
			}
			return QObject::eventFilter(watched, event);
		}

	  private:
		QAbstractItemView* m_view;
	};

	//! Menu text -> plain title ("&Open..." -> "Open")
	QString CleanTitle(QString text)
	{
		text = text.section('\t', 0, 0);
		text.replace(QStringLiteral("&&"), QStringLiteral("\x01"));
		text.remove('&');
		text.replace(QStringLiteral("\x01"), QStringLiteral("&"));
		while (text.endsWith('.') || text.endsWith(QChar(0x2026)))
		{
			text.chop(1);
		}
		return text.trimmed();
	}

	bool ClassicRequested()
	{
		if (qEnvironmentVariableIsSet("CC_CLASSIC_UI"))
		{
			return true;
		}
		QSettings settings;
		settings.beginGroup(c_settingsGroup);
		return settings.value("classic", false).toBool();
	}

	void AddClassicToggle(QMainWindow* window)
	{
		QMenu* menu = window->findChild<QMenu*>("menuDisplay");
		if (!menu)
		{
			return;
		}

		QAction* toggle = new QAction(QObject::tr("Classic interface (after restart)"), window);
		toggle->setObjectName("actionShellClassicInterface");
		toggle->setCheckable(true);
		{
			QSettings settings;
			settings.beginGroup(c_settingsGroup);
			toggle->setChecked(settings.value("classic", false).toBool());
		}
		QObject::connect(toggle, &QAction::toggled, window, [window](bool classic)
		                 {
			                 QSettings settings;
			                 settings.beginGroup(c_settingsGroup);
			                 settings.setValue("classic", classic);
			                 QMessageBox::information(window,
			                                          QObject::tr("Interface"),
			                                          classic ? QObject::tr("The classic interface will be used the next time CloudCompare starts.")
			                                                  : QObject::tr("The new interface will be used the next time CloudCompare starts.")); });

		menu->addSeparator();
		menu->addAction(toggle);
	}
} // namespace

// ---------------------------------------------------------------------------
// ccShellAction
// ---------------------------------------------------------------------------

ccShellAction::ccShellAction(QAction* action, QObject* parent)
    : QObject(parent)
    , m_action(action)
{
	if (action)
	{
		connect(action, &QAction::changed, this, &ccShellAction::changed);
		connect(action, &QAction::toggled, this, &ccShellAction::changed);
	}
}

QString ccShellAction::text() const
{
	if (!m_action)
	{
		return {};
	}
	const QString tip = m_action->toolTip();
	return CleanTitle(tip.isEmpty() ? m_action->text() : tip);
}

QString ccShellAction::shortcut() const
{
	return m_action ? m_action->shortcut().toString(QKeySequence::NativeText) : QString();
}

bool ccShellAction::enabled() const
{
	return m_action && m_action->isEnabled();
}

bool ccShellAction::checked() const
{
	return m_action && m_action->isCheckable() && m_action->isChecked();
}

void ccShellAction::trigger()
{
	if (m_action && m_action->isEnabled())
	{
		// leave the QML event handler before a (possibly modal) tool starts
		QTimer::singleShot(0, m_action, &QAction::trigger);
	}
}

// ---------------------------------------------------------------------------
// ccShellCommandModel
// ---------------------------------------------------------------------------

ccShellCommandModel::ccShellCommandModel(QMainWindow* window, QObject* parent)
    : QAbstractListModel(parent)
    , m_window(window)
{
}

int ccShellCommandModel::rowCount(const QModelIndex& parent) const
{
	return parent.isValid() ? 0 : static_cast<int>(m_visible.size());
}

QVariant ccShellCommandModel::data(const QModelIndex& index, int role) const
{
	if (!index.isValid() || index.row() < 0 || index.row() >= m_visible.size())
	{
		return {};
	}

	const Entry& entry = m_all[m_visible[index.row()]];
	switch (role)
	{
	case TitleRole:
		return entry.title;
	case PathRole:
		return entry.path;
	case ShortcutRole:
		return entry.action ? entry.action->shortcut().toString(QKeySequence::NativeText) : QString();
	case EnabledRole:
		return entry.action && entry.action->isEnabled();
	case CheckedRole:
		return entry.action && entry.action->isCheckable() && entry.action->isChecked();
	case GroupRole:
		return entry.group;
	case ReasonRole:
		return ccShellReasons::Why(entry.action);
	default:
		return {};
	}
}

QHash<int, QByteArray> ccShellCommandModel::roleNames() const
{
	return {{TitleRole, "title"}, {PathRole, "path"}, {ShortcutRole, "shortcut"}, {EnabledRole, "usable"}, {CheckedRole, "ticked"}, {GroupRole, "group"}, {ReasonRole, "reason"}};
}

void ccShellCommandModel::setQuery(const QString& query)
{
	if (query == m_query)
	{
		return;
	}
	m_query = query;
	beginResetModel();
	applyFilter();
	endResetModel();
	Q_EMIT queryChanged();
	Q_EMIT countChanged();
}

void ccShellCommandModel::refresh()
{
	beginResetModel();

	m_all.clear();
	QSet<QAction*> seen;

	// (named in ccPluginUIManager)
	QMenu* pluginMenu = m_window->findChild<QMenu*>("menuPlugins");

	// depth-first walk of the menu bar: this picks up plugin menus as well
	struct Walker
	{
		QVector<Entry>& out;
		QSet<QAction*>& seen;
		QString         group;
		bool            skipRecentFiles = false;

		void walk(QMenu* menu, const QString& path)
		{
			if (skipRecentFiles && menu->objectName() == QLatin1String("menuRecentFiles"))
			{
				return;
			}
			for (QAction* action : menu->actions())
			{
				if (action->isSeparator() || !action->isVisible())
				{
					continue;
				}
				const QString title = CleanTitle(action->text());
				if (QMenu* subMenu = action->menu())
				{
					walk(subMenu, path.isEmpty() ? title : path + QStringLiteral(" › ") + title);
					continue;
				}
				if (title.isEmpty() || seen.contains(action) || action->objectName() == QLatin1String("actionShellSearch"))
				{
					continue;
				}
				seen.insert(action);
				out.push_back({action, title, path, skipRecentFiles ? path : group}); // (Tools tab: one heading per sub-menu)
			}
		}
	};

	Walker walker{m_all, seen, QString(), m_scope == ToolsOnly};
	for (QAction* top : m_window->menuBar()->actions())
	{
		QMenu* menu = top->menu();
		if (!menu)
		{
			continue;
		}
		const bool isPluginMenu = (menu == pluginMenu);
		if ((m_scope == ToolsOnly && isPluginMenu) || (m_scope == PluginsOnly && !isPluginMenu))
		{
			continue;
		}
		if (m_scope == PluginsOnly)
		{
			// one group per plugin sub-menu (loose entries go under "Plugins")
			for (QAction* action : menu->actions())
			{
				if (QMenu* subMenu = action->menu())
				{
					walker.group = CleanTitle(action->text());
					walker.walk(subMenu, CleanTitle(top->text()) + QStringLiteral(" \u203A ") + walker.group);
				}
			}
			walker.group = CleanTitle(top->text());
			QMenu loose;
			for (QAction* action : menu->actions())
			{
				if (!action->menu())
				{
					loose.addAction(action);
				}
			}
			walker.walk(&loose, walker.group);
			continue;
		}
		walker.group = CleanTitle(top->text());
		walker.walk(menu, walker.group);
	}

	// commands that only exist as buttons of the classic toolbars (views, pivot, zoom...):
	// the toolbars are hidden in the shell, so they must be found here
	if (m_scope != PluginsOnly)
	{
		for (QToolBar* toolbar : m_window->findChildren<QToolBar*>())
		{
			const QString heading = CleanTitle(toolbar->windowTitle());
			walker.group          = heading;
			QMenu loose;
			for (QAction* action : toolbar->actions())
			{
				if (qobject_cast<QWidgetAction*>(action) || seen.contains(action))
				{
					continue;
				}
				if (!action->menu() && CleanTitle(action->text()).startsWith(QLatin1String("action")))
				{
					// (a few buttons have no proper text: use their tooltip)
					const QString tip = action->toolTip().section('\n', 0, 0).section(QLatin1String(" ("), 0, 0);
					if (!tip.isEmpty() && !tip.startsWith(QLatin1String("action")))
					{
						seen.insert(action);
						m_all.push_back({action, tip, heading, heading});
						continue;
					}
				}
				loose.addAction(action);
			}
			walker.walk(&loose, heading);
			for (QToolButton* button : toolbar->findChildren<QToolButton*>())
			{
				if (button->menu())
				{
					walker.walk(button->menu(), heading);
				}
			}
		}
	}

	applyFilter();
	endResetModel();
	Q_EMIT countChanged();
}

void ccShellCommandModel::applyFilter()
{
	m_visible.clear();

	const QString     query  = m_query.trimmed().toLower();
	const QStringList tokens = query.split(' ', Qt::SkipEmptyParts);

	QVector<QPair<int, int>> ranked; // (rank, index)
	for (int i = 0; i < m_all.size(); ++i)
	{
		const Entry&  entry    = m_all[i];
		const QString title    = entry.title.toLower();
		const QString haystack = title + ' ' + entry.path.toLower();

		bool match = true;
		for (const QString& token : tokens)
		{
			if (!haystack.contains(token))
			{
				match = false;
				break;
			}
		}
		if (!match)
		{
			continue;
		}

		int rank = 2;
		if (query.isEmpty() || title.startsWith(query))
		{
			rank = 0;
		}
		else if (title.contains(query))
		{
			rank = 1;
		}
		ranked.push_back({rank, i});
	}

	std::stable_sort(ranked.begin(), ranked.end(), [](const QPair<int, int>& a, const QPair<int, int>& b)
	                 { return a.first < b.first; });

	m_visible.reserve(ranked.size());
	for (const auto& item : ranked)
	{
		m_visible.push_back(item.second);
	}
}

void ccShellCommandModel::run(int row)
{
	QAction* classic = actionAt(row);
	if (classic && classic->isEnabled())
	{
		QTimer::singleShot(0, classic, &QAction::trigger);
	}
}

void ccShellCommandModel::setLive(bool live)
{
	if (live && !m_liveTimer)
	{
		m_liveTimer = new QTimer(this);
		m_liveTimer->setInterval(600);
		connect(m_liveTimer, &QTimer::timeout, this, [this]()
		        {
			        if (!m_visible.isEmpty())
			        {
				        Q_EMIT dataChanged(index(0), index(static_cast<int>(m_visible.size()) - 1), {EnabledRole, CheckedRole, ReasonRole});
			        } });
	}
	if (m_liveTimer)
	{
		live ? m_liveTimer->start() : m_liveTimer->stop();
	}
}

QAction* ccShellCommandModel::actionAt(int row) const
{
	if (row < 0 || row >= m_visible.size())
	{
		return nullptr;
	}
	return m_all[m_visible[row]].action;
}

// ---------------------------------------------------------------------------
// ccShell
// ---------------------------------------------------------------------------

ccShell* ccShell::s_instance = nullptr;

bool ccShell::Enabled()
{
	static const bool s_enabled = !ClassicRequested();
	return s_enabled;
}

void ccShell::FitValueColumn(QTreeView* properties)
{
	if (properties && Enabled())
	{
		ValueColumnFitter::Fit(properties);
	}
}

QString ccShell::AttentionButtonStyle()
{
	return Enabled() ? QStringLiteral("color: #FFFFFF; background-color: #B5532F; border-color: #B5532F; font-weight: 600;")
	                 : QStringLiteral("color: white; background-color:red;");
}

QString ccShell::WindowStateKey()
{
	return Enabled() ? ccPS::MainWinState() + QStringLiteral("Shell") : ccPS::MainWinState();
}

void ccShell::Install(QMainWindow* window)
{
	if (!window || s_instance)
	{
		return;
	}

	AddClassicToggle(window);

	if (!Enabled())
	{
		return;
	}

	// the 3D views are QOpenGLWidgets: Qt Quick has to render with OpenGL as well
	QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

	ccShellIcons::Install();

	s_instance = new ccShell(window);
}

void ccShell::AfterShow()
{
	// (the picture aid also works in classic mode: shell-tests/dialog-shots.sh compares the two)
	RunShotAid(MainWindow::TheInstance());

	if (!s_instance)
	{
		return;
	}

	ccShell* shell = s_instance;
	QTimer::singleShot(0, shell, [shell]()
	                   {
		                   shell->hideClassicToolbars();
		                   shell->m_commands->refresh();
		                   // first start: give Properties room for its values (they were cut off at the default width)
		                   if (!QSettings().contains(WindowStateKey()))
		                   {
			                   if (QDockWidget* properties = shell->m_window->findChild<QDockWidget*>("DockableProperties"))
			                   {
				                   shell->m_window->resizeDocks({properties}, {380}, Qt::Horizontal);
			                   }
		                   }
		                   shell->layoutOverlays(); });

	// development aid: CC_SHELL_ICON_SHEET=<file.png> saves a sheet of every line icon, then quits
	const QString sheet = qEnvironmentVariable("CC_SHELL_ICON_SHEET");
	if (!sheet.isEmpty())
	{
		const QStringList names   = ccShellIcons::Names();
		const int         columns = 12;
		const int         cell    = 96;
		const int         rows    = (static_cast<int>(names.size()) + columns - 1) / columns;
		QImage            image(columns * cell, rows * cell, QImage::Format_ARGB32_Premultiplied);
		image.fill(QColor(shell->m_colors.value("panel").toString()));
		QPainter painter(&image);
		painter.setPen(QColor(shell->m_colors.value("muted").toString()));
		QFont font = painter.font();
		font.setPixelSize(9);
		painter.setFont(font);
		for (int i = 0; i < names.size(); ++i)
		{
			const QRect box((i % columns) * cell, (i / columns) * cell, cell, cell);
			ccShellIcons::Icon(names[i]).paint(&painter, box.adjusted(24, 10, -24, -38));
			ccShellIcons::Icon(names[i]).paint(&painter, QRect(box.x() + 6, box.y() + 6, 16, 16));
			painter.drawText(box.adjusted(2, 62, -2, -2), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWrapAnywhere, names[i]);
		}
		painter.end();
		image.save(sheet);
		std::_Exit(0);
	}

}

void ccShell::RunShotAid(QMainWindow* window)
{
	ccShell* shell = s_instance; // (null in classic mode)
	// development aid: CC_SHELL_SHOT=<file.png> saves a picture of the window, then quits
	const QString shot = qEnvironmentVariable("CC_SHELL_SHOT");
	if (!shot.isEmpty())
	{
		const int delay = qEnvironmentVariableIntValue("CC_SHELL_SHOT_DELAY");
		// (CC_SHELL_SHOT_SIZE=<width>x<height>: the size of the main window, to test narrow layouts)
		const QStringList wanted = qEnvironmentVariable("CC_SHELL_SHOT_SIZE").split('x');
		if (wanted.size() == 2 && wanted[0].toInt() > 0 && wanted[1].toInt() > 0)
		{
			window->showNormal();
			window->resize(wanted[0].toInt(), wanted[1].toInt());
		}
		const int tab = qEnvironmentVariableIntValue("CC_SHELL_SHOT_TAB");
		if (tab > 0 && shell)
		{
			QTimer::singleShot(1200, window, [window, tab]()
			                   {
				                   const QList<QPushButton*> segments = window->findChildren<QPushButton*>("shellSegment");
				                   if (tab < segments.size())
				                   {
					                   segments[tab]->click();
				                   } });
		}
		// (test: CC_SHELL_SHOT_CLICK=<text>,<text> clicks the shell's own buttons with these texts, in order, after the selection)
		if (shell && qEnvironmentVariableIsSet("CC_SHELL_SHOT_CLICK"))
		{
			QTimer::singleShot(2500, window, [window]()
			                   {
				                   for (const QString& text : qEnvironmentVariable("CC_SHELL_SHOT_CLICK").split(','))
				                   {
					                   for (QToolButton* button : window->findChildren<QToolButton*>())
					                   {
						                   if (button->text() == text && button->objectName().startsWith("shell"))
						                   {
							                   fprintf(stderr, "CLICK %s enabled=%d\n", qPrintable(text), button->isEnabled() ? 1 : 0);
							                   button->click();
							                   QCoreApplication::processEvents();
							                   break;
						                   }
					                   }
				                   } });
		}
		// (test: CC_SHELL_JOB_TEST shows a progress window for two seconds, as a slow command would)
		if (shell && qEnvironmentVariableIsSet("CC_SHELL_JOB_TEST"))
		{
			QTimer::singleShot(2500, window, [window]()
			                   {
				                   ccProgressDialog* job = new ccProgressDialog(true, window);
				                   job->setMethodTitle(QStringLiteral("Test job"));
				                   job->setInfo(QStringLiteral("Counting to one hundred"));
				                   job->start();
				                   for (int step = 1; step <= 20; ++step)
				                   {
					                   QTimer::singleShot(step * 200, job, [job, step]()
					                                      {
						                                      job->update(step * 5.0f);
						                                      if (step == 20)
						                                      {
							                                      job->stop();
							                                      job->deleteLater();
						                                      } });
				                   } });
		}
		// (test: CC_SHELL_BIN_TEST deletes and puts back the first loaded entity, and prints what the Scene list and the bin hold)
		if (shell && qEnvironmentVariableIsSet("CC_SHELL_BIN_TEST"))
		{
			QTimer::singleShot(2500, window, [window]()
			                   {
				                   QTreeView* tree = MainWindow::TheInstance()->findChild<QTreeView*>("dbTreeView");
				                   QAction*   del  = window->findChild<QAction*>("actionDelete");
				                   QAction*   back = window->findChild<QAction*>("actionShellBinPutBack");
				                   QToolButton* bin = window->findChild<QToolButton*>("shellStatusBin");
				                   if (!tree || !del || !back || !bin)
				                   {
					                   fprintf(stderr, "BINTEST: parts missing\n");
					                   return;
				                   }
				                   const auto report = [tree, bin, back](const char* step)
				                   {
					                   const QModelIndex first = tree->model()->index(0, 0);
					                   fprintf(stderr, "BINTEST %s: top=%d under-first=%d first='%s' bin-shown=%d bin='%s' put-back-enabled=%d\n", step, tree->model()->rowCount(), first.isValid() ? tree->model()->rowCount(first) : -1, qPrintable(first.data().toString()), bin->isVisibleTo(bin->window()) ? 1 : 0, qPrintable(bin->text()), back->isEnabled() ? 1 : 0);
				                   };
				                   const auto remove = [tree, del](bool child)
				                   {
					                   const QModelIndex file = tree->model()->index(0, 0);
					                   tree->selectionModel()->select(child ? tree->model()->index(0, 0, file) : file, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
					                   QCoreApplication::processEvents();
					                   // (the classic "Are you sure?" question: answer Yes)
					                   QTimer::singleShot(300, qApp, []()
					                                      {
						                                      if (QMessageBox* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
						                                      {
							                                      box->button(QMessageBox::Yes)->click();
						                                      } });
					                   del->trigger();
					                   QCoreApplication::processEvents();
				                   };
				                   report("start");
				                   remove(true);
				                   report("cloud deleted");
				                   back->trigger();
				                   report("cloud put back");
				                   remove(true);
				                   remove(false);
				                   report("cloud then its file deleted");
				                   if (bin->menu() && bin->menu()->actions().size() > 1)
				                   {
					                   bin->menu()->actions()[1]->trigger(); // (the older deletion: the cloud, whose parent is in the bin)
				                   }
				                   report("cloud put back without its file");
				                   back->trigger();
				                   report("file put back");
				                   remove(false);
				                   report("deleted again, left in the bin"); });
		}
		// (CC_SHELL_SHOT_SELECT selects the first loaded entity, CC_SHELL_SHOT_ACTION then runs a command by name)
		if (qEnvironmentVariableIsSet("CC_SHELL_SHOT_SELECT"))
		{
			QTimer::singleShot(1500, window, []()
			                   {
				                   // (CC_SHELL_SHOT_SELECT=2: the first entity of the first two files, for two-cloud tools)
				                   QTreeView* tree = MainWindow::TheInstance()->findChild<QTreeView*>("dbTreeView");
				                   const int  count = std::max(1, qEnvironmentVariableIntValue("CC_SHELL_SHOT_SELECT"));
				                   for (int i = 0; tree && i < std::min(count, tree->model()->rowCount()); ++i)
				                   {
					                   const QModelIndex file = tree->model()->index(i, 0);
					                   const QModelIndex item = tree->model()->rowCount(file) ? tree->model()->index(0, 0, file) : file;
					                   tree->selectionModel()->select(item, (i == 0 ? QItemSelectionModel::ClearAndSelect : QItemSelectionModel::Select) | QItemSelectionModel::Rows);
				                   } });
			const QString actionName = qEnvironmentVariable("CC_SHELL_SHOT_ACTION");
			if (!actionName.isEmpty())
			{
				QTimer::singleShot(2500, window, [window, actionName]()
				                   {
					                   if (QAction* classic = window->findChild<QAction*>(actionName))
					                   {
						                   classic->trigger();
						                   return;
					                   }
					                   // (plugin commands have no object name: look for the text of a menu entry)
					                   const QList<QMenu*> menus = window->findChildren<QMenu*>();
					                   for (QMenu* menu : menus)
					                   {
						                   const QList<QAction*> actions = menu->actions();
						                   for (QAction* action : actions)
						                   {
							                   if (action->text() == actionName && !action->menu())
							                   {
								                   action->trigger();
								                   return;
							                   }
						                   }
					                   } });
				// (CC_SHELL_SHOT_ACCEPT: accept the first dialog, e.g. "choose role", to reach the one behind it)
				if (qEnvironmentVariableIsSet("CC_SHELL_SHOT_ACCEPT"))
				{
					QTimer::singleShot(3500, window, []()
					                   {
						                   if (QDialog* first = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
						                   {
							                   first->accept();
						                   } });
				}
			}
		}
		if (qEnvironmentVariableIsSet("CC_SHELL_SHOT_DIALOG_TAB"))
		{
			// (test: show page <n> of the front dialog's tabs, 1 s before the picture)
			QTimer::singleShot(qMax(500, (delay > 0 ? delay : 3500) - 1000), window, []()
			                   {
				                   QWidget* dialog = QApplication::activeModalWidget();
				                   if (!dialog)
				                   {
					                   // (a dialog that is not modal, e.g. Distance computation)
					                   for (QWidget* top : QApplication::topLevelWidgets())
					                   {
						                   if (qobject_cast<QDialog*>(top) && top->isVisible())
						                   {
							                   dialog = top;
						                   }
					                   }
				                   }
				                   if (QTabWidget* tabs = dialog ? dialog->findChild<QTabWidget*>() : nullptr)
				                   {
					                   tabs->setCurrentIndex(qEnvironmentVariableIntValue("CC_SHELL_SHOT_DIALOG_TAB"));
				                   } });
		}
		if (shell && qEnvironmentVariableIsSet("CC_SHELL_SHOT_FLIP"))
		{
			// (test: switch to the other theme while a dialog is open, 2 s before the picture)
			QTimer::singleShot(qMax(500, (delay > 0 ? delay : 3500) - 2000), shell, [shell]()
			                   {
				                   qputenv("CC_SHELL_THEME", shell->m_dark ? "light" : "dark");
				                   shell->applyTheme(); });
		}
		if (shell && qEnvironmentVariableIsSet("CC_SHELL_SHOT_KEYS"))
		{
			// (test: open the list of keys of the tool panel on screen, 1.5 s before the picture)
			QTimer::singleShot(qMax(500, (delay > 0 ? delay : 3500) - 500), window, []()
			                   {
				                   for (QWidget* top : QApplication::topLevelWidgets())
				                   {
					                   QToolButton* keys = top->isVisible() ? top->findChild<QToolButton*>("shellToolKeys") : nullptr;
					                   if (keys)
					                   {
						                   keys->click();
						                   break;
					                   }
				                   } });
		}
		if (shell && qEnvironmentVariableIsSet("CC_SHELL_SHOT_PALETTE"))
		{
			// (test: a value other than 1 is typed as the search words)
			QTimer::singleShot(1500, shell, [shell]()
			                   {
				                   shell->openPalette();
				                   const QString words = qEnvironmentVariable("CC_SHELL_SHOT_PALETTE");
				                   if (words != QLatin1String("1") && QApplication::focusObject())
				                   {
					                   for (const QChar c : words)
					                   {
						                   QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
						                   QApplication::sendEvent(QApplication::focusObject(), &press);
					                   }
				                   } });
		}
		QTimer::singleShot(delay > 0 ? delay : 3500, window, [window, shot]()
		                   {
			                   // (a dialog in front is what we want to look at)
			                   // (test: CC_SHELL_SHOT_FOCUS=<n> presses Tab n times in the front dialog, to show the focus ring)
			                   for (int i = 0; i < qEnvironmentVariableIntValue("CC_SHELL_SHOT_FOCUS"); ++i)
			                   {
				                   if (QWidget* dialog = QApplication::activeModalWidget())
				                   {
					                   dialog->activateWindow();
					                   QWidget*  target = QApplication::focusWidget() ? QApplication::focusWidget() : dialog;
					                   QKeyEvent press(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
					                   QApplication::sendEvent(target, &press);
				                   }
			                   }
			                   if (qEnvironmentVariableIsSet("CC_SHELL_SHOT_TIP"))
			                   {
				                   // (test: ask for the tooltip of the first cut-off name in Properties and print it)
				                   QTreeView* properties = MainWindow::TheInstance()->findChild<QTreeView*>("propertiesTreeView");
				                   for (int row = 0; properties && row < properties->model()->rowCount(); ++row)
				                   {
					                   const QModelIndex index = properties->model()->index(row, 0);
					                   const QRect       rect  = properties->visualRect(index);
					                   if (properties->fontMetrics().horizontalAdvance(index.data().toString()) + 8 > rect.width() && rect.isValid())
					                   {
						                   QHelpEvent help(QEvent::ToolTip, rect.center(), properties->viewport()->mapToGlobal(rect.center()));
						                   QApplication::sendEvent(properties->viewport(), &help);
						                   fprintf(stderr, "[shot] cell '%s' tooltip '%s'\n", qPrintable(index.data().toString()), qPrintable(QToolTip::text()));
						                   break;
					                   }
				                   }
			                   }
			                   QWidget* front = QApplication::activeModalWidget();
			                   for (QWidget* top : QApplication::topLevelWidgets())
			                   {
				                   // (some tools open a separate window that is not modal, e.g. cloud-to-cloud distance)
				                   if (!front && top->isVisible() && qobject_cast<QDialog*>(top))
				                   {
					                   front = top;
				                   }
			                   }
			                   // (an inactive window is drawn differently, e.g. no focus ring: wait until it is the active one,
			                   //  so that two pictures of the same dialog are the same, see shell-tests/dialog-shots.sh)
			                   QWidget* target = front ? front : window;
			                   QTimer*  poll   = new QTimer(window);
			                   int*     tries  = new int(0);
			                   QObject::connect(poll, &QTimer::timeout, window, [target, poll, tries, shot]()
			                                    {
				                                    const bool active = QGuiApplication::applicationState() == Qt::ApplicationActive && target->isActiveWindow();
				                                    if (!active && ++*tries < 60)
				                                    {
					                                    target->raise();
					                                    target->activateWindow();
					                                    return;
				                                    }
				                                    poll->stop();
				                                    // (a blinking caret or a selection would differ from one picture to the next;
				                                    //  the wait lets the native style finish its activation animations)
				                                    if (!qEnvironmentVariableIsSet("CC_SHELL_SHOT_FOCUS") && QApplication::focusWidget())
				                                    {
					                                    QApplication::focusWidget()->clearFocus();
				                                    }
				                                    QTimer::singleShot(1500, target, [target, shot]()
				                                                       {
					                                                       // (CC_SHELL_SHOT_WINDOW: the main window, with the tool panels drawn where they float)
					                                                       if (qEnvironmentVariableIsSet("CC_SHELL_SHOT_WINDOW"))
					                                                       {
					                                                       	QWidget* main  = MainWindow::TheInstance();
					                                                       	QPixmap  whole = main->grab();
					                                                       	QPainter painter(&whole);
					                                                       	for (QWidget* top : QApplication::topLevelWidgets())
					                                                       	{
					                                                       		if (top != main && top->isVisible() && (top->inherits("ccOverlayDialog") || top->objectName() == QLatin1String("shellToolKeysPopup")))
					                                                       		{
					                                                       			painter.drawPixmap(main->mapFromGlobal(top->pos()), top->grab());
					                                                       		}
					                                                       	}
					                                                       	painter.end();
					                                                       	whole.save(shot);
					                                                       	std::_Exit(0);
					                                                       }
					                                                       target->grab().save(shot);
					                                                       std::_Exit(0); /* (skips the "quit?" prompt) */ }); });
			                   poll->start(100); });
	}
}

ccShell::ccShell(QMainWindow* window)
    : QObject(window)
    , m_window(window)
    , m_mdi(window->findChild<QMdiArea*>())
    , m_commands(new ccShellCommandModel(window, this))
    , m_dark(false)
    , m_toolbar(nullptr)
    , m_viewBar(nullptr)
    , m_palette(nullptr)
{
	m_commands->setObjectName("shellCommands"); // (read by shell-tests/probe.cpp)
	if (QStyle* fusion = QStyleFactory::create("Fusion"))
	{
		qApp->setStyle(fusion);
	}

	buildCards();
	buildScenePanel();
	applyTheme();
	connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &ccShell::applyTheme);
	ccShellDialogs::Install(this); // (dialogs are tidied as they open)
	ccShellStatus::Install(m_window); // (keys of the tool in use, what is selected)
	ccShellBin::Install(m_window);    // (Delete moves items to a bin; Edit > Put back the last deleted item)
	ccShellDock::Install(m_window);   // (parameter dialogs open at the right edge, progress windows as a job card)

	// command search
	{
		QAction* search = new QAction(tr("Search all tools..."), m_window);
		search->setObjectName("actionShellSearch");
		search->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K));
		search->setShortcutContext(Qt::ApplicationShortcut);
		connect(search, &QAction::triggered, this, &ccShell::openPalette);
		m_window->addAction(search);
		if (QMenu* menu = m_window->findChild<QMenu*>("menuDisplay"))
		{
			menu->addAction(search);
		}
	}

	// standard views: in the classic interface they sit on the View tool bar, which the shell
	// hides; the view chips only offer four of them and are drawn in QML, out of reach of the
	// keyboard menus and of accessibility clients. Back, Right and Bottom had no way in at all.
	if (QMenu* display = m_window->findChild<QMenu*>("menuDisplay"))
	{
		QMenu* views = new QMenu(tr("Standard views"), display);
		views->setObjectName("menuShellStandardViews");
		for (const char* name : {"actionSetViewTop", "actionSetViewBottom", "actionSetViewFront", "actionSetViewBack",
		                         "actionSetViewLeft", "actionSetViewRight", "actionSetViewIso1", "actionSetViewIso2"})
		{
			if (QAction* action = m_window->findChild<QAction*>(name))
			{
				views->addAction(action);
			}
		}
		if (!views->isEmpty())
		{
			display->addMenu(views);
		}
	}

	// theme choice: follow the system, or always light / dark
	if (QMenu* display = m_window->findChild<QMenu*>("menuDisplay"))
	{
		QMenu* menu = new QMenu(tr("Theme"), display);
		menu->setObjectName("menuShellTheme");
		QActionGroup* group = new QActionGroup(menu);
		QSettings     settings;
		settings.beginGroup(c_settingsGroup);
		const QString current = settings.value("theme", "system").toString();
		const struct
		{
			const char* key;
			const char* objectName;
			QString     text;
		} choices[] = {
		    {"system", "actionShellThemeSystem", tr("Follow the system")},
		    {"light", "actionShellThemeLight", tr("Light")},
		    {"dark", "actionShellThemeDark", tr("Dark")},
		};
		for (const auto& choice : choices)
		{
			QAction* action = menu->addAction(choice.text);
			action->setObjectName(choice.objectName);
			action->setCheckable(true);
			action->setChecked(current == QLatin1String(choice.key));
			group->addAction(action);
			const QString key = QString::fromLatin1(choice.key);
			connect(action, &QAction::triggered, this, [this, key]()
			        {
				        QSettings settings;
				        settings.beginGroup(c_settingsGroup);
				        settings.setValue("theme", key);
				        applyTheme(); });
		}
		display->addMenu(menu);
	}

	if (m_mdi)
	{
		buildOverlays();
		m_mdi->installEventFilter(this);
		connect(ccShellTools::Notifier(), &ccShellToolsNotifier::panelsChanged, this, &ccShell::layoutOverlays);

		// 3D views without the MDI title bar (the Display > 3D views commands still tile, cascade and close them)
		const auto frameless = [this]()
		{
			const QList<QMdiSubWindow*> views = m_mdi->subWindowList();
			for (QMdiSubWindow* view : views)
			{
				if (!view->windowFlags().testFlag(Qt::FramelessWindowHint))
				{
					const bool maximize = view->isMaximized() || views.size() == 1;
					view->setWindowFlags(view->windowFlags() | Qt::FramelessWindowHint);
					if (maximize)
					{
						view->showMaximized();
					}
					else
					{
						view->show();
					}
				}
			}
			layoutOverlays();
		};
		frameless();
		connect(m_mdi, &QMdiArea::subWindowActivated, this, frameless);
	}
}

void ccShell::applyTheme()
{
	const QString forced = qEnvironmentVariable("CC_SHELL_THEME").toLower();
	if (forced == QLatin1String("dark") || forced == QLatin1String("light"))
	{
		m_dark = (forced == QLatin1String("dark"));
	}
	else
	{
		// the user's choice (Display > Theme); "system" follows the OS
		QSettings settings;
		settings.beginGroup(c_settingsGroup);
		const QString choice = settings.value("theme", "system").toString();
		if (choice == QLatin1String("dark") || choice == QLatin1String("light"))
		{
			m_dark = (choice == QLatin1String("dark"));
		}
		else
		{
			m_dark = (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);
		}
	}

	m_colors.clear();
	for (const Token& token : c_tokens)
	{
		m_colors.insert(token.name, QString::fromLatin1(m_dark ? token.dark : token.light));
	}
	const auto colour = [this](const char* name)
	{
		return QColor(m_colors.value(name).toString());
	};

	// palette (drives the Fusion style, i.e. every dialog)
	{
		QPalette palette;
		palette.setColor(QPalette::Window, colour("panel"));
		palette.setColor(QPalette::WindowText, colour("text"));
		palette.setColor(QPalette::Base, colour("field"));
		palette.setColor(QPalette::AlternateBase, colour("panel"));
		palette.setColor(QPalette::Text, colour("text"));
		palette.setColor(QPalette::Button, colour("panel"));
		palette.setColor(QPalette::ButtonText, colour("text"));
		palette.setColor(QPalette::BrightText, Qt::white);
		palette.setColor(QPalette::Highlight, colour("accent"));
		palette.setColor(QPalette::HighlightedText, Qt::white);
		palette.setColor(QPalette::Link, colour("link"));
		palette.setColor(QPalette::PlaceholderText, colour("muted"));
		palette.setColor(QPalette::ToolTipBase, colour("text"));
		palette.setColor(QPalette::ToolTipText, colour("panel"));
		palette.setColor(QPalette::Light, colour("panel"));
		palette.setColor(QPalette::Midlight, colour("line"));
		palette.setColor(QPalette::Mid, colour("line"));
		palette.setColor(QPalette::Dark, colour("muted"));
		palette.setColor(QPalette::Shadow, m_dark ? QColor(0, 0, 0) : QColor(20, 20, 19, 60));
		for (QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
		{
			palette.setColor(QPalette::Disabled, role, colour("muted"));
		}
		qApp->setPalette(palette);
	}

	// style sheet
	{
		QFile file(":/shell/theme.qss");
		if (file.open(QFile::ReadOnly | QFile::Text))
		{
			QString sheet = QString::fromUtf8(file.readAll());
			// (the application's own text size, for content that sits inside a restyled heading)
			sheet.replace(QLatin1String("@bodyfont"), QStringLiteral("%1pt").arg(QApplication::font().pointSizeF()));
			for (const Token& token : c_tokens)
			{
				sheet.replace(QLatin1Char('@') + QLatin1String(token.name), m_colors.value(token.name).toString());
			}
			qApp->setStyleSheet(sheet);
		}
		else
		{
			ccLog::Warning("[Shell] Failed to load the theme style sheet");
		}
	}

	if (m_mdi)
	{
		m_mdi->setBackground(colour("canvas"));
	}

	ccShellIcons::SetColours(colour("text"), colour("muted"));

	// 3D views: same ground as the window (not saved: the Display settings stay the user's)
	{
		QSettings settings;
		settings.beginGroup(c_settingsGroup);
		if (settings.value("themeViewBackground", true).toBool())
		{
			const auto rgba = [&colour](const char* name)
			{
				const QColor c = colour(name);
				return ccColor::Rgba(static_cast<ColorCompType>(c.red()), static_cast<ColorCompType>(c.green()), static_cast<ColorCompType>(c.blue()), ccColor::MAX);
			};
			const QColor canvas = colour("canvas");

			ccGui::ParamStruct params     = ccGui::Parameters();
			params.backgroundCol          = ccColor::Rgbub(static_cast<ColorCompType>(canvas.red()), static_cast<ColorCompType>(canvas.green()), static_cast<ColorCompType>(canvas.blue()));
			params.drawBackgroundGradient = false;
			params.textDefaultCol         = rgba("text");
			params.pointsDefaultCol       = rgba(m_dark ? "text" : "muted");
			params.bbDefaultCol           = rgba("accent");
			params.labelBackgroundCol     = rgba("panel");
			params.labelMarkerCol         = rgba("accent");
			ccGui::Set(params);

			if (MainWindow* mainWindow = MainWindow::TheInstance())
			{
				static_cast<ccMainAppInterface*>(mainWindow)->redrawAll(); // (public in the interface only)
			}
		}
	}

	Q_EMIT themeChanged();
}

void ccShell::buildCards()
{
	m_window->setContentsMargins(8, 8, 8, 0);

	// Properties: the value column takes the room that is left, so editors are never cut off
	// at the right and there is no sideways scrolling
	if (QTreeView* properties = m_window->findChild<QTreeView*>("propertiesTreeView"))
	{
		properties->viewport()->installEventFilter(new ValueColumnFitter(properties));
		properties->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		// (the room for the scroll bar is always kept: when it appeared, the editors already open
		// stayed 10 px too wide and their arrows were cut off)
		properties->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
		if (QDockWidget* dock = m_window->findChild<QDockWidget*>("DockableProperties"))
		{
			dock->setMinimumWidth(340);
		}
	}

	for (const char* name : {"propertiesTreeView", "dbTreeView"})
	{
		if (QAbstractItemView* view = m_window->findChild<QAbstractItemView*>(name))
		{
			new FullTextTip(view);
		}
	}

	struct Card
	{
		const char* dockName;
		QString     title;
	};
	const Card cards[] = {
	    {"DockableDBTree", tr("Scene")},
	    {"DockableProperties", tr("Properties")},
	    {"DockableConsole", tr("Console")},
	};

	for (const Card& item : cards)
	{
		QDockWidget* dock = m_window->findChild<QDockWidget*>(item.dockName);
		if (!dock || !dock->widget())
		{
			continue;
		}

		QWidget* content = dock->widget();

		QFrame* card = new QFrame(dock);
		card->setObjectName("shellCard");
		QVBoxLayout* layout = new QVBoxLayout(card);
		layout->setContentsMargins(2, 2, 2, 8);
		layout->setSpacing(0);

		QLabel* title = new QLabel(item.title, card);
		title->setObjectName("shellCardTitle");
		layout->addWidget(title);

		// Properties: the scalar field commands of the classic tool bar (hidden in the shell), as a row of small buttons
		if (QLatin1String(item.dockName) == QLatin1String("DockableProperties"))
		{
			if (QToolBar* classicBar = m_window->findChild<QToolBar*>("toolBarSFTools"))
			{
				QWidget* bar = new QWidget(card);
				bar->setObjectName("shellSfBar");
				QHBoxLayout* row = new QHBoxLayout(bar);
				row->setContentsMargins(10, 0, 10, 4);
				row->setSpacing(2);
				QLabel* caption = new QLabel(tr("Scalar field"), bar);
				caption->setObjectName("shellSfBarCaption");
				row->addWidget(caption);
				row->addSpacing(6);
				for (QAction* action : classicBar->actions())
				{
					if (action->isSeparator())
					{
						continue;
					}
					QToolButton* button = new QToolButton(bar);
					button->setDefaultAction(action);
					button->setAutoRaise(true);
					button->setIconSize(QSize(18, 18));
					button->setFixedSize(28, 28);
					button->setFocusPolicy(Qt::TabFocus);
					row->addWidget(button);
				}
				row->addStretch(1);
				layout->addWidget(bar);
			}
			// how the selection is coloured, and a line of text while nothing is selected
			layout->addWidget(ccShellColour::Create(card));
		}

		dock->setWidget(card); // (the former content is hidden, not deleted)
		layout->addWidget(content);
		content->show();

		dock->setTitleBarWidget(new QWidget(dock)); // an empty widget hides the native title bar
	}

	// default arrangement (a layout saved by a previous session of the shell is restored afterwards)
	if (QDockWidget* properties = m_window->findChild<QDockWidget*>("DockableProperties"))
	{
		m_window->addDockWidget(Qt::RightDockWidgetArea, properties);
	}
	QSettings settings;
	if (!settings.contains(WindowStateKey()))
	{
		if (QDockWidget* console = m_window->findChild<QDockWidget*>("DockableConsole"))
		{
			console->hide();
		}
	}
}

void ccShell::buildScenePanel()
{
	QDockWidget* dock = m_window->findChild<QDockWidget*>("DockableDBTree");
	QFrame*      card = dock ? qobject_cast<QFrame*>(dock->widget()) : nullptr;
	QVBoxLayout* layout = card ? qobject_cast<QVBoxLayout*>(card->layout()) : nullptr;
	if (!layout || layout->count() < 2)
	{
		return;
	}

	QWidget* tree = layout->itemAt(1)->widget();
	if (!tree)
	{
		return;
	}
	if (QWidget* title = layout->itemAt(0)->widget())
	{
		title->hide(); // the tabs name this card
	}

	// Scene | Tools | Plugins
	QWidget*     tabs       = new QWidget(card);
	QHBoxLayout* tabsLayout = new QHBoxLayout(tabs);
	tabsLayout->setContentsMargins(8, 8, 8, 6);
	tabsLayout->setSpacing(2);
	QButtonGroup*   group = new QButtonGroup(tabs);
	QStackedWidget* stack = new QStackedWidget(card);

	layout->removeWidget(tree);
	stack->addWidget(tree);

	const auto addList = [this, stack](ccShellCommandModel::Scope scope)
	{
		ccShellCommandModel* model = new ccShellCommandModel(m_window, this);
		model->setScope(scope);
		m_panelModels.push_back(model);

		QQuickWidget* list = new QQuickWidget(stack);
		list->setResizeMode(QQuickWidget::SizeRootObjectToView);
		list->setClearColor(QColor(m_colors.value("panel", "#FAF9F5").toString()));
		list->engine()->addImageProvider("shell", new ShellIconProvider);
		list->rootContext()->setContextProperty("shell", this);
		list->rootContext()->setContextProperty("listModel", model);
		list->setSource(QUrl(QStringLiteral("qrc:/shell/ToolList.qml")));
		for (const QQmlError& error : list->errors())
		{
			ccLog::Warning("[Shell] " + error.toString());
		}
		connect(this, &ccShell::themeChanged, list, [this, list]()
		        { list->setClearColor(QColor(m_colors.value("panel").toString())); });
		stack->addWidget(list);
	};
	addList(ccShellCommandModel::ToolsOnly);
	addList(ccShellCommandModel::PluginsOnly);

	const QString names[] = {tr("Scene"), tr("Tools"), tr("Plugins")};
	for (int i = 0; i < 3; ++i)
	{
		QPushButton* button = new QPushButton(names[i], tabs);
		button->setObjectName("shellSegment");
		button->setCheckable(true);
		button->setChecked(i == 0);
		button->setCursor(Qt::PointingHandCursor);
		group->addButton(button, i);
		tabsLayout->addWidget(button);
	}
	// (idToggled, not idClicked: VoiceOver and other accessibility clients press a checkable
	// button by toggling it, which never emits clicked, and the page stayed as it was)
	connect(group, &QButtonGroup::idToggled, this, [this, stack](int id, bool checked)
	        {
		        if (!checked)
		        {
			        return; // (the tab being left)
		        }
		        for (int i = 0; i < m_panelModels.size(); ++i)
		        {
			        const bool shown = (id == i + 1);
			        if (shown)
			        {
				        m_panelModels[i]->refresh();
			        }
			        m_panelModels[i]->setLive(shown);
		        }
		        stack->setCurrentIndex(id); });

	layout->insertWidget(1, tabs);
	layout->insertWidget(2, stack, 1);

	// one-line console: the latest message; click to open the full console
	if (QListWidget* console = m_window->findChild<QListWidget*>("consoleWidget"))
	{
		QPushButton* line = new QPushButton(card);
		line->setObjectName("shellConsoleLine");
		line->setCursor(Qt::PointingHandCursor);
		line->setToolTip(tr("Show or hide the console"));
		line->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
		layout->addWidget(line);

		const auto update = [console, line]()
		{
			QString text;
			if (console->count() > 0)
			{
				text = console->item(console->count() - 1)->text();
				// drop the "[hh:mm:ss] " prefix
				if (text.startsWith('[') && text.indexOf("] ") > 0)
				{
					text = text.mid(text.indexOf("] ") + 2);
				}
			}
			line->setText(line->fontMetrics().elidedText(text, Qt::ElideRight, std::max(60, line->width() - 28)));
		};
		connect(console->model(), &QAbstractItemModel::rowsInserted, line, update);
		update();

		QDockWidget* consoleDock = m_window->findChild<QDockWidget*>("DockableConsole");
		connect(line, &QPushButton::clicked, this, [consoleDock]()
		        {
			        if (consoleDock)
			        {
				        consoleDock->setVisible(!consoleDock->isVisible());
			        } });
	}
}

QQuickWidget* ccShell::createOverlay(const QString& qmlFile)
{
	QQuickWidget* overlay = new QQuickWidget(m_mdi);
	overlay->setAttribute(Qt::WA_TranslucentBackground);
	overlay->setAttribute(Qt::WA_AlwaysStackOnTop); // (needed for real transparency over the OpenGL view: without it the rounded corners come out black)
	overlay->setClearColor(Qt::transparent);
	overlay->setResizeMode(QQuickWidget::SizeViewToRootObject);
	overlay->engine()->addImageProvider("shell", new ShellIconProvider); // (owned by the engine)
	overlay->rootContext()->setContextProperty("shell", this);
	overlay->setSource(QUrl(QStringLiteral("qrc:/shell/") + qmlFile));

	if (overlay->status() != QQuickWidget::Ready)
	{
		for (const QQmlError& error : overlay->errors())
		{
			ccLog::Warning("[Shell] " + error.toString());
		}
	}

	overlay->installEventFilter(this);
	return overlay;
}

void ccShell::buildOverlays()
{
	m_toolbar = createOverlay("Toolbar.qml");
	m_viewBar = createOverlay("ViewBar.qml");
	m_palette = createOverlay("Palette.qml");
	m_palette->setFocusPolicy(Qt::StrongFocus);
	m_palette->hide();

	layoutOverlays();
}

void ccShell::layoutOverlays()
{
	if (!m_mdi || !m_toolbar || !m_viewBar || !m_palette)
	{
		return;
	}

	const QSize area = m_mdi->size();

	// view chips: top centre, below the 3D view's top message line; they keep clear of a tool panel
	// (centred in the room left of it when they fit there, below it otherwise)
	int chipsX = std::max(0, (area.width() - m_viewBar->width()) / 2);
	int chipsY = 40;
	for (QWidget* panel : ccShellTools::VisiblePanels())
	{
		const QRect box(m_mdi->mapFromGlobal(panel->mapToGlobal(QPoint(0, 0))), panel->size());
		const QRect chips(chipsX, chipsY, m_viewBar->width(), m_viewBar->height());
		if (!box.adjusted(-8, -8, 8, 8).intersects(chips))
		{
			continue;
		}
		const int room = box.left() - 8;
		if (room >= m_viewBar->width() + 16)
		{
			chipsX = std::max(8, (room - m_viewBar->width()) / 2);
		}
		else
		{
			chipsY = box.bottom() + 8;
		}
	}
	m_viewBar->move(chipsX, chipsY);
	// (the 3D view draws its scale bar and axes in the bottom-right corner: keep clear of them)
	const int toolbarX = std::min((area.width() - m_toolbar->width()) / 2, area.width() - m_toolbar->width() - 300);
	m_toolbar->move(std::max(12, toolbarX), std::max(0, area.height() - m_toolbar->height() - 16));
	m_palette->move(std::max(0, (area.width() - m_palette->width()) / 2), std::min(96, std::max(0, (area.height() - m_palette->height()) / 2)));

	m_viewBar->raise();
	m_toolbar->raise();
	m_palette->raise();
}

void ccShell::hideClassicToolbars()
{
	for (QToolBar* toolbar : m_window->findChildren<QToolBar*>())
	{
		toolbar->hide();
	}

	// A shortcut only works while its command sits on something visible. Many commands
	// (views 0-9, pick rotation centre, zoom...) sit on the classic toolbars only, so
	// hiding those would kill their shortcuts: keep them on the window itself.
	for (QAction* action : m_window->findChildren<QAction*>())
	{
		if (!action->isSeparator() && !action->menu() && !m_window->actions().contains(action)
		    && (!action->shortcut().isEmpty() || !action->objectName().isEmpty()))
		{
			m_window->addAction(action);
		}
	}
}

QObject* ccShell::action(const QString& objectName)
{
	auto it = m_actions.find(objectName);
	if (it != m_actions.end())
	{
		return it.value();
	}

	QAction* classic = m_window->findChild<QAction*>(objectName);
	if (!classic)
	{
		ccLog::Warning("[Shell] Unknown action: " + objectName);
	}
	ccShellAction* wrapper = new ccShellAction(classic, this);
	m_actions.insert(objectName, wrapper);
	return wrapper;
}

void ccShell::openPalette()
{
	if (!m_palette)
	{
		return;
	}

	m_commands->refresh();
	m_commands->setQuery(QString());
	layoutOverlays();
	m_palette->show();
	m_palette->raise();
	m_palette->setFocus(Qt::ShortcutFocusReason);
	Q_EMIT paletteOpened();
}

void ccShell::closePalette()
{
	if (m_palette && m_palette->isVisible())
	{
		m_palette->hide();
		m_window->setFocus();
	}
}

void ccShell::runCommand(int row)
{
	QAction* classic = m_commands->actionAt(row);
	closePalette();
	if (classic && classic->isEnabled())
	{
		QTimer::singleShot(0, classic, &QAction::trigger);
	}
}

void ccShell::tip(const QString& text)
{
	if (!text.isEmpty())
	{
		QToolTip::showText(QCursor::pos() + QPoint(0, -44), text, m_window);
	}
}

void ccShell::hideTip()
{
	QToolTip::hideText();
}

bool ccShell::eventFilter(QObject* watched, QEvent* event)
{
	if (event->type() == QEvent::Resize && (watched == m_mdi || watched == m_toolbar || watched == m_viewBar || watched == m_palette))
	{
		layoutOverlays();
	}
	else if (event->type() == QEvent::FocusOut && watched == m_palette)
	{
		// (test: a picture run is rarely the front application, and would lose the palette at once)
		if (!qEnvironmentVariableIsSet("CC_SHELL_SHOT_PALETTE"))
			closePalette();
	}
	return QObject::eventFilter(watched, event);
}
