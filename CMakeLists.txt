cmake_minimum_required(VERSION 3.21)
project(crosshairs LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)
find_package(LayerShellQt REQUIRED)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB crosshairs_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM crosshairs_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(crosshairs_core STATIC ${crosshairs_sources})
target_include_directories(crosshairs_core PUBLIC src)
target_link_libraries(crosshairs_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus LayerShellQt::Interface)
target_compile_options(crosshairs_core PUBLIC -Wall -Wextra)
qt_add_qml_module(crosshairs_core
  URI Crosshairs VERSION 1.0 CLASS_NAME CrosshairsPlugin
  RESOURCE_PREFIX "/qt/qml"
  OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Crosshairs")

add_executable(crosshairs src/main.cpp src/resources.qrc)
target_link_libraries(crosshairs PRIVATE crosshairs_core crosshairs_coreplugin)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(crosshairs_tests tests/crosshairs_tests.cpp src/resources.qrc)
target_link_libraries(crosshairs_tests PRIVATE crosshairs_core crosshairs_coreplugin Qt6::Test)
add_test(NAME crosshairs_tests COMMAND crosshairs_tests)
set_tests_properties(crosshairs_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS crosshairs RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/crosshairs.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/crosshairs.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/crosshairs)
