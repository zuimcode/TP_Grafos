CXX = g++
TARGET = build/segmentacao
SRC = src/segmentacao_felzenszwalb.cpp

CXXFLAGS = -std=c++17 -O2 -Wall -Wextra
PKG_CONFIG ?= pkg-config
OPENCV_PKG = opencv5

OPENCV_CFLAGS := $(shell $(PKG_CONFIG) --cflags $(OPENCV_PKG) 2>/dev/null)
OPENCV_LIBS := $(shell $(PKG_CONFIG) --libs $(OPENCV_PKG) 2>/dev/null)

ifeq ($(strip $(OPENCV_LIBS)),)
$(warning OpenCV nao foi encontrado pelo pkg-config. Verifique se o pacote opencv5 esta instalado.)
endif

.PHONY: all clean help

all: $(TARGET)

$(TARGET): $(SRC)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(OPENCV_CFLAGS) $(SRC) -o $(TARGET) $(OPENCV_LIBS)

clean:
	rm -rf build

help:
	@echo "Compilacao: make"
	@echo "Execucao:   ./build/segmentacao entrada.jpg saida.png [k] [min_size] [conectividade] [sigma]"
	@echo "Exemplo:    ./build/segmentacao foto.jpg resultado.png 300 20 8 0.8"
