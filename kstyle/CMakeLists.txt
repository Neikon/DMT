################# includes #################
include_directories(
    animations
    debug
    ${CMAKE_SOURCE_DIR}/libdarklycommon
    ${CMAKE_BINARY_DIR}/libdarklycommon
)

################# configuration #################
configure_file(config-darkly.h.cmake ${CMAKE_CURRENT_BINARY_DIR}/config-darkly.h)

########### next target ###############
set(darkly_PART_SRCS
    animations/darklyanimation.cpp
    animations/darklyanimations.cpp
    animations/darklyanimationdata.cpp
    animations/darklybaseengine.cpp
    animations/darklybusyindicatordata.cpp
    animations/darklybusyindicatorengine.cpp
    animations/darklydialdata.cpp
    animations/darklydialengine.cpp
    animations/darklyenabledata.cpp
    animations/darklygenericdata.cpp
    animations/darklyheaderviewdata.cpp
    animations/darklyheaderviewengine.cpp
    animations/darklyscrollbardata.cpp
    animations/darklyscrollbarengine.cpp
    animations/darklyspinboxengine.cpp
    animations/darklyspinboxdata.cpp
    animations/darklystackedwidgetdata.cpp
    animations/darklystackedwidgetengine.cpp
    animations/darklytabbarengine.cpp
    animations/darklytabbardata.cpp
    animations/darklytoolboxengine.cpp
    animations/darklytransitiondata.cpp
    animations/darklytransitionwidget.cpp
    animations/darklywidgetstateengine.cpp
    animations/darklywidgetstatedata.cpp
    debug/darklywidgetexplorer.cpp
    darklyaddeventfilter.cpp
    darklyblurhelper.cpp
    darklyframeshadow.cpp
    darklyhelper.cpp
    darklymdiwindowshadow.cpp
    darklymnemonics.cpp
    darklypropertynames.cpp
    darklyshadowhelper.cpp
    darklysplitterproxy.cpp
    darklystyle.cpp
    darklystyleplugin.cpp
    darklytileset.cpp
    darklywindowmanager.cpp
    darklytoolsareamanager.cpp
)

kconfig_add_kcfg_files(darkly_PART_SRCS ../kdecoration/darklysettings.kcfgc)
kconfig_add_kcfg_files(darkly_PART_SRCS darklystyleconfigdata.kcfgc)

add_library(darkly6 MODULE ${darkly_PART_SRCS})
set_target_properties(darkly6 PROPERTIES OUTPUT_NAME dmt6)

################# find Qt modules #################
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Quick QuickWidgets QuickControls2)

################# link Qt libraries #################
target_link_libraries(darkly6
    PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::DBus
    Qt6::Quick
)

target_link_libraries(darkly6
    PRIVATE
        Qt6::QuickWidgets
        Qt6::QuickControls2
)

################# link KDE Frameworks #################
target_link_libraries(darkly6
    PRIVATE
    KF6::CoreAddons
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::GuiAddons
    KF6::IconThemes
    KF6::WindowSystem
)

target_link_libraries(darkly6 PRIVATE KF6::ColorScheme KF6::KirigamiPlatform)

################# link internal library #################
target_link_libraries(darkly6 PRIVATE darklycommon6)

################# KDE style integration #################
if(KF6FrameworkIntegration_FOUND)
    target_link_libraries(darkly6 PRIVATE KF6::Style)
endif()

if (WIN32)
    # As stated in https://docs.microsoft.com/en-us/cpp/c-runtime-library/math-constants M_PI only gets defined
    # when if _USE_MATH_DEFINES is defined
    target_compile_definitions(darkly6 PRIVATE _USE_MATH_DEFINES _BSD_SOURCE)
endif()


########### install files ###############
if (FOR_FLATPAK)
    set(LIB_TARGET ${QT_PLUGINS_DIR}/styles/)
else()
    set(LIB_TARGET ${KDE_INSTALL_QTPLUGINDIR}/styles/)
endif()
install(TARGETS darkly6 DESTINATION ${LIB_TARGET})

if (NOT FOR_FLATPAK)
    install(FILES dmt.themerc  DESTINATION  ${KDE_INSTALL_DATADIR}/kstyle/themes)
endif()

if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT FOR_FLATPAK)
    install(DIRECTORY quick/org DESTINATION "${KDE_INSTALL_QMLDIR}")

    # Kirigami looks up its platform plugin by the active Quick style name.
    include(ECMQueryQt)
    ecm_query_qt(dmt_qt_plugins_dir QT_INSTALL_PLUGINS)
    ecm_query_qt(dmt_qt_qml_dir QT_INSTALL_QML)
    set(dmt_kirigami_module "${dmt_qt_qml_dir}/org/kde/kirigami")
    if (EXISTS "${dmt_kirigami_module}/qmldir")
        install(CODE "
            set(destination \"${KDE_INSTALL_QMLDIR}/org/kde/kirigami\")
            cmake_path(ABSOLUTE_PATH destination BASE_DIRECTORY \"\${CMAKE_INSTALL_PREFIX}\" NORMALIZE)
            execute_process(
                COMMAND bash \"${CMAKE_CURRENT_SOURCE_DIR}/quick/install-kirigami-style.sh\"
                    \"${dmt_kirigami_module}\" \"\$ENV{DESTDIR}\${destination}\"
                    \"${CMAKE_CURRENT_SOURCE_DIR}/quick/kirigami\" \"\${destination}\"
                COMMAND_ERROR_IS_FATAL ANY
            )
        ")
    else()
        install(DIRECTORY quick/kirigami/ DESTINATION "${KDE_INSTALL_QMLDIR}/org/kde/kirigami/styles/org.neikon.dmt")
    endif()
    set(dmt_kirigami_platform_dir "kf6/kirigami/platform")
    file(CREATE_LINK "${dmt_qt_plugins_dir}/${dmt_kirigami_platform_dir}/org.kde.desktop.so"
         "${CMAKE_CURRENT_BINARY_DIR}/org.neikon.dmt.so" SYMBOLIC)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/org.neikon.dmt.so"
            DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/${dmt_kirigami_platform_dir}")
endif()

########### subdirectories ###############

if (TARGET "KF6::KCMUtils" AND NOT FOR_FLATPAK)
    add_subdirectory(config)
endif()

########### tests ###############
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
