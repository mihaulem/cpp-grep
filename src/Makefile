CXX = g++
CPPFLAGS = -Wall -O3 -I../../include/
LIBS = -lboost_program_options
BIN = main
ODIR = obj
MAIN = $(ODIR)/main.o
READ_PARAMETRS = $(ODIR)/read_parameters.o
OBJECTS = $(MAIN) $(READ_PARAMETRS)

$(BIN): $(OBJECTS)
	$(CXX) $(CPPFLAGS) $^ $(LIBS) -o $@  
	
$(MAIN): main.cpp $(READ_PARAMETRS)
	$(CXX) $(CPPFLAGS) -c $< -o $@

$(READ_PARAMETRS): read_parameters.cpp 
	mkdir $(ODIR)
	$(CXX) $(CPPFLAGS) -c $< -o $@

.PHONY: clean

clean:
	rm -rf $(ODIR) main