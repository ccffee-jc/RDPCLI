add_executable(rdpctl
    src/daemon_client.cpp
    src/main.cpp
    src/command_dispatcher.cpp
)

target_compile_features(rdpctl PRIVATE cxx_std_20)
target_include_directories(rdpctl PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

if(TARGET rdp-core)
    target_link_libraries(rdpctl PRIVATE rdp-core)
    target_include_directories(rdpctl PRIVATE 
        "${PROJECT_SOURCE_DIR}/libs/rdp-core/include"
    )
endif()

if(WIN32)
    target_link_libraries(rdpctl PRIVATE ws2_32)
endif()
