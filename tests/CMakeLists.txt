add_executable(http_tests http_tests.cpp)
target_link_libraries(http_tests PRIVATE server_net)
add_test(NAME http_unit COMMAND http_tests)

# Python's standard library drives the actual server over loopback.
find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(
        NAME http_loopback
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/http_loopback.py"
                "$<TARGET_FILE:media_server>"
    )
    # The demonstration server listens on a fixed port.
    set_tests_properties(http_loopback PROPERTIES RUN_SERIAL TRUE TIMEOUT 60)
else()
    message(STATUS "Python 3 not found; HTTP loopback test unavailable")
endif()
