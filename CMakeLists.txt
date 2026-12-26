
cmake_minimum_required(VERSION 3.16)

project(CommunicationServer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

add_executable(server src/server.cpp)
add_executable(client src/client.cpp)
add_executable(udp_client src/udp_client.cpp)

target_link_libraries(server PRIVATE Threads::Threads)
