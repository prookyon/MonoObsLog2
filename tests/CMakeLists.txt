qt_add_executable(SkyStatsTests
    skystatstab_test.cpp
)

target_link_libraries(SkyStatsTests PRIVATE monoobslog_core)

add_test(NAME SkyStats COMMAND SkyStatsTests -platform offscreen)

set_tests_properties(SkyStats PROPERTIES
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    ENVIRONMENT_MODIFICATION
        "QT_QPA_PLATFORM=set:offscreen;QT_QPA_FONTDIR=set:C:/Windows/Fonts;QT_PLUGIN_PATH=set:${QT6_INSTALL_PREFIX}/plugins;PATH=path_list_prepend:${QT6_INSTALL_PREFIX}/bin"
)

qt_add_executable(AstroCalcTests
    astrocalc_test.cpp
)

target_link_libraries(AstroCalcTests PRIVATE monoobslog_core)

add_test(NAME AstroCalc COMMAND AstroCalcTests)
