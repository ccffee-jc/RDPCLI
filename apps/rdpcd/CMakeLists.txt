add_executable(rdpcd
    src/main.cpp
    src/daemon_app.cpp
    src/session_service.cpp
    src/tcp_server.cpp
)

target_compile_features(rdpcd PRIVATE cxx_std_20)
target_include_directories(rdpcd PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

if(TARGET rdp-core)
    target_link_libraries(rdpcd PRIVATE rdp-core)
    target_include_directories(rdpcd PRIVATE "${PROJECT_SOURCE_DIR}/libs/rdp-core/include")
endif()

if(WIN32)
    target_link_libraries(rdpcd PRIVATE ws2_32)
endif()
