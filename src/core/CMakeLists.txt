add_library(barscore STATIC
    signalformat.h signalformat.cpp
    canvas.h canvas.cpp
    properties.h properties.cpp
    region.h
    pattern.h pattern.cpp
    patterns_bars.cpp
    patterns_basic.cpp
    patterns_geometry.cpp
    brandkit.h brandkit.cpp
    imagecache.h imagecache.cpp
    tokens.h tokens.cpp
    layer.h layer.cpp
    layers.cpp
    cardtemplate.h cardtemplate.cpp
    renderer.h renderer.cpp
    protection.h protection.cpp
    tiffwriter.h tiffwriter.cpp
    exporter.h exporter.cpp
    presets.h presets.cpp
)

target_include_directories(barscore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(barscore PUBLIC Qt6::Core Qt6::Gui Qt6::Svg)
target_compile_definitions(barscore PUBLIC BARS_VERSION="${PROJECT_VERSION}")
