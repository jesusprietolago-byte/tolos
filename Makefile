CXX      := .tools\w64devkit\bin\g++.exe
SDL      := .tools/SDL2-2.32.10/x86_64-w64-mingw32
CXXFLAGS := -std=c++17 -O2 -g -Wall -Wextra -Wno-unused-parameter \
            -Ishared -Isim -Ithird_party -I$(SDL)/include/SDL2
LDFLAGS  := -L$(SDL)/lib -lmingw32 -lSDL2main -lSDL2 -lwinmm
TARGET   := build/pocket-pal.exe

SRC := $(wildcard shared/*/*.cpp) $(wildcard sim/*.cpp)
OBJ := $(addprefix build/,$(addsuffix .o,$(basename $(notdir $(SRC)))))

vpath %.cpp shared/core shared/gfx shared/game shared/net shared/platform sim tests

TEST_TARGET := build/pocket-pal-tests.exe
SHARED_OBJ  := $(filter-out build/main.o,$(OBJ))
TEST_OBJ    := $(SHARED_OBJ) build/test_main.o

.PHONY: all run shot clean test pack gen-test-asset

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(OBJ) -o $@ $(LDFLAGS)
	@copy /Y "$(SDL)\bin\SDL2.dll" build >NUL

build/%.o: %.cpp | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build:
	@if not exist build mkdir build

run: $(TARGET)
	build\pocket-pal.exe --profile a

shot: $(TARGET)
	build\pocket-pal.exe --profile a --shot shots/a.png --frames 150

test: $(TEST_TARGET)
	build\pocket-pal-tests.exe

$(TEST_TARGET): $(TEST_OBJ)
	$(CXX) $(TEST_OBJ) -o $@

pack:
	python tools\pack_assets.py assets\tiles.png assets\tiles.pak --tile 16

gen-test-asset:
	python tools\pack_assets.py --gen-test assets\test_sheet.png --tile 16

clean:
	@if exist build rmdir /S /Q build
	@if exist shots rmdir /S /Q shots
