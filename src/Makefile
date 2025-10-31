CXX = g++
STD = -std=c++20
CPPFLAGS = -Wall -O3 -I../../include/
LIBS = -lboost_program_options -lboost_filesystem -lboost_thread 
BIN = main
ODIR = obj

# Objects
MAIN_OBJ = $(ODIR)/main.o
READ_PARAMETRS_OBJ = $(ODIR)/read_parameters.o
SEARCH_FILES_OBJ = $(ODIR)/search_files.o
OUTPUT_DATA_OBJ = $(ODIR)/output_data.o
ALL_OBJS_BUT_MAIN = $(READ_PARAMETRS_OBJ) $(SEARCH_FILES_OBJ) $(OUTPUT_DATA_OBJ)

$(BIN): $(MAIN_OBJ) $(ALL_OBJS_BUT_MAIN)
	$(CXX) $(STD) $(CPPFLAGS) $^ $(LIBS) -o $@  
	
# create obj dir before bilding first object
$(READ_PARAMETRS_OBJ): read_parameters.cpp 
	mkdir $(ODIR) 
	$(CXX) $(STD) $(CPPFLAGS) -c $< -o $@

$(SEARCH_FILES_OBJ): search_files.cpp
	$(CXX) $(STD) $(CPPFLAGS) -c $< -o $@

$(OUTPUT_DATA_OBJ): output_data.cpp 
	$(CXX) $(STD) $(CPPFLAGS) -c $< -o $@

$(MAIN_OBJ): main.cpp $(ALL_OBJS_BUT_MAIN)
	$(CXX) $(STD) $(CPPFLAGS) -c $< -o $@

.PHONY: clean

clean:
	rm -rf $(ODIR) main