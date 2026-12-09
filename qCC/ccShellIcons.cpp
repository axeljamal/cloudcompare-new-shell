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

#include "ccShellIcons.h"

// Qt
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QEvent>
#include <QFile>
#include <QHash>
#include <QIconEngine>
#include <QImage>
#include <QPainter>
#include <QDirIterator>
#include <QFileInfo>
#include <QAbstractProxyModel>
#include <QLineEdit>
#include <QStandardItemModel>
#include <QAbstractItemView>
#include <QPixmap>
#include <QRegularExpression>
#include <QSvgRenderer>
#include <QToolButton>
#include <QWidget>

namespace
{
	QColor s_normal(20, 20, 19);
	QColor s_disabled(94, 93, 89);

	// Shared shapes ($c = the icon colour, for the few filled parts)
	const char c_cube[]    = "<path d='M4 8l8-4 8 4v8l-8 4-8-4zM4 8l8 4 8-4M12 12v8'/>";
	const char c_folder[]  = "<path d='M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z'/>";
	const char c_dots[]    = "<g fill='$c' stroke='none'><circle cx='6' cy='7' r='1.8'/><circle cx='12' cy='5' r='1.8'/><circle cx='18' cy='8' r='1.8'/><circle cx='8' cy='13' r='1.8'/><circle cx='15' cy='12.5' r='1.8'/><circle cx='5' cy='18.5' r='1.8'/><circle cx='11.5' cy='19' r='1.8'/><circle cx='18.5' cy='17.5' r='1.8'/></g>";
	const char c_mesh[]    = "<path d='M4 19L12 4l8 15zM8 11.5h8M12 19l-4-7.5M12 19l4-7.5'/>";
	const char c_lock[]    = "<rect x='5' y='11' width='14' height='9' rx='2'/><path d='M8 11V8a4 4 0 0 1 8 0v3'/>";
	const char c_badge[]   = "<rect x='14.5' y='17' width='8' height='5.5' rx='1.2' fill='$c' stroke='none'/><path d='M16.5 17v-1.4a2 2 0 0 1 4 0V17'/>";
	const char c_bars[]    = "<path d='M4 20V10M10 20V4M16 20v-8M22 20H2'/>";
	const char c_bell[]    = "<path d='M2 19c5 0 6-14 10-14s5 14 10 14'/>";
	const char c_funnel[]  = "<path d='M4 5h16l-6 8v6l-4-2v-4z'/>";
	const char c_trash[]   = "<path d='M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 11v6M14 11v6'/>";
	const char c_sphere[]  = "<circle cx='12' cy='12' r='8'/><path d='M4 12c0 2 3.6 3.5 8 3.5s8-1.5 8-3.5'/>";
	const char c_camera[]  = "<path d='M4 8h3l2-3h6l2 3h3v11H4z'/><circle cx='12' cy='13' r='3.5'/>";
	const char c_target[]  = "<circle cx='12' cy='12' r='6'/><path d='M12 2v6M12 16v6M2 12h6M16 12h6'/>";
	const char c_search[]  = "<circle cx='11' cy='11' r='6.5'/><path d='M16 16l5 5'/>";
	const char c_swap[]    = "<path d='M8 4v16M8 4l-3 3M8 4l3 3M16 20V4M16 20l-3-3M16 20l3-3'/>";
	const char c_move[]    = "<path d='M12 3v18M3 12h18M12 3l-3 3M12 3l3 3M12 21l-3-3M12 21l3-3M3 12l3-3M3 12l3 3M21 12l-3-3M21 12l-3 3'/>";
	const char c_scissor[] = "<circle cx='6' cy='18' r='2.5'/><circle cx='18' cy='18' r='2.5'/><path d='M7.5 16L18 4M16.5 16L6 4'/>";
	const char c_crop[]    = "<path d='M6 2v16h16M2 6h16v16'/>";
	const char c_layers[]  = "<path d='M4 7l8-4 8 4-8 4zM4 12l8 4 8-4M4 17l8 4 8-4'/>";
	const char c_compare[] = "<path d='M8 4v16M16 4v16M8 8h8M8 16h8'/>";
	const char c_save[]    = "<path d='M12 4v11M7 11l5 5 5-5M4 20h16'/>";
	const char c_ruler[]   = "<path d='M3 16L16 3l5 5L8 21zM7 12l2 2M10 9l2 2M13 6l2 2'/>";
	const char c_undo[]    = "<path d='M4 9h10a5 5 0 0 1 0 10H9M4 9l4-4M4 9l4 4'/>";
	const char c_reset[]   = "<path d='M4 12a8 8 0 1 0 2.5-5.8M4 4v5h5'/>";
	const char c_dashRect[] = "<rect x='4' y='6' width='16' height='12' rx='1' stroke-dasharray='3 2.5'/>";

