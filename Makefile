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

.PHONY: all clean run debug asan