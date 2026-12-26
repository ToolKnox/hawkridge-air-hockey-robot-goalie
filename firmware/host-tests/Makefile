# Host unit tests for the goalie firmware logic. Native g++, no board.
# make -C firmware/host-tests              (build output in ./build unless BUILD=<dir> is given)
BUILD ?= build
CXX ?= g++
CXXFLAGS ?= -std=c++11 -Wall -Wextra -Werror -O1 -I../goalie

all: $(BUILD)/test_goalie_logic
	$(BUILD)/test_goalie_logic

$(BUILD)/test_goalie_logic: test_goalie_logic.cpp ../goalie/goalie_logic.h ../goalie/config.h
	mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ test_goalie_logic.cpp -lm

clean:
	rm -f $(BUILD)/test_goalie_logic

.PHONY: all clean
