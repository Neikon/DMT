# Tests for Darkly KStyle

include(ECMAddTests)

find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test Widgets)

# Generate the config data for tests
kconfig_add_kcfg_files(test_config_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/../darklystyleconfigdata.kcfgc)

# Include directories
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_BINARY_DIR}/..
    ${CMAKE_CURRENT_BINARY_DIR}
)

# Test for DolphinViewOpacity configuration
ecm_add_test(
    dolphinviewopacity_test.cpp
    ${test_config_SRCS}
    LINK_LIBRARIES
        Qt6::Test
        Qt6::Widgets
        KF6::ConfigCore
        KF6::ConfigGui
    TEST_NAME
        dolphinviewopacity_test6
)

# The GTK palette integration uses the Qt 6 settings module.
ecm_add_test(
    gtkcardopacity_test.cpp
    ../config/gtkpalette.cpp
    LINK_LIBRARIES Qt6::Test Qt6::Gui KF6::ConfigCore
    TEST_NAME gtkcardopacity_test6
)
qt6_add_resources(gtkcardopacity_test6 "dmt_gtk_palette"
    PREFIX "/dmt/gtk"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/../config/gtk"
    FILES ../config/gtk/common.css ../config/gtk/gtk4.css
)
target_include_directories(gtkcardopacity_test6 PRIVATE ../config)

ecm_add_test(
    plasmapanelopacity_test.cpp
    ../config/plasmapanelopacity.cpp
    LINK_LIBRARIES Qt6::Test Qt6::Widgets KF6::ConfigCore
    TEST_NAME plasmapanelopacity_test6
)
target_include_directories(plasmapanelopacity_test6 PRIVATE ../config)

# Test for blur helper behavior (config-only tests, no actual blur helper)
ecm_add_test(
    blurhelper_test.cpp
    ${test_config_SRCS}
    LINK_LIBRARIES
        Qt6::Test
        Qt6::Widgets
        KF6::ConfigCore
        KF6::ConfigGui
    TEST_NAME
        blurhelper_test6
)

# Test for style configuration module
ecm_add_test(
    styleconfig_test.cpp
    ${test_config_SRCS}
    LINK_LIBRARIES
        Qt6::Test
        Qt6::Widgets
        KF6::ConfigCore
        KF6::ConfigGui
    TEST_NAME
        styleconfig_test6
)

# Test for OpaqueInactiveWindows (opaque translucent areas while the window is inactive)
ecm_add_test(
    opaqueinactivewindows_test.cpp
    ${test_config_SRCS}
    LINK_LIBRARIES
        Qt6::Test
        Qt6::Widgets
        KF6::ConfigCore
        KF6::ConfigGui
    TEST_NAME
        opaqueinactivewindows_test6
)

ecm_add_test(
    dmtstyle_test.cpp
    LINK_LIBRARIES
        Qt6::Test
        Qt6::Widgets
        KF6::ConfigCore
    TEST_NAME dmtstyle_test6
)
add_dependencies(dmtstyle_test6 darkly6)
target_compile_definitions(dmtstyle_test6 PRIVATE
    DMT_STYLE_PLUGIN="$<TARGET_FILE:darkly6>")
