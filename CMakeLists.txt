cmake_minimum_required(VERSION 3.7...3.22)

if(${CMAKE_VERSION} VERSION_LESS 3.12)
    cmake_policy(VERSION ${CMAKE_MAJOR_VERSION}.${CMAKE_MINOR_VERSION})
endif()

project(BitCoinLearn VERSION 1.0
                     DESCRIPTION "Project used learn blockchain"
                     LANGUAGES CXX)

# C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# add subdirectory
# add_subdirectory(src)

set(NET_SCRS src/net/node_manager.cpp
             src/net/node.cpp
             src/net/connection.cpp
             src/net/message.cpp)
set(UTILS_SCRS src/utils/sha256.cpp
               src/utils/buffer.cpp
               src/utils/log.cpp)
set(ADAPTER_SCRS src/adapter/net_adapter.cpp)

set(BITCOIN bitcoin)

add_executable(${BITCOIN} src/main.cpp src/env.cpp ${NET_SCRS} ${ADAPTER_SCRS} ${UTILS_SCRS})

target_include_directories(${BITCOIN} PUBLIC include)

# link Boost library
find_package(Boost REQUIRED COMPONENTS log_setup log)
target_link_libraries(${BITCOIN} 
    PRIVATE 
        Boost::log 
        Boost::log_setup
)

# link openssl
find_package(OpenSSL REQUIRED)
target_link_libraries(${BITCOIN} 
    PRIVATE OpenSSL::Crypto
)