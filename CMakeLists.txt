cmake_minimum_required(VERSION 3.20)
project(specpaint VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(Threads REQUIRED)
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

add_library(specpaint_core STATIC src/stft.cpp src/audio.cpp)
target_include_directories(specpaint_core PUBLIC src PRIVATE third_party)
target_link_libraries(specpaint_core PUBLIC Threads::Threads ${CMAKE_DL_LIBS} m)

add_library(specpaint_ui STATIC src/mainwindow.cpp src/spectrogram_view.cpp)
target_link_libraries(specpaint_ui PUBLIC specpaint_core Qt6::Widgets)
qt_add_resources(specpaint_ui "style" PREFIX "/" BASE src FILES src/style.qss)

qt_add_executable(specpaint src/main.cpp)
target_link_libraries(specpaint PRIVATE specpaint_ui)

# Renders docs/ screenshots: ./build/shots docs
qt_add_executable(shots tools/shots.cpp)
target_link_libraries(shots PRIVATE specpaint_ui)

enable_testing()
add_executable(test_stft tests/test_stft.cpp)
target_link_libraries(test_stft PRIVATE specpaint_core)
add_test(NAME stft COMMAND test_stft)
add_test(NAME ui_strokes COMMAND shots ${CMAKE_CURRENT_BINARY_DIR}/shots-out)
