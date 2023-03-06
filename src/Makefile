CXX = g++
CPPFLAGS = -Wall -O3 -I../../include/
LIBS = -lboost_program_options -lboost_filesystem
BIN = main
ODIR = obj

# Objects
MAIN_OBJ = $(ODIR)/main.o
READ_PARAMETRS_OBJ = $(ODIR)/read_parameters.o
ALL_OBJS_BUT_MAIN = $(READ_PARAMETRS_OBJ)

	
$(BIN): $(MAIN_OBJ) $(ALL_OBJS_BUT_MAIN)
	$(CXX) $(CPPFLAGS) $^ $(LIBS) -o $@  
	
$(MAIN_OBJ): main.cpp $(ALL_OBJS_BUT_MAIN)
	$(CXX) $(CPPFLAGS) -c $< -o $@

# create obj dir before bilding first object
$(READ_PARAMETRS_OBJ): read_parameters.cpp 
	mkdir $(ODIR) 
	$(CXX) $(CPPFLAGS) -c $< -o $@

.PHONY: clean

clean:
	rm -rf $(ODIR) main