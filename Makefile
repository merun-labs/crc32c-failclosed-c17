CC ?= gcc
PYTHON ?= python3
PORTABLE_CFLAGS := -O2 -std=c17 -Wall -Wextra -Werror -pthread
HW_CFLAGS := -O2 -std=c17 -Wall -Wextra -Werror -msse4.2 -pthread
LIBS := -lm -pthread

.PHONY: all run prove disasm clean

all: crc32c_bench

tu1_crc32c_sw.o: tu1_crc32c_sw.c crc32c_frame.h
	$(CC) $(PORTABLE_CFLAGS) -c tu1_crc32c_sw.c -o $@

tu2_crc32c_hw.o: tu2_crc32c_hw.c crc32c_frame.h
	$(CC) $(HW_CFLAGS) -c tu2_crc32c_hw.c -o $@

crc32c_bench.o: crc32c_bench.c crc32c_frame.h
	$(CC) $(PORTABLE_CFLAGS) -c crc32c_bench.c -o $@

crc32c_bench: tu1_crc32c_sw.o tu2_crc32c_hw.o crc32c_bench.o
	$(CC) $(PORTABLE_CFLAGS) $^ -o $@ $(LIBS)

run: all
	./crc32c_bench

prove:
	$(PYTHON) verify_frame_z3.py

disasm: tu1_crc32c_sw.o tu2_crc32c_hw.o
	objdump -d -M intel tu1_crc32c_sw.o > tu1_crc32c_sw.asm
	objdump -d -M intel tu2_crc32c_hw.o > tu2_crc32c_hw.asm

clean:
	rm -f crc32c_bench *.o *.asm
