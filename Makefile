CC = C:/msys64/mingw64/bin/gcc.exe
CFLAGS = -Wall -Wextra -O2 -D_CRT_SECURE_NO_WARNINGS -DWIN32_LEAN_AND_MEAN
LDFLAGS = -lws2_32 -lpsapi

SRC_DIR = src
GUI_DIR = src/gui
TEST_DIR = tests
HELPER_DIR = tests/helpers
BUILD_DIR = build

CORE_SRCS = $(SRC_DIR)/logger.c $(SRC_DIR)/config.c $(SRC_DIR)/process.c $(SRC_DIR)/backoff.c $(SRC_DIR)/health.c $(SRC_DIR)/resource_monitor.c $(SRC_DIR)/pipe_server.c $(SRC_DIR)/watchdog.c
CORE_OBJS = $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(CORE_SRCS))

GUI_SRCS = $(GUI_DIR)/gui_pipe.c $(GUI_DIR)/gui_window.c $(GUI_DIR)/gui_main.c
GUI_OBJS = $(patsubst $(GUI_DIR)/%.c,$(BUILD_DIR)/gui_%.o,$(GUI_SRCS))

TEST_SRCS = $(TEST_DIR)/test_runner.c $(TEST_DIR)/test_config.c $(TEST_DIR)/test_logger.c $(TEST_DIR)/test_backoff.c $(TEST_DIR)/test_process.c $(TEST_DIR)/test_watchdog.c
TEST_OBJS = $(patsubst $(TEST_DIR)/%.c,$(BUILD_DIR)/%.o,$(TEST_SRCS))

HELPERS = crash_program.exe hang_program.exe normal_program.exe slow_program.exe cpu_hog.exe

all: dirs watchdog.exe watchdog_gui.exe $(HELPERS) test_runner.exe

dirs:
	@mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/gui_%.o: $(GUI_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: $(TEST_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

watchdog.exe: $(CORE_OBJS) $(BUILD_DIR)/main.o
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

watchdog_gui.exe: $(GUI_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS) -lgdi32 -lcomctl32 -mwindows

crash_program.exe: $(HELPER_DIR)/crash_program.c
	$(CC) $(CFLAGS) $< -o $@

hang_program.exe: $(HELPER_DIR)/hang_program.c
	$(CC) $(CFLAGS) $< -o $@

normal_program.exe: $(HELPER_DIR)/normal_program.c
	$(CC) $(CFLAGS) $< -o $@

slow_program.exe: $(HELPER_DIR)/slow_program.c
	$(CC) $(CFLAGS) $< -o $@

cpu_hog.exe: $(HELPER_DIR)/cpu_hog.c
	$(CC) $(CFLAGS) $< -o $@

test_runner.exe: $(TEST_OBJS) $(CORE_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

clean:
	@rm -rf $(BUILD_DIR) *.exe *.log
