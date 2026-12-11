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
 * Allocate the RGB framebuffer, check its layout and bounds handling,
 * draw a gradient and white square, save the PPM, and free the memory.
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
    for(int y=0;y<H;++y) for(int x=0;x<W;++x)
        put_pixel(fb,x,y,(Color){x*255/(W-1),y*255/(H-1),90});
    for(int y=180;y<300;++y) for(int x=260;x<380;++x)
        put_pixel(fb,x,y,(Color){255,255,255});
    int ok=save_ppm("01_framebuffer.ppm",fb);
    free(fb);
    return ok?EXIT_SUCCESS:EXIT_FAILURE;
}
