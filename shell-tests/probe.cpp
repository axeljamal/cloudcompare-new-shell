// Parity probe for the new shell.
//
// A small library that is loaded into ANY CloudCompare binary of this version
// (the untouched original, the classic mode of this fork, the new shell) with
// DYLD_INSERT_LIBRARIES. It uses nothing but Qt, so the very same probe drives
// all of them: it reads the state of every command, selects entities in the
// scene list, runs commands (accepting their dialogs with the default values)
// and writes what it sees to a JSON file. compare.py then checks that the runs
// agree.
//
// Environment:
//   CC_PARITY_OUT     result file (the probe does nothing without it)
//   CC_PARITY_SCRIPT  step file, one step per line:
//                       dump <label>            record the state of every command
//                       select <path> [<path>]  select scene entities ("0.0" = first child of first root)
//                       pick <name>             select the first scene entity with this name
//                       run <action> [first|last]  trigger a command by object name (first/last = which button of a question)
//                       run <menu path>         or by its menu path, e.g. "run Plugins > CSF Filter"
//                       click <button>          click a visible button by object name
//                       snap <label>            record scene list, properties, console

#include <QAbstractButton>
#include <QAccessible>
#include <QAccessibleActionInterface>
#include <QDockWidget>
#include <QStackedWidget>
#include <QAbstractScrollArea>
#include <QAbstractSlider>
#include <QGroupBox>
#include <QImage>
#include <QShowEvent>
#include <QTabBar>
#include <QTabWidget>
#include <QLabel>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QAbstractItemModel>
#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QDialog>
#include <QFile>
#include <QFileDialog>
#include <QItemSelectionModel>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QSet>
#include <QSettings>
#include <QTimer>
#include <QTreeView>

#include <cstdio>
#include <cstdlib>

namespace
{
	QString Clean(QString text)
	{
		return text.remove('&').trimmed();
	}

	class Probe : public QObject
	{
	  public:
		Probe()
		{
			QFile script(qEnvironmentVariable("CC_PARITY_SCRIPT"));
			if (script.open(QIODevice::ReadOnly))
			{
				for (const QByteArray& line : script.readAll().split('\n'))
				{
					const QString step = QString::fromUtf8(line).trimmed();
					if (!step.isEmpty() && !step.startsWith('#'))
					{
						m_steps << step;
					}
				}
			}
			connect(&m_timer, &QTimer::timeout, this, &Probe::tick);
			m_timer.start(200);
		}

	  private:
		QMainWindow* window() const
		{
			for (QWidget* widget : QApplication::topLevelWidgets())
			{
				if (QMainWindow* w = qobject_cast<QMainWindow*>(widget))
				{
					return w;
				}
			}
			return nullptr;
		}

		// ---- reading ------------------------------------------------------

		void walkMenu(QMenu* menu, const QString& path, QHash<QAction*, QString>& paths) const
		{
			for (QAction* action : menu->actions())
			{
				if (action->isSeparator())
				{
					continue;
				}
				const QString here = path + " > " + Clean(action->text());
				if (action->menu())
				{
					walkMenu(action->menu(), here, paths);
				}
				else if (!paths.contains(action))
				{
					paths.insert(action, here);
				}
			}
		}

		QHash<QAction*, QString> menuPaths() const
		{
			QHash<QAction*, QString> paths;
			for (QAction* top : m_window->menuBar()->actions())
			{
				if (top->menu())
				{
					walkMenu(top->menu(), Clean(top->text()), paths);
				}
			}
			return paths;
		}

		QJsonObject dumpActions() const
		{
			const QHash<QAction*, QString> paths = menuPaths();
			QSet<QAction*>                 all(paths.keyBegin(), paths.keyEnd());
			for (QAction* action : m_window->findChildren<QAction*>())
			{
				if (!action->objectName().isEmpty() && !action->isSeparator() && !action->menu())
				{
					all.insert(action);
				}
			}

			QJsonObject out;
			for (QAction* action : all)
			{
				const QString path = paths.value(action);
				// "Open Recent" entries depend on the machine's history
				if (path.contains("Open Recent"))
				{
					continue;
				}
				bool       onVisibleWidget = false;
				QJsonArray widgets;
				for (QObject* object : action->associatedObjects())
				{
					if (QWidget* widget = qobject_cast<QWidget*>(object))
					{
						if (!qobject_cast<QMenu*>(widget))
						{
							onVisibleWidget |= widget->isVisible();
							widgets.append(QString(widget->metaObject()->className()) + (widget->isVisible() ? "" : " (hidden)"));
						}
					}
				}
				QJsonObject o;
				o["text"]      = Clean(action->text());
				o["path"]      = path;
				o["shortcut"]  = action->shortcut().toString(QKeySequence::PortableText);
				o["enabled"]   = action->isEnabled();
				o["visible"]   = action->isVisible();
				o["checkable"] = action->isCheckable();
				o["checked"]   = action->isChecked();
				o["inMenu"]    = !path.isEmpty();
				o["onWidget"]  = onVisibleWidget;
				o["widgets"]   = widgets;
				out[action->objectName().isEmpty() ? path : action->objectName()] = o;
			}
			return out;
		}

