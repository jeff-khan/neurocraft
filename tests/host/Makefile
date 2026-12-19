# Host unit tests: make -C tests/host test
CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined
ROOT := ../..
SRCS := test_main.cpp $(ROOT)/firmware/shared/nc_signal.cpp $(ROOT)/firmware/shared/nc_protocol.cpp \
        $(ROOT)/firmware/Main_ESP32_UserUnit/src/nc_config.cpp
test: nc_tests
	./nc_tests
nc_tests: $(SRCS) $(wildcard $(ROOT)/firmware/shared/*.h) $(wildcard $(ROOT)/firmware/Main_ESP32_UserUnit/src/*.h)
	$(CXX) $(CXXFLAGS) -I$(ROOT)/firmware -o $@ $(SRCS)
clean:
	rm -f nc_tests
.PHONY: test clean
