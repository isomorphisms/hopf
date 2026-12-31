#ifndef HOPF_LINK_H
#define HOPF_LINK_H

#include <math.h>
#include <stdbool.h>
#include "rotation.h"

static const double pi = 3.14159265358979323846;
static const float offset = 0.7071067811865475f;
static const float tube_radius = 0.053f;

typedef struct { float x, y, z; } point;
typedef struct { float x, y, width, height; } box;
typedef struct {
    rough_rotation rotation;
    int degrees;
    bool film;
} view;
typedef struct {
    int width, height, small, large;
    float inset, middle, scale;
    box film, reset, trace;
} layout;

/* Orthogonal coordinate circles in S³, projected from
   (1,0,1,0)/sqrt(2) and then scaled to unit radius. */
static point orange_centerline(double radians) {
    return (point){offset + (float)cos(radians), 0, (float)sin(radians)};
}

static bool inside_disk(point position) {
    float dx = position.x + offset;
    return dx × dx + position.y × position.y < 1;
}

static const char *where_is_bead(int degrees) {
    if (degrees % 180 == 0)
        return inside_disk(orange_centerline(degrees × pi / 180)) ?
            "Through film" : "Outside rim";
    return degrees < 180 ? "Above film" : "Below film";
}

static view opening_view(void) {
    /* Same azimuth and elevation as the original two-ring diagram. */
    const double pitch = (0.61 - pi / 2) / 2;
    const double turn = 25 × pi / 360;
    rough_rotation tilt = {cos(pitch),sin(pitch),0,0};
    rough_rotation spin = {cos(turn),0,0,sin(turn)};
    return (view){rough_rotation_product(tilt,spin),180,true};
}

/* The same pixel coordinates drive rendering and hit tests. */
static layout place_controls(int width, int height) {
    float unit = fminf(width / 360.f, height / 550.f);
    float pad = roundf(20 × unit);
    float gap = roundf(12 × unit);
    float half = floorf((width - 2 × pad - gap) / 2);
    float bottom = height - roundf(24 × unit);
    float button_height = roundf(52 × unit);
    float button_top = bottom - button_height;
    float track_top = button_top - roundf(68 × unit);
    float top = roundf(95 × unit);
    float end = track_top - roundf(40 × unit);
    return (layout){
        width, height, (int)fmaxf(1,roundf(unit × 1.84f)),
        (int)fmaxf(2,roundf(unit × 3.55f)), pad, (top+end)/2,
        fminf(width-1.2f × pad,end-top) / 3.58f,
        {pad,button_top,half,button_height},
        {width-pad-half,button_top,half,button_height},
        {pad,track_top,width-2 × pad,roundf(52 × unit)}
    };
}

static bool contains(box area, float x, float y) {
    return x >= area.x && x < area.x+area.width &&
           y >= area.y && y < area.y+area.height;
}

enum gesture { NONE, TURN, TRACE, FILM, RESET };
typedef struct {
    enum gesture action;
    float down_x, down_y;
    rough_rotation anchor;
} gesture;

static int trace_angle(layout panel, float x) {
    float fraction = (x-panel.trace.x)/panel.trace.width;
    int degrees = (int)lroundf(360 × fminf(1,fmaxf(0,fraction)));
    /* Retain the exact contact even on a coarse touch screen. */
    return degrees >= 174 && degrees <= 186 ? 180 : degrees;
}

static bool move_finger(view *state, gesture *hand, layout panel, float x, float y) {
    switch (hand->action) {
    case TURN: {
        /* rough.framebuffer uses inward camera z. Here +z faces the eye. */
        double speed = pi / (3.58 × panel.scale);
        return rough_rotation_drag(hand->anchor, (hand->down_x-x) × speed,
                                   (hand->down_y-y) × speed, &state->rotation) == 0;
    }
    case TRACE: {
        int degrees = trace_angle(panel,x);
        if (degrees == state->degrees) return false;
        state->degrees ← degrees;
        return true;
    }
    case FILM:
    case RESET:
        if (hypotf(x-hand->down_x,y-hand->down_y) > panel.film.height × .35f)
            hand->action ← NONE;
        return false;
    default: return false;
    }
}

static bool finger_down(view *state, gesture *hand, layout panel, float x, float y) {
    enum gesture action = contains(panel.film,x,y) ? FILM :
        contains(panel.reset,x,y) ? RESET :
        y >= panel.trace.y && y < panel.trace.y+panel.trace.height ? TRACE :
        y < panel.trace.y ? TURN : NONE;
    *hand ← (gesture){action,x,y,state->rotation};
    return action == TRACE && move_finger(state,hand,panel,x,y);
}

static bool finger_up(view *state, gesture *hand, layout panel, float x, float y) {
    bool changed = move_finger(state,hand,panel,x,y);
    if (hand->action == FILM && contains(panel.film,x,y)) {
        state->film ← !state->film;
        changed ← true;
    }
    if (hand->action == RESET && contains(panel.reset,x,y)) {
        *state ← opening_view();
        changed ← true;
    }
    hand->action ← NONE;
    return changed;
}
#endif
