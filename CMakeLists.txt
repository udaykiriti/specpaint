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

qt_add_executable(specpaint src/main.cpp src/spectrogram_view.cpp)
target_link_libraries(specpaint PRIVATE specpaint_core Qt6::Widgets)

enable_testing()
add_executable(test_stft tests/test_stft.cpp)
target_link_libraries(test_stft PRIVATE specpaint_core)
add_test(NAME stft COMMAND test_stft)
