add_library(rdp-core STATIC
  src/frame_io.cpp
  src/fake_session_backend.cpp
  src/freerdp_session_backend.cpp
  src/session.cpp
  src/xfreerdp_process_backend.cpp
)

add_library(rdp::core ALIAS rdp-core)

target_compile_features(rdp-core PUBLIC cxx_std_20)

target_include_directories(rdp-core
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(rdp-core
  PUBLIC
    RDP_CORE_WITH_FREERDP=$<BOOL:${RDPCC_ENABLE_FREERDP}>
)

if(RDPCC_ENABLE_FREERDP AND TARGET PkgConfig::FREERDP)
  target_link_libraries(rdp-core PUBLIC PkgConfig::FREERDP)
endif()

if(TARGET PkgConfig::X11XTEST)
  target_link_libraries(rdp-core PUBLIC PkgConfig::X11XTEST)
endif()