	//! Cube with one face filled (views)
	QByteArray CubeFace(const char* face, const char* opacity)
	{
		return QByteArray("<path d='") + face + "' fill='$c' fill-opacity='" + opacity + "' stroke='none'/>" + c_cube;
	}

	const QHash<QString, QByteArray>& Bodies()
	{
		static const QHash<QString, QByteArray> s_bodies = []()
		{
			const char top[]   = "M4 8l8-4 8 4-8 4z";
			const char left[]  = "M4 8l8 4v8l-8-4z";
			const char right[] = "M12 12l8-4v8l-8 4z";

			QHash<QString, QByteArray> b;

			// --- scene list -------------------------------------------------
			b["dbHObjectSymbol"]         = c_folder;
			b["dbCloudSymbol"]           = c_dots;
			b["dbMeshSymbol"]            = c_mesh;
			b["dbSubMeshSymbol"]         = QByteArray("<path d='M8 11.5h8l-4 7.5z' fill='$c' stroke='none'/>") + c_mesh;
			b["dbMiscGeomSymbol"]        = "<rect x='3' y='10' width='10' height='10' rx='1'/><circle cx='15' cy='9' r='5'/>";
			b["dbPolylineSymbol"]        = "<path d='M4 18l5-9 5 5 6-9'/><g fill='$c' stroke='none'><circle cx='4' cy='18' r='1.6'/><circle cx='9' cy='9' r='1.6'/><circle cx='14' cy='14' r='1.6'/><circle cx='20' cy='5' r='1.6'/></g>";
			b["dbOctreeSymbol"]          = "<rect x='4' y='4' width='16' height='16' rx='1'/><path d='M12 4v16M4 12h16M12 8h8M16 4v8'/>";
			b["dbImageSymbol"]           = "<rect x='3' y='5' width='18' height='14' rx='2'/><circle cx='8.5' cy='10' r='1.5'/><path d='M21 16l-5-5-8 8'/>";
			b["dbCalibratedImageSymbol"] = "<rect x='3' y='5' width='18' height='14' rx='2'/><path d='M12 8v8M8 12h8'/><circle cx='12' cy='12' r='2.5'/>";
			b["dbGBLSensorSymbol"]       = "<rect x='8' y='3' width='8' height='8' rx='1.5'/><path d='M12 11v10M12 14l-5 7M12 14l5 7'/>";
			b["dbCamSensorSymbol"]       = c_camera;
			b["dbMaterialSymbol"]        = "<circle cx='12' cy='12' r='8'/><path d='M8 10a5 5 0 0 1 4-3.5'/>";
			b["dbContainerSymbol"]       = c_cube;
			b["dbLabelSymbol"]           = "<path d='M3 12V4h8l10 10-8 8z'/><circle cx='7.5' cy='8.5' r='1.3' fill='$c' stroke='none'/>";
			b["dbViewportSymbol"]        = "<path d='M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z'/><circle cx='12' cy='12' r='2.8'/>";
			b["dbAreaLabelSymbol"]       = c_dashRect;
			b["dbCircle"]                = "<circle cx='12' cy='12' r='8'/>";
			b["dbCoordinateSystem"]      = "<path d='M5 19V5M5 19h14M5 19l8-6M3 7l2-2 2 2M17 17l2 2-2 2'/>";
			b["dbLockSymbol"]            = c_lock;
			for (const char* name : {"dbHObjectSymbol", "dbCloudSymbol", "dbMiscGeomSymbol", "dbMeshSymbol", "dbSubMeshSymbol", "dbOctreeSymbol", "dbContainerSymbol"})
			{
				b[QString(name) + "Locked"] = b[name] + c_badge;
			}

			// --- primitives -------------------------------------------------
			b["primBox"]      = c_cube;
			b["primSphere"]   = c_sphere;
			b["smallSphere"]  = c_sphere;
			b["primCylinder"] = "<ellipse cx='12' cy='6' rx='7' ry='3'/><path d='M5 6v12c0 1.7 3.1 3 7 3s7-1.3 7-3V6'/>";
			b["primCone"]     = "<ellipse cx='12' cy='18' rx='7' ry='3'/><path d='M5 18L12 3l7 15'/>";
			b["primPlane"]    = "<path d='M3 16l6-9h12l-6 9z'/>";
			b["primTorus"]    = "<ellipse cx='12' cy='12' rx='9' ry='5.5'/><ellipse cx='12' cy='11.5' rx='3.5' ry='1.5'/>";
			b["primDish"]     = "<ellipse cx='12' cy='9' rx='9' ry='3'/><path d='M3 9c0 5 4 9 9 9s9-4 9-9'/>";

			// --- tool overlays (small buttons) ------------------------------
			b["smallValidate"]        = "<path d='M5 12.5l4.5 4.5L19 7.5'/>";
			b["smallCancel"]          = "<path d='M6 6l12 12M18 6L6 18'/>";
			b["smallPause"]           = "<path d='M8 5v14M16 5v14'/>";
			b["smallReset"]           = c_reset;
			b["smallRevert"]          = c_undo;
			b["restore"]              = c_undo;
			b["smallTrash"]           = c_trash;
			b["smallBasket"]          = "<path d='M3 9h18l-2 11H5zM8 9l4-6 4 6'/>";
			b["smallCSVFile"]         = "<path d='M6 3h8l4 4v14H6zM14 3v4h4M9 12h6M9 16h6'/>";
			b["exportIconSmall"]      = "<path d='M12 15V4M8 8l4-4 4 4M5 14v6h14v-6'/>";
			b["smallPointDistance"]   = "<path d='M6.5 16.5l11-9'/><circle cx='5' cy='18' r='2'/><circle cx='19' cy='6' r='2'/>";
			b["smallPointProperties"] = "<circle cx='12' cy='12' r='2' fill='$c' stroke='none'/><path d='M12 3v5M12 16v5M3 12h5M16 12h5'/>";
			b["smallPointsAngle"]     = "<path d='M4 19h16M4 19L16 5M11 19a7 7 0 0 0-2.2-5.1'/>";
			b["smallPolygonSelect"]   = "<path d='M5 8l7-4 7 6-3 9H7z' stroke-dasharray='3 2.5'/>";
			b["smallRectangleSelect"] = c_dashRect;
			b["smallSegmentIn"]       = "<rect x='4' y='4' width='16' height='16' rx='2' stroke-dasharray='3 2.5'/><rect x='8.5' y='8.5' width='7' height='7' fill='$c' stroke='none'/>";
			b["smallSegmentOut"]      = "<path d='M4 4h16v16H4zM9 9v6h6V9z' fill='$c' fill-rule='evenodd' stroke='none'/>";
			b["swapIconSmall"]        = c_swap;
			b["ccSwapUpDown"]         = c_swap;
			b["unfoldSmall"]          = "<path d='M6 9l6 6 6-6'/>";
			b["square"]               = "<rect x='5' y='5' width='14' height='14' rx='1'/>";
			b["lockedAxis"]           = c_lock;

			// --- general ----------------------------------------------------
			b["ccPlus"]        = "<path d='M12 5v14M5 12h14'/>";
			// --- plugin dialogs and plugin commands (resources under :/CC/plugin/<name>/images) ---
			b["std_plugin"]        = "<path d='M9 4h3v2.2a1.8 1.8 0 1 0 3 0V4h4v5h-2.2a1.8 1.8 0 1 0 0 3H19v7h-5v-2.2a1.8 1.8 0 1 0-3 0V19H5v-5h2.2a1.8 1.8 0 1 0 0-3H5V4z'/>";
			b["gl_plugin"]         = "<circle cx='12' cy='12' r='8'/><path d='M12 4a8 8 0 0 1 0 16z' fill='$c' stroke='none'/>";
			b["io_plugin"]         = "<path d='M4 9h13M13 5l4 4-4 4M20 15H7M11 11l-4 4 4 4'/>";
			b["iconSwap"]          = c_swap;
			b["iconLoad"]          = c_folder;
			b["iconSave"]          = c_save;
			b["iconCreate"]        = "<path d='M12 5v14M5 12h14'/>";
			b["iconClassify"]      = "<path d='M4 6h7v5H4zM13 13h7v5h-7z'/><path d='M11 8.5h4.5V13M13 15.5H8.5V11'/>";
			b["ccSmallValidate"]   = "<path d='M5 12.5l4.5 4.5L19 7.5'/>";
			b["ccCancel"]          = "<path d='M6 6l12 12M18 6L6 18'/>";
			b["ccStart"]           = "<path d='M8 5l11 7-11 7z'/>";
			b["ccSmallPause"]      = "<path d='M8 5v14M16 5v14'/>";
			b["icon_delete"]       = c_trash;
			b["warning"]           = "<path d='M12 4l9 16H3z'/><path d='M12 10v5M12 17.5v.5'/>";
			b["mapIcon"]           = "<path d='M3 6l6-2 6 2 6-2v14l-6 2-6-2-6 2z'/><path d='M9 4v14M15 6v14'/>";
			b["extractKD"]         = "<rect x='4' y='4' width='16' height='16' rx='1'/><path d='M11 4v16M11 12h9M4 9h7'/>";
			b["extractFM"]         = "<circle cx='12' cy='12' r='2'/><path d='M12 5a7 7 0 0 1 7 7M12 19a7 7 0 0 1-7-7'/><path d='M12 2.5a9.5 9.5 0 0 1 9.5 9.5' opacity='.5'/>";
			b["shpFile"]           = "<path d='M6 3h8l4 4v14H6z'/><path d='M14 3v4h4'/><path d='M9 17l2-5 4 1.5-1 3.5z'/>";
			b["csvFile"]           = "<path d='M6 3h8l4 4v14H6z'/><path d='M14 3v4h4'/><path d='M9 12h6M9 15h6M9 18h6'/>";
			b["classifIcon"]       = "<circle cx='12' cy='12' r='8'/><path d='M12 12V4M12 12l6.9 4M12 12l-6.9 4'/>";
			b["stereogram"]        = "<circle cx='12' cy='12' r='8'/><path d='M4 12h16M12 4v16'/><path d='M12 4a12 12 0 0 1 0 16M12 4a12 12 0 0 0 0 16'/>";
			b["icon_rgb"]          = "<circle cx='12' cy='9' r='4.5'/><circle cx='9' cy='14.5' r='4.5'/><circle cx='15' cy='14.5' r='4.5'/>";
			b["icon_hsv"]          = "<circle cx='12' cy='12' r='8'/><circle cx='12' cy='12' r='3'/><path d='M12 4v5M19 16l-4.4-2.5M5 16l4.4-2.5'/>";
			b["icon_scalar"]       = "<path d='M4 18V6M4 18h16'/><path d='M7 15l4-5 3 3 5-6'/>";
			b["icon_quantif_h"]    = "<path d='M4 19h16'/><path d='M6 19v-5h3v5M10.5 19V8h3v11M15 19v-8h3v8'/>";
			b["icon_quantif_k"]    = "<g fill='$c' stroke='none'><circle cx='7' cy='8' r='1.5'/><circle cx='10' cy='6.5' r='1.5'/><circle cx='8.5' cy='11' r='1.5'/><circle cx='15' cy='15' r='1.5'/><circle cx='18' cy='17' r='1.5'/><circle cx='16.5' cy='12.5' r='1.5'/></g><circle cx='8.5' cy='8.5' r='5'/><circle cx='16.5' cy='15' r='5'/>";
			b["loadProfileIcon"]   = "<path d='M4 20V4'/><path d='M4 6c6 0 6 5 3 7s-1 6 5 6'/><path d='M17 4v8M14 9l3 3 3-3'/>";
			b["distToProfileIcon"] = "<path d='M5 20V4'/><path d='M5 6c5 1 5 5 3 7s0 6 4 6'/><path d='M11 11h8M16 8l3 3-3 3'/>";
			b["createMapIcon"]     = "<rect x='3' y='5' width='18' height='14' rx='1.5'/><path d='M3 10h18M3 14.5h18M9 5v14M15 5v14'/>";

			b["ccMinus"]       = "<path d='M5 12h14'/>";
			b["ccOpen"]        = c_folder;
			b["ccSave"]        = c_save;
			b["ccSaveProject"] = "<path d='M5 4h11l3 3v13H5zM8 4v5h7V4M8 20v-6h8v6'/>";
			b["ccExit"]        = "<path d='M10 4H5v16h5M14 8l4 4-4 4M18 12H9'/>";
			b["ccDelete"]      = c_trash;
			b["ccGear"]        = "<circle cx='12' cy='12' r='3'/><circle cx='12' cy='12' r='7'/><path d='M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9l2.1 2.1M17 17l2.1 2.1M4.9 19.1L7 17M17 7l2.1-2.1'/>";
			b["gearIcon"]      = b["ccGear"];
			b["ccPencil"]      = "<path d='M4 20l1-4L16 5l3 3L8 19zM14 7l3 3'/>";
			b["ccClone"]       = "<rect x='8' y='8' width='12' height='12' rx='2'/><path d='M16 8V6a2 2 0 0 0-2-2H6a2 2 0 0 0-2 2v8a2 2 0 0 0 2 2h2'/>";
			b["ccMerge"]       = "<path d='M6 4v5a6 6 0 0 0 6 6v5M18 4v5a6 6 0 0 1-6 6M9 17l3 3 3-3'/>";
			b["ccConsole"]     = "<path d='M4 6l6 6-6 6M12 18h8'/>";
			b["clipboard"]     = "<rect x='6' y='5' width='12' height='16' rx='2'/><path d='M9 5V3h6v2'/>";
			b["search"]        = c_search;
			b["hashtag"]       = "<path d='M9 4L7 20M17 4l-2 16M4 9h17M3 15h17'/>";
			b["monitor"]       = "<rect x='3' y='4' width='18' height='12' rx='2'/><path d='M8 20h8M12 16v4'/>";
			b["photo-camera"]  = c_camera;

			// --- views ------------------------------------------------------
			b["ccZoomIn"]                    = QByteArray(c_search) + "<path d='M11 8v6M8 11h6'/>";
			b["ccGlobalZoom"]                = "<path d='M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5'/><circle cx='12' cy='12' r='2' fill='$c' stroke='none'/>";
			b["ccFullScreen"]                = "<path d='M9 4H4v5M15 4h5v5M9 20H4v-5M15 20h5v-5M4 4l6 6M20 4l-6 6M4 20l6-6M20 20l-6-6'/>";
			b["ccViewZpos"]                  = CubeFace(top, "1");
			b["ccViewZneg"]                  = CubeFace(top, ".3");
			b["ccViewYneg"]                  = CubeFace(left, "1");
			b["ccViewYpos"]                  = CubeFace(left, ".3");
			b["ccViewXpos"]                  = CubeFace(right, "1");
			b["ccViewXneg"]                  = CubeFace(right, ".3");
			b["ccViewIso1"]                  = CubeFace("M4 8l8-4 8 4v8l-8 4-8-4z", ".25");
			b["ccViewIso2"]                  = QByteArray(c_cube) + "<circle cx='12' cy='12' r='1.8' fill='$c' stroke='none'/>";
			b["ccOrthoMode32"]               = "<rect x='4' y='5' width='16' height='14' rx='1'/><path d='M4 12h16M12 5v14'/>";
			b["ccCenteredPerspective32"]     = "<path d='M3 20l5-16h8l5 16zM5.500 12h13M12 4v16'/>";
			b["ccViewerBasedPerspective32"]  = "<path d='M3 12l8-5v10zM11 9l9-4M11 15l9 4M20 5v14'/>";
			b["ccPivotOn"]                   = "<circle cx='12' cy='12' r='7'/><circle cx='12' cy='12' r='2.2' fill='$c' stroke='none'/>";
			b["ccPivotOff"]                  = "<circle cx='12' cy='12' r='7'/><path d='M5 19L19 5'/>";
			b["ccPivotAuto"]                 = "<circle cx='12' cy='12' r='7' stroke-dasharray='3 2.5'/><circle cx='12' cy='12' r='2.2' fill='$c' stroke='none'/>";
			b["ccPickCenter"]                = c_target;
			b["ccPickCenterAuto"]            = "<circle cx='12' cy='12' r='6' stroke-dasharray='3 2.5'/><path d='M12 2v6M12 16v6M2 12h6M16 12h6'/>";
			b["ccSunLight"]                  = "<circle cx='12' cy='12' r='4'/><path d='M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9l2.1 2.1M17 17l2.1 2.1M4.9 19.1L7 17M17 7l2.1-2.1'/>";
			b["ccLightParams"]               = "<path d='M9 18h6M10 21h4M8 14a6 6 0 1 1 8 0c-.7.7-1 1.500-1 2.500H9c0-1-.3-1.800-1-2.500z'/>";
			b["ccStereo"]                    = "<path d='M3 9h18v5a3 3 0 0 1-3 3h-2l-2-3h-4l-2 3H6a3 3 0 0 1-3-3z'/>";
			b["ccPointSize"]                 = "<circle cx='6.5' cy='16' r='2' fill='$c' stroke='none'/><circle cx='15.5' cy='10' r='5.5'/>";

			// --- tools ------------------------------------------------------
			b["ccPointPicking"]              = "<path d='M5 3l10 7-4.500 1 2.500 5.500-2 1-2.500-5.500L5 15z'/><circle cx='19' cy='18' r='1.8' fill='$c' stroke='none'/>";
			b["ccPointListPicking"]          = "<g fill='$c' stroke='none'><circle cx='5' cy='6' r='1.6'/><circle cx='5' cy='12' r='1.6'/><circle cx='5' cy='18' r='1.6'/></g><path d='M10 6h10M10 12h10M10 18h10'/>";
			b["ccSegment"]                   = c_scissor;
			b["ccClippingBox"]               = c_crop;
			b["ccClippingBoxSingleExport"]   = QByteArray(c_crop) + "<path d='M10 10h5v5h-5z'/>";
			b["ccClippingBoxMultExport"]     = QByteArray(c_crop) + "<path d='M9 9h3v3H9zM13 13h3v3h-3z'/>";
			b["ccInteractiveTransformation"] = c_move;
			b["ccRegister"]                  = c_layers;
			b["ccAlign"]                     = "<circle cx='5' cy='7' r='2'/><circle cx='19' cy='7' r='2'/><circle cx='5' cy='17' r='2'/><circle cx='19' cy='17' r='2'/><path d='M7 7h10M7 17h10'/>";
			b["ccCloudCloudDistance"]        = c_compare;
			b["ccCloudMeshDistance"]         = "<path d='M3 20l7-12 7 12z'/><circle cx='19' cy='5' r='1.8' fill='$c' stroke='none'/><path d='M17.500 7l-3 4.500' stroke-dasharray='2 2'/>";
			b["ccCloudPrimitiveDistance"]    = "<circle cx='9' cy='14' r='6'/><circle cx='19' cy='5' r='1.8' fill='$c' stroke='none'/><path d='M17.500 6.500l-3.500 3.500' stroke-dasharray='2 2'/>";
			b["ccHistogram"]                 = c_bars;
			b["ccComputeStat"]               = QByteArray(c_bell) + "<path d='M12 5v14' stroke-dasharray='2 2'/>";
			b["ccStatTest"]                  = QByteArray(c_bell) + "<path d='M17 19v-5'/>";
			b["ccGaussianFilter"]            = c_bell;
			b["ccBilateralFilter"]           = c_funnel;
			b["ccSORFilter"]                 = QByteArray(c_funnel) + "<circle cx='19' cy='18' r='1.6' fill='$c' stroke='none'/>";
			b["ccFilterByValue"]             = "<path d='M4 6h16M7 12h10M10 18h4'/>";
			b["noFilter"]                    = QByteArray(c_funnel) + "<path d='M4 20L20 4'/>";
			b["ccSampleCloud"]               = "<g fill='$c' stroke='none'><circle cx='6' cy='7' r='1.6'/><circle cx='17' cy='6' r='1.6'/><circle cx='11' cy='13' r='1.6'/><circle cx='6' cy='18' r='1.6'/><circle cx='18' cy='17' r='1.6'/></g>";
			b["ccSamplePoints"]              = "<path d='M4 19L12 4l8 15z'/><g fill='$c' stroke='none'><circle cx='12' cy='10' r='1.4'/><circle cx='9.500' cy='15.500' r='1.4'/><circle cx='14.500' cy='15.500' r='1.4'/></g>";
			b["ccLevel"]                     = "<rect x='3' y='9' width='18' height='6' rx='3'/><circle cx='12' cy='12' r='1.5'/>";
			b["ccGrid"]                      = "<path d='M4 4h16v16H4zM4 9.300h16M4 14.700h16M9.300 4v16M14.700 4v16'/>";
			b["ccGradient"]                  = "<path d='M3 19h18V7z'/>";
			b["ccSfArithmetic"]              = "<path d='M4 7h6M7 4v6M14 7h6M4.500 14.500l5 5M9.500 14.500l-5 5M14 15h6M14 19h6'/>";
			b["ccSFManager"]                 = "<path d='M4 6h16M4 12h16M4 18h16'/><g fill='$c' stroke='none'><circle cx='9' cy='6' r='2'/><circle cx='15' cy='12' r='2'/><circle cx='8' cy='18' r='2'/></g>";
			b["ccAddConstSF"]                = "<path d='M4 20V11M9 20V6M14 20v-6M2 20h14M19 4v6M16 7h6'/>";
			b["ccDeleteSF"]                  = "<path d='M4 20V11M9 20V6M14 20v-6M2 20h14M16.500 4.500l5 5M21.500 4.500l-5 5'/>";
			b["ccCCExtract"]                 = "<circle cx='7' cy='8' r='3.5'/><circle cx='17' cy='9' r='3'/><circle cx='11' cy='17' r='3.5'/>";
			b["ccUnstack"]                   = "<path d='M4 6l8-3 8 3-8 3zM4 12l8 3 8-3M4 18l8 3 8-3'/>";
			b["ccTracePolyline"]             = "<path d='M3 19l5-8 4 4 3-5'/><path d='M15 10l5-5 1.500 1.500-5 5-2.500 1z'/>";
			b["sectionExtraction"]           = "<path d='M3 18c4-11 14-11 18 0M3 18h18M12 4v16' /><path d='M12 4v16' stroke-dasharray='2 2'/>";
			b["orthoSections"]               = "<path d='M3 18c4-11 14-11 18 0M7 6v14M12 6v14M17 6v14'/>";

			// --- column types (text file import) ---------------------------
			b["typeXCoordinate"] = "<path d='M7 6l10 12M17 6L7 18'/>";
			b["typeYCoordinate"] = "<path d='M7 6l5 6 5-6M12 12v6'/>";
			b["typeZCoordinate"] = "<path d='M7 6h10L7 18h10'/>";
			b["typeNormal"]      = "<path d='M3 19c5-3 13-3 18 0M12 16V4M8 8l4-4 4 4'/>";
			b["typeRgbCcolor"]   = "<circle cx='9' cy='9' r='5'/><circle cx='15' cy='9' r='5'/><circle cx='12' cy='14.5' r='5'/>";
			b["typeGrayColor"]   = "<circle cx='12' cy='12' r='8'/><path d='M12 4a8 8 0 0 1 0 16z' fill='$c' stroke='none'/>";
			b["typeSF"]          = c_bars;
			b["typePositiveSF"]  = "<path d='M4 20V11M9 20V6M14 20v-6M2 20h14M19 4v6M16 7h6'/>";
			b["typeQuaternion"]  = QByteArray(c_reset) + "<circle cx='12' cy='12' r='1.8' fill='$c' stroke='none'/>";

			// --- short names used by the QML tool bar -----------------------
			b["open"]    = c_folder;
			b["save"]    = c_save;
			b["move"]    = c_move;
			b["cut"]     = c_scissor;
			b["crop"]    = c_crop;
			b["ruler"]   = c_ruler;
			b["align"]   = c_layers;
			b["compare"] = c_compare;

			return b;
		}();
		return s_bodies;
	}

