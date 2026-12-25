CXX := c++
CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -O2
CC := cc
CFLAGS := -std=c11 -Wall -Wextra -Werror -O2
C_SRC := $(wildcard ../src/core/*.c ../src/algorithms/*.c ../src/operations/*.c ../src/parser/*.c)
C_OBJ := $(patsubst ../src/%.c,.build/%.o,$(C_SRC))
all: exact beam multi rank_data memetic patch wave
exact: exact.cpp state.hpp
	$(CXX) $(CXXFLAGS) exact.cpp -o $@
beam: beam.cpp state.hpp optimizer.hpp
	$(CXX) $(CXXFLAGS) beam.cpp -o $@
multi: multi.cpp starts.cpp starts.hpp macro.hpp rank.hpp window_dp.hpp state.hpp optimizer.hpp $(C_OBJ)
	$(CXX) $(CXXFLAGS) -I../include multi.cpp starts.cpp $(C_OBJ) -o $@
memetic: memetic.cpp genome.hpp symmetry.hpp starts.cpp starts.hpp macro.hpp window_dp.hpp state.hpp optimizer.hpp $(C_OBJ)
	$(CXX) $(CXXFLAGS) -I../include memetic.cpp starts.cpp $(C_OBJ) -o $@
patch: patch.cpp collision.hpp bridge.hpp optimizer.hpp state.hpp
	$(CXX) $(CXXFLAGS) patch.cpp -o $@
wave: wave.cpp wave.hpp genome.hpp symmetry.hpp optimizer.hpp starts.cpp starts.hpp macro.hpp window_dp.hpp state.hpp $(C_OBJ)
	$(CXX) $(CXXFLAGS) -I../include wave.cpp starts.cpp $(C_OBJ) -o $@
.build/%.o: ../src/%.c ../include/push_swap.h
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I../include -c $< -o $@
rank_data: rank_data.cpp rank.hpp macro.hpp starts.hpp state.hpp
	$(CXX) $(CXXFLAGS) rank_data.cpp -o $@
test_search: test_search.cpp window_dp.hpp rank.hpp macro.hpp starts.hpp state.hpp
	$(CXX) $(CXXFLAGS) test_search.cpp -o $@
test_genome: test_genome.cpp genome.hpp window_dp.hpp macro.hpp starts.hpp state.hpp
	$(CXX) $(CXXFLAGS) test_genome.cpp -o $@
test_symmetry: test_symmetry.cpp symmetry.hpp optimizer.hpp state.hpp
	$(CXX) $(CXXFLAGS) test_symmetry.cpp -o $@
test_bridge: test_bridge.cpp collision.hpp bridge.hpp optimizer.hpp state.hpp
	$(CXX) $(CXXFLAGS) test_bridge.cpp -o $@
test_wave: test_wave.cpp wave.hpp genome.hpp window_dp.hpp macro.hpp starts.hpp state.hpp
	$(CXX) $(CXXFLAGS) test_wave.cpp -o $@
test: test_search test_genome test_symmetry test_bridge test_wave
	./test_search
	./test_genome
	./test_symmetry
	./test_bridge
	./test_wave
clean:
	rm -rf exact beam multi rank_data test_search memetic test_genome test_symmetry patch test_bridge wave test_wave .build
.PHONY: all clean test
