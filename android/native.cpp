#include "touch.h"
#include <android/configuration.h>
#include <android/input.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <cairo-ft.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static FT_Library library;
static FT_Face regular,heavy;
static cairo_font_face_t *typefaces[2];
static double density=1;
static Point offset;
static bool focused;
static bool twoFingers;
static Point centroid;
static double span;
static int firstId;

void saveDownload(ANativeActivity *activity,FileType type);
int receivePlan(ANativeActivity *activity,const char *directory);
int planPicker(ANativeActivity *activity,bool open);
void pulse(ANativeActivity *activity,int effect);

static bool editorRunning;
static int importResult;

static void showImport() {
    int result=__atomic_exchange_n(&importResult,0,__ATOMIC_ACQUIRE);
    if (result<0) notify("Cannot read this plan. Choose a .house file.",true);
    if (result>0) {
        if (!app.room.id && !app.walk.active && !app.ruler.active && !app.field && !app.confirmation &&
            !app.sitePanel && (!app.menu || app.menu==BrowsePlans)) {
            execute(BrowsePlans);
            notify("Imported. Tap the new copy to open it.");
        } else notify("Plan added to Files. Your work is unchanged.");
    }
}

unsigned long long now() {
    timespec time;
    clock_gettime(CLOCK_MONOTONIC,&time);
    return time.tv_sec*1000ULL+time.tv_nsec/1000000;
}

static bool loadTypeface(bool bold) {
    const char *names[]={"Roboto","RobotoStatic","NotoSans","DroidSans"};
    FT_Face &face=bold ? heavy : regular;
    char file[160];
    for (const char *name:names) {
        snprintf(file,sizeof(file),"/system/fonts/%s-%s.ttf",name,bold ? "Bold" : "Regular");
        if (!FT_New_Face(library,file,0,&face)) break;
    }
    if (!face && !bold) FT_New_Face(library,"/system/fonts/Roboto-Regular.ttf",0,&face);
    if (!face && !regular) return false;
    typefaces[bold]=cairo_ft_font_face_create_for_ft_face(face ? face : regular,0);
    if (bold && !face) cairo_ft_font_face_set_synthesize(typefaces[bold],CAIRO_FT_SYNTHESIZE_BOLD);
    return cairo_font_face_status(typefaces[bold])==CAIRO_STATUS_SUCCESS;
}

cairo_font_face_t *typeface(bool bold) {
    return typefaces[bold];
}

static void frame(android_app *device) {
    ANativeWindow_Buffer display;
    if (!device->window || ANativeWindow_lock(device->window,&display,nullptr)!=0) return;
    double width=display.width,height=display.height;
    ARect content=device->contentRect;
    offset={};
    if (content.right>content.left && content.bottom>content.top && content.right<=width &&
        content.bottom<=height && content.left>=0 && content.top>=0) {
        offset={(double)content.left,(double)content.top};
        width=content.right-content.left;
        height=content.bottom-content.top;
    }
    density=limit(AConfiguration_getDensity(device->config)/160.,1,5);
    density=fmin(density,fmin(width,height)/340.);
    if (display.format==WINDOW_FORMAT_RGBA_8888 || display.format==WINDOW_FORMAT_RGBX_8888) {
        unsigned *pixels=(unsigned *)display.bits;
        cairo_surface_t *surface=cairo_image_surface_create_for_data((unsigned char *)pixels,CAIRO_FORMAT_ARGB32,
                                                                   display.width,display.height,display.stride*4);
        pen=cairo_create(surface);
        color(graphite);cairo_paint(pen);
        cairo_translate(pen,offset.x,offset.y);
        cairo_scale(pen,density,density);
        drawTouch(width/density,height/density);
        cairo_destroy(pen);
        cairo_surface_flush(surface);
        cairo_surface_destroy(surface);
        for (int y=0;y<display.height;++y) {
            unsigned *row=pixels+y*display.stride;
            for (int x=0;x<display.width;++x) {
                unsigned c=row[x];
                row[x]=(c&0xff00ff00u)|((c>>16)&255)|((c&255)<<16);
            }
        }
    }
    ANativeWindow_unlockAndPost(device->window);
    app.dirty=false;
}