	//! Paints a line icon in the current theme colours (so a theme change needs a repaint only)
	class LineIconEngine : public QIconEngine
	{
	  public:
		explicit LineIconEngine(const QString& name)
		    : m_name(name)
		{
		}

		void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State) override
		{
			QSvgRenderer renderer(ccShellIcons::Svg(m_name, mode == QIcon::Disabled ? s_disabled : s_normal));
			painter->save();
			painter->setRenderHint(QPainter::Antialiasing);
			if (mode == QIcon::Disabled)
			{
				painter->setOpacity(painter->opacity() * 0.55);
			}
			// keep the icon square inside the rectangle it is given
			const int side = std::min(rect.width(), rect.height());
			const QRect square(rect.x() + (rect.width() - side) / 2, rect.y() + (rect.height() - side) / 2, side, side);
			renderer.render(painter, square);
			painter->restore();
		}

		QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
		{
			QPixmap pixmap(size);
			pixmap.fill(Qt::transparent);
			QPainter painter(&pixmap);
			paint(&painter, QRect(QPoint(0, 0), size), mode, state);
			return pixmap;
		}

		QIconEngine* clone() const override
		{
			return new LineIconEngine(m_name);
		}

	  private:
		QString m_name;
	};

	//! Fingerprint of an icon's pixels (same source file -> same fingerprint)
	size_t Fingerprint(const QIcon& icon)
	{
		const QImage image = icon.pixmap(QSize(24, 24), 1.0).toImage().convertToFormat(QImage::Format_ARGB32);
		if (image.isNull())
		{
			return 0;
		}
		return qHashBits(image.constBits(), static_cast<size_t>(image.sizeInBytes()));
	}

	QHash<size_t, QString> s_byFingerprint; // classic icon pixels -> line icon name
	QHash<qint64, QIcon>   s_cache;         // classic icon (cache key) -> line icon

	//! Swaps the icons of every button as it is shown
	class IconSwapper : public QObject
	{
	  public:
		using QObject::QObject;

	  protected:
		bool eventFilter(QObject* watched, QEvent* event) override
		{
			if (event->type() == QEvent::Show)
			{
				// About 25 dialogs hard-code pure red in their own style sheet ("color: red",
				// "background-color: red"). Shown as they are, they clash with the theme and the
				// text is hard to read on the dark one: map them to the theme's warning colours.
				if (QWidget* widget = qobject_cast<QWidget*>(watched))
				{
					const QString sheet = widget->styleSheet();
					if (sheet.contains(QLatin1String("red")))
					{
						static const QRegularExpression fill(QStringLiteral("background-color\\s*:\\s*red\\b"));
						static const QRegularExpression ink(QStringLiteral("(?<![-\\w])color\\s*:\\s*red\\b"));
						const bool                      dark  = s_normal.lightness() > 128; // (light text = dark theme)
						QString                         fixed = sheet;
						fixed.replace(fill, QStringLiteral("background-color: #B5532F; border-color: #B5532F"));
						fixed.replace(ink, dark ? QStringLiteral("color: #F97066") : QStringLiteral("color: #B42318"));
						if (fixed != sheet)
						{
							widget->setStyleSheet(fixed);
						}
					}
				}

				if (QAbstractItemView* view = qobject_cast<QAbstractItemView*>(watched))
				{
					// (lists filled with items that carry their own picture, e.g. the plugin list)
					QAbstractItemModel* model = view->model();
					while (QAbstractProxyModel* proxy = qobject_cast<QAbstractProxyModel*>(model))
					{
						model = proxy->sourceModel();
					}
					if (QStandardItemModel* items = qobject_cast<QStandardItemModel*>(model))
					{
						for (int row = 0; row < items->rowCount(); ++row)
						{
							for (int column = 0; column < items->columnCount(); ++column)
							{
								QStandardItem* item = items->item(row, column);
								const QIcon    icon = item ? item->icon() : QIcon();
								if (!icon.isNull())
								{
									const QIcon themed = ccShellIcons::Themed(icon);
									if (themed.cacheKey() != icon.cacheKey())
									{
										item->setIcon(themed);
									}
								}
							}
						}
					}
				}
				else if (QLineEdit* edit = qobject_cast<QLineEdit*>(watched))
				{
					// (the magnifier of search fields)
					if (edit->placeholderText() == QString::fromUtf8("\xF0\x9F\x94\x8D")) // (a magnifier emoji stands in for an icon)
					{
						edit->setPlaceholderText(QObject::tr("Filter"));
						edit->addAction(ccShellIcons::Icon(QStringLiteral("search")), QLineEdit::LeadingPosition);
					}
					const QList<QAction*> actions = edit->actions();
					for (QAction* action : actions)
					{
						const QIcon icon = action->icon();
						if (!icon.isNull())
						{
							const QIcon themed = ccShellIcons::Themed(icon);
							if (themed.cacheKey() != icon.cacheKey())
							{
								action->setIcon(themed);
							}
						}
					}
				}
				else if (QComboBox* combo = qobject_cast<QComboBox*>(watched))
				{
					// (drop-down entries, e.g. the column types of the text file import)
					for (int i = 0; i < combo->count(); ++i)
					{
						const QIcon icon = combo->itemIcon(i);
						if (!icon.isNull())
						{
							const QIcon themed = ccShellIcons::Themed(icon);
							if (themed.cacheKey() != icon.cacheKey())
							{
								combo->setItemIcon(i, themed);
							}
						}
					}
				}
				else if (QAbstractButton* button = qobject_cast<QAbstractButton*>(watched))
				{
					QToolButton* toolButton = qobject_cast<QToolButton*>(button);
					QAction*     action     = toolButton ? toolButton->defaultAction() : nullptr;
					if (action)
					{
						if (!action->icon().isNull())
						{
							const QIcon themed = ccShellIcons::Themed(action->icon());
							if (themed.cacheKey() != action->icon().cacheKey())
							{
								action->setIcon(themed);
							}
						}
					}
					else if (!button->icon().isNull())
					{
						const QIcon themed = ccShellIcons::Themed(button->icon());
						if (themed.cacheKey() != button->icon().cacheKey())
						{
							button->setIcon(themed);
						}
					}
				}
			}
			return QObject::eventFilter(watched, event);
		}
	};
} // namespace

