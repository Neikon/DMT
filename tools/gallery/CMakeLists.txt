cmake_minimum_required(VERSION 3.21)
project(DMTGalleries LANGUAGES CXX)

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Quick QuickControls2)
include(GNUInstallDirs)

add_executable(dmt-gallery-widgets widgets.cpp)
target_link_libraries(dmt-gallery-widgets PRIVATE Qt6::Widgets)

add_executable(dmt-gallery-quick quick.cpp)
target_link_libraries(dmt-gallery-quick PRIVATE Qt6::Widgets Qt6::Quick Qt6::QuickControls2)
qt_add_resources(dmt-gallery-quick "gallery"
    PREFIX "/dmt/gallery"
    BASE qml
    FILES qml/Controls.qml qml/Quick.qml qml/KirigamiGallery.qml
)

install(TARGETS dmt-gallery-widgets dmt-gallery-quick RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS gtk.py DESTINATION ${CMAKE_INSTALL_BINDIR} RENAME dmt-gallery-gtk)
