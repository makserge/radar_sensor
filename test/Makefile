# Host test of the quick "somebody is here" message:  make -C test
CXX ?= g++
SANITIZE ?= -fsanitize=address,undefined -fno-sanitize-recover=all -g

.PHONY: all clean
all: sighting_host_test
	./sighting_host_test

sighting_host_test: sighting_host_test.cpp ../src/ld2454_sighting.cpp ../include/ld2454_sighting.h
	$(CXX) -std=c++11 -Wall -Wextra -pedantic $(SANITIZE) -I../include sighting_host_test.cpp ../src/ld2454_sighting.cpp -o $@

clean:
	rm -rf sighting_host_test *.dSYM
