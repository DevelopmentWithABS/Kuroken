cmake_minimum_required(VERSION 3.20)
project(KUROKEN VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(KUROKEN_BUILD_GAME "Build the SFML game" ON)
option(KUROKEN_STATIC_SFML "Link against static SFML libraries" ON)

if(MSVC AND VCPKG_TARGET_TRIPLET MATCHES "-static$")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(KUROKEN_BUILD_GAME)
    set(SFML_STATIC_LIBRARIES ${KUROKEN_STATIC_SFML})
    find_package(SFML 3.0 COMPONENTS Graphics Window System Audio REQUIRED)
    add_executable(KUROKEN
        src/main.cpp src/Game.cpp src/Fighter.cpp src/Animation.cpp
        src/Background.cpp src/HealthBar.cpp src/HumanController.cpp
        src/CpuController.cpp src/Menu.cpp src/SoundManager.cpp)
    target_link_libraries(KUROKEN PRIVATE SFML::Graphics SFML::Window SFML::System SFML::Audio)
    if(MINGW AND KUROKEN_STATIC_SFML)
        target_link_options(KUROKEN PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(kuroken_combat_tests tests/CombatRulesTests.cpp)
    target_include_directories(kuroken_combat_tests PRIVATE src)
    add_test(NAME combat_rules COMMAND kuroken_combat_tests)
    add_executable(kuroken_rules_tests tests/GameRulesTests.cpp)
    target_include_directories(kuroken_rules_tests PRIVATE src)
    add_test(NAME game_rules COMMAND kuroken_rules_tests)
    add_executable(kuroken_gif_tests tests/GifDecodeTests.cpp)
    target_include_directories(kuroken_gif_tests PRIVATE src)
    add_test(NAME arena_gifs COMMAND kuroken_gif_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets/backgrounds")
    add_executable(kuroken_arcade_update_tests tests/ArcadeUpdateTests.cpp)
    target_include_directories(kuroken_arcade_update_tests PRIVATE src)
    add_test(NAME arcade_update COMMAND kuroken_arcade_update_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets/backgrounds/london.gif")
endif()
