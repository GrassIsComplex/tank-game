CC = zig c++
TARGET = app.exe

SRC = $(wildcard src/*.cpp)
OBJ = $(SRC:.cpp=.o)

ENET_DIR = C:/enet
RAYLIB_PATH = C:/raylib

INCLUDES = -I$(ENET_DIR)/include -I$(RAYLIB_PATH)/include

ENET_LIB = $(ENET_DIR)/lib/libenet.a
RAYLIB_LIB = $(RAYLIB_PATH)/lib/libraylib.a

CFLAGS = -std=c++17 -O2
LIBS = $(ENET_LIB) $(RAYLIB_LIB) -lws2_32 -lwinmm

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(OBJ) -o $@ $(LIBS)

%.o: %.cpp
	$(CC) -c $< -o $@ $(CFLAGS) $(INCLUDES)

clean:
	rm -f src/*.o $(TARGET)
