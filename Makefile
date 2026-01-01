CXX = g++
CC = gcc
CXXFLAGS = -std=c++11 -Wall
CFLAGS = -std=c11 -Wall -D_GNU_SOURCE

# DEBUG 模式 (使用 DEBUG=0 make 来关闭)
DEBUG ?= 1
ifeq ($(DEBUG),1)
    CFLAGS += -g -DDEBUG
    CXXFLAGS += -g -DDEBUG
endif
SDL2_CONFIG = sdl2-config

SDL_CFLAGS = $(shell $(SDL2_CONFIG) --cflags)
SDL_LDFLAGS = $(shell $(SDL2_CONFIG) --libs)
SDL_TTF_LDFLAGS = -lSDL2_ttf

# X11库（用于按键模拟）
X11_LDFLAGS = -lX11 -lXtst

# 静态 Rime 库安装目录（注意：使用 install 目录而非 build/librime）
RIME_INSTALL_DIR = $(PWD)/build/rime_static/install
BOOST_INSTALL = $(PWD)/build/rime_static/boost/install
RIME_INCLUDE = -I$(RIME_INSTALL_DIR)/include -I$(BOOST_INSTALL)/include
RIME_LIBDIR = -L$(RIME_INSTALL_DIR)/lib -L$(BOOST_INSTALL)/lib
RIME_LDFLAGS = -Wl,--start-group $(RIME_LIBDIR) -lrime -lyaml-cpp -lleveldb -lmarisa -lopencc -lglog -lgflags -lboost_system -lboost_filesystem -lboost_regex -lboost_program_options -Wl,--end-group -lpthread -ldl -lm -lstdc++
RIME_LDFLAGS += -lboost_system -lboost_filesystem -lboost_regex -lboost_program_options

# 检查是否已构建静态 Rime
RIME_BUILT = $(shell test -f $(RIME_INSTALL_DIR)/lib/librime.a && echo "1" || echo "0")

TARGET = sdl_input
TEST_TARGET = test_rime
GAME_TARGET = plane_game
SOURCE = selfinput_main.c
TEST_SOURCE = test_rime_simple.c
GAME_SOURCE = game_main.c
GAME_LIB = game.c
SIMPLE_IME_LIB = simple_ime.c

all: check-rime $(TARGET) $(GAME_TARGET)

test: check-rime $(TEST_TARGET)

game: check-rime $(GAME_TARGET)

check-rime:
	@if [ "$(RIME_BUILT)" = "0" ]; then \
		echo "=== 使用系统 Rime 库 ==="; \
		echo "注意: 使用的是系统的动态库"; \
		echo "要使用静态库，请运行: ./build_rime_static.sh"; \
		echo ""; \
	else \
		echo "=== 使用静态 Rime 库 ==="; \
		echo "Rime 库目录: $(RIME_INSTALL_DIR)"; \
		echo ""; \
	fi

$(TARGET): $(SOURCE) $(SIMPLE_IME_LIB)
	$(CC) $(CFLAGS) $(SDL_CFLAGS) $(RIME_INCLUDE) -o $(TARGET) $(SOURCE) $(SIMPLE_IME_LIB) $(SDL_LDFLAGS) $(SDL_TTF_LDFLAGS) $(X11_LDFLAGS) $(RIME_LDFLAGS)

$(TEST_TARGET): $(TEST_SOURCE)
	$(CC) $(CFLAGS) $(SDL_CFLAGS) $(RIME_INCLUDE) -o $(TEST_TARGET) $(TEST_SOURCE) $(SDL_LDFLAGS) $(RIME_LDFLAGS)

$(GAME_TARGET): $(GAME_SOURCE) $(GAME_LIB) $(SIMPLE_IME_LIB)
	$(CC) $(CFLAGS) $(SDL_CFLAGS) $(RIME_INCLUDE) -o $(GAME_TARGET) $(GAME_SOURCE) $(GAME_LIB) $(SIMPLE_IME_LIB) $(SDL_LDFLAGS) $(SDL_TTF_LDFLAGS) $(X11_LDFLAGS) $(RIME_LDFLAGS)

clean:
	rm -f $(TARGET) $(GAME_TARGET)
	rm -rf build/rime_static

rime-static:
	./build_rime_static.sh

run: $(TARGET)
	./$(TARGET)

run-game: $(GAME_TARGET)
	./$(GAME_TARGET)

.PHONY: all clean check-rime rime-static run test game run-game
