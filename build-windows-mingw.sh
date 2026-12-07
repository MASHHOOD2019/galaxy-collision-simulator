#!/bin/bash
# build-windows-mingw.sh — cross-compile the Windows .exe from Linux.
# Uses the MinGW-w64 cross-compiler and the vendored GLFW 3.4 Win32
# source (third_party/glfw), so no Windows machine is needed to
# PRODUCE the .exe. It is NOT a substitute for building in Visual
# Studio 2022 on the real laptop (GalaxyCollision.sln): that build
# is still unproven here and must be checked on Windows.
#   ./build-windows-mingw.sh
# Output: dist-windows/GalaxyCollision.exe + assets + shaders +
#         settings.txt + scenarios.txt (run the .exe from that folder).
#
# The C sources (glad.c and the GLFW .c files) are compiled with the
# C compiler (x86_64-w64-mingw32-gcc), NOT with g++: g++ rejects
# the implicit void* conversions that C allows (egl_context.c
# fails with "invalid conversion from 'void*'"), so a single
# g++ command for everything cannot build. The C++ sources use
# g++ as before; the final link uses g++.
set -e
cd "$(dirname "$0")"

CXX=x86_64-w64-mingw32-g++
CC=x86_64-w64-mingw32-gcc
OUT=dist-windows
OBJDIR=build-mingw
mkdir -p "$OUT" "$OBJDIR"

COMMON_DEFS="-D_GLFW_WIN32 -D_WIN32_WINNT=0x0A00"
INCLUDES="-Iglad/include -Isrc_gl -Ithird_party/glfw/include"
CXX_FLAGS="-std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter $COMMON_DEFS $INCLUDES"
CC_FLAGS="-O2 -Wall -Wno-unused-parameter $COMMON_DEFS $INCLUDES"

CPP_SRCS="main.cpp GpuRenderer.cpp CelestialBody.cpp SpiralGalaxy.cpp \
DarkMatterHalo.cpp GravitationalCore.cpp LuminousEmitter.cpp \
IntruderGalaxy.cpp StarParticle.cpp AstrophysicsAuditor.cpp \
SimulationException.cpp ScenarioMapper.cpp SimulationEngine.cpp \
UserInterface.cpp"
C_SRCS="glad/src/glad.c \
third_party/glfw/src/context.c third_party/glfw/src/init.c \
third_party/glfw/src/input.c third_party/glfw/src/monitor.c \
third_party/glfw/src/platform.c third_party/glfw/src/vulkan.c \
third_party/glfw/src/window.c third_party/glfw/src/win32_init.c \
third_party/glfw/src/win32_joystick.c third_party/glfw/src/win32_module.c \
third_party/glfw/src/win32_monitor.c third_party/glfw/src/win32_thread.c \
third_party/glfw/src/win32_time.c third_party/glfw/src/win32_window.c \
third_party/glfw/src/wgl_context.c third_party/glfw/src/egl_context.c \
third_party/glfw/src/null_init.c third_party/glfw/src/null_joystick.c \
third_party/glfw/src/null_monitor.c third_party/glfw/src/null_window.c \
third_party/glfw/src/osmesa_context.c"

echo "Compiling C++ sources..."
OBJS=""
for src in $CPP_SRCS; do
    obj="$OBJDIR/$(basename "${src%.cpp}").o"
    $CXX $CXX_FLAGS -c "$src" -o "$obj"
    OBJS="$OBJS $obj"
done

echo "Compiling C sources (glad + GLFW)..."
for src in $C_SRCS; do
    obj="$OBJDIR/$(basename "${src%.c}").o"
    $CC $CC_FLAGS -c "$src" -o "$obj"
    OBJS="$OBJS $obj"
done

echo "Linking GalaxyCollision.exe (MinGW cross-compile)..."
# -static: link libstdc++, libgcc and libwinpthread statically into
# the .exe, so it runs on a plain Windows laptop with no MinGW
# installed. Without this the .exe fails at startup with
# "libstdc++-6.dll was not found".
$CXX -static -o "$OUT/GalaxyCollision.exe" $OBJS \
    -lopengl32 -lgdi32 -luser32 -lkernel32 -lshell32

echo "Copying assets, shaders and data files..."
rm -rf "$OUT/assets" "$OUT/shaders"
cp -r assets "$OUT/assets"
cp -r shaders "$OUT/shaders"
cp settings.txt scenarios.txt "$OUT/"

echo "Done: $OUT/GalaxyCollision.exe"
ls -la "$OUT" | head -20
