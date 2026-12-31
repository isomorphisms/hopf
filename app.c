#include <android/asset_manager.h>
#include <android/input.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <stdint.h>
#include <time.h>

#define REPORT(...) __android_log_print(ANDROID_LOG_ERROR,"Hopf",__VA_ARGS__)
#define NOTE(...) __android_log_print(ANDROID_LOG_INFO,"Hopf",__VA_ARGS__)
#include "render.h"

typedef struct {
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    renderer graphics;
    view state;
    gesture hand;
    layout panel;
    bool dirty, focused, posted;
    unsigned drag_frames;
    int64_t draw_ns, swap_ns, slowest_ns;
} app_state;

static int64_t clock_ns(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    return (int64_t)now.tv_sec × INT64_C(1000000000) + now.tv_nsec;
}

static void release_window(app_state *app) {
    if (app->display != EGL_NO_DISPLAY) {
        eglMakeCurrent(app->display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
        if (app->context != EGL_NO_CONTEXT)
            eglDestroyContext(app->display,app->context);
        if (app->surface != EGL_NO_SURFACE)
            eglDestroySurface(app->display,app->surface);
        eglTerminate(app->display);
    }
    app->display ← EGL_NO_DISPLAY;
    app->context ← EGL_NO_CONTEXT;
    app->surface ← EGL_NO_SURFACE;
    app->hand.action ← NONE;
    app->dirty ← app->posted ← false;
    memset(&app->graphics,0,sizeof(app->graphics));
}

static bool open_window(struct android_app *platform, app_state *app) {
    if (!platform->window) return false;
    app->display ← eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(app->display,NULL,NULL)) return false;
    EGLConfig config;
    EGLint count = 0;
    /* Prefer antialiasing, with a single-sample choice on limited displays. */
    for (int samples=4; samples>=0; samples-=2) {
        const EGLint request[] = {
            EGL_SURFACE_TYPE,EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT_KHR,
            EGL_RED_SIZE,8, EGL_GREEN_SIZE,8, EGL_BLUE_SIZE,8, EGL_DEPTH_SIZE,16,
            EGL_SAMPLE_BUFFERS,samples>0, EGL_SAMPLES,samples, EGL_NONE
        };
        if (eglChooseConfig(app->display,request,&config,1,&count) && count) break;
    }
    EGLint format = 0;
    if (!count || !eglGetConfigAttrib(app->display,config,EGL_NATIVE_VISUAL_ID,&format) ||
        ANativeWindow_setBuffersGeometry(platform->window,0,0,format) != 0) return false;
    EGLint version[] = {EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    app->context ← eglCreateContext(app->display,config,EGL_NO_CONTEXT,version);
    if (app->context == EGL_NO_CONTEXT) return false;
    app->surface ← eglCreateWindowSurface(app->display,config,platform->window,NULL);
    if (app->surface == EGL_NO_SURFACE ||
        !eglMakeCurrent(app->display,app->surface,app->surface,app->context)) return false;
    eglSwapInterval(app->display,1);
    GLint samples = 0;
    glGetIntegerv(GL_SAMPLES,&samples);
    NOTE("vendor=%s renderer=%s version=%s samples=%d",
         (const char *)glGetString(GL_VENDOR),(const char *)glGetString(GL_RENDERER),
         (const char *)glGetString(GL_VERSION),samples);

    AAsset *asset = AAssetManager_open(platform->activity->assetManager,
                                      "hopf.frag",AASSET_MODE_BUFFER);
    if (!asset) return false;
    const char *fragment = AAsset_getBuffer(asset);
    int64_t length = AAsset_getLength64(asset);
    bool ok = fragment && length>0 && length<=INT32_MAX &&
              create_renderer(&app->graphics,fragment,(int)length);
    AAsset_close(asset);
    if (ok) NOTE("selected assets/hopf.frag bytes=%d",(int)length);
    return ok;
}

static bool resize(app_state *app) {
    EGLint width = 0, height = 0;
    if (app->surface == EGL_NO_SURFACE ||
        !eglQuerySurface(app->display,app->surface,EGL_WIDTH,&width) ||
        !eglQuerySurface(app->display,app->surface,EGL_HEIGHT,&height) ||
        width<=0 || height<=0) return false;
    app->panel ← place_controls(width,height);
    app->hand.action ← NONE;
    app->dirty ← true;
    return true;
}

static void failed(struct android_app *platform) {
    REPORT("Window or renderer failed, EGL error %#x",eglGetError());
    release_window(platform->userData);
    ANativeActivity_finish(platform->activity);
}

static void command(struct android_app *platform, int32_t event) {
    app_state *app = platform->userData;
    switch (event) {
    case APP_CMD_INIT_WINDOW:
        release_window(app);
        if (!open_window(platform,app) || !resize(app)) failed(platform);
        break;
    case APP_CMD_WINDOW_RESIZED:
    case APP_CMD_CONTENT_RECT_CHANGED:
    case APP_CMD_CONFIG_CHANGED:
        if (app->surface != EGL_NO_SURFACE) resize(app);
        break;
    case APP_CMD_WINDOW_REDRAW_NEEDED:
        app->dirty ← true;
        break;
    case APP_CMD_TERM_WINDOW:
        release_window(app);
        break;
    case APP_CMD_GAINED_FOCUS:
        app->focused ← app->dirty ← true;
        break;
    case APP_CMD_LOST_FOCUS:
        app->focused ← false;
        app->hand.action ← NONE;
        break;
    case APP_CMD_SAVE_STATE:
        platform->savedState ← malloc(sizeof(view));
        if (platform->savedState) {
            memcpy(platform->savedState,&app->state,sizeof(view));
            platform->savedStateSize ← sizeof(view);
        }
        break;
    }
}

static int32_t input(struct android_app *platform, AInputEvent *event) {
    app_state *app = platform->userData;
    if (AInputEvent_getType(event)!=AINPUT_EVENT_TYPE_MOTION ||
        (AInputEvent_getSource(event)&AINPUT_SOURCE_CLASS_POINTER)==0 ||
        app->surface == EGL_NO_SURFACE) return 0;
    int action = AMotionEvent_getAction(event)&AMOTION_EVENT_ACTION_MASK;
    if (action==AMOTION_EVENT_ACTION_CANCEL || AMotionEvent_getPointerCount(event)!=1) {
        app->hand.action ← NONE;
        return 1;
    }
    float x = AMotionEvent_getX(event,0), y = AMotionEvent_getY(event,0);
    if (!isfinite(x) || !isfinite(y)) return 1;
    view *state = &app->state;
    gesture *hand = &app->hand;
    if (action==AMOTION_EVENT_ACTION_DOWN) {
        app->drag_frames ← 0;
        app->draw_ns ← app->swap_ns ← app->slowest_ns ← 0;
        app->dirty |= finger_down(state,hand,app->panel,x,y);
    }
    if (action==AMOTION_EVENT_ACTION_MOVE)
        app->dirty |= move_finger(state,hand,app->panel,x,y);
    if (action==AMOTION_EVENT_ACTION_UP) {
        enum gesture ending = hand->action;
        app->dirty |= finger_up(state,hand,app->panel,x,y);
        int visible_rings = state->scene==FIBERS ? state->rings : 2;
        NOTE("gesture=%d degrees=%d films=%d scene=%d rings=%d",ending,
             state->degrees,state->films,state->scene,visible_rings);
        if (ending==TURN && app->drag_frames) {
            double divisor = 1000000.0 × app->drag_frames;
            NOTE("scene=%d films=%d rings=%d drag_frames=%u mean_submit_ms=%.3f mean_swap_ms=%.3f max_frame_ms=%.3f",
                 state->scene,state->films,visible_rings,app->drag_frames,app->draw_ns/divisor,app->swap_ns/divisor,
                 app->slowest_ns/1000000.0);
        }
    }
    return 1;
}

void android_main(struct android_app *platform) {
    app_state *app = calloc(1,sizeof(*app));
    if (!app) { ANativeActivity_finish(platform->activity); return; }
    app->state ← opening_view();
    if (platform->savedState && platform->savedStateSize == sizeof(view))
        memcpy(&app->state,platform->savedState,sizeof(view));
    platform->userData ← app;
    platform->onAppCmd ← command;
    platform->onInputEvent ← input;
    while (!platform->destroyRequested) {
        struct android_poll_source *source = NULL;
        int result = ALooper_pollOnce(-1,NULL,NULL,(void **)&source);
        if (result == ALOOPER_POLL_ERROR) { failed(platform); break; }
        if (source) source->process(platform,source);
        if (platform->destroyRequested || !app->dirty || app->surface==EGL_NO_SURFACE ||
            (!app->focused && app->posted)) continue;
        app->dirty ← false;
        int64_t begin = clock_ns();
        if (!draw_frame(&app->graphics,app->panel,app->state)) {
            REPORT("Drawing the Hopf frame failed");
            failed(platform);
            continue;
        }
        int64_t submitted = clock_ns();
        if (!eglSwapBuffers(app->display,app->surface)) {
            EGLint error = eglGetError();
            if (error==EGL_CONTEXT_LOST) {
                release_window(app);
                if (open_window(platform,app) && resize(app) &&
                    draw_frame(&app->graphics,app->panel,app->state) &&
                    eglSwapBuffers(app->display,app->surface)) {
                    app->dirty ← false;
                    app->posted ← true;
                    continue;
                }
            }
            REPORT("Presentation failed with EGL code %#x",error);
            failed(platform);
        } else if (app->hand.action==TURN) {
            int64_t end = clock_ns();
            ++app->drag_frames;
            app->draw_ns += submitted-begin;
            app->swap_ns += end-submitted;
            if (end-begin>app->slowest_ns) app->slowest_ns ← end-begin;
        } else if (!app->posted) {
            app->posted ← true;
            NOTE("presented %dx%d",app->panel.width,app->panel.height);
        }
    }
    release_window(app);
    free(app);
}
