// ##########################################################################
// #                                                                        #
// #                 CLOUDCOMPARE PLUGIN: qFigureExport                     #
// #                                                                        #
// #  This program is free software; you can redistribute it and/or modify  #
// #  it under the terms of the GNU General Public License as published by  #
// #  the Free Software Foundation; version 2 of the License.               #
// #                                                                        #
// #  This program is distributed in the hope that it will be useful,       #
// #  but WITHOUT ANY WARRANTY; without even the implied warranty of        #
// #  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         #
// #  GNU General Public License for more details.                          #
// #                                                                        #
// #                       COPYRIGHT: Marea Dvipa                           #
// #                                                                        #
// ##########################################################################

#include "qFigureExport.h"

#include "ccFigureExportDlg.h"

// qCC_db
#include <ccHObject.h>

// qCC_glWindow
#include <ccGLWindowInterface.h>

// Qt
#include <QAction>
#include <QDate>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMainWindow>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QSettings>

//! Resolution a PDF page is sized for: the figure keeps its pixels and gets a physical size
static const int PDF_DOTS_PER_INCH = 150;

qFigureExport::qFigureExport(QObject* parent)
    : QObject(parent)
    , ccStdPluginInterface(":/CC/plugin/qFigureExport/info.json")
    , m_action(nullptr)
{
}

void qFigureExport::onNewSelection(const ccHObject::Container& selectedEntities)
{
	// (the figure shows the whole view: nothing has to be selected)
	Q_UNUSED(selectedEntities);
}

QList<QAction*> qFigureExport::getActions()
{
	if (!m_action)
	{
		m_action = new QAction(tr("Export figure..."), this);
		m_action->setToolTip(getDescription());
		m_action->setIcon(getIcon());
		connect(m_action, &QAction::triggered, this, &qFigureExport::doAction);
	}

	return {m_action};
}

QImage qFigureExport::Compose(const QImage& view, const Options& options)
{
	if (view.isNull())
	{
		return {};
	}

	// the page takes the colour of the view (its corner pixel) or is white, and the text
	// takes whichever of dark or light reads on it
	const QColor page     = options.whitePage ? QColor(Qt::white) : view.pixelColor(1, 1);
	const bool   darkPage = page.lightness() < 128;
	const QColor ink      = darkPage ? QColor(0xFA, 0xF9, 0xF5) : QColor(0x14, 0x14, 0x13);
	const QColor softInk  = darkPage ? QColor(0xB4, 0xB2, 0xA8) : QColor(0x5E, 0x5D, 0x59);

	// everything scales with the width of the view, so a figure looks the same at any size
	const int width  = view.width();
	const int margin = std::max(16, width / 40);

	QFont titleFont;
	titleFont.setPixelSize(std::max(14, width / 42));
	titleFont.setWeight(QFont::DemiBold);
	QFont captionFont;
	captionFont.setPixelSize(std::max(10, width / 72));

	const int   textFlags = Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap;
	const QRect textBounds(0, 0, width, 100000);
	const int   titleHeight   = options.title.isEmpty() ? 0 : QFontMetrics(titleFont).boundingRect(textBounds, textFlags, options.title).height();
	const int   captionHeight = options.caption.isEmpty() ? 0 : QFontMetrics(captionFont).boundingRect(textBounds, textFlags, options.caption).height();

	int height = margin + view.height() + margin;
	if (titleHeight > 0)
	{
		height += titleHeight + margin / 2;
	}
	if (captionHeight > 0)
	{
		height += captionHeight + margin / 2;
	}

	QImage figure(width + 2 * margin, height, QImage::Format_RGB32);
	figure.fill(page);

	QPainter painter(&figure);
	painter.setRenderHint(QPainter::TextAntialiasing);

	int y = margin;
	if (titleHeight > 0)
	{
		painter.setFont(titleFont);
		painter.setPen(ink);
		painter.drawText(QRect(margin, y, width, titleHeight), textFlags, options.title);
		y += titleHeight + margin / 2;
	}

	painter.drawImage(margin, y, view);
	if (options.whitePage)
	{
		// (a hairline keeps a light view from running into the white page)
		painter.setPen(QPen(QColor(0xC8, 0xC6, 0xBE), std::max(1, width / 1600)));
		painter.setBrush(Qt::NoBrush);
		painter.drawRect(margin, y, view.width() - 1, view.height() - 1);
	}
	y += view.height() + margin / 2;

	if (captionHeight > 0)
	{
		painter.setFont(captionFont);
		painter.setPen(softInk);
		painter.drawText(QRect(margin, y, width, captionHeight), textFlags, options.caption);
	}

	return figure;
}