		void walkTree(const QAbstractItemModel* model, const QModelIndex& parent, int depth, QJsonArray& out) const
		{
			for (int row = 0; row < model->rowCount(parent); ++row)
			{
				const QModelIndex index = model->index(row, 0, parent);
				const QVariant    check = index.data(Qt::CheckStateRole);
				out.append(QString(depth * 2, ' ') + index.data().toString() + (check.isValid() ? (check.toInt() ? " [x]" : " [ ]") : ""));
				walkTree(model, index, depth + 1, out);
			}
		}

		QJsonObject snapshot()
		{
			QJsonObject out;

			QJsonArray tree;
			if (QTreeView* view = m_window->findChild<QTreeView*>("dbTreeView"))
			{
				walkTree(view->model(), QModelIndex(), 0, tree);
				QJsonArray selected;
				for (const QModelIndex& index : view->selectionModel()->selectedIndexes())
				{
					selected.append(index.data().toString());
				}
				out["selected"] = selected;
			}
			out["tree"] = tree;

			QJsonArray properties;
			if (QTreeView* view = m_window->findChild<QTreeView*>("propertiesTreeView"))
			{
				if (const QAbstractItemModel* model = view->model())
				{
					for (int row = 0; row < model->rowCount(); ++row)
					{
						properties.append(model->index(row, 0).data().toString() + " | " + model->index(row, 1).data().toString());
					}
				}
			}
			out["properties"] = properties;

			QJsonArray console;
			if (QListWidget* list = m_window->findChild<QListWidget*>("consoleWidget"))
			{
				for (; m_consoleRow < list->count(); ++m_consoleRow)
				{
					console.append(list->item(m_consoleRow)->text());
				}
			}
			out["console"] = console;

			// tools that stay open over the 3D view (Segment, Translate/Rotate, ...)
			QJsonArray open;
			for (QDialog* dialog : m_window->findChildren<QDialog*>())
			{
				if (dialog->isVisible())
				{
					open.append(QString(dialog->metaObject()->className()));
				}
			}
			out["openTools"] = open;
			return out;
		}

		// ---- acting -------------------------------------------------------

		bool select(const QStringList& paths)
		{
			QTreeView* view = m_window->findChild<QTreeView*>("dbTreeView");
			if (!view)
			{
				return false;
			}
			bool first = true;
			bool ok    = true;
			for (const QString& path : paths)
			{
				QModelIndex index;
				for (const QString& row : path.split('.'))
				{
					index = view->model()->index(row.toInt(), 0, index);
				}
				if (!index.isValid())
				{
					ok = false;
					continue;
				}
				view->selectionModel()->select(index, (first ? QItemSelectionModel::ClearAndSelect : QItemSelectionModel::Select) | QItemSelectionModel::Rows);
				first = false;
			}
			return ok;
		}

