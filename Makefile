# ===========================================
#        Project configuration
# ===========================================
CXX       := g++
CXXFLAGS  := -std=c++20 -Wall -Wextra -Wpedantic -O2
LDFLAGS   := 
INCLUDES  := -Iinclude
SRC_DIR   := src
OBJ_DIR   := obj
BIN       := cpp-grep

# collect all .cpp files automatically
SRC       := $(wildcard $(SRC_DIR)/*.cpp)
OBJ       := $(patsubst $(SRC_DIR)/%.cpp, $(OBJ_DIR)/%.o, $(SRC))

# ===========================================
#             Build rules
# ===========================================

all: $(BIN)

$(BIN): $(OBJ)
	$(CXX) $(OBJ) -o $@ $(LDFLAGS)

# rule for compiling each .cpp file into .o
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(OBJ_DIR)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# ===========================================
#              Utility targets
# ===========================================

clean:
	rm -rf $(OBJ_DIR) *.o $(BIN)

run: $(BIN)
	./$(BIN)

debug: CXXFLAGS += -g -O0
debug: clean $(BIN)

asan: CXXFLAGS += -fsanitize=address,undefined -g -O1
asan: LDFLAGS  += -fsanitize=address,undefined
asan: clean $(BIN)

# ===========================================
#           Unit test targets (Catch2)
# ===========================================

TEST_DIR := tests
TEST_BIN := test_run
TEST_SRC := $(wildcard $(TEST_DIR)/*.cpp)
TEST_SOURCES := $(filter-out $(SRC_DIR)/main.cpp, $(wildcard $(SRC_DIR)/*.cpp))

test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): $(TEST_SRC)
	$(CXX) $(CXXFLAGS) \
	-Iinclude -I$(TEST_DIR) \
	$(TEST_SRC) $(TEST_SOURCES) \
	-o $(TEST_BIN)
	
.PHONY: all clean run debug asan