cmake_minimum_required(VERSION 3.15)
project(FileTransferApp LANGUAGES CXX C)

include(${CMAKE_BINARY_DIR}/conan_toolchain.cmake OPTIONAL)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

add_subdirectory(libs/fileio)
add_subdirectory(libs/progress)

add_executable(server_app src/server.cpp)
add_executable(client_app src/client.cpp)

target_link_libraries(server_app PRIVATE fileio pthread)
target_link_libraries(client_app PRIVATE fileio pthread dl)

add_custom_command(
    TARGET client_app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
        $<TARGET_FILE:progress>
        $<TARGET_FILE_DIR:client_app>/
)