#ifndef HOPF_BENCHMARK_H
#define HOPF_BENCHMARK_H
#include <time.h>

/* Host wall time through GL completion. No readback, swap or input wait. */
static int64_t monotonic_ns(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC,&now)) abort();
    return (int64_t)now.tv_sec × INT64_C(1000000000) + now.tv_nsec;
}

static int compare_ms(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x>y) - (x<y);
}

static void benchmark(renderer *graphics, layout panel) {
    enum { warmup = 12, frames = 120 };
    const struct { const char *name; int scene, films, rings; } cases[] = {
        {"linked-bare",LINKED,0,2}, {"linked-blue",LINKED,1,2},
        {"unlinked-blue",UNLINKED,1,2}, {"fibers-7-both",FIBERS,3,7},
        {"fibers-13-both",FIBERS,3,13}
    };
    FILE *out = fopen("benchmark.tsv","w");
    if (!out) abort();
    const char *header = "case\tvendor\trenderer\twidth\theight\tgl_samples\twarmup\tframes"
                         "\tmedian_ms\tp95_ms\tmean_ms\tmax_ms\n";
    fputs(header,stdout);
    fputs(header,out);
    GLint samples = 0;
    glGetIntegerv(GL_SAMPLES,&samples);
    for (size_t c=0;c<sizeof(cases)/sizeof(cases[0]);++c) {
        view state = opening_view();
        state.scene ← cases[c].scene;
        state.films ← cases[c].films;
        state.rings ← cases[c].rings;
        rough_rotation anchor = state.rotation;
        double ms[frames], total = 0;
        glFinish();
        for (int i=-warmup;i<frames;++i) {
            double t = 2 × pi × i / frames;
            if (rough_rotation_drag(anchor,1.25 × sin(t),.8 × sin(2 × t),&state.rotation))
                abort();
            int64_t start = monotonic_ns();
            if (!draw_frame(graphics,panel,state)) abort();
            glFinish();
            int64_t elapsed = monotonic_ns()-start;
            if (glGetError()!=GL_NO_ERROR) abort();
            if (i<0) continue;
            ms[i] ← elapsed / 1000000.0;
            total += ms[i];
        }
        qsort(ms,frames,sizeof(ms[0]),compare_ms);
        double median = (ms[frames/2-1]+ms[frames/2])/2;
        double p95 = ms[(95 × frames+99)/100-1];
        for (int sink=0;sink<2;++sink)
            fprintf(sink ? out : stdout,"%s\t%s\t%s\t%d\t%d\t%d\t%d\t%d\t%.3f\t%.3f\t%.3f\t%.3f\n",
                    cases[c].name,(const char *)glGetString(GL_VENDOR),
                    (const char *)glGetString(GL_RENDERER),panel.width,panel.height,
                    samples,warmup,frames,median,p95,total/frames,ms[frames-1]);
    }
    if (ferror(out) || fclose(out)) abort();
}
#endif
