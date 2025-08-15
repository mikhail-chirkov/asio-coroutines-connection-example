cmake_minimum_required(VERSION 3.22.1)
project(simple-server-asio VERSION 0.1.0)

# global settings
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)

##### asio target
add_library(asio INTERFACE)

target_include_directories(asio INTERFACE 
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/asio/asio/include
)

target_compile_definitions(asio INTERFACE
    ASIO_STANDALONE
)
#####


##### connection library
add_library(connection INTERFACE
    "${CMAKE_CURRENT_LIST_DIR}/src/Connection.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/src/DummyReadParser.hpp"
)

target_include_directories(connection INTERFACE
    "${CMAKE_CURRENT_LIST_DIR}/src"
)

target_link_libraries(connection INTERFACE
    asio
)
#####

add_subdirectory(test)