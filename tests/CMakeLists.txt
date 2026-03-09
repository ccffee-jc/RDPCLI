include(CTest)

function(add_rdp_control_test test_name source_file)
  add_executable(${test_name} ${source_file})
  target_compile_features(${test_name} PRIVATE cxx_std_20)
  if(TARGET rdp-core)
    target_link_libraries(${test_name} PRIVATE rdp-core)
  endif()
  add_test(NAME ${test_name} COMMAND ${test_name})
endfunction()

add_rdp_control_test(rdp_contract_test contract_test.cpp)
add_rdp_control_test(rdp_recording_options_test recording_options_test.cpp)
add_rdp_control_test(rdp_session_smoke_test session_smoke_test.cpp)
