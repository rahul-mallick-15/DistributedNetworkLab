cmake_minimum_required(VERSION 3.20)
project(DistributedNetworkLab VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)

# Everything except main() lives in a library, so the tests can use it too.
add_library(netlab_core STATIC
    src/core/event_log.cpp
    src/core/metrics.cpp
    src/network/cluster.cpp
    src/network/network.cpp
    src/network/node.cpp
    src/network/topology.cpp
    src/simulation/load_balancer.cpp
    src/simulation/simulation.cpp
    src/simulation/traffic_generator.cpp
    src/ui/dashboard.cpp
    src/ui/terminal.cpp
)
target_include_directories(netlab_core PUBLIC src)
target_link_libraries(netlab_core PUBLIC Threads::Threads)

if(MSVC)
    target_compile_options(netlab_core PUBLIC /W4 /permissive-)
else()
    target_compile_options(netlab_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # GCC 12+ reports false -Wrestrict warnings from inside std::string's operator+
    # (https://gcc.gnu.org/bugzilla/show_bug.cgi?id=105329).
    target_compile_options(netlab_core PUBLIC -Wno-restrict)
endif()

if(MINGW)
    # Bundle the MinGW runtime into the .exe so it also runs where MinGW is not installed.
    target_link_options(netlab_core PUBLIC -static)
endif()

add_executable(netlab src/main.cpp)
target_link_libraries(netlab PRIVATE netlab_core)

enable_testing()
add_executable(netlab_tests tests/tests.cpp)
target_link_libraries(netlab_tests PRIVATE netlab_core)
add_test(NAME netlab_tests COMMAND netlab_tests)
