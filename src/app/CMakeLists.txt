kconfig_add_kcfg_files(gnome_gestures_center_KCFG_SRCS ../gnomegesturesconfig.kcfgc)

add_executable(gnome-gestures-center
    main.cpp
    ../ui/controlcenterwidget.cpp
    ${gnome_gestures_center_KCFG_SRCS}
)

target_include_directories(gnome-gestures-center PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_SOURCE_DIR}/../ui
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_link_libraries(gnome-gestures-center
    KF6::ConfigCore
    KF6::ConfigGui
    Qt6::Core
    Qt6::DBus
    Qt6::Widgets
)

install(TARGETS gnome-gestures-center DESTINATION ${KDE_INSTALL_BINDIR})
install(FILES kwin-gnome-gestures-center.desktop DESTINATION ${KDE_INSTALL_APPDIR})
