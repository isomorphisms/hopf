/* Test the same interactive state and geometry used for each Android frame. */
#include <assert.h>
#include "controls.h"

/* Independent construction. Take the unit circles in the two complex
   coordinate planes, project from (1,0,1,0)/sqrt(2), then rescale. */
static void check_projection(void) {
    for (int i=0;i<360;++i) {
        double angle = i × pi / 180;
        double real = cos(angle), imaginary = sin(angle);
        double denominator = 1 - real/sqrt(2);
        double x = real/(2 × denominator);
        double perpendicular = imaginary/(sqrt(2) × denominator);
        assert(fabs(hypot(-x+offset,perpendicular)-1)<1e-6);
        point orange = orange_centerline(atan2(perpendicular,x-offset));
        assert(fabs(orange.x-x)<1e-6 && orange.y==0 &&
               fabs(orange.z-perpendicular)<1e-6);
    }
}

static void check_mesh(void) {
    static mesh m;
    make_mesh(&m);
    assert(m.used == vertices && m.written == indices);
    for (unsigned j=0; j<m.written; ++j) assert(m.triangles[j]<vertices);
    for (unsigned j=0; j<m.used; ++j) {
        point n = m.points[j].normal;
        assert(fabs(hypot(hypot(n.x,n.y),n.z)-1)<1e-6);
    }
    /* Recover the model centerline from opposite vertices of each tube
       cross section. In the vertical instance mesh y becomes world z. */
    for (unsigned i=0;i<along;++i) {
        point outer = m.points[i × around].position;
        point inner = m.points[i × around + around/2].position;
        point bead = orange_centerline(i × 2 × pi/along);
        assert(fabs((outer.x+inner.x)/2+offset-bead.x)<1e-6);
        assert(fabs((outer.y+inner.y)/2-bead.z)<1e-6);
        assert(fabs((outer.z+inner.z)/2)<1e-6);
    }
    /* Sample the analytic path just off the two exact crossings. */
    int through = 0, outside = 0;
    for (int i=0;i<along;++i) {
        point a = orange_centerline((i+.25) × 2 × pi/along);
        point b = orange_centerline((i+1.25) × 2 × pi/along);
        if (a.z × b.z >= 0) continue;
        float x = a.x+(b.x-a.x) × a.z/(a.z-b.z);
        if (fabs(x+offset)<1) ++through;
        else ++outside;
    }
    assert(through==1 && outside==1);
    assert(!strcmp(where_is_bead(180),"Through film"));
    assert(!strcmp(where_is_bead(0),"Outside rim"));
    assert(!strcmp(where_is_bead(360),"Outside rim"));
}

static void tap(view *state, layout panel, box button) {
    gesture hand = {0};
    float x = button.x+button.width/2, y = button.y+button.height/2;
    finger_down(state,&hand,panel,x,y);
    assert(finger_up(state,&hand,panel,x,y));
}

static void check_panel(int width,int height) {
    view state = opening_view();
    layout l = place_controls(width,height);
    gesture hand = {0};
    static overlay labels;
    assert(l.scale>0 && l.reset.x>l.film.x+l.film.width);
    for(int step=0;step<=360;++step) {
        state.degrees ← step;
        build_controls(&labels,l,state);
        assert(!labels.full && labels.used>0);
        for(unsigned i=0;i<labels.used;++i) {
            pixel p = labels.pixels[i];
            assert(p.x>=0 && p.x<=width && p.y>=0 && p.y<=height);
        }
    }
    finger_down(&state,&hand,l,width/2,l.trace.y+1);
    assert(state.degrees==180);
    move_finger(&state,&hand,l,0,l.trace.y);
    assert(state.degrees==0);
    finger_up(&state,&hand,l,width,l.trace.y);
    assert(state.degrees==360);
    assert(state.film);
    tap(&state,l,l.film);
    assert(!state.film);
    finger_down(&state,&hand,l,l.film.x+1,l.film.y+1);
    finger_up(&state,&hand,l,l.reset.x+1,l.reset.y+1);
    assert(!state.film && state.degrees==360);
    rough_rotation original = state.rotation;
    finger_down(&state,&hand,l,width/2,l.middle);
    assert(move_finger(&state,&hand,l,width/4,l.middle));
    assert(fabs(state.rotation.w-original.w)>.001);
    finger_up(&state,&hand,l,width/4,l.middle);
    tap(&state,l,l.reset);
    assert(state.film && state.degrees==180 && state.rotation.w==original.w);
    printf("%d x %d   arcball, trace, buttons, label bounds passed\n",width,height);
}

int main(void) {
    check_projection();
    check_mesh();
    check_panel(720,1600);
    check_panel(720,1480);
    check_panel(1080,1920);
    check_panel(480,800);
    check_panel(500,1000);
    check_panel(320,640);
    check_panel(1200,1200);
    return 0;
}
