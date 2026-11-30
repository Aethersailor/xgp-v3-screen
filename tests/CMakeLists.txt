foreach(test_name IN ITEMS traffic screen_config modem system_metrics)
    add_executable(test_${test_name} test_${test_name}.c)
    target_compile_options(test_${test_name} PRIVATE -UNDEBUG)
    target_link_libraries(test_${test_name} PRIVATE screen_core)
endforeach()

add_test(NAME traffic COMMAND test_traffic)
add_test(NAME system_metrics COMMAND test_system_metrics)
add_test(NAME screen_config COMMAND test_screen_config)
set_tests_properties(screen_config PROPERTIES TIMEOUT 5)
add_test(NAME modem COMMAND test_modem "${CMAKE_CURRENT_SOURCE_DIR}/modem_fixture.py")
add_test(NAME modem_info COMMAND python3 -B -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}" -p test_modem_info.py)
add_test(NAME uci_defaults COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_uci_defaults.sh"
    "${CMAKE_CURRENT_SOURCE_DIR}/../files/uci-defaults-xgp-screen")
add_test(NAME init_service COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_init.sh"
    "${CMAKE_CURRENT_SOURCE_DIR}/../files/zz_xgp_screen.init")
