kconfig_add_kcfg_files(gnome_gestures_config_KCFG_SRCS ../gnomegesturesconfig.kcfgc)

kcoreaddons_add_plugin(kwin_gnome_gestures_config
    SOURCES
        gnomegestures_config.cpp
        ../ui/controlcenterwidget.cpp
        ${gnome_gestures_config_KCFG_SRCS}
    INSTALL_NAMESPACE "kwin/effects/configs"
)

target_include_directories(kwin_gnome_gestures_config PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_SOURCE_DIR}/../ui
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_link_libraries(kwin_gnome_gestures_config
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::ConfigWidgets
    KF6::CoreAddons
    KF6::I18n
    KF6::KCMUtils
    Qt6::Core
    Qt6::DBus
    Qt6::Widgets
)
