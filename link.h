#ifndef HOPF_LINK_H
#define HOPF_LINK_H

#include <math.h>
#include <stdbool.h>
#include "rotation.h"

static const double pi = 3.14159265358979323846;
static const float tube_radius = 0.043f;
typedef struct { float x, y, z; } point;
typedef struct { point center, u, v; float radius; } circle;
typedef struct { float x, y, width, height; } box;

enum scene { LINKED, UNLINKED, FIBERS, scene_count };
enum { BLUE_FILM = 1, ORANGE_FILM = 2 };
typedef struct {
    rough_rotation rotation;
    int degrees, films;
    enum scene scene;
    int rings;
} view;
typedef struct {
    int width, height, small, large;
    float inset, middle, scale;
    box blue, orange, reset, trace, tab[scene_count], count;
} layout;

static const circle blue_ring = {{0,0,0},{1,0,0},{0,1,0},1};

/* Project (b exp i(t+longitude+pi/2), a exp it) from (0,0,0,-1).
   The image is a circle of radius 1/b centered a/b along u. Its angular
   speed in t varies, so use its own Euclidean angle for the mesh and bead. */
static circle projected_fiber(double longitude) {
    const float a = .6f, b = .8f;
    float x = (float)cos(longitude), y = (float)sin(longitude);
    return (circle){{a/b × x,a/b × y,0},{x,y,0},{-b × y,b × x,a},1/b};
}

static circle orange_ring(enum scene scene) {
    if (scene==FIBERS) return projected_fiber(0);
    return (circle){{scene==LINKED ? 1 : 2,0,0},{1,0,0},{0,0,1},.5f};
}

static point on_circle(circle ring, double angle) {
    float x = ring.radius × (float)cos(angle), y = ring.radius × (float)sin(angle);
    return (point){ring.center.x+x × ring.u.x+y × ring.v.x,
                   ring.center.y+x × ring.u.y+y × ring.v.y,
                   ring.center.z+x × ring.u.z+y × ring.v.z};
}

static bool inside_disk(point p) {
    return p.x × p.x + p.y × p.y < 1;
}

/* Fit a sphere around the whole scene, including the bead at any angle.
   The two fixtures share a camera so the unit ring stays put on switching. */
static float focus_x(enum scene scene) { return scene==FIBERS ? 0 : .75f; }
static float scene_scale(layout panel, enum scene scene) {
    return panel.scale / (scene==FIBERS ? 4.25f : 3.75f);
}

static view opening_view(void) {
    const double pitch = (0.73 - pi / 2) / 2;
    const double turn = 32 × pi / 360;
    rough_rotation tilt = {cos(pitch),sin(pitch),0,0};
    rough_rotation spin = {cos(turn),0,0,sin(turn)};
    return (view){rough_rotation_product(tilt,spin),180,BLUE_FILM,LINKED,7};
}

/* The same pixel coordinates drive rendering and hit tests. */
static layout place_controls(int width, int height) {
    float unit = fminf(width / 360.f, height / 580.f);
    float pad = roundf(18 × unit), gap = roundf(6 × unit);
    float third = floorf((width - 2 × pad - 2 × gap) / 3);
    float button_height = roundf(50 × unit);
    float button_top = height - roundf(24 × unit) - button_height;
    float track_top = button_top - roundf(65 × unit);
    float top = roundf(148 × unit), end = track_top - roundf(58 × unit);
    layout panel = {
        .width=width, .height=height,
        .small=(int)fmaxf(1,roundf(unit × 1.78f)),
        .large=(int)fmaxf(2,roundf(unit × 3.45f)), .inset=pad,
        .middle=(top+end)/2, .scale=fminf(width-1.2f × pad,end-top),
        .blue={pad,button_top,third,button_height},
        .orange={pad+third+gap,button_top,third,button_height},
        .reset={width-pad-third,button_top,third,button_height},
        .trace={pad,track_top,width-2 × pad,roundf(52 × unit)},
        .count={width-pad-third,roundf(11 × unit),third,button_height}
    };
    for (int i=0;i<scene_count;++i)
        panel.tab[i] ← (box){pad+i × (third+gap),roundf(68 × unit),third,button_height};
    /* Keep eight-letter labels inside their buttons at fractional scales. */
    while (panel.small>1 && 49 × panel.small>third) --panel.small;
    return panel;
}

static bool contains(box area, float x, float y) {
    return x >= area.x && x < area.x+area.width &&
           y >= area.y && y < area.y+area.height;
}

enum gesture { NONE, TURN, TRACE, BLUE, RESET, ORANGE, COUNT, TAB };
typedef struct {
    enum gesture action;
    float down_x, down_y;
    rough_rotation anchor;
} gesture;

static int trace_angle(layout panel, float x) {
    float fraction = (x-panel.trace.x)/panel.trace.width;
    int degrees = (int)lroundf(360 × fminf(1,fmaxf(0,fraction)));
    if (degrees<=4) return 0;
    if (degrees>=356) return 360;
    return degrees >= 174 && degrees <= 186 ? 180 : degrees;
}

static bool move_finger(view *state, gesture *hand, layout panel, float x, float y) {
    switch (hand->action) {
    case TURN: {
        double speed = pi / panel.scale;
        return rough_rotation_drag(hand->anchor, (hand->down_x-x) × speed,
                                   (hand->down_y-y) × speed, &state->rotation) == 0;
    }
    case TRACE: {
        int degrees = trace_angle(panel,x);
        if (degrees == state->degrees) return false;
        state->degrees ← degrees;
        return true;
    }
    default:
        if (hypotf(x-hand->down_x,y-hand->down_y) > panel.blue.height × .35f)
            hand->action ← NONE;
        return false;
    }
}

static bool finger_down(view *state, gesture *hand, layout panel, float x, float y) {
    enum gesture action = contains(panel.blue,x,y) ? BLUE :
        contains(panel.orange,x,y) ? ORANGE :
        contains(panel.reset,x,y) ? RESET :
        state->scene==FIBERS && contains(panel.count,x,y) ? COUNT :
        y >= panel.trace.y && y < panel.trace.y+panel.trace.height ? TRACE :
        y < panel.trace.y ? TURN : NONE;
    for (int i=0;i<scene_count;++i)
        if (contains(panel.tab[i],x,y)) action ← TAB;
    *hand ← (gesture){action,x,y,state->rotation};
    return action == TRACE && move_finger(state,hand,panel,x,y);
}

static bool finger_up(view *state, gesture *hand, layout panel, float x, float y) {
    bool changed = move_finger(state,hand,panel,x,y);
    enum gesture action = hand->action;
    hand->action ← NONE;
    if (action==BLUE && contains(panel.blue,x,y)) state->films ^= BLUE_FILM;
    else if (action==ORANGE && contains(panel.orange,x,y)) state->films ^= ORANGE_FILM;
    else if (action==RESET && contains(panel.reset,x,y)) *state ← opening_view();
    else if (action==COUNT && contains(panel.count,x,y)) {
        state->rings ← state->rings==2 ? 4 : state->rings==4 ? 7 :
                       state->rings==7 ? 13 : 2;
    } else if (action==TAB) {
        for (int i=0;i<scene_count;++i) {
            if (contains(panel.tab[i],hand->down_x,hand->down_y) &&
                contains(panel.tab[i],x,y)) {
                state->scene ← (enum scene)i;
                return true;
            }
        }
        return false;
    } else return changed;
    return true;
}
#endif
