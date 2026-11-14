cmake_minimum_required(VERSION 3.16)
project(TowerBash CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# SFML 3 (the code uses the SFML 3 API). Audio is needed for the sound effects and music.
find_package(SFML 3 COMPONENTS Graphics Window System Audio REQUIRED)

add_executable(TowerBash
    src/main.cpp
    src/Game.cpp
    src/Fighter.cpp
    src/Animation.cpp
    src/Background.cpp
    src/HealthBar.cpp
    src/HumanController.cpp
    src/CpuController.cpp
    src/Menu.cpp
    src/SoundManager.cpp)

target_link_libraries(TowerBash PRIVATE SFML::Graphics SFML::Window SFML::System SFML::Audio)

# Run the game from the project folder (the one that contains assets/).
