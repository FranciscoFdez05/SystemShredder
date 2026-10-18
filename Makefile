# Makefile para ForceTool / SystemShredder (MinGW-w64 / MSYS2)
#
#   make            Compila ForceTool.exe (optimizado, subsistema GUI).
#   make debug      Compila con simbolos de depuracion y sin optimizar.
#   make clean      Elimina los artefactos de compilacion.

CC      := gcc
WINDRES := windres
CFLAGS  := -O2 -s -Wall -Wextra -std=c11 -D_WIN32_WINNT=0x0600
LDFLAGS := -mwindows
LDLIBS  := -ladvapi32 -luser32 -lkernel32 -lshell32 -lbcrypt -lrstrtmgr -lcomctl32 -lole32
SRC     := $(wildcard src/*.c)
RC      := src/resource.rc
RES     := src/resource.o
TARGET  := ForceTool.exe

.PHONY: all debug clean

all: $(TARGET)

$(RES): $(RC) src/app.manifest
	$(WINDRES) $(RC) -O coff -o $(RES) -I src

$(TARGET): $(SRC) $(RES)
	$(CC) $(CFLAGS) $(LDFLAGS) $(SRC) $(RES) -o $@ $(LDLIBS)

debug: CFLAGS := -O0 -g -Wall -Wextra -std=c11 -D_WIN32_WINNT=0x0600
debug: all

clean:
	-rm -f $(TARGET) $(RES)
