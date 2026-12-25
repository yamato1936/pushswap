CXX := c++
CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -O2
all: exact beam
exact: exact.cpp state.hpp
	$(CXX) $(CXXFLAGS) exact.cpp -o $@
beam: beam.cpp state.hpp optimizer.hpp
	$(CXX) $(CXXFLAGS) beam.cpp -o $@
clean:
	rm -f exact beam
.PHONY: all clean
