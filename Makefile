CC = gcc
CFLAGS ?= -std=c99 -Wall -Wextra -Isrc -Itests
CORE_SOURCES = src/main.c src/config.c src/logger.c src/process.c src/backoff.c src/resource_monitor.c src/health.c src/pipe_server.c src/watchdog.c
COMMON_LIBS = -lpsapi -lws2_32 -lm
GUI_LIBS = -lgdi32 -luser32 -lcomctl32 -lpsapi -lws2_32 -lm
TEST_SOURCES = tests/test_runner.c tests/test_backoff.c tests/test_config.c tests/test_resource_monitor.c tests/test_integration.c src/backoff.c src/config.c src/resource_monitor.c src/gui/gui_pipe.c

.PHONY: all core gui tests clean

all: core gui tests

core: build/watchdog.exe

gui: build/watchdog-gui.exe

tests: build/watchdog.exe build/dummy_target.exe build/tests.exe
	build/tests.exe

build:
	mkdir build

build/watchdog.exe: $(CORE_SOURCES) | build
	$(CC) $(CFLAGS) $(CORE_SOURCES) -o $@ $(COMMON_LIBS)

build/watchdog-gui.exe: src/gui/gui_main.c src/gui/gui_window.c src/gui/gui_pipe.c $(CORE_SOURCES) | build
	$(CC) $(CFLAGS) -mwindows src/gui/gui_main.c src/gui/gui_window.c src/gui/gui_pipe.c $(filter-out src/main.c,$(CORE_SOURCES)) -o $@ $(GUI_LIBS)

build/dummy_target.exe: tests/dummy_target.c | build
	$(CC) $(CFLAGS) $< -o $@

build/tests.exe: $(TEST_SOURCES) | build
	$(CC) $(CFLAGS) $(TEST_SOURCES) -o $@ $(COMMON_LIBS)

clean:
	cmd /c "if exist build rmdir /s /q build"
