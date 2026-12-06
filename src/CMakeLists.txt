kconfig_add_kcfg_files(gnomegestures_KCFG_SRCS gnomegesturesconfig.kcfgc)

set(gnome_gestures_SRCS
    autotiler.cpp
    dynamicworkspaces.cpp
    gesturefilter.cpp
    gnomegestures.cpp
    springanimator.cpp
    ${gnomegestures_KCFG_SRCS}
)

kcoreaddons_add_plugin(gnome_gestures
    SOURCES ${gnome_gestures_SRCS}
    INSTALL_NAMESPACE "kwin/effects/plugins"
)

target_link_libraries(gnome_gestures
    KWin::kwin
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::CoreAddons
    KF6::I18n
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
)

add_subdirectory(kcm)
add_subdirectory(app)