static void lifecycle(android_app *device, int32_t command) {
    switch (command) {
        case APP_CMD_INIT_WINDOW:
            if (device->window) ANativeWindow_setBuffersGeometry(device->window,0,0,WINDOW_FORMAT_RGBA_8888);
            app.dirty=true;
            break;
        case APP_CMD_CONFIG_CHANGED: case APP_CMD_WINDOW_RESIZED: case APP_CMD_CONTENT_RECT_CHANGED:
        case APP_CMD_WINDOW_REDRAW_NEEDED:
            cancelTouch();app.dirty=true;break;
        case APP_CMD_RESUME: {
            int result=planPicker(device->activity,false);
            if (result) __atomic_store_n(&importResult,result,__ATOMIC_RELEASE);
            focused=true;app.dirty=true;showImport();break;
        }
        case APP_CMD_GAINED_FOCUS:
            focused=true;app.dirty=true;showImport();break;
        case APP_CMD_SAVE_STATE:
            device->savedState=calloc(1,1);
            if (device->savedState) device->savedStateSize=1;
            break;
        case APP_CMD_LOST_FOCUS: case APP_CMD_PAUSE:
            focused=false;twoFingers=false;cancelTouch();
            if (command==APP_CMD_PAUSE && saveDirectory[0]) saveSession();
            break;
        case APP_CMD_TERM_WINDOW: case APP_CMD_LOW_MEMORY:
            releaseModel();break;
    }
}

static Point finger(const AInputEvent *event, size_t index) {
    return {(AMotionEvent_getX(event,index)-offset.x)/density,(AMotionEvent_getY(event,index)-offset.y)/density};
}

static int32_t input(android_app *device, AInputEvent *event) {
    if (AInputEvent_getType(event)==AINPUT_EVENT_TYPE_KEY) {
        if (AKeyEvent_getKeyCode(event)!=AKEYCODE_BACK) return 0;
        if (AKeyEvent_getAction(event)==AKEY_EVENT_ACTION_UP && !touchBack()) ANativeActivity_finish(device->activity);
        return 1;
    }
    if (AInputEvent_getType(event)!=AINPUT_EVENT_TYPE_MOTION || !AMotionEvent_getPointerCount(event)) return 0;
    int action=AMotionEvent_getAction(event);
    int index=(action&AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)>>AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    action&=AMOTION_EVENT_ACTION_MASK;
    Point p=finger(event,0);
    if (action==AMOTION_EVENT_ACTION_CANCEL) {cancelTouch();twoFingers=false;return 1;}
    if (action==AMOTION_EVENT_ACTION_DOWN) {
        firstId=AMotionEvent_getPointerId(event,0);
        twoFingers=false;
        touchStart(p);
    } else if (action==AMOTION_EVENT_ACTION_UP) {
        if (!twoFingers) touchEnd(p);
        else cancelTouch();
        twoFingers=false;
    } else if (AMotionEvent_getPointerCount(event)>=2) {
        Point q=finger(event,1);
        if (app.walk.active && !(app.walk.follow && (app.walk.turning || twoFingers))) {
            if (firstId!=AMotionEvent_getPointerId(event,0)) {Point swap=p;p=q;q=swap;}
            if (action==AMOTION_EVENT_ACTION_POINTER_UP && AMotionEvent_getPointerId(event,index)==firstId) {
                touchEnd(p);cancelTouch();twoFingers=true;
            } else if (!twoFingers) {
                touchMove(p);
                touchSecondFinger(q,action!=AMOTION_EVENT_ACTION_POINTER_UP);
            }
            return 1;
        }
        Point middle={(p.x+q.x)*.5,(p.y+q.y)*.5};
        double distance=hypot(q.x-p.x,q.y-p.y);
        if (!twoFingers) {cancelTouch();twoFingers=true;}
        else if (action==AMOTION_EVENT_ACTION_MOVE && span>5 && distance>5)
            touchPinch(middle,distance/span,{middle.x-centroid.x,middle.y-centroid.y});
        centroid=middle;span=distance;
    } else if (action==AMOTION_EVENT_ACTION_MOVE && !twoFingers) touchMove(p);
    return 1;
}

