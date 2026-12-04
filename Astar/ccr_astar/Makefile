# Environment: windows or linux
OS ?= windows

ifeq ($(OS),windows)
    CXX = C:/qp/qtools/mingw32/bin/g++.exe
    EXE = .exe
    LIB_DIR = C:/qp/qtools/libraries
    PLATFORM_LIBS = -lws2_32 -lwinhttp
else ifeq ($(OS),linux)
    CXX = g++
    EXE =
    LIB_DIR ?= ./libraries
    PLATFORM_LIBS =
else
    $(error Unsupported OS: $(OS))
endif

SYNC_STRATEGY ?= coarse

CXXFLAGS = -std=c++20 -O2 -Wall -Wextra -g -pthread \
    -D_LARGEFILE_SOURCE -D_FILE_OFFSET_BITS=64 \
    -I./include \
    -I$(LIB_DIR)/libosmium/include \
    -I$(LIB_DIR)/protozero/include \
    -I$(LIB_DIR)/zlib

LDFLAGS = -L$(LIB_DIR)/zlib \
    -Wl,-Bstatic -lz -Wl,-Bdynamic \
    -pthread $(PLATFORM_LIBS)

SRC = astar_ccr_benchmark.cpp
SRC += export.cpp
SRC += http_server.cpp
SRC += osm_loader.cpp
SRC += http_export.cpp
SRC += traffic_api.cpp
SRC += route_export.cpp
SRC += findpath_concurrent_fine.cpp
SRC += findpath_concurrent_coarse.cpp
SRC += findpath_dynamic.cpp
SRC += benchmark.cpp

# Sanitizer
ifeq ($(SANITIZER),thread)
    CXXFLAGS += -O1 -fsanitize=thread -fno-omit-frame-pointer
    LDFLAGS += -fsanitize=thread
endif

ifeq ($(SANITIZER),address)
    CXXFLAGS += -O1 -fsanitize=address -fno-omit-frame-pointer
    LDFLAGS += -fsanitize=address
endif

TARGET = out/$(OS)/mycpp$(EXE)

.PHONY: all run clean

all:
	mkdir -p out/$(OS)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS)

run:
	./$(TARGET)

clean:
	rm -f out/$(OS)/mycpp*