		//! Describes a dialog: its class and every named input control with its value and state
		/** compare.py checks that these are the same in every build: a dialog the new shell
		    re-arranges must keep all its controls, with the same values. **/
		static QJsonObject describe(QDialog* dialog)
		{
			QMap<QString, QJsonObject> byName;
			for (QWidget* widget : dialog->findChildren<QWidget*>())
			{
				const QString name = widget->objectName();
				if (name.isEmpty() || name.startsWith("qt_"))
				{
					continue;
				}
				QString value;
				if (QAbstractSpinBox* spin = qobject_cast<QAbstractSpinBox*>(widget))
				{
					value = spin->text();
				}
				else if (QComboBox* combo = qobject_cast<QComboBox*>(widget))
				{
					value = combo->currentText();
				}
				else if (QAbstractButton* button = qobject_cast<QAbstractButton*>(widget))
				{
					if (!button->isCheckable())
					{
						continue;
					}
					value = button->isChecked() ? "true" : "false";
				}
				else if (QLineEdit* line = qobject_cast<QLineEdit*>(widget))
				{
					value = line->text();
				}
				else if (QAbstractSlider* slider = qobject_cast<QAbstractSlider*>(widget))
				{
					value = QString::number(slider->value());
				}
				else if (QPlainTextEdit* plain = qobject_cast<QPlainTextEdit*>(widget))
				{
					value = plain->toPlainText();
				}
				else if (QTextEdit* text = qobject_cast<QTextEdit*>(widget))
				{
					value = text->toPlainText();
				}
				else
				{
					continue;
				}
				QJsonObject control;
				control["name"]    = name;
				control["class"]   = QString(widget->metaObject()->className());
				control["value"]   = value;
				control["enabled"] = widget->isEnabledTo(dialog);
				control["visible"] = widget->isVisibleTo(dialog);
				byName.insert(name, control); // (sorted by name)
			}
			QJsonArray controls;
			for (const QJsonObject& control : byName)
			{
				controls.append(control);
			}
			QJsonObject out;
			out["class"]    = QString(dialog->metaObject()->className());
			out["title"]    = dialog->windowTitle();
			out["controls"] = controls;
			// the new shell's dialog tidy-up (qCC/ccShellDialogs.cpp); always false / 0 in the other builds
			out["tidy"]   = dialog->property("shellTidy").toBool();
			out["titles"] = static_cast<int>(dialog->findChildren<QLabel*>("shellDialogTitle").size());
			out["recipe"] = dialog->property("shellRecipe").toBool(); // (re-laid in one aligned column)
			// a visible widget that sticks out of the dialog is cut off (content of scroll areas aside)
			QString clipped;
			for (QWidget* widget : dialog->findChildren<QWidget*>())
			{
				if (!widget->isVisibleTo(dialog) || widget->isWindow())
				{
					continue;
				}
				bool scrolled = false;
				for (QWidget* up = widget->parentWidget(); up && up != dialog; up = up->parentWidget())
				{
					if (qobject_cast<QAbstractScrollArea*>(up) || up->isWindow())
					{
						scrolled = true;
						break;
					}
				}
				if (!scrolled && !dialog->rect().contains(QRect(widget->mapTo(dialog, QPoint(0, 0)), widget->size())))
				{
					clipped = widget->objectName().isEmpty() ? QString(widget->metaObject()->className()) : widget->objectName();
					break;
				}
			}
			out["clipped"] = clipped;
			// tabs that do not fit are scrolled out of sight (the classic dialogs have a few of those)
			bool tabsCut = false;
			for (QTabBar* bar : dialog->findChildren<QTabBar*>())
			{
				tabsCut = tabsCut || (bar->isVisibleTo(dialog) && bar->sizeHint().width() > bar->parentWidget()->width());
			}
			out["tabsCut"] = tabsCut;
			// the page a tabbed dialog opens on (some remember the last one used)
			const QTabWidget* tabs = dialog->findChild<QTabWidget*>();
			out["tab"]             = tabs ? tabs->currentIndex() : -1;
			// group boxes that still draw a frame (the tidy-up turns them into plain sections):
			// the box is painted without its children, and its bottom edge compared with its inside
			int boxes = 0;
			for (QGroupBox* box : dialog->findChildren<QGroupBox*>())
			{
				if (!box->isVisibleTo(dialog) || box->width() < 8 || box->height() < 12)
				{
					continue;
				}
				QImage image(box->size(), QImage::Format_ARGB32_Premultiplied);
				image.fill(Qt::transparent);
				box->render(&image, QPoint(), QRegion(), QWidget::DrawWindowBackground);
				if (image.pixel(box->width() / 2, box->height() - 1) != image.pixel(box->width() / 2, box->height() - 5))
				{
					++boxes;
				}
			}
			out["boxes"] = boxes;
			return out;
		}

