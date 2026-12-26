cmake_minimum_required(VERSION 3.23)
project(cpp_media_library CXX)

# Add project library media_core
add_library(media_core
    src/image.cpp
    src/operations.cpp
    src/gaussian_blur.cpp
    src/pipeline.cpp
)
target_include_directories(media_core PUBLIC include)
target_compile_features(media_core PUBLIC cxx_std_20)

# third party media I/O library
add_library(media_io src/image_io.cpp)
target_include_directories(media_io PUBLIC include)
target_include_directories(media_io SYSTEM PRIVATE third_party/stb)

# Declare executable media_demo
add_executable(media_demo src/main.cpp src/cli.cpp)
target_link_libraries(media_io PUBLIC media_core) # Add libraries to linker
target_link_libraries(media_demo PRIVATE media_io)

# server_net library for handling tcp connections and networking via sockets
add_library(server_net
    server/net/network.cpp
    server/net/socket.cpp
    server/net/network_runtime.cpp
)
target_include_directories(server_net PUBLIC server)
target_compile_features(server_net PUBLIC cxx_std_20)

# server_http library (handles http requests, responses, and parsing)
add_library(server_http
    server/http/header.cpp
    server/http/host.cpp
    server/http/request_headers.cpp
    server/http/response.cpp
    server/http/request.cpp
    server/http/request_line.cpp
    server/http/router.cpp
)
target_include_directories(server_http PUBLIC server)
target_compile_features(server_http PUBLIC cxx_std_20)

if(WIN32)
    target_link_libraries(server_net PRIVATE Ws2_32)
    # Host validation uses the OS address conversion functions.
    target_link_libraries(server_http PRIVATE Ws2_32)
endif()

# app library
add_library(server_application 
    server/app/connection.cpp
    server/app/routes/general.cpp
    server/app/routes/image.cpp
)
target_include_directories(server_application PUBLIC server)
target_link_libraries(server_application
    PUBLIC server_net server_http
    PRIVATE media_io
)

add_executable(media_server server/main.cpp)
target_link_libraries(media_server PRIVATE server_application)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
