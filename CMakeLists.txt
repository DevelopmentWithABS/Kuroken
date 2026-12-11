cmake_minimum_required(VERSION 3.16)
project(KUROKEN CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static SFML 3: everything gets linked INTO the exe, so no SFML / MinGW DLLs are needed.
set(SFML_STATIC_LIBRARIES TRUE)
find_package(SFML 3 COMPONENTS Graphics Window System Audio REQUIRED)

add_executable(KUROKEN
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

target_link_libraries(KUROKEN PRIVATE SFML::Graphics SFML::Window SFML::System SFML::Audio)

# MinGW only: also link the compiler runtime (libgcc, libstdc++, winpthread) statically.
if(MINGW)
    target_link_options(KUROKEN PRIVATE -static -static-libgcc -static-libstdc++)
endif()
