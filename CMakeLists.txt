cmake_minimum_required(VERSION 3.21)
project(crossharis LANGUAGES CXX)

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
file(GLOB crossharis_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM crossharis_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(crossharis_core STATIC ${crossharis_sources})
target_include_directories(crossharis_core PUBLIC src)
target_link_libraries(crossharis_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus LayerShellQt::Interface)
target_compile_options(crossharis_core PUBLIC -Wall -Wextra)
qt_add_qml_module(crossharis_core
  URI Crossharis VERSION 1.0 CLASS_NAME CrossharisPlugin
  RESOURCE_PREFIX "/qt/qml"
  OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Crossharis")

add_executable(crossharis src/main.cpp src/resources.qrc)
target_link_libraries(crossharis PRIVATE crossharis_core crossharis_coreplugin)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(crossharis_tests tests/crossharis_tests.cpp src/resources.qrc)
target_link_libraries(crossharis_tests PRIVATE crossharis_core crossharis_coreplugin Qt6::Test)
add_test(NAME crossharis_tests COMMAND crossharis_tests)
set_tests_properties(crossharis_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS crossharis RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/crossharis.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/crossharis.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/crossharis)
