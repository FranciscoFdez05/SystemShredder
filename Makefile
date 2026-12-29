# Makefile para ForceTool / SystemShredder (MinGW-w64 / MSYS2)
#
#   make            Compila ForceTool.exe (GUI) y ftool.exe (consola).
#   make debug      Compila con símbolos de depuración y sin optimizar.
#   make test       Compila y ejecuta las pruebas.
#   make clean      Elimina los artefactos de compilación.
#
# Con Visual Studio (sin MinGW) use build.ps1.

CC       := gcc
WINDRES  := windres
OPT      := -O2 -s
CFLAGS   := -Wall -Wextra -std=c11 -D_WIN32_WINNT=0x0A00 -DUNICODE -D_UNICODE
LDLIBS   := -ladvapi32 -luser32 -lgdi32 -lkernel32 -lshell32 -lbcrypt -lrstrtmgr -lcomctl32 \
            -lole32 -lwintrust -lcrypt32 -lntdll -luuid -lshlwapi
SRC      := $(wildcard src/*.c)
HDR      := $(wildcard src/*.h)
RES      := src/resource.o src/resource-cli.o
RES_DEPS := src/resource.rc src/resource.h src/version.h src/app.manifest assets/logo.ico

.PHONY: all debug test clean

all: ForceTool.exe ftool.exe

src/resource.o: $(RES_DEPS)
	$(WINDRES) src/resource.rc -O coff -o $@ -I src

src/resource-cli.o: $(RES_DEPS)
	$(WINDRES) src/resource.rc -O coff -o $@ -I src -DFT_CLI

ForceTool.exe: $(SRC) $(HDR) src/resource.o
	$(CC) $(OPT) $(CFLAGS) -mwindows $(SRC) src/resource.o -o $@ $(LDLIBS)

ftool.exe: $(SRC) $(HDR) src/resource-cli.o
	$(CC) $(OPT) $(CFLAGS) -mconsole $(SRC) src/resource-cli.o -o $@ $(LDLIBS)

debug: OPT := -O0 -g
debug: all

test: all
	powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-tests.ps1

clean:
	-rm -f ForceTool.exe ftool.exe $(RES)
