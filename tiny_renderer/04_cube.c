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
 * Return a signed 2D cross product for the directed edge a -> b.
 * The sign tells us which side of the edge the sample lies on.
 * x2 and y2 are doubled coordinates: 2*x+1 represents x+0.5.
 * This samples pixel centres using integer arithmetic; int64_t gives
 * the products additional range for the modest coordinates used here.
 */
static int64_t edge(Point a, Point b, int x2, int y2) {
    return (int64_t)(b.x-a.x)*(y2-2*a.y)
         - (int64_t)(b.y-a.y)*(x2-2*a.x);
}
/*
 * Return the smallest of three coordinates for a bounding-box minimum.
 */
static int min3(int a,int b,int c) { return a<b?(a<c?a:c):(b<c?b:c); }
/*
 * Return the largest of three coordinates for a bounding-box maximum.
 */
static int max3(int a,int b,int c) { return a>b?(a>c?a:c):(b>c?b:c); }
/*
 * Fill the triangle defined by the three screen-space vertices.
 * Reject zero-area triangles, then find and clip their bounding box.
 * Test each pixel centre against all three directed edges. A sample is
 * inside when all edge signs match the triangle orientation (or are zero).
 * Both clockwise and counterclockwise vertex orders are supported.
 * Shared boundary pixels can be written twice; there is no depth test.
 */
static void triangle(uint8_t *fb, Point a, Point b, Point c, Color color) {
    int64_t area=edge(a,b,2*c.x,2*c.y);
    if (!area) return;
    int xmin=min3(a.x,b.x,c.x), xmax=max3(a.x,b.x,c.x);
    int ymin=min3(a.y,b.y,c.y), ymax=max3(a.y,b.y,c.y);
    if (xmin<0) xmin=0;
    if (ymin<0) ymin=0;
    if (xmax>=W) xmax=W-1;
    if (ymax>=H) ymax=H-1;
    for(int y=ymin;y<=ymax;++y) for(int x=xmin;x<=xmax;++x) {
        int64_t e0=edge(a,b,2*x+1,2*y+1);
        int64_t e1=edge(b,c,2*x+1,2*y+1);
        int64_t e2=edge(c,a,2*x+1,2*y+1);
        if ((area>0 && e0>=0 && e1>=0 && e2>=0) ||
            (area<0 && e0<=0 && e1<=0 && e2<=0)) put_pixel(fb,x,y,color);
    }
}

typedef struct { double x,y,z; } Vec3;
typedef struct { int a,b,c; Color color; double depth; } Face;
/*
 * Rotate a 3D vertex around the Y axis, then the X axis.
 * ay and ax are angles in radians. Sine and cosine mix the coordinates.
 * Return the transformed vector by value; the input vertex is unchanged.
 */
static Vec3 rotate(Vec3 v, double ay, double ax) {
    double x=v.x*cos(ay)+v.z*sin(ay), z=-v.x*sin(ay)+v.z*cos(ay);
    return (Vec3){x,v.y*cos(ax)-z*sin(ax),v.y*sin(ax)+z*cos(ax)};
}
/*
 * Convert a camera-space 3D vertex into a 2D framebuffer coordinate.
 * Dividing x and y by positive z makes distant geometry appear smaller.
 * Multiply by focal length (350 pixels), offset by the image centre,
 * invert y for screen coordinates, and round to integer pixel positions.
 * This demo assumes z > 0 and does not implement near-plane clipping.
 */
static Point project(Vec3 v) {
    /* All demo vertices are in front of camera; no near-plane clipping. */
    assert(v.z>0);
    return (Point){(int)lround(W/2.0+350*v.x/v.z),
                   (int)lround(H/2.0-350*v.y/v.z)};
}
/*
 * Compare two Face records for qsort, ordering farthest depth first.
 * qsort supplies generic const void pointers to array elements. Cast
 * them to const Face pointers before using -> to read their depth fields.
 * Return negative, zero or positive to indicate ordering. Farther faces
 * are drawn first so nearer faces can overwrite them (painter algorithm).
 */
static int far_first(const void *a,const void *b) {
    double d=((const Face*)b)->depth-((const Face*)a)->depth;
    return (d>0)-(d<0);
}
/*
 * Allocate the framebuffer and define a cube using eight vertices and
 * twelve triangular faces. Rotate and translate vertices into camera space,
 * project them, compute average face depths, sort far-to-near, rasterize,
 * save the image, and release the allocated memory.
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
    Vec3 v[8]={{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},
               {-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
    Face faces[]={
        {0,1,2,{55,151,226},0},{0,2,3,{55,151,226},0},
        {4,5,6,{40,90,160},0},{4,6,7,{40,90,160},0},
        {0,4,7,{42,190,160},0},{0,7,3,{42,190,160},0},
        {1,5,6,{235,141,65},0},{1,6,2,{235,141,65},0},
        {3,2,6,{150,210,250},0},{3,6,7,{150,210,250},0},
        {0,1,5,{90,100,150},0},{0,5,4,{90,100,150},0}};
    Point screen[8];
    for(int i=0;i<8;++i) {
        v[i]=rotate(v[i],0.65,0.42); v[i].z+=4.5;
        screen[i]=project(v[i]);
    }
    Point center=project((Vec3){0,0,4.5});
    assert(center.x==W/2 && center.y==H/2);
    for(size_t i=0;i<sizeof faces/sizeof *faces;++i)
        faces[i].depth=(v[faces[i].a].z+v[faces[i].b].z+v[faces[i].c].z)/3;
    qsort(faces,sizeof faces/sizeof *faces,sizeof *faces,far_first);
    for(size_t i=0;i<sizeof faces/sizeof *faces;++i) {
        Face f=faces[i];
        triangle(fb,screen[f.a],screen[f.b],screen[f.c],f.color);
        line(fb,screen[f.a],screen[f.b],f.color);
    }
    int ok=save_ppm("04_cube.ppm",fb);
    free(fb);
    return ok?EXIT_SUCCESS:EXIT_FAILURE;
}
