
CXX = C:/qp/qtools/mingw32/bin/g++.exe
LIB_DIR = C:/qp/qtools/libraries

STATIC ?= true
USE_UNCERTAINTY ?= 1

CXXFLAGS = -std=c++20 -O2 -Wall -Wextra -g \
    -D_LARGEFILE_SOURCE -D_FILE_OFFSET_BITS=64 \
    -I./include \
    -I$(LIB_DIR)/libosmium/include \
    -I$(LIB_DIR)/protozero/include \
    -I$(LIB_DIR)/zlib
CXXFLAGS += -DUSE_UNCERTAINTY=$(USE_UNCERTAINTY)

LDFLAGS = -L$(LIB_DIR)/zlib -Wl,-Bstatic -lz -Wl,-Bdynamic -pthread -lws2_32 -lwinhttp

SRC = main.cpp
SRC += export.cpp
SRC += http_server.cpp
SRC += osm_loader.cpp
SRC += http_export.cpp
SRC += traffic_api.cpp
SRC += route_export.cpp

ifeq ($(STATIC),true)
    VARIANT = _static
    SRC += findpath_static.cpp
else
    VARIANT = _dynamic
    SRC += findpath_dynamic.cpp
endif

ifeq ($(STATIC),false)
ifeq ($(USE_UNCERTAINTY),1)
    UNCERTAINTY = _uncertainty
else
    UNCERTAINTY = _no_uncertainty
endif
endif

TARGET = out/mycpp$(VARIANT)$(UNCERTAINTY).exe

all:
	mkdir -p out
	$(CXX) -v $(CXXFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS)

run:
	./$(TARGET)

clean:
	rm -f out/mycpp$(VARIANT)$(UNCERTAINTY).exe
