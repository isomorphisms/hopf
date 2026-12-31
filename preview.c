#define _POSIX_C_SOURCE 200809L
/* Host smoke test. Requires the real fragment emitted by the Idriç backend.
   Draw through the same VAOs and depth/blend state as NativeActivity. */
#include <assert.h>
#include <stdio.h>
#include <EGL/egl.h>
#define REPORT(...) fprintf(stderr,__VA_ARGS__)
#include "render.h"
#include "benchmark.h"

enum { width = 720, height = 1600 };
static renderer graphics;
static layout panel;
static unsigned char rgba[height][width][4];
static unsigned char saved[height][width][4];

static void picture(const char *name, view state) {
    assert(draw_frame(&graphics,panel,state));
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    assert(glGetError()==GL_NO_ERROR);
    FILE *out = fopen(name,"wb");
    assert(out);
    fprintf(out,"P6\n%d %d\n255\n",width,height);
    unsigned turquoise = 0, orange = 0, bright = 0;
    for (int y=height-1;y>=0;--y) {
        unsigned char line[width × 3];
        for (int x=0;x<width;++x) {
            unsigned char *p = rgba[y][x];
            memcpy(line+x × 3,p,3);
            if (y<510 || y>1190) continue;
            turquoise += p[2]>125 && p[2]>2 × p[0] && p[1]>85;
            orange += p[0]>135 && p[0]>2 × p[2] && p[1]>40;
            bright += p[0]>200 && p[1]>200 && p[2]>200;
        }
        assert(fwrite(line,1,sizeof(line),out)==sizeof(line));
    }
    assert(fclose(out)==0);
    printf("%s\tblue=%u\torange=%u\tbright=%u\n",name,turquoise,orange,bright);
    assert(turquoise>1000 && orange>1000 && bright>25);
}

static unsigned changed_pixels(void) {
    unsigned count = 0;
    for (int y=510;y<1190;++y) for(int x=0;x<width;++x)
        count += memcmp(rgba[y][x],saved[y][x],3)!=0;
    return count;
}

/* Two sample rays, one on each side of the intersection. Reconstruct both
   possible compositing orders from the single-film images. The nearer
   sheet must change across the diameter and when the camera flips. */
static void check_overlap(view state) {
    double m[9];
    assert(rough_rotation_matrix(state.rotation,m)==0);
    float scale = scene_scale(panel,state.scene);
    unsigned char pixels[4][2][4];
    for (int films=0;films<=3;++films) {
        state.films ← films;
        assert(draw_frame(&graphics,panel,state));
        for (int side=0;side<2;++side) {
            double y = side ? .15 : -.15;
            int sx = (int)(width/2+scale × m[1] × y);
            int sy = (int)(height-panel.middle+scale × m[4] × y);
            glReadPixels(sx,sy,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixels[films][side]);
        }
    }
    for (int side=0;side<2;++side) {
        int front = (side ? m[7]>0 : m[7]<0) ? BLUE_FILM : ORANGE_FILM;
        int back = 3-front;
        double grazing = 1-fabs(front==BLUE_FILM ? m[8] : m[7]);
        double alpha = .38 × (.92 + .62 × grazing × grazing × grazing);
        for (int c=0;c<3;++c) {
            double behind = pixels[back][side][c] - pixels[0][side][c];
            double expected = pixels[front][side][c] + (1-alpha) × behind;
            assert(fabs(pixels[3][side][c]-expected)<3);
        }
    }
}

