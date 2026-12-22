add_executable(media_tests media_tests.cpp)
target_link_libraries(media_tests PRIVATE media_io)
add_test(NAME media_unit COMMAND media_tests)

find_package(Threads REQUIRED)
add_executable(network_tests network_tests.cpp)
target_link_libraries(network_tests PRIVATE server_net Threads::Threads)
add_test(NAME network_unit COMMAND network_tests)
set_tests_properties(network_unit PROPERTIES TIMEOUT 20)

add_executable(http_tests http_tests.cpp)
target_link_libraries(http_tests PRIVATE server_http)
add_test(NAME http_unit COMMAND http_tests)

add_executable(connection_tests connection_tests.cpp)
target_link_libraries(connection_tests PRIVATE server_application Threads::Threads)
add_test(NAME connection_integration COMMAND connection_tests)
set_tests_properties(connection_integration PROPERTIES TIMEOUT 30)

# Python's standard library drives both executable integration tests.
find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(
        NAME media_cli
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/media_cli.py"
                "$<TARGET_FILE:media_demo>"
    )
    add_test(
        NAME http_loopback
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/http_loopback.py"
                "$<TARGET_FILE:media_server>"
    )
    # The demonstration server listens on a fixed port.
    set_tests_properties(http_loopback PROPERTIES RUN_SERIAL TRUE TIMEOUT 60)
else()
    message(STATUS "Python 3 not found; CLI and HTTP loopback tests unavailable")
endif()
