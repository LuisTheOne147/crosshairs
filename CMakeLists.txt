cmake_minimum_required(VERSION 3.21)
project(crosshairs VERSION 0.2.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)
find_package(LayerShellQt 6.3 QUIET)
find_package(Qt6 QUIET COMPONENTS WaylandClient)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(X11_SHORTCUTS QUIET IMPORTED_TARGET xcb xcb-keysyms)
  pkg_check_modules(X11_TEST QUIET IMPORTED_TARGET xcb-xtest)
  pkg_check_modules(XKB QUIET IMPORTED_TARGET xkbcommon)
endif()

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB crosshairs_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM crosshairs_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(crosshairs_core STATIC ${crosshairs_sources})
target_include_directories(crosshairs_core PUBLIC src)
target_link_libraries(crosshairs_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
if(LayerShellQt_FOUND AND TARGET Qt6::WaylandClient)
  target_link_libraries(crosshairs_core PUBLIC LayerShellQt::Interface Qt6::WaylandClient)
  target_compile_definitions(crosshairs_core PUBLIC CROSSHAIRS_LAYER_SHELL)
  if(LayerShellQt_VERSION VERSION_GREATER_EQUAL 6.6)
    target_compile_definitions(crosshairs_core PRIVATE CROSSHAIRS_LAYER_SHELL_NEW_API)
  endif()
endif()
if(X11_SHORTCUTS_FOUND)
  target_link_libraries(crosshairs_core PUBLIC PkgConfig::X11_SHORTCUTS)
  target_compile_definitions(crosshairs_core PUBLIC CROSSHAIRS_X11)
endif()
if(XKB_FOUND)
  target_link_libraries(crosshairs_core PUBLIC PkgConfig::XKB)
  target_compile_definitions(crosshairs_core PRIVATE CROSSHAIRS_XKB)
endif()
target_compile_options(crosshairs_core PUBLIC -Wall -Wextra)
qt_add_qml_module(crosshairs_core
  URI Crosshairs VERSION 1.0 CLASS_NAME CrosshairsPlugin
  RESOURCE_PREFIX "/qt/qml"
  OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Crosshairs")

add_executable(crosshairs src/main.cpp src/resources.qrc)
target_link_libraries(crosshairs PRIVATE crosshairs_core crosshairs_coreplugin)
target_compile_definitions(crosshairs PRIVATE CROSSHAIRS_VERSION="${PROJECT_VERSION}")

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)
add_executable(crosshairs_tests tests/crosshairs_tests.cpp src/resources.qrc)
target_link_libraries(crosshairs_tests PRIVATE crosshairs_core crosshairs_coreplugin Qt6::Test)
add_dependencies(crosshairs_tests crosshairs)
if(X11_SHORTCUTS_FOUND AND X11_TEST_FOUND)
  target_link_libraries(crosshairs_tests PRIVATE PkgConfig::X11_TEST)
  target_compile_definitions(crosshairs_tests PRIVATE CROSSHAIRS_TEST_X11)
endif()
add_test(NAME crosshairs_tests COMMAND "${DBUS_RUN_SESSION}" --config-file=${CMAKE_CURRENT_SOURCE_DIR}/tests/session-bus.conf -- $<TARGET_FILE:crosshairs_tests>)
set_tests_properties(crosshairs_tests PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=generic" TIMEOUT 30)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS crosshairs RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/crosshairs.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/crosshairs.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/crosshairs)

set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_PACKAGE_CONTACT "Crosshairs contributors")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Layered crosshair designer and desktop overlay")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "qml6-module-qtquick, qml6-module-qtquick-window, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-dialogs, qml6-module-qtquick-templates, qml6-module-qtqml-workerscript, qt6-svg-plugins, qt6-qpa-plugins, xdg-desktop-portal")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland, xdg-desktop-portal-gtk")
include(CPack)
