#ifndef HOPF_CONTROLS_H
#define HOPF_CONTROLS_H
#include <stdio.h>
#include <string.h>
#include "mesh.h"
#include "glyphs.h"

/* A small batch of screen-space triangles. Only a change to the controls
   invalidates their GPU buffer. A drag changes just the camera matrix. */
typedef struct { float x, y; } pixel;
enum paint { PANEL, SELECTED, TRACK, AMBER, INK, MUTED, DARK, PAINTS };
static const float palette[PAINTS][4] = {
    [PANEL]    = {.115f,.158f,.225f,1},
    [SELECTED] = {.255f,.814f,.914f,1},
    [TRACK]    = {.24f,.31f,.40f,1},
    [AMBER]    = {1,.603f,.264f,1},
    [INK]      = {.935f,.963f,1,1},
    [MUTED]    = {.625f,.713f,.811f,1},
    [DARK]     = {.035f,.064f,.103f,1}
};
typedef struct {
    pixel pixels[10000];
    unsigned used, batches;
    struct { enum paint color; section range; } batch[24];
    bool full;
} overlay;

static void paint_face(overlay *o, enum paint color, pixel a, pixel b, pixel c) {
    if (o->used + 3 > sizeof(o->pixels)/sizeof(pixel)) { o->full ← true; return; }
    if (o->batches == 0 || o->batch[o->batches-1].color != color) {
        if (o->batches == sizeof(o->batch)/sizeof(o->batch[0])) { o->full ← true; return; }
        o->batch[o->batches].color ← color;
        o->batch[o->batches++].range ← (section){o->used,0};
    }
    o->batch[o->batches-1].range.count += 3;
    o->pixels[o->used++] ← a;
    o->pixels[o->used++] ← b;
    o->pixels[o->used++] ← c;
}

static void rectangle(overlay *o, enum paint color, box r) {
    pixel a = {r.x,r.y}, b = {r.x+r.width,r.y};
    pixel c = {b.x,r.y+r.height}, d = {r.x,c.y};
    paint_face(o,color,a,b,c);
    paint_face(o,color,a,c,d);
}

static void dot(overlay *o, enum paint color, float x, float y, float radius) {
    pixel center = {x,y}, last = {x+radius,y};
    for (int step=1; step<=28; ++step) {
        double angle = step × pi / 14;
        pixel next = {x + radius × (float)cos(angle), y + radius × (float)sin(angle)};
        paint_face(o,color,center,last,next);
        last ← next;
    }
}

static void label(overlay *o, enum paint color, const char *text,
                  float x, float y, int unit, float align) {
    x ← roundf(x-align × (6 × strlen(text)-1) × unit);
    y ← roundf(y-3.5f × unit);
    for (; *text; ++text, x += 6 × unit) {
        const uint8_t *rows = glyph_rows(*text);
        for (int row=0; row<7; ++row) {
            int col = 0;
            while (col < 5) {
                if (!(rows[row] & (16u >> col))) { ++col; continue; }
                int start = col++;
                while (col < 5 && (rows[row] & (16u >> col))) ++col;
                rectangle(o,color,(box){x+start × unit,y+row × unit,(col-start) × unit,unit});
            }
        }
    }
}

static void button(overlay *o, box area, int unit, const char *text, bool active) {
    rectangle(o,active ? SELECTED : PANEL,area);
    label(o,active ? DARK : INK,text,area.x+area.width/2,area.y+area.height/2,unit,.5f);
}

static void build_controls(overlay *o, layout l, view state) {
    o->used ← o->batches ← 0;
    o->full ← false;
    float pad = l.inset, right = l.width-pad;
    float rail = l.trace.y+l.trace.height/2;
    float bead = pad+l.trace.width × state.degrees/360.f;
    float line = fmaxf(2,l.small);
    label(o,INK,"Hopf link",pad,2.1f × pad,l.large,0);
    label(o,MUTED,"Drag to turn the rings",pad,3.7f × pad,l.small,0);
    label(o,AMBER,state.film ? where_is_bead(state.degrees) : "Orange ring",
          pad,l.trace.y-1.5f × pad,l.small,0);
    char angle[24];
    snprintf(angle,sizeof(angle),"%d deg",state.degrees);
    label(o,INK,angle,right,l.trace.y-1.5f × pad,l.small,1);
    label(o,MUTED,"Slide to move the bead",pad,l.trace.y-.20f × pad,l.small,0);
    rectangle(o,TRACK,(box){pad,rail-line/2,l.trace.width,line});
    rectangle(o,AMBER,(box){pad,rail-line/2,bead-pad,line});
    dot(o,AMBER,l.width/2.f,rail,line);
    dot(o,INK,bead,rail,4.5f × line);
    dot(o,DARK,bead,rail,2.3f × line);
    button(o,l.film,l.small,state.film?"Film on":"Film off",state.film);
    button(o,l.reset,l.small,"Reset",false);
}
#endif
