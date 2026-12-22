CC     = gcc
CFLAGS = -Wall -Wextra -Wvla -Wno-unknown-pragmas

SRC = src/tpg.c
HDR = src/tpg.h
TB  = tb/tb.c

# Build the testbench into build/
build/tb: $(TB) $(SRC) $(HDR)
	mkdir -p build
	$(CC) $(CFLAGS) -o build/tb $(TB) $(SRC)

# Build (if needed) and run the testbench
test: build/tb
	./build/tb

# Delete everything generated (including HLS results)
clean:
	rm -rf build

.PHONY: test clean
