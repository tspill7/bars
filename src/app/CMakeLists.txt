set(APP_SOURCES
    main.cpp
    theme.h theme.cpp
    explain.h explain.cpp
    previewwidget.h previewwidget.cpp
    propertyeditor.h propertyeditor.cpp
    layerspanel.h layerspanel.cpp
    librarypanel.h librarypanel.cpp
    outputs.h outputs.cpp
    dialogs.h dialogs.cpp
    mainwindow.h mainwindow.cpp
)

set(APP_ICON_RESOURCES)
if(APPLE)
    set(MACOSX_BUNDLE_ICON_FILE bars.icns)
    set(APP_ICON_RESOURCES ${CMAKE_SOURCE_DIR}/resources/icons/bars.icns)
    set_source_files_properties(${APP_ICON_RESOURCES} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
elseif(WIN32)
    set(APP_ICON_RESOURCES ${CMAKE_SOURCE_DIR}/resources/icons/bars.rc)
endif()

qt_add_executable(Bars WIN32 MACOSX_BUNDLE ${APP_SOURCES} ${APP_ICON_RESOURCES})

qt_add_resources(Bars "bars_resources"
    PREFIX "/bars"
    BASE "${CMAKE_SOURCE_DIR}/resources"
    FILES
        "${CMAKE_SOURCE_DIR}/resources/explain.json"
        "${CMAKE_SOURCE_DIR}/resources/bars.svg"
        "${CMAKE_SOURCE_DIR}/resources/appicon.svg"
)

target_link_libraries(Bars PRIVATE barscore Qt6::Widgets Qt6::Svg)

set_target_properties(Bars PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER "app.bars.testcard"
    MACOSX_BUNDLE_BUNDLE_NAME "Bars"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/resources/Info.plist.in"
)

install(TARGETS Bars
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
