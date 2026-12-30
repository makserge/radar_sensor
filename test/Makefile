# Host tests:  make -C test
CXX ?= g++
SANITIZE ?= -fsanitize=address,undefined -fno-sanitize-recover=all -g

.PHONY: all clean
all: sighting_host_test ld24xx_host_test
	./sighting_host_test
	./ld24xx_host_test

ld24xx_host_test: ld24xx_host_test.cpp ../src/ld24xx_frames.cpp ../src/ld2412_config.cpp ../include/ld24xx_frames.h ../include/ld2412_config.h
	$(CXX) -std=c++11 -Wall -Wextra -pedantic $(SANITIZE) -I../include ld24xx_host_test.cpp ../src/ld24xx_frames.cpp ../src/ld2412_config.cpp -o $@

sighting_host_test: sighting_host_test.cpp ../src/ld2454_sighting.cpp ../include/ld2454_sighting.h
	$(CXX) -std=c++11 -Wall -Wextra -pedantic $(SANITIZE) -I../include sighting_host_test.cpp ../src/ld2454_sighting.cpp -o $@

clean:
	rm -rf sighting_host_test ld24xx_host_test *.dSYM
