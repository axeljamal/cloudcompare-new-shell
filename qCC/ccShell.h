#pragma once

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

// The "new shell": a restyled main window (floating cards, bottom tool bar,
// view chips, command search) laid over the classic MainWindow. Every command
// still runs through the classic QActions, so no tool code is duplicated.
// Set the CC_CLASSIC_UI environment variable (or tick "Classic interface" in
// the Display menu) to get the original interface back.

#include <QAbstractListModel>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QVariantMap>
#include <QVector>

class QTreeView;
class QAction;
class QMainWindow;
class QMdiArea;
class QQuickWidget;

//! Thin QML-facing wrapper around one classic QAction
class ccShellAction : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString text READ text NOTIFY changed)
	Q_PROPERTY(QString shortcut READ shortcut NOTIFY changed)
	Q_PROPERTY(bool enabled READ enabled NOTIFY changed)
	Q_PROPERTY(bool checked READ checked NOTIFY changed)

  public:
	ccShellAction(QAction* action, QObject* parent);

	QString text() const;
	QString shortcut() const;
	bool    enabled() const;
	bool    checked() const;

	Q_INVOKABLE void trigger();

  Q_SIGNALS:
	void changed();

  private:
	QPointer<QAction> m_action;
};

//! Searchable list of every command found in the menu bar (plugins included)
class ccShellCommandModel : public QAbstractListModel
{
	Q_OBJECT
	Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
	Q_PROPERTY(int count READ count NOTIFY countChanged)

  public:
	enum Roles
	{
		TitleRole = Qt::UserRole + 1,
		PathRole,
		ShortcutRole,
		EnabledRole,
		CheckedRole,
		GroupRole,
		ReasonRole //!< why the command is greyed out (may be empty)
	};

	ccShellCommandModel(QMainWindow* window, QObject* parent);

	int                    rowCount(const QModelIndex& parent = QModelIndex()) const override;
	QVariant               data(const QModelIndex& index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	QString query() const
	{
		return m_query;
	}
	void setQuery(const QString& query);
	int  count() const
	{
		return static_cast<int>(m_visible.size());
	}

	//! Which part of the menu bar is listed
	enum Scope
	{
		AllCommands,
		ToolsOnly,   //!< everything but the Plugins menu
		PluginsOnly, //!< the Plugins menu
	};
	void setScope(Scope scope)
	{
		m_scope = scope;
	}

	//! Re-reads the menu bar (menus change when plugins load or files open)
	Q_INVOKABLE void refresh();
	//! Runs the command shown at the given row
	Q_INVOKABLE void run(int row);
	//! Keeps the enabled / ticked states of the rows up to date (for lists that stay on screen)
	void setLive(bool live);
	//! Returns the action shown at the given row (or null)
	QAction* actionAt(int row) const;

  Q_SIGNALS:
	void queryChanged();
	void countChanged();

  private:
	struct Entry
	{
		QPointer<QAction> action;
		QString           title;
		QString           path;
		QString           group;
	};

	void applyFilter();

	QMainWindow*   m_window;
	QVector<Entry> m_all;
	QVector<int>   m_visible;
	QString        m_query;
	Scope          m_scope = AllCommands;
	class QTimer*  m_liveTimer = nullptr;
};

//! The shell itself
class ccShell : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QVariantMap colors READ colors NOTIFY themeChanged)
	Q_PROPERTY(bool dark READ dark NOTIFY themeChanged)
	Q_PROPERTY(ccShellCommandModel* commands READ commands CONSTANT)

  public:
	//! Whether the new shell is in use (false = classic interface)
	static bool Enabled();
	//! Key under which the main window layout is saved (kept apart from the classic one)
	static QString WindowStateKey();

	//! Style sheet of a button that asks for attention ("the grid is out of date: update it")
	/** Classic interface: white on red, as before. New shell: the accent colour. **/
	static QString AttentionButtonStyle();

	//! Gives the value column of Properties the room left by the name column (new shell only)
	static void FitValueColumn(QTreeView* properties);
	//! Call once, after the plugins are loaded and before the window is shown
	static void Install(QMainWindow* window);
	//! Call once, right after the window is first shown
	static void AfterShow();
	//! Development aid (CC_SHELL_SHOT=<png> and friends): saves a picture of the window or the front dialog, then quits
	static void RunShotAid(QMainWindow* window);

	QVariantMap colors() const
	{
		return m_colors;
	}
	bool dark() const
	{
		return m_dark;
	}
	ccShellCommandModel* commands() const
	{
		return m_commands;
	}

	//! Returns the wrapper of a classic action, by its object name (e.g. "actionSegment")
	Q_INVOKABLE QObject* action(const QString& objectName);
	Q_INVOKABLE void     openPalette();
	Q_INVOKABLE void     closePalette();
	Q_INVOKABLE void     runCommand(int row);
	Q_INVOKABLE void     tip(const QString& text);
	Q_INVOKABLE void     hideTip();

  Q_SIGNALS:
	void themeChanged();
	void paletteOpened();

  protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

  private:
	explicit ccShell(QMainWindow* window);

	void          applyTheme();
	void          buildCards();
	void          buildScenePanel();
	void          buildOverlays();
	void          layoutOverlays();
	void          hideClassicToolbars();
	QQuickWidget* createOverlay(const QString& qmlFile);

	static ccShell* s_instance;

	QMainWindow*                   m_window;
	QMdiArea*                      m_mdi;
	ccShellCommandModel*           m_commands;
	QHash<QString, ccShellAction*> m_actions;
	QVariantMap                    m_colors;
	bool                           m_dark;
	QQuickWidget*                  m_toolbar;
	QQuickWidget*                  m_viewBar;
	QQuickWidget*                  m_palette;
	QVector<ccShellCommandModel*>   m_panelModels;
};
