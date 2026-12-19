# Makefile - builds TAMS on Windows (MinGW/MSYS2) and on Linux/macOS.
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2
TARGET   = tams
SRC      = $(wildcard src/*.cpp)
OBJ      = $(SRC:src/%.cpp=build/%.o)
HDRS     = $(wildcard include/*.h)

# Windows builds link WinHTTP for the AI server connection.
ifeq ($(OS),Windows_NT)
  TARGET := tams.exe
  LDLIBS = -lwinhttp
endif

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDLIBS)

build/%.o: src/%.cpp $(HDRS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -Iinclude -c $< -o $@

clean:
	rm -rf build tams tams.exe

.PHONY: all clean
