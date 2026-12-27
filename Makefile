CC := gcc
CXX := g++
CFLAGS := -std=c11 -Wall -Wextra -Werror -O2
CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -O2

BUILD_DIR := build
INC_FLAGS := -ICore/Inc -Itests/mocks
GUI_INC_FLAGS := -ITouchGFX/gui/include -ICore/Inc -Itests/mocks

.PHONY: all test clean

all: test

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/app_backend.o: Core/Src/app_backend.c Core/Inc/app_backend.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INC_FLAGS) -c Core/Src/app_backend.c -o $@

$(BUILD_DIR)/mock_peripherals.o: tests/mocks/mock_peripherals.c tests/mocks/mock_peripherals.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INC_FLAGS) -c tests/mocks/mock_peripherals.c -o $@

$(BUILD_DIR)/test_backend: tests/test_backend.c $(BUILD_DIR)/app_backend.o $(BUILD_DIR)/mock_peripherals.o | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INC_FLAGS) tests/test_backend.c $(BUILD_DIR)/app_backend.o $(BUILD_DIR)/mock_peripherals.o -o $@

$(BUILD_DIR)/test_model_cpp: tests/test_model_cpp.cpp TouchGFX/gui/src/model/Model.cpp $(BUILD_DIR)/app_backend.o $(BUILD_DIR)/mock_peripherals.o | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(GUI_INC_FLAGS) tests/test_model_cpp.cpp TouchGFX/gui/src/model/Model.cpp $(BUILD_DIR)/app_backend.o $(BUILD_DIR)/mock_peripherals.o -o $@

$(BUILD_DIR)/model_sim_check.o: TouchGFX/gui/src/model/Model.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -DSIMULATOR -ITouchGFX/gui/include -ICore/Inc -c TouchGFX/gui/src/model/Model.cpp -o $@

test: $(BUILD_DIR)/test_backend $(BUILD_DIR)/test_model_cpp $(BUILD_DIR)/model_sim_check.o
	./$(BUILD_DIR)/test_backend
	./$(BUILD_DIR)/test_model_cpp

clean:
	rm -rf $(BUILD_DIR)
