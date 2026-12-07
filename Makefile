# Makefile — Linux build (verification build).
#   make            builds ./GalaxyCollision
#   make run        builds and runs it
#   make shot-menu  builds and saves shot_menu.png (1920x1080)
#   make shot-approach / shot-merger / shot-nobloom
#   make clean
# Needs: g++, GLFW 3, OpenGL 4.3 (or Mesa llvmpipe for screenshots).
#   sudo apt install libglfw3-dev libgl1-mesa-dev
# The Windows build is the Visual Studio 2022 project
# (GalaxyCollision.sln); see build-windows-mingw.sh for a
# cross-compiled .exe from Linux.
CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter \
           -Iglad/include -Isrc_gl
LDFLAGS = -lglfw -lGL -ldl -lm -lpthread

SRCS = main.cpp \
       GpuRenderer.cpp \
       CelestialBody.cpp \
       SpiralGalaxy.cpp \
       DarkMatterHalo.cpp \
       GravitationalCore.cpp \
       LuminousEmitter.cpp \
       IntruderGalaxy.cpp \
       StarParticle.cpp \
       AstrophysicsAuditor.cpp \
       SimulationException.cpp \
       ScenarioMapper.cpp \
       SimulationEngine.cpp \
       UserInterface.cpp \
       glad/src/glad.c

OBJS = $(SRCS:.cpp=.o)
OBJS := $(OBJS:.c=.o)
TARGET = GalaxyCollision

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJS) $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

glad/src/glad.o: glad/src/glad.c
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET) shot_*.png galaxy-share.png

run: $(TARGET)
	./$(TARGET)

shot-menu: $(TARGET)
	./$(TARGET) --shot menu --frames 60 --out shot_menu.png

shot-approach: $(TARGET)
	./$(TARGET) --shot approach --frames 60 --out shot_approach.png

shot-merger: $(TARGET)
	./$(TARGET) --shot merger --frames 240 --out shot_merger.png

shot-nobloom: $(TARGET)
	./$(TARGET) --shot approach --frames 120 --bloom off --out shot_approach_nobloom.png

.PHONY: all clean run shot-menu shot-approach shot-merger shot-nobloom
