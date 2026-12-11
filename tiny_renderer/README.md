# Tiny software renderer in C

Four standalone C17 exercises, with explanatory comments above every function. No graphics library is needed.

1. `01_framebuffer.c`: RGB memory, pointers and PPM output.
2. `02_lines.c`: Bresenham line rasterization.
3. `03_triangles.c`: filled triangles with signed edge functions.
4. `04_cube.c`: rotation, perspective projection and painter sorting.

Run `make run` in this directory to compile and generate all four PPM images. Run `make clean` to remove generated files. The cube assumes positive camera depth; it has no depth buffer or near-plane clipping. Start with the first program and work through them in order.
