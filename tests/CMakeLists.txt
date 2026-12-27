qt_add_executable(SkyStatsTests
    skystatstab_test.cpp
)

target_link_libraries(SkyStatsTests PRIVATE monoobslog_core)

add_test(NAME SkyStats COMMAND SkyStatsTests -platform offscreen)