void android_main(android_app *device) {
    char directory[sizeof(saveDirectory)]={};
    const char *folder=device->activity->internalDataPath;
    if (folder && (mkdir(folder,0700)==0 || access(folder,W_OK)==0))
        snprintf(directory,sizeof(directory),"%s/",folder);
    bool existing=__atomic_test_and_set(&editorRunning,__ATOMIC_ACQUIRE);
    int received=device->savedState ? 0 : receivePlan(device->activity,directory);
    if (received) __atomic_store_n(&importResult,received,__ATOMIC_RELEASE);
    if (existing) {
        ANativeActivity_finish(device->activity);
        while (!device->destroyRequested) {
            android_poll_source *source=nullptr;
            if (ALooper_pollOnce(-1,nullptr,nullptr,(void **)&source)>=0 && source) source->process(device,source);
        }
        return;
    }
    device->onAppCmd=lifecycle;
    device->onInputEvent=input;
    focused=twoFingers=false;
    snprintf(saveDirectory,sizeof(saveDirectory),"%s",directory);
    if (FT_Init_FreeType(&library) || !loadTypeface(false) || !loadTypeface(true)) {
        __android_log_print(ANDROID_LOG_ERROR,"House Planner","Unable to load the system font");
        ANativeActivity_finish(device->activity);
    } else {
        initialize(true);
        app.interactive=true;
        if (app.saved) resumeSession();
    }
    unsigned long long previous=now();
    bool moving=false;
    while (!device->destroyRequested) {
        bool active=focused && device->window;
        int timeout=active && app.dirty ? 0 : active && (moving || roomsMoving() || floorPictureFading() || exteriorPicturesWaiting()) ? 8 : -1;
        if (active && app.messageUntil) {
            unsigned long long time=now();
            int wait=app.messageUntil<=time ? 0 : (int)(app.messageUntil-time);
            if (timeout<0 || timeout>wait) timeout=wait;
        }
        bool waiting=active && floorPictureWaiting();
        if (active && (tracing() || waiting) && (timeout<0 || timeout>40)) timeout=40;
        android_poll_source *source=nullptr;
        if (ALooper_pollOnce(timeout,nullptr,nullptr,(void **)&source)>=0 && source) source->process(device,source);
        if (device->destroyRequested || !focused || !device->window || !typefaces[0]) continue;
        unsigned long long time=now();
        moving=advanceTouch(limit((time-previous)*.001,.001,.068));
        previous=time;
        if (app.openRequested) {
            app.openRequested=false;
            if (planPicker(device->activity,true)<0) notify("Cannot open Files. Share a .house file instead.",true);
        }
        if (app.exporting) {
            saveDownload(device->activity,app.exporting);
            app.exporting=NoFile;
        }
        if (app.messageUntil && time>=app.messageUntil) {app.messageUntil=0;app.dirty=true;}
        if (roomsMoving() || floorPictureFading() || exteriorPicturesWaiting()) app.dirty=true;
        if (app.sound) {
            constexpr int tick=4,press=0,confirm=6;
            pulse(device->activity,app.sound==StepSound ? tick : app.sound==StopSound ? press : confirm);
            app.sound=NoSound;
        }
        if (app.dirty) frame(device);
    }
    releaseModel();
    for (cairo_font_face_t *&face:typefaces) {
        if (face) cairo_font_face_destroy(face);
        face=nullptr;
    }
    if (regular) FT_Done_Face(regular);
    if (heavy) FT_Done_Face(heavy);
    if (library) FT_Done_FreeType(library);
    regular=heavy=nullptr;
    library=nullptr;
    __atomic_clear(&editorRunning,__ATOMIC_RELEASE);
}
