CC = zig c++

CFLAGS = -std=c++17 -O2

ENET_DIR = C:/enet
RAYLIB_PATH = C:/raylib

ENET_LIB = $(ENET_DIR)/lib/libenet.a
RAYLIB_LIB = $(RAYLIB_PATH)/lib/libraylib.a

INCLUDES = -I$(ENET_DIR)/include -I$(RAYLIB_PATH)/include

LIBS = $(ENET_LIB) $(RAYLIB_LIB) -lopengl32 -lgdi32 -lws2_32 -lwinmm

# Source and object files
SRC := $(wildcard src/*.cpp)
OBJ := $(SRC:.cpp=.o)

# Default target
all: game.exe

# Link step
game.exe: $(OBJ)
	$(CC) $(OBJ) -o $@ $(LIBS)

# Compile .cpp to .o
src/%.o: src/%.cpp
	$(CC) -c $< -o $@ $(CFLAGS) $(INCLUDES)

# Clean up
clean:
	rm -f src/*.o game.exe
