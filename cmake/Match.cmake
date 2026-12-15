find_package(Jolt CONFIG REQUIRED)
find_package(GameNetworkingSockets CONFIG REQUIRED)

add_library(undertow_sim STATIC
    src/sim/island.cpp
    src/sim/field.cpp
    src/sim/wildlife.cpp
    src/sim/ranger.cpp
    src/sim/match.cpp
    src/sim/motor.cpp
    src/sim/visibility.cpp
    src/sim/bot.cpp)
target_link_libraries(undertow_sim PUBLIC undertow_world PRIVATE Jolt::Jolt)
target_compile_features(undertow_sim PUBLIC cxx_std_20)

add_library(undertow_network STATIC
    src/network/peer.cpp
    src/network/host.cpp)
target_link_libraries(undertow_network PUBLIC undertow_sim PRIVATE GameNetworkingSockets::GameNetworkingSockets_s)

add_executable(undertow_server src/server/main.cpp)
target_link_libraries(undertow_server PRIVATE undertow_network)

add_executable(undertow_island_checks EXCLUDE_FROM_ALL tests/island_checks.cpp)
target_link_libraries(undertow_island_checks PRIVATE undertow_sim)

add_executable(undertow_match_checks tests/match_checks.cpp)
target_link_libraries(undertow_match_checks PRIVATE undertow_sim)

add_executable(undertow_local_pair tests/local_pair.cpp)
target_link_libraries(undertow_local_pair PRIVATE undertow_network)
add_dependencies(undertow_local_pair undertow_server)