		//! Accepts the dialog in front (default values); returns its description
		QString answer(QWidget* modal)
		{
			QString what = QString(modal->metaObject()->className()) + ": " + modal->windowTitle();
			if (QMessageBox* box = qobject_cast<QMessageBox*>(modal))
			{
				what += " / " + box->text().left(80);
				const QList<QAbstractButton*> buttons = box->buttons();
				QAbstractButton*              button  = box->defaultButton();
				if (m_choice == "first" && !buttons.isEmpty())
				{
					button = buttons.first();
				}
				else if (m_choice == "last" && !buttons.isEmpty())
				{
					button = buttons.last();
				}
				if (!button && !buttons.isEmpty())
				{
					button = buttons.first();
				}
				if (button)
				{
					what += " -> " + Clean(button->text());
					button->click();
				}
				else
				{
					box->accept();
				}
			}
			else if (qobject_cast<QFileDialog*>(modal))
			{
				static_cast<QDialog*>(modal)->reject();
				what += " -> cancelled";
			}
			else if (QDialog* dialog = qobject_cast<QDialog*>(modal))
			{
				++m_dialogsInStep;
				if (dialog->property("shellTidy").toBool())
				{
					// a dialog object can be shown again later: the tidy-up must not be applied twice
					QShowEvent again;
					QApplication::sendEvent(dialog, &again);
				}
				m_dialogInfo.append(describe(dialog));
				if (m_dialogsInStep > 6)
				{
					dialog->reject();
					what += " -> cancelled (too many)";
				}
				else
				{
					dialog->accept();
				}
			}
			else
			{
				modal->close();
			}
			return what;
		}

