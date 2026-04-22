cmake_minimum_required(VERSION 3.24)
project(Floor_Is_Lava)

set(CMAKE_CXX_STANDARD 17)

# Homebrew로 설치하면 별도 경로 지정 없이 바로 찾습니다.
find_package(SFML 3 COMPONENTS Graphics Window System REQUIRED)

add_executable(Floor_Is_Lava main.cpp)
target_link_libraries(Floor_Is_Lava SFML::Graphics SFML::Window SFML::System)
