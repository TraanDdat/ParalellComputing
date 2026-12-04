
# Environment: windows or linux
OS ?= windows

ifeq ($(OS),windows)
    CXX = C:/qp/qtools/mingw32/bin/g++.exe
    EXE = .exe
    LIB_DIR = C:/qp/qtools/libraries
else ifeq ($(OS),linux)
    CXX = g++
    EXE =
    LIB_DIR ?= ./libraries
else
    $(error Unsupported OS: $(OS))
endif

IS_BENCHMARK ?= false
IS_CORRECTNESS ?= false

CXXFLAGS = -std=c++20 -O2 -Wall -Wextra -g -pthread \
    -D_LARGEFILE_SOURCE -D_FILE_OFFSET_BITS=64 \
    -I./include \
    -I$(LIB_DIR)/libosmium/include \
    -I$(LIB_DIR)/protozero/include \
    -I$(LIB_DIR)/zlib

LDFLAGS = -L$(LIB_DIR)/zlib -Wl,-Bstatic -lz -Wl,-Bdynamic -pthread

ifeq ($(SANITIZER),thread)
    CXXFLAGS += -O1 -fsanitize=thread -fno-omit-frame-pointer
    LDFLAGS += -fsanitize=thread
endif

ifeq ($(SANITIZER),address)
    CXXFLAGS += -O1 -fsanitize=address -fno-omit-frame-pointer
    LDFLAGS += -fsanitize=address
endif

ifeq ($(IS_BENCHMARK),true)
    SRC += benchmark.cpp
    BENCHMARK = _benchmark
endif

ifeq ($(IS_CORRECTNESS),true)
    SRC += ccr_testing.cpp
    CORRECTNESS = _correctness
endif

ifeq ($(MAKECMDGOALS),clean)
else
    ifeq ($(IS_BENCHMARK),true)
    ifeq ($(IS_CORRECTNESS),true)
        $(error BENCHMARK and CORRECTNESS cannot both be true)
    endif
    endif

    ifeq ($(IS_BENCHMARK),false)
    ifeq ($(IS_CORRECTNESS),false)
        $(error Either BENCHMARK or CORRECTNESS must be true)
    endif
    endif
endif

TARGET = out/$(OS)/mycpp$(BENCHMARK)$(CORRECTNESS)$(EXE)

.PHONY: all run clean

all:
	mkdir -p out/$(OS)
	$(CXX) -v $(CXXFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS)

run:
	./$(TARGET)

clean:
	rm -f out/$(OS)/mycpp*