bool qFigureExport::Save(const QImage& figure, const QString& filename)
{
	if (figure.isNull() || filename.isEmpty())
	{
		return false;
	}

	if (QFileInfo(filename).suffix().compare(QLatin1String("pdf"), Qt::CaseInsensitive) != 0)
	{
		return figure.save(filename);
	}

	// PDF: one page of exactly the size of the figure
	QPdfWriter writer(filename);
	writer.setResolution(PDF_DOTS_PER_INCH);
	writer.setPageSize(QPageSize(QSizeF(figure.width(), figure.height()) / PDF_DOTS_PER_INCH, QPageSize::Inch));
	writer.setPageMargins(QMarginsF(0, 0, 0, 0));

	QPainter painter;
	if (!painter.begin(&writer))
	{
		return false;
	}
	painter.drawImage(QRect(0, 0, writer.width(), writer.height()), figure);
	return painter.end();
}

void qFigureExport::doAction()
{
	if (!m_app)
	{
		return;
	}

	ccGLWindowInterface* view = m_app->getActiveGLWindow();
	if (!view)
	{
		m_app->dispToConsole(tr("[qFigureExport] There is no 3D view to export"), ccMainAppInterface::ERR_CONSOLE_MESSAGE);
		return;
	}

	// the dialog opens with the name of what is selected as the title, and a caption that
	// says what the figure shows and when it was made
	Options     options;
	QStringList names;
	for (const ccHObject* entity : m_app->getSelectedEntities())
	{
		if (entity)
		{
			names << entity->getName();
		}
	}
	options.title   = names.isEmpty() ? QString() : names.first();
	options.caption = tr("%1 - CloudCompare, %2").arg(names.isEmpty() ? tr("3D view") : names.join(QStringLiteral(", ")), QDate::currentDate().toString(Qt::ISODate));

	QString filename = qEnvironmentVariable("CC_FIGURE_EXPORT_AUTO"); // (test: export with the defaults, no dialog)
	if (filename.isEmpty())
	{
		ccFigureExportDlg dialog(QSize(view->glWidth(), view->glHeight()), options, m_app->getMainWindow());
		if (dialog.exec() != QDialog::Accepted)
		{
			return;
		}
		options = dialog.options();

		QSettings settings;
		settings.beginGroup(QStringLiteral("qFigureExport"));
		const QString folder   = settings.value(QStringLiteral("folder"), QDir::homePath()).toString();
		QString       baseName = options.title.isEmpty() ? tr("figure") : options.title;
		baseName.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("_"));

		filename = QFileDialog::getSaveFileName(m_app->getMainWindow(),
		                                        tr("Save figure"),
		                                        QDir(folder).filePath(baseName + QStringLiteral(".png")),
		                                        tr("PNG image (*.png);;JPEG image (*.jpg);;PDF document (*.pdf)"));
		if (filename.isEmpty())
		{
			return;
		}
		settings.setValue(QStringLiteral("folder"), QFileInfo(filename).absolutePath());
	}

	// (features are not scaled with the zoom: lines and points keep their look, text stays readable)
	const QImage rendered = view->renderToImage(options.zoom, false, options.overlayItems, true);
	if (rendered.isNull())
	{
		m_app->dispToConsole(tr("[qFigureExport] The view could not be rendered (not enough memory?)"), ccMainAppInterface::ERR_CONSOLE_MESSAGE);
		return;
	}

	if (Save(Compose(rendered, options), filename))
	{
		m_app->dispToConsole(tr("[qFigureExport] Figure saved: %1").arg(filename), ccMainAppInterface::STD_CONSOLE_MESSAGE);
	}
	else
	{
		m_app->dispToConsole(tr("[qFigureExport] The figure could not be saved: %1").arg(filename), ccMainAppInterface::ERR_CONSOLE_MESSAGE);
	}
}
