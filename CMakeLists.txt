cmake_minimum_required(VERSION 3.20)

project(rdp_control_center VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

option(BUILD_GUI "Build the Qt-based desktop application" ON)
option(BUILD_TESTING "Build tests" ON)
option(RDP_USE_FREERDP "Enable FreeRDP integration when available" OFF)

set(RDPCC_ENABLE_FREERDP ${RDP_USE_FREERDP})

include(CTest)
include(GNUInstallDirs)
include(ProjectDependencies)

add_subdirectory(libs/rdp-core)
add_subdirectory(apps/rdpcd)
add_subdirectory(apps/rdpctl)

if(BUILD_GUI AND RDP_HAS_QT6)
  add_subdirectory(apps/rdp-studio)
elseif(BUILD_GUI)
  message(WARNING "BUILD_GUI=ON but Qt6 is unavailable; skipping rdp-studio target.")
endif()

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
