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
#include "mainwindow.h"

// qCC_glWindow
#include <ccGuiParameters.h>

// CCAppCommon / qCC_db
#include <ccLog.h>
#include <ccPersistentSettings.h>

// Qt
#include <QAction>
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
#include <QTimer>
#include <QToolBar>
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
	};

	//! Stroke icons (24 x 24 grid), drawn in the colour the QML side asks for
	QByteArray IconBody(const QString& name)
	{
		static const QHash<QString, QByteArray> s_icons = {
		    {"open", "<path d='M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z'/>"},
		    {"save", "<path d='M12 4v11M7 11l5 5 5-5M4 20h16'/>"},
		    {"move", "<path d='M12 3v18M3 12h18M12 3l-3 3M12 3l3 3M12 21l-3-3M12 21l3-3M3 12l3-3M3 12l3 3M21 12l-3-3M21 12l-3 3'/>"},
		    {"cut", "<circle cx='6' cy='18' r='2.5'/><circle cx='18' cy='18' r='2.5'/><path d='M7.5 16L18 4M16.5 16L6 4'/>"},
		    {"crop", "<path d='M6 2v16h16M2 6h16v16'/>"},
		    {"ruler", "<path d='M3 16L16 3l5 5L8 21zM7 12l2 2M10 9l2 2M13 6l2 2'/>"},
		    {"align", "<path d='M4 7l8-4 8 4-8 4zM4 12l8 4 8-4M4 17l8 4 8-4'/>"},
		    {"compare", "<path d='M8 4v16M16 4v16M8 8h8M8 16h8'/>"},
		    {"search", "<circle cx='11' cy='11' r='6.5'/><path d='M16 16l5 5'/>"},
		};
		return s_icons.value(name);
	}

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
			const QStringList parts  = id.split('/');
			const QByteArray  colour = parts.value(1, QStringLiteral("808080")).toLatin1();
			const int         side   = requestedSize.width() > 0 ? requestedSize.width() : 48;

			const QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='#" + colour
			                       + "' stroke-width='1.7' stroke-linecap='round' stroke-linejoin='round'>" + IconBody(parts.value(0)) + "</svg>";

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
	default:
		return {};
	}
}

QHash<int, QByteArray> ccShellCommandModel::roleNames() const
{
	return {{TitleRole, "title"}, {PathRole, "path"}, {ShortcutRole, "shortcut"}, {EnabledRole, "usable"}, {CheckedRole, "ticked"}, {GroupRole, "group"}};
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
				        Q_EMIT dataChanged(index(0), index(static_cast<int>(m_visible.size()) - 1), {EnabledRole, CheckedRole});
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

	s_instance = new ccShell(window);
}

void ccShell::AfterShow()
{
	if (!s_instance)
	{
		return;
	}

	ccShell* shell = s_instance;
	QTimer::singleShot(0, shell, [shell]()
	                   {
		                   shell->hideClassicToolbars();
		                   shell->layoutOverlays(); });

	// development aid: CC_SHELL_SHOT=<file.png> saves a picture of the window, then quits
	const QString shot = qEnvironmentVariable("CC_SHELL_SHOT");
	if (!shot.isEmpty())
	{
		const int delay = qEnvironmentVariableIntValue("CC_SHELL_SHOT_DELAY");
		const int tab = qEnvironmentVariableIntValue("CC_SHELL_SHOT_TAB");
		if (tab > 0)
		{
			QTimer::singleShot(1200, shell, [shell, tab]()
			                   {
				                   const QList<QPushButton*> segments = shell->m_window->findChildren<QPushButton*>("shellSegment");
				                   if (tab < segments.size())
				                   {
					                   segments[tab]->click();
				                   } });
		}
		if (qEnvironmentVariableIsSet("CC_SHELL_SHOT_PALETTE"))
		{
			QTimer::singleShot(1500, shell, [shell]()
			                   { shell->openPalette(); });
		}
		QTimer::singleShot(delay > 0 ? delay : 3500, shell, [shell, shot]()
		                   {
			                   shell->m_window->grab().save(shot);
			                   std::_Exit(0); /* (skips the "quit?" prompt) */ });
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
	if (QStyle* fusion = QStyleFactory::create("Fusion"))
	{
		qApp->setStyle(fusion);
	}

	buildCards();
	buildScenePanel();
	applyTheme();
	connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &ccShell::applyTheme);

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

	if (m_mdi)
	{
		buildOverlays();
		m_mdi->installEventFilter(this);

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
		m_dark = (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);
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
		palette.setColor(QPalette::Link, colour("accent"));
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
	connect(group, &QButtonGroup::idClicked, this, [this, stack](int id)
	        {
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

	m_viewBar->move(std::max(0, (area.width() - m_viewBar->width()) / 2), 12);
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
		closePalette();
	}
	return QObject::eventFilter(watched, event);
}