void ccShellIcons::Install()
{
	if (!s_byFingerprint.isEmpty())
	{
		return;
	}

	for (auto it = Bodies().constBegin(); it != Bodies().constEnd(); ++it)
	{
		for (const char* extension : {".png", ".gif", ".svg"})
		{
			const QString path = QStringLiteral(":/CC/images/") + it.key() + QLatin1String(extension);
			if (QFile::exists(path))
			{
				const size_t fingerprint = Fingerprint(QIcon(path));
				if (fingerprint != 0)
				{
					s_byFingerprint.insert(fingerprint, it.key());
				}
			}
		}
	}

	// plugins and the plugin manager keep their pictures under their own prefix (:/CC/plugin/<name>/images/<icon>.png)
	QDirIterator it(QStringLiteral(":/CC"), QDir::Files, QDirIterator::Subdirectories);
	while (it.hasNext())
	{
		const QString path = it.next();
		if (Bodies().contains(QFileInfo(path).completeBaseName()))
		{
			const size_t fingerprint = Fingerprint(QIcon(path));
			if (fingerprint != 0 && !s_byFingerprint.contains(fingerprint))
			{
				s_byFingerprint.insert(fingerprint, QFileInfo(path).completeBaseName());
			}
		}
	}

	qApp->installEventFilter(new IconSwapper(qApp));
}

