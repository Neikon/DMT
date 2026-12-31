#####  config classes ææææææ

set(darklydecoration_config_SRCS
  ../darklyexceptionlist.cpp
    ../../kstyle/config/gtkpalette.cpp
    darklyconfigwidget.cpp
    darklyexceptiondialog.cpp
    darklyexceptionlistwidget.cpp
    darklyexceptionmodel.cpp
    darklyitemmodel.cpp
)
ki18n_wrap_ui(darklydecoration_config_SRCS
    ui/darklyconfigurationui.ui
    ui/darklyexceptiondialog.ui
    ui/darklyexceptionlistwidget.ui
)

kcoreaddons_add_plugin(kcm_dmtdecoration SOURCES kcm_darklydecoration.cpp ${darklydecoration_config_SRCS} INSTALL_NAMESPACE "${KDECORATION_KCM_PLUGIN_DIR}")
qt6_add_resources(kcm_dmtdecoration "dmt_gtk_palette"
    PREFIX "/dmt/gtk"
    BASE "${CMAKE_SOURCE_DIR}/kstyle/config/gtk"
    FILES ../../kstyle/config/gtk/common.css ../../kstyle/config/gtk/gtk4.css)
kconfig_add_kcfg_files(kcm_dmtdecoration ../darklysettings.kcfgc)
target_include_directories(kcm_dmtdecoration PRIVATE ${CMAKE_SOURCE_DIR}/kdecoration ${CMAKE_BINARY_DIR}/kdecoration/)
target_link_libraries(kcm_dmtdecoration
     PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::DBus
        KDecoration3::KDecoration
     PRIVATE
        KF6::CoreAddons
        KF6::ConfigWidgets
        KF6::GuiAddons
        KF6::I18n
        KF6::IconThemes
        KF6::WindowSystem
        KF6::KCMUtils
)
kcmutils_generate_desktop_file(kcm_dmtdecoration)
# kcoreaddons_add_plugin does not install the plugin metadata here.
install(FILES kcm_dmtdecoration.json DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/${KDECORATION_KCM_PLUGIN_DIR}")
