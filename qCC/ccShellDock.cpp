#include "ccShellDock.h"

#include "ccShell.h"
#include "ccShellDialogs.h"

#include <QApplication>
#include <QDialog>
#include <QElapsedTimer>
#include <QEvent>
#include <QHash>
#include <QLabel>
#include <QMainWindow>
#include <QPointer>
#include <QProgressDialog>
#include <QStatusBar>
#include <QTimer>

namespace
{
	constexpr int c_margin = 16;

	class Watcher : public QObject
	{
	  public:
		Watcher(QMainWindow* window, QLabel* lastJob)
		    : QObject(window)
		    , m_window(window)
		    , m_lastJob(lastJob)
		{
		}

		bool eventFilter(QObject* watched, QEvent* event) override
		{
			if (event->type() != QEvent::Show && event->type() != QEvent::Hide)
			{
				return QObject::eventFilter(watched, event);
			}
			QDialog* dialog = qobject_cast<QDialog*>(watched);
			if (!dialog || !dialog->isWindow() || !m_window)
			{
				return QObject::eventFilter(watched, event);
			}

			if (QProgressDialog* job = qobject_cast<QProgressDialog*>(dialog))
			{
				if (event->type() == QEvent::Show)
				{
					if (!m_started.contains(job))
					{
						m_started[job].start();
					}
					placeJob(job);
					// (again once it has its final size)
					QTimer::singleShot(0, job, [this, job]()
					                   { placeJob(job); });
				}
				else if (m_started.contains(job))
				{
					jobEnded(job, m_started.take(job).elapsed());
				}
			}
			else if (event->type() == QEvent::Show && dialog->isModal() && !ccShellDialogs::IsSkipped(dialog) && !qEnvironmentVariableIsSet("CC_SHELL_NO_DOCK"))
			{
				// (after the tidy-up of the dialog, which changes its size on the same event)
				QPointer<QDialog> shown(dialog);
				QTimer::singleShot(0, this, [this, shown]()
				                   {
					                   if (shown && shown->isVisible())
					                   {
						                   dock(shown);
					                   } });
			}
			return QObject::eventFilter(watched, event);
		}

	  private:
		//! A parameter dialog: against the right edge of the main window, below its top
		void dock(QDialog* dialog)
		{
			const QRect main  = m_window->geometry();
			const QSize frame = dialog->frameGeometry().size();
			// (a dialog too big for the side of the window stays where Qt centred it)
			if (frame.width() > main.width() / 2 || frame.height() > main.height() - 2 * c_margin)
			{
				return;
			}
			dialog->move(main.right() - c_margin - frame.width(), main.top() + c_margin);
			report("dialog", dialog);
		}

		//! A progress window: bottom right, above the status strip
		void placeJob(QProgressDialog* job)
		{
			const QRect main  = m_window->geometry();
			const QSize frame = job->frameGeometry().size();
			const int   strip = m_window->statusBar() ? m_window->statusBar()->height() : 0;
			job->move(main.right() - c_margin - frame.width(), main.bottom() - strip - c_margin - frame.height());
			report("job", job);
		}

		//! (test: CC_SHELL_DOCK_LOG prints where a window was put, and where the main window is)
		void report(const char* what, QWidget* placed)
		{
			if (qEnvironmentVariableIsSet("CC_SHELL_DOCK_LOG"))
			{
				const QRect at   = placed->frameGeometry();
				const QRect main = m_window->geometry();
				fprintf(stderr, "DOCK %s '%s' at %d,%d %dx%d; main window %d,%d %dx%d\n", what, qPrintable(placed->windowTitle()), at.x(), at.y(), at.width(), at.height(), main.x(), main.y(), main.width(), main.height());
			}
		}

		void jobEnded(QProgressDialog* job, qint64 milliseconds)
		{
			// (instant jobs are not worth a line)
			if (!m_lastJob || milliseconds < 400)
			{
				return;
			}
			QString name = job->windowTitle().trimmed();
			if (name.isEmpty())
			{
				name = job->labelText().section('\n', 0, 0).trimmed();
			}
			if (name.isEmpty())
			{
				name = QObject::tr("Job");
			}
			const double  seconds = milliseconds / 1000.0;
			const QString time    = seconds < 60.0 ? QObject::tr("%1 s").arg(seconds, 0, 'f', 1) : QObject::tr("%1 min %2 s").arg(static_cast<int>(seconds) / 60).arg(static_cast<int>(seconds) % 60);
			m_lastJob->setText(job->wasCanceled() ? QObject::tr("Last job: %1, cancelled after %2").arg(name, time) : QObject::tr("Last job: %1, %2").arg(name, time));
			m_lastJob->setVisible(true);
		}

		QPointer<QMainWindow>                  m_window;
		QPointer<QLabel>                       m_lastJob;
		QHash<QProgressDialog*, QElapsedTimer> m_started;
	};
} // namespace

void ccShellDock::Install(QMainWindow* window)
{
	if (!window || !ccShell::Enabled() || window->findChild<QLabel*>("shellStatusJob"))
	{
		return;
	}
	QLabel* lastJob = new QLabel(window->statusBar());
	lastJob->setObjectName("shellStatusJob");
	lastJob->hide();
	window->statusBar()->insertPermanentWidget(0, lastJob);
	qApp->installEventFilter(new Watcher(window, lastJob));
}