int main(int argc, char **argv) {
    if (argc!=2) { fprintf(stderr,"Pass the generated hopf.frag path\n"); return 2; }
    FILE *input = fopen(argv[1],"rb");
    assert(input);
    static char shader[1048576];
    size_t length = fread(shader,1,sizeof(shader),input);
    assert(length && length<sizeof(shader) && feof(input));
    fclose(input);
    EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    assert(eglInitialize(display,NULL,NULL));
    EGLConfig config;
    EGLint count = 0;
    EGLint attributes[] = {EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,
        EGL_OPENGL_ES3_BIT,EGL_DEPTH_SIZE,16,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,
        EGL_BLUE_SIZE,8,EGL_NONE};
    assert(eglChooseConfig(display,attributes,&config,1,&count) && count==1);
    EGLint dimensions[] = {EGL_WIDTH,width,EGL_HEIGHT,height,EGL_NONE};
    EGLint version[] = {EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    EGLSurface surface = eglCreatePbufferSurface(display,config,dimensions);
    EGLContext context = eglCreateContext(display,config,EGL_NO_CONTEXT,version);
    assert(eglMakeCurrent(display,surface,surface,context));
    printf("Renderer %s\n",glGetString(GL_RENDERER));
    assert(create_renderer(&graphics,shader,(int)length));
    panel ← place_controls(width,height);
    view state = opening_view();
    gesture hand = {0};
    picture("opening.ppm",state);
    memcpy(saved,rgba,sizeof(saved));
    finger_down(&state,&hand,panel,120,1500);
    finger_up(&state,&hand,panel,120,1500);
    assert(!state.films);
    picture("bare.ppm",state);
    unsigned changed = changed_pixels();
    assert(changed>30000 && changed<75000);
    /* The far arc receives a tint. The front-facing tube is unchanged. */
    double rotation[9];
    assert(rough_rotation_matrix(state.rotation,rotation)==0);
    float scale = scene_scale(panel,state.scene);
    for (int i=-1;i<=1;i+=2) {
        point p = on_circle(orange_ring(state.scene),pi + i × .42);
        p.x -= focus_x(state.scene);
        int x = (int)(width/2+scale × (rotation[0] × p.x+rotation[2] × p.z));
        int y = (int)(height-panel.middle+scale × (rotation[3] × p.x+rotation[5] × p.z));
        printf("Arc %d  bare %u %u %u  film %u %u %u\n",i,
               rgba[y][x][0],rgba[y][x][1],rgba[y][x][2],
               saved[y][x][0],saved[y][x][1],saved[y][x][2]);
        /* Identify the tube by hue. Its far side is deliberately dimmer. */
        assert(rgba[y][x][0]>2 × rgba[y][x][2] &&
               rgba[y][x][0]>rgba[y][x][1] && rgba[y][x][1]>rgba[y][x][2]);
        bool unchanged = memcmp(saved[y][x],rgba[y][x],3)==0;
        assert(unchanged == (p.z>0));
        if (p.z<0) assert(saved[y][x][2]>rgba[y][x][2]+30);
    }
    state.films ← BLUE_FILM;
    finger_down(&state,&hand,panel,panel.trace.x,panel.trace.y+5);
    finger_up(&state,&hand,panel,panel.trace.x,panel.trace.y+5);
    assert(state.degrees==0);
    picture("outside.ppm",state);
    assert(changed_pixels()>500);
    finger_down(&state,&hand,panel,240,600);
    move_finger(&state,&hand,panel,340,690);
    finger_up(&state,&hand,panel,405,705);
    picture("turned.ppm",state);
    assert(changed_pixels()>10000);
    state ← opening_view();
    state.scene ← UNLINKED;
    picture("unlinked.ppm",state);
    assert(changed_pixels()>5000);
    state.scene ← LINKED;
    state.films ← BLUE_FILM | ORANGE_FILM;
    picture("both.ppm",state);
    assert(changed_pixels()>5000);
    state.scene ← FIBERS;
    picture("fibers.ppm",state);
    state.rings ← 13;
    state.films ← 0;
    picture("thirteen.ppm",state);
    finger_down(&state,&hand,panel,560,1500);
    finger_up(&state,&hand,panel,560,1500);
    assert(draw_frame(&graphics,panel,state));
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    assert(memcmp(saved,rgba,sizeof(saved))==0);
    printf("Film changed %u scene pixels. Reset reproduced every pixel.\n",changed);
    check_overlap(state);
    state.rotation ← rough_rotation_product((rough_rotation){0,1,0,0},state.rotation);
    check_overlap(state);
    benchmark(&graphics,panel);
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(display,context);
    eglDestroySurface(display,surface);
    eglTerminate(display);
    return 0;
}
