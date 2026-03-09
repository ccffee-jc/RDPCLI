if(NOT DEFINED BUILD_GUI)
  set(BUILD_GUI OFF)
endif()

if(NOT BUILD_GUI)
  message(STATUS "rdp-studio skipped because BUILD_GUI=OFF")
  return()
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Network Widgets)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

qt_add_executable(rdp-studio
  src/daemon_client_qt.cpp
  src/daemon_client_qt.hpp
  src/main.cpp
  src/main_window.cpp
  src/main_window.hpp
  src/preview_widget.cpp
  src/preview_widget.hpp
)

target_compile_features(rdp-studio PRIVATE cxx_std_20)
target_link_libraries(rdp-studio PRIVATE Qt6::Core Qt6::Network Qt6::Widgets)

if(TARGET rdp-core)
  target_link_libraries(rdp-studio PRIVATE rdp-core)
endif()
