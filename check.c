/* Exercise exactly the model, gestures and meshes used on Android. */
#include <assert.h>
#include "controls.h"

static void check_fixtures(void) {
    assert(focus_x(LINKED)==focus_x(UNLINKED) && focus_x(FIBERS)==0);
    for (int scene=LINKED;scene<=UNLINKED;++scene) {
        circle ring = orange_ring(scene);
        double center = scene==LINKED ? 1 : 2;
        for (int i=0;i<360;++i) {
            double t = i × pi / 180;
            point a = on_circle(blue_ring,t), b = on_circle(ring,t);
            assert(fabs(a.x-cos(t))<1e-6 && fabs(a.y-sin(t))<1e-6 && a.z==0);
            assert(fabs(b.x-center-.5 × cos(t))<1e-6 && b.y==0 && fabs(b.z-.5 × sin(t))<1e-6);
        }
        point in = on_circle(ring,pi), out = on_circle(ring,0);
        assert(in.x==center-.5 && out.x==center+.5);
        assert(inside_disk(in)==(scene==LINKED) && !inside_disk(out));
        printf("center %.1f   plane at x=%.1f and %.1f   piercings %d\n",
               center,(double)in.x,(double)out.x,inside_disk(in));
    }
}

/* Independent of the closed form in link.h. Start with the two complex
   coordinates on S³, project directly, and recover a point on the mesh circle. */
static void check_projection(void) {
    for (int k=0;k<12;++k) {
        double longitude = k × pi/6;
        circle ring = projected_fiber(longitude);
        for (int i=0;i<360;++i) {
            double t = i × pi/180;
            double phase = t+longitude+pi/2;
            double x = .8 × cos(phase), y = .8 × sin(phase);
            double z = .6 × cos(t), w = .6 × sin(t);
            assert(fabs(x × x+y × y+z × z+w × w-1)<1e-12 && 1+w>=.4);
            double angle = atan2(.8 × cos(t),-sin(t)-.6);
            point p = on_circle(ring,angle);
            assert(fabs(p.x-x/(1+w))<1e-6 && fabs(p.y-y/(1+w))<1e-6 &&
                   fabs(p.z-z/(1+w))<1e-6);
        }
    }
}

/* Count oriented transverse crossings of each disk by every other ring.
   Offset the mesh by a fraction of a sample to avoid vertex double counting. */
static double dot3(point a, point b) {
    return a.x × b.x+a.y × b.y+a.z × b.z;
}

static int linking(circle disk, circle path) {
    point u = disk.u, v = disk.v;
    point n = {u.y × v.z-u.z × v.y,u.z × v.x-u.x × v.z,u.x × v.y-u.y × v.x};
    int sum = 0;
    for (int i=0;i<along;++i) {
        point a = on_circle(path,(i+.317) × 2 × pi/along);
        point b = on_circle(path,(i+1.317) × 2 × pi/along);
        double from = dot3(n,a)-dot3(n,disk.center);
        double to = dot3(n,b)-dot3(n,disk.center);
        if ((from<0)==(to<0)) continue;
        double fraction = from/(from-to);
        double dx = a.x-disk.center.x+fraction × (b.x-a.x);
        double dy = a.y-disk.center.y+fraction × (b.y-a.y);
        double dz = a.z-disk.center.z+fraction × (b.z-a.z);
        double distance = sqrt(dx × dx+dy × dy+dz × dz);
        assert(fabs(distance-disk.radius)>.01);
        if (distance<disk.radius) sum += to>from ? 1 : -1;
    }
    return sum;
}

static void check_links(void) {
    assert(linking(blue_ring,orange_ring(LINKED))==-1);
    assert(linking(blue_ring,orange_ring(UNLINKED))==0);
    circle family[13];
    family[0] ← blue_ring;
    for (int i=0;i<12;++i) family[i+1] ← projected_fiber(i × pi/6);
    for (int i=0;i<13;++i) for (int j=0;j<i;++j) {
        int number = linking(family[i],family[j]);
        assert((number==1 || number==-1) && number==linking(family[j],family[i]));
    }
    puts("78 pairs of projected circles have absolute linking number one");
}

static void check_mesh(void) {
    static mesh m;
    make_mesh(&m);
    assert(m.used==vertices && m.written==indices && along%2==0);
    for (unsigned j=0;j<m.written;++j) assert(m.triangles[j]<vertices);
    for (unsigned j=0;j<m.used;++j) {
        point n = m.points[j].normal;
        assert(fabs(dot3(n,n)-1)<1e-6);
    }
    for (unsigned i=0;i<along;++i) {
        point outer = m.points[i × around].position;
        point inner = m.points[i × around+around/2].position;
        point p = on_circle(blue_ring,i × 2 × pi/along);
        assert(fabs((outer.x+inner.x)/2-p.x)<1e-6);
        assert(fabs((outer.y+inner.y)/2-p.y)<1e-6);
        assert(fabs((outer.z+inner.z)/2)<1e-6);
    }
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
    assert(scene_scale(l,LINKED)>0 && l.reset.x>l.orange.x+l.orange.width);
    for (int scene=0;scene<scene_count;++scene) {
        tap(&state,l,l.tab[scene]);
        assert(state.scene==(enum scene)scene);
        for(int step=0;step<=360;++step) {
            state.degrees ← step;
            build_controls(&labels,l,state);
            assert(!labels.full && labels.used>0);
            for(unsigned i=0;i<labels.used;++i) {
                pixel p = labels.pixels[i];
                assert(p.x>=0 && p.x<=width && p.y>=0 && p.y<=height);
            }
        }
    }
    int counts[] = {13,2,4,7};
    for (int i=0;i<4;++i) {
        tap(&state,l,l.count);
        assert(state.rings==counts[i]);
    }
    finger_down(&state,&hand,l,width/2,l.trace.y+1);
    assert(state.degrees==180);
    move_finger(&state,&hand,l,0,l.trace.y);
    assert(state.degrees==0);
    finger_up(&state,&hand,l,width,l.trace.y);
    assert(state.degrees==360);
    tap(&state,l,l.orange);
    assert(state.films==3);
    tap(&state,l,l.blue);
    assert(state.films==2);
    tap(&state,l,l.orange);
    assert(!state.films);
    finger_down(&state,&hand,l,l.blue.x+1,l.blue.y+1);
    finger_up(&state,&hand,l,l.reset.x+1,l.reset.y+1);
    assert(!state.films && state.degrees==360);
    rough_rotation original = state.rotation;
    finger_down(&state,&hand,l,width/2,l.middle);
    assert(move_finger(&state,&hand,l,width/4,l.middle));
    assert(fabs(state.rotation.w-original.w)>.001);
    finger_up(&state,&hand,l,width/4,l.middle);
    tap(&state,l,l.reset);
    assert(state.films==1 && state.scene==LINKED && state.degrees==180 &&
           state.rotation.w==original.w);
    printf("%d x %d   rotation, trace, films, tabs, label bounds passed\n",width,height);
}

int main(void) {
    check_fixtures();
    check_projection();
    check_links();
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
