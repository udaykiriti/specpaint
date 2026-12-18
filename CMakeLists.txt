cmake_minimum_required(VERSION 3.20)
project(specpaint VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
include(GNUInstallDirs)

find_package(Threads REQUIRED)
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

add_library(specpaint_core STATIC src/stft.cpp src/repair.cpp src/audio.cpp)
target_include_directories(specpaint_core PUBLIC src PRIVATE third_party)
target_link_libraries(specpaint_core PUBLIC Threads::Threads ${CMAKE_DL_LIBS} m)

add_library(specpaint_ui STATIC src/mainwindow.cpp src/spectrogram_view.cpp)
target_link_libraries(specpaint_ui PUBLIC specpaint_core Qt6::Widgets)
qt_add_resources(specpaint_ui "style" PREFIX "/" BASE src FILES src/style.qss)

qt_add_executable(specpaint src/main.cpp)
target_link_libraries(specpaint PRIVATE specpaint_ui)
target_compile_definitions(specpaint PRIVATE SPECPAINT_VERSION="${PROJECT_VERSION}")

# Renders docs/ screenshots: ./build/shots docs
qt_add_executable(shots tools/shots.cpp)
target_link_libraries(shots PRIVATE specpaint_ui)

enable_testing()
add_executable(test_stft tests/test_stft.cpp)
target_link_libraries(test_stft PRIVATE specpaint_core)
add_test(NAME stft COMMAND test_stft)
add_test(NAME ui_strokes COMMAND shots ${CMAKE_CURRENT_BINARY_DIR}/shots-out)

# `cmake --install build` (default prefix /usr/local; use --prefix ~/.local for a per-user install)
install(TARGETS specpaint RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/specpaint.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/specpaint.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES packaging/io.github.udaykiriti.specpaint.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