void ccShellIcons::SetColours(const QColor& normal, const QColor& disabled)
{
	s_normal   = normal;
	s_disabled = disabled;

	const QWidgetList widgets = QApplication::allWidgets();
	for (QWidget* widget : widgets)
	{
		widget->update();
	}
}

QStringList ccShellIcons::Names()
{
	QStringList names = Bodies().keys();
	names.sort(Qt::CaseInsensitive);
	return names;
}

QByteArray ccShellIcons::Svg(const QString& name, const QColor& colour)
{
	const auto it = Bodies().constFind(name);
	if (it == Bodies().constEnd())
	{
		return {};
	}

	const QByteArray hex = colour.name(QColor::HexRgb).toLatin1();
	QByteArray       body = it.value();
	body.replace("$c", hex);

	return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='" + hex
	       + "' stroke-width='1.7' stroke-linecap='round' stroke-linejoin='round'>" + body + "</svg>";
}

QIcon ccShellIcons::Icon(const QString& name)
{
	return Bodies().contains(name) ? QIcon(new LineIconEngine(name)) : QIcon();
}

QIcon ccShellIcons::Themed(const QIcon& classic)
{
	if (s_byFingerprint.isEmpty() || classic.isNull())
	{
		return classic;
	}

	const qint64 key = classic.cacheKey();
	const auto   hit = s_cache.constFind(key);
	if (hit != s_cache.constEnd())
	{
		return hit.value();
	}

	const QString name   = s_byFingerprint.value(Fingerprint(classic));
	const QIcon   themed = name.isEmpty() ? classic : Icon(name);
	s_cache.insert(key, themed);
	return themed;
}
