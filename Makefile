# Makefile — build + test for cpp-grep project
# -------------------------------------------
# Structure assumptions:
#  - source files: src/*.cpp
#  - headers: include/*.hpp
#  - tests: tests/*.cpp (Catch2 single-header tests)
#  - main program entry point: src/main.cpp
#
# Important:
#  - Test runner will link all src object files EXCEPT src/main.cpp
#    (Catch2 provides its own main or tests include test harness).
#  - Do NOT put production function implementations inside tests/*.cpp.
#    Tests should only include headers and call production functions.
#
# Usage:
#   make            -> builds the main program (cpp-grep)
#   make test       -> builds and runs tests (test_run)
#   make clean      -> remove obj/ and bin/ files
#   make V=1        -> verbose build output
#

# Compiler and flags
CXX      ?= g++
CXXFLAGS ?= -std=c++20 -Wall -Wextra -O2 -pthread -Iinclude
LDFLAGS  ?= -pthread

# Directories
SRC_DIR    := src
INCLUDE_DIR:= include
TEST_DIR   := tests
OBJ_DIR    := obj
BIN_DIR    := bin

# Binaries
APP_NAME   := cpp-grep
APP_BIN    := $(BIN_DIR)/$(APP_NAME)
TEST_BIN   := $(BIN_DIR)/test_run

# Source lists
SRC_FILES  := $(wildcard $(SRC_DIR)/*.cpp)
TEST_FILES := $(wildcard $(TEST_DIR)/*.cpp)

# Build object names in obj/ directory
# e.g. src/foo.cpp -> obj/src_foo.o  (keeps unique names if files share names across dirs)
OBJ_SRC := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/src_%.o,$(filter-out $(SRC_DIR)/main.cpp,$(SRC_FILES)))
OBJ_MAIN := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/src_%.o,$(filter $(SRC_DIR)/main.cpp,$(SRC_FILES)))
OBJ_TESTS := $(patsubst $(TEST_DIR)/%.cpp,$(OBJ_DIR)/test_%.o,$(TEST_FILES))

# NOTE:
# - OBJ_SRC contains all src object files except main.cpp (these will be linked into test runner)
# - OBJ_MAIN is the obj for main.cpp (linked into the final app)
# - OBJ_TESTS are object files for tests

# If you ever need to exclude a specific test source from compilation (e.g. it contains
# accidental implementation duplicates), add it here (path relative to repo root):
EXCLUDE_TESTS :=  # tests/bad_test.cpp

# Filter excluded tests out of TEST_FILES and OBJ_TESTS
ifneq ($(EXCLUDE_TESTS),)
    TEST_FILES := $(filter-out $(EXCLUDE_TESTS),$(TEST_FILES))
    OBJ_TESTS  := $(patsubst $(TEST_DIR)/%.cpp,$(OBJ_DIR)/test_%.o,$(TEST_FILES))
endif

# Phony targets
.PHONY: all build test clean run debug

# Default target builds the app
all: build

# Build app: link main.o + other src objects
build: $(APP_BIN)

$(APP_BIN): $(OBJ_MAIN) $(OBJ_SRC)
	@mkdir -p $(BIN_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)
	@echo "Built app: $@"

# Test target: compile tests + link with all src objects (except main)
# This ensures test runner uses the same production code as the app.
test: $(TEST_BIN)
	@echo "Running tests..."
	@./$(TEST_BIN)

$(TEST_BIN): $(OBJ_TESTS) $(OBJ_SRC)
	@mkdir -p $(BIN_DIR)
	$(CXX) $(CXXFLAGS) -I$(TEST_DIR) $^ -o $@ $(LDFLAGS)
	@echo "Built test runner: $@"

# Generic rule: compile src/*.cpp -> obj/src_%.o
$(OBJ_DIR)/src_%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(OBJ_DIR)
	@echo "Compiling $< -> $@"
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Generic rule: compile tests/*.cpp -> obj/test_%.o
$(OBJ_DIR)/test_%.o: $(TEST_DIR)/%.cpp
	@mkdir -p $(OBJ_DIR)
	@echo "Compiling test $< -> $@"
	$(CXX) $(CXXFLAGS) -I$(TEST_DIR) -c $< -o $@

# Explicit clean
clean:
	@echo "Cleaning object and binary files..."
	@rm -rf $(OBJ_DIR) $(BIN_DIR)
	@echo "Clean complete."

# Debug helper: show lists (useful when diagnosing linking issues)
debug:
	@echo "SRC_FILES:    $(SRC_FILES)"
	@echo "TEST_FILES:   $(TEST_FILES)"
	@echo "OBJ_SRC:      $(OBJ_SRC)"
	@echo "OBJ_MAIN:     $(OBJ_MAIN)"
	@echo "OBJ_TESTS:    $(OBJ_TESTS)"
	@echo "APP_BIN:      $(APP_BIN)"
	@echo "TEST_BIN:     $(TEST_BIN)"
