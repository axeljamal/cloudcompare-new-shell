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

#ifndef Q_FIGURE_EXPORT_PLUGIN_HEADER
#define Q_FIGURE_EXPORT_PLUGIN_HEADER

#include "ccStdPluginInterface.h"

// Qt
#include <QImage>
#include <QString>

//! Saves the current 3D view as a figure for a report
/** The figure is the view as rendered (optionally with its overlay items: scale bar,
    colour legend, trihedron), with a title above and a caption below, on a page of a
    chosen colour. It is saved as PNG, JPEG or PDF.
**/
class qFigureExport : public QObject
    , public ccStdPluginInterface
{
	Q_OBJECT
	Q_INTERFACES(ccPluginInterface ccStdPluginInterface)

	Q_PLUGIN_METADATA(IID "cccorp.cloudcompare.plugin.qFigureExport" FILE "../info.json")

  public:
	//! What goes into a figure
	struct Options
	{
		//! Title, above the view (may be empty)
		QString title;
		//! Caption, below the view (may be empty)
		QString caption;
		//! Rendering zoom, relative to the size of the view on screen
		float zoom = 2.0f;
		//! Whether the overlay items of the view are drawn (scale bar, colour legend...)
		bool overlayItems = true;
		//! Whether the page is white (for print) or takes the background colour of the view
		bool whitePage = true;
	};

	//! Default constructor
	explicit qFigureExport(QObject* parent = nullptr);

	~qFigureExport() override = default;

	// inherited from ccStdPluginInterface
	void            onNewSelection(const ccHObject::Container& selectedEntities) override;
	QList<QAction*> getActions() override;

	//! Lays out a rendered view with its title and caption on a page
	static QImage Compose(const QImage& view, const Options& options);

	//! Saves a figure (the format follows the extension: .png, .jpg or .pdf)
	static bool Save(const QImage& figure, const QString& filename);

  protected:
	//! Slot called when the action is triggered
	void doAction();

	//! Associated action
	QAction* m_action;
};

#endif // Q_FIGURE_EXPORT_PLUGIN_HEADER
