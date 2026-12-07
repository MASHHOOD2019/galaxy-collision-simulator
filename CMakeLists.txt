# CMakeLists.txt — Galaxy Collision Simulator
#   Linux:   cmake -B build && cmake --build build
#            (uses the system GLFW if found, else the vendored source)
#   Windows: cmake -B build -G "Visual Studio 17 2022" -A x64
#            (uses the vendored GLFW 3.4 source in third_party/)
cmake_minimum_required(VERSION 3.16)
project(GalaxyCollision CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The app's own sources (one class per .h/.cpp pair, viva-safe).
set(APP_SOURCES
    main.cpp
    GpuRenderer.cpp
    CelestialBody.cpp
    SpiralGalaxy.cpp
    DarkMatterHalo.cpp
    GravitationalCore.cpp
    LuminousEmitter.cpp
    IntruderGalaxy.cpp
    StarParticle.cpp
    AstrophysicsAuditor.cpp
    SimulationException.cpp
    ScenarioMapper.cpp
    SimulationEngine.cpp
    UserInterface.cpp
    glad/src/glad.c
)

add_executable(GalaxyCollision ${APP_SOURCES})

target_include_directories(GalaxyCollision PRIVATE
    glad/include
    src_gl
)

# GLFW: prefer the system library, fall back to the vendored source.
find_package(glfw3 QUIET)
if (glfw3_FOUND)
    message(STATUS "Using system GLFW")
    target_link_libraries(GalaxyCollision PRIVATE glfw)
else()
    message(STATUS "Using vendored GLFW 3.4")
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    add_subdirectory(third_party/glfw)
    target_link_libraries(GalaxyCollision PRIVATE glfw)
endif()

if (WIN32)
    target_link_libraries(GalaxyCollision PRIVATE opengl32)
    # The pictures, shaders and data files must sit next to the .exe.
    add_custom_command(TARGET GalaxyCollision POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                ${CMAKE_CURRENT_SOURCE_DIR}/assets
                $<TARGET_FILE_DIR:GalaxyCollision>/assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                ${CMAKE_CURRENT_SOURCE_DIR}/shaders
                $<TARGET_FILE_DIR:GalaxyCollision>/shaders
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${CMAKE_CURRENT_SOURCE_DIR}/settings.txt
                $<TARGET_FILE_DIR:GalaxyCollision>/settings.txt
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${CMAKE_CURRENT_SOURCE_DIR}/scenarios.txt
                $<TARGET_FILE_DIR:GalaxyCollision>/scenarios.txt
    )
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(GalaxyCollision PRIVATE OpenGL::GL dl m pthread)
endif()
