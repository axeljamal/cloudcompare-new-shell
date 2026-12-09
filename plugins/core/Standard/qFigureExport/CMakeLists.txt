option( PLUGIN_STANDARD_QFIGURE_EXPORT "Install qFigureExport plugin (saves the 3D view as a titled figure)" ON )

if( PLUGIN_STANDARD_QFIGURE_EXPORT )
	project( QFIGURE_EXPORT_PLUGIN )

	AddPlugin( NAME ${PROJECT_NAME} )

	target_sources( ${PROJECT_NAME}
		PRIVATE
			${CMAKE_CURRENT_LIST_DIR}/include/qFigureExport.h
			${CMAKE_CURRENT_LIST_DIR}/include/ccFigureExportDlg.h
			${CMAKE_CURRENT_LIST_DIR}/src/qFigureExport.cpp
			${CMAKE_CURRENT_LIST_DIR}/src/ccFigureExportDlg.cpp
	)

	target_include_directories( ${PROJECT_NAME}
		PRIVATE
			${CMAKE_CURRENT_LIST_DIR}/include
	)
endif()
