CC ?= cc
CFLAGS ?= -std=c17 -O2 -Wall -Wextra -Wpedantic
PROGRAMS = 01_framebuffer 02_lines 03_triangles 04_cube
.PHONY: all run clean
all: $(PROGRAMS)
%: %.c
	$(CC) $(CFLAGS) $< -lm -o $@
run: all
	@set -e; for p in $(PROGRAMS); do ./$$p; done
clean:
	rm -f $(PROGRAMS) $(addsuffix .ppm,$(PROGRAMS))
