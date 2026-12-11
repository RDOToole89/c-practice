#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>

enum { W = 640, H = 480 };
typedef struct { uint8_t r, g, b; } Color;
typedef struct { int x, y; } Point;

/*
 * Write one RGB pixel directly into the framebuffer.
 * fb points to the first byte of the allocated image; no copy is made.
 * Reject coordinates outside the image before doing pointer arithmetic.
 * (y * W + x) finds the pixel index; multiplying by 3 finds its byte offset.
 * Since fb is a uint8_t pointer, adding the offset advances by bytes.
 * pixel[0], pixel[1], pixel[2] dereference the red, green and blue bytes.
 */
static void put_pixel(uint8_t *fb, int x, int y, Color c) {
    if (x < 0 || x >= W || y < 0 || y >= H) return;
    uint8_t *pixel = fb + ((size_t)y * W + x) * 3;
    pixel[0] = c.r; pixel[1] = c.g; pixel[2] = c.b;
}
/*
 * Fill the entire framebuffer with a single background colour.
 * Visit every row and column and reuse put_pixel to write the RGB bytes.
 */
static void clear(uint8_t *fb, Color c) {
    for (int y=0; y<H; ++y)
        for (int x=0; x<W; ++x) put_pixel(fb,x,y,c);
}
/*
 * Save the framebuffer as a binary P6 PPM image.
 * path points to a null-terminated filename; const prevents modification.
 * fb is read-only here: write the header, then all W * H * 3 raw bytes.
 * Return 1 on success or 0 if opening, writing or closing fails.
 */
static int save_ppm(const char *path, const uint8_t *fb) {
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return 0; }
    int ok = fprintf(f,"P6\n%d %d\n255\n",W,H) > 0;
    ok = (fwrite(fb,1,(size_t)W*H*3,f) == (size_t)W*H*3) && ok;
    if (fclose(f) != 0) ok = 0;
    return ok;
}

/*
 * Rasterize a line from a to b using Bresenham's integer algorithm.
 * dx and dy describe the horizontal and vertical distances; sx and sy
 * choose the direction of travel. err tracks deviation from the ideal line.
 * Each iteration writes a pixel and advances one or both coordinates.
 * a is passed by value, so moving it does not change the caller's point.
 */
static void line(uint8_t *fb, Point a, Point b, Color c) {
    int dx=abs(b.x-a.x), sx=a.x<b.x?1:-1;
    int dy=-abs(b.y-a.y), sy=a.y<b.y?1:-1;
    int err=dx+dy;
    for (;;) {
        put_pixel(fb,a.x,a.y,c);
        if (a.x==b.x && a.y==b.y) break;
        int e2=2*err;
        if (e2>=dy) { err+=dy; a.x+=sx; }
        if (e2<=dx) { err+=dx; a.y+=sy; }
    }
}
/*
 * Allocate the framebuffer, verify pixel writes, draw a grid and radial
 * lines, test a zero-length line, save the PPM, and release the memory.
 */
int main(void) {
    uint8_t *fb=malloc((size_t)W*H*3);
    if (!fb) { perror("malloc"); return EXIT_FAILURE; }
    clear(fb,(Color){15,23,42});
    /* Check RGB layout and bounds before drawing. */
    put_pixel(fb,1,1,(Color){11,22,33});
    size_t off=((size_t)W+1)*3;
    assert(fb[off]==11 && fb[off+1]==22 && fb[off+2]==33);
    put_pixel(fb,-1,0,(Color){255,255,255});
    assert(fb[0]==15);
    clear(fb,(Color){15,23,42});
    for(int x=40;x<W;x+=40) line(fb,(Point){x,0},(Point){x,H-1},(Color){30,41,59});
    for(int y=40;y<H;y+=40) line(fb,(Point){0,y},(Point){W-1,y},(Color){30,41,59});
    for(int i=0;i<32;++i) {
        double a=i*6.28318530718/32;
        Point end={320+(int)(190*cos(a)),240+(int)(190*sin(a))};
        line(fb,(Point){320,240},end,(Color){70+i*5,220-i*3,245});
    }
    line(fb,(Point){0,0},(Point){0,0},(Color){1,2,3});
    assert(fb[0]==1 && fb[1]==2 && fb[2]==3);
    int ok=save_ppm("02_lines.ppm",fb);
    free(fb);
    return ok?EXIT_SUCCESS:EXIT_FAILURE;
}