		void tick()
		{
			if (!m_ready)
			{
				m_window = window();
				if (m_window && m_window->isVisible() && ++m_warmUp >= 15)
				{
					m_ready = true;
				}
				return;
			}

			// a dialog in front? (progress bars are left alone)
			QWidget* modal = QApplication::activeModalWidget();
			if (modal && !qobject_cast<QProgressDialog*>(modal))
			{
				if (modal == m_lastModal)
				{
					m_dialogs.append(answer(modal));
					m_lastModal = nullptr;
				}
				else
				{
					m_lastModal = modal;
				}
				return;
			}
			if (modal || m_busy)
			{
				return;
			}

			// let things settle before the next step
			if (++m_settle < 3)
			{
				return;
			}
			m_settle = 0;

			if (!m_current.isEmpty())
			{
				QJsonObject result = snapshot();
				result["step"]     = m_current;
				result["note"]     = m_note;
				result["dialogs"]  = m_dialogs;
				// (dialogs that stay open without blocking, e.g. the distance computation, are described here)
				for (QWidget* top : QApplication::topLevelWidgets())
				{
					QDialog* dialog = qobject_cast<QDialog*>(top);
					if (dialog && dialog->isVisible() && !qobject_cast<QProgressDialog*>(dialog))
					{
						m_dialogInfo.append(describe(dialog));
					}
				}
				result["dialogInfo"] = m_dialogInfo;
				m_dialogInfo         = QJsonArray();
				m_results.append(result);
				m_current.clear();
				m_note.clear();
				m_dialogs = QJsonArray();
			}

			if (m_steps.isEmpty())
			{
				finish();
				return;
			}

			m_current               = m_steps.takeFirst();
			fprintf(stderr, "[probe] %s\n", qPrintable(m_current)); // (the log shows where a session stopped)
			const QStringList words = m_current.split(' ', Qt::SkipEmptyParts);
			const QString     verb  = words.value(0);
			m_dialogsInStep         = 0;
			m_choice                = words.value(2);

			if (verb == "dump")
			{
				m_dumps[words.value(1)] = dumpActions();
				// (commands tied to the active 3D view read differently while the app is in the background)
				m_active[words.value(1)] = (QGuiApplication::applicationState() == Qt::ApplicationActive);
			}
			else if (verb == "select")
			{
				m_note = select(words.mid(1)) ? "ok" : "not found";
			}
			else if (verb == "pick")
			{
				// select the first scene entity with this exact name (paths move when entities are added)
				m_note = "not found";
				if (QTreeView* view = m_window->findChild<QTreeView*>("dbTreeView"))
				{
					const QModelIndexList found = view->model()->match(view->model()->index(0, 0), Qt::DisplayRole, m_current.mid(5).trimmed(), 1, Qt::MatchExactly | Qt::MatchRecursive);
					if (!found.isEmpty())
					{
						view->selectionModel()->select(found.first(), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
						m_note = "ok";
					}
				}
			}
			else if (verb == "run")
			{
				QAction* action = m_window->findChild<QAction*>(words.value(1));
				if (!action)
				{
					// not an object name: a menu path such as "Plugins > CSF Filter" (plugin commands have no names)
					m_choice = QString();
					action   = menuPaths().key(m_current.mid(4).trimmed(), nullptr);
				}
				if (!action)
				{
					m_note = "no such command";
				}
				else if (!action->isEnabled())
				{
					m_note = "disabled";
				}
				else
				{
					m_note = "ran";
					m_busy = true;
					QTimer::singleShot(0, this, [this, action]()
					                   {
						                   action->trigger();
						                   m_busy = false; });
				}
			}
			else if (verb == "axpress")
			{
				// press the nth button with this object name the way VoiceOver does: through the
				// accessibility interface (a checkable button is toggled, which does not emit clicked)
				m_note = "no such button";
				const QList<QAbstractButton*> buttons = m_window->findChildren<QAbstractButton*>(words.value(1));
				QAbstractButton*              button  = buttons.value(words.value(2).toInt(), nullptr);
				QAccessibleInterface*         access  = button ? QAccessible::queryAccessibleInterface(button) : nullptr;
				QAccessibleActionInterface*   actions = access ? access->actionInterface() : nullptr;
				if (actions)
				{
					const QString name = actions->actionNames().contains(QAccessibleActionInterface::toggleAction())
					                         ? QAccessibleActionInterface::toggleAction()
					                         : QAccessibleActionInterface::pressAction();
					actions->doAction(name);
					m_note = "pressed " + name;
				}
			}
			else if (verb == "panel")
			{
				// which page the Scene card shows: 0 Scene, 1 Tools, 2 Plugins
				m_note = "no panel";
				if (QDockWidget* dock = m_window->findChild<QDockWidget*>("DockableDBTree"))
				{
					if (QStackedWidget* stack = dock->findChild<QStackedWidget*>())
					{
						m_note = QString("page %1").arg(stack->currentIndex());
					}
				}
			}
			else if (verb == "click")
			{
				m_note = "no such button";
				for (QAbstractButton* button : m_window->findChildren<QAbstractButton*>(words.value(1)))
				{
					if (button->isVisible() && button->isEnabled())
					{
						m_note = "clicked";
						m_busy = true;
						QTimer::singleShot(0, this, [this, button]()
						                   {
							                   button->click();
							                   m_busy = false; });
						break;
					}
				}
			}
		}

		void finish()
		{
			QJsonObject out;
			// the new shell's command search (absent in the other builds)
			QJsonArray search;
			if (QAbstractItemModel* model = m_window->findChild<QAbstractItemModel*>("shellCommands"))
			{
				const int role = model->roleNames().key("title", Qt::DisplayRole);
				for (int row = 0; row < model->rowCount(); ++row)
				{
					search.append(model->index(row, 0).data(role).toString());
				}
			}
			out["search"] = search;
			out["dumps"]  = m_dumps;
			out["active"] = m_active;
			out["steps"] = m_results;
			QFile file(qEnvironmentVariable("CC_PARITY_OUT"));
			if (file.open(QIODevice::WriteOnly))
			{
				file.write(QJsonDocument(out).toJson());
				file.close();
			}
			std::_Exit(0);
		}

		QTimer       m_timer;
		QMainWindow* m_window = nullptr;
		QStringList  m_steps;
		QString      m_current;
		QString      m_note;
		QString      m_choice;
		QJsonArray   m_dialogs;
		QJsonArray   m_dialogInfo;
		QJsonArray   m_results;
		QJsonObject  m_dumps;
		QJsonObject  m_active;
		QWidget*     m_lastModal     = nullptr;
		int          m_warmUp        = 0;
		int          m_settle        = 0;
		int          m_consoleRow    = 0;
		int          m_dialogsInStep = 0;
		bool         m_ready         = false;
		bool         m_busy          = false;
	};

	void Start()
	{
		// Keep the session away from the user's real settings: store them as a plain file in
		// the folder given. (CFFIXED_USER_HOME does not do it: the macOS preferences service
		// ignores it, and the first versions of these tests wrote to the real settings.)
		const QString home = qEnvironmentVariable("CC_PARITY_HOME");
		if (!home.isEmpty())
		{
			QSettings::setDefaultFormat(QSettings::IniFormat);
			QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, home);
			QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, home + "/system");
		}
		if (qEnvironmentVariableIsSet("CC_PARITY_OUT") && qobject_cast<QApplication*>(QCoreApplication::instance()))
		{
			new Probe;
		}
	}
} // namespace

Q_COREAPP_STARTUP_FUNCTION(Start)
