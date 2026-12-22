#include "planner.h"
#include "rendering.h"
#include "model.h"

struct PictureView {
    Rect frame;
    Point origin;
    double scale,ratio;
};

struct PictureSource {
    Plan plan;
    int level=-1,room=0;
    bool furniture=false;
};

struct FloorView {
    PictureSource source;
    PictureView view;
    cairo_surface_t *image,*quick;
    bool complete;
};

static FloorView floors[4],held;
static struct {
    PictureSource source;
    PictureView view;
    cairo_surface_t *quick;
    unsigned long long since,trace;
    int version;
    bool waiting,started;
} pending;
static struct {
    PictureSource source;
    PictureView view;
    cairo_surface_t *image,*previous;
    unsigned long long fade;
} screenPicture;
static Records<unsigned char,1> changed,spread;
struct ToneCurve {
    unsigned char values[3][256];
    bool ready;
};
static ToneCurve planTones,roomTones;
static constexpr int fadeTime=180;

static bool sameView(const PictureView &a,const PictureView &b) {
    return !memcmp(&a.frame,&b.frame,sizeof(Rect)) && a.origin.x==b.origin.x && a.origin.y==b.origin.y && a.scale==b.scale && a.ratio==b.ratio;
}

static bool sameSource(const PictureSource &a,const Plan &plan,int level) {
    return a.level==level && a.room==app.room.id && a.furniture==app.furniture && samePlan(a.plan,plan,false);
}

static bool sized(cairo_surface_t *&image,int width,int height) {
    if (image && (cairo_image_surface_get_width(image)!=width || cairo_image_surface_get_height(image)!=height)) {
        cairo_surface_destroy(image);
        image=nullptr;
    }
    if (!image) image=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,width,height);
    return cairo_surface_status(image)==CAIRO_STATUS_SUCCESS;
}

static unsigned *row(cairo_surface_t *image,int y) {
    return (unsigned *)(cairo_image_surface_get_data(image)+(size_t)y*cairo_image_surface_get_stride(image));
}

static void copyCanvas(cairo_surface_t *target,cairo_surface_t *image,const PictureView &view,double ratio) {
    cairo_t *out=cairo_create(image);
    cairo_scale(out,ratio/view.ratio,ratio/view.ratio);
    cairo_set_source_surface(out,target,-view.frame.x*view.ratio,-view.frame.y*view.ratio);
    cairo_pattern_set_filter(cairo_get_source(out),CAIRO_FILTER_NEAREST);
    cairo_set_operator(out,CAIRO_OPERATOR_SOURCE);
    cairo_paint(out);
    cairo_destroy(out);
    cairo_surface_flush(image);
}

static bool duplicate(cairo_surface_t *source,cairo_surface_t *&copy) {
    int width=cairo_image_surface_get_width(source),height=cairo_image_surface_get_height(source);
    if (!sized(copy,width,height)) return false;
    cairo_surface_flush(source);
    for (int y=0;y<height;++y) memcpy(row(copy,y),row(source,y),sizeof(unsigned)*width);
    cairo_surface_mark_dirty(copy);
    return true;
}

enum PictureKind {RoughPicture,FullPicture,SimulatedPicture};

static bool drawInto(cairo_surface_t *image,const Plan &plan,int level,const PictureView &view,double ratio,PictureKind kind) {
    cairo_t *original=pen;
    pen=cairo_create(image);
    cairo_scale(pen,ratio,ratio);
    Point origin={view.origin.x-view.frame.x,view.origin.y-view.frame.y};
    Rect area={0,0,view.frame.w,view.frame.h};
    bool valid=kind==SimulatedPicture ? recordFloor(plan,level,image,area,origin,view.scale) :
               quickFloor(plan,level,image,area,origin,view.scale,kind==RoughPicture);
    cairo_destroy(pen);
    pen=original;
    return valid;
}

static bool drawQuick(cairo_surface_t *target,cairo_surface_t *&image,const Plan &plan,int level,const PictureView &view) {
    double ratio=fmin(view.ratio,sqrt(130000/(view.frame.w*view.frame.h)));
    if (!sized(image,(int)ceil(view.frame.w*ratio),(int)ceil(view.frame.h*ratio))) return false;
    copyCanvas(target,image,view,ratio);
    return drawInto(image,plan,level,view,ratio,RoughPicture);
}

static void calibrate(cairo_surface_t *image,int startX,int startY,int width,int height,cairo_surface_t *quick,ToneCurve &tones) {
    int wide=cairo_image_surface_get_width(quick),high=cairo_image_surface_get_height(quick);
    double sums[3][4]={};
    int count=0;
    for (int y=0;y<high;y+=2) {
        const unsigned *rough=row(quick,y),*sharp=row(image,startY+y*height/high)+startX;
        for (int x=0;x<wide;x+=2) {
            unsigned a=rough[x],b=sharp[x*width/wide];
            if (a==b) continue;
            ++count;
            for (int i=0;i<3;++i) {
                double from=a>>(i*8)&255,to=b>>(i*8)&255;
                sums[i][0]+=from;sums[i][1]+=to;sums[i][2]+=from*from;sums[i][3]+=to*to;
            }
        }
    }
    if (count<100) return;
    for (int i=0;i<3;++i) {
        double *s=sums[i],rough=s[2]-s[0]*s[0]/count,sharp=s[3]-s[1]*s[1]/count;
        double gain=rough>1 ? limit(sqrt(sharp/rough),.7,1.5) : 1,offset=(s[1]-gain*s[0])/count;
        for (int j=0;j<256;++j) tones.values[i][j]=(unsigned char)limit(j*gain+offset+.5,0,255);
    }
    tones.ready=true;
}

static void keepLargest(unsigned char *__restrict to,const unsigned char *__restrict from,int count,int less) {
    unsigned char take=(unsigned char)less;
    for (int i=0;i<count;++i) {
        unsigned char value=from[i]>take ? from[i]-take : 0;
        to[i]=to[i]>value ? to[i] : value;
    }
}

static void findChanges(cairo_surface_t *before,cairo_surface_t *after) {
    int width=cairo_image_surface_get_width(after),height=cairo_image_surface_get_height(after);
    changed.resize(width*height);spread.resize(width*height);
    for (int y=0;y<height;++y) {
        const unsigned *a=row(before,y),*b=row(after,y);
        unsigned char *out=&changed[y*width];
        for (int x=0;x<width;++x) {
            unsigned p=a[x],q=b[x];
            if (p==q) {out[x]=0;continue;}
            int most=0;
            for (int i=0;i<24;i+=8) {
                int difference=abs((int)(p>>i&255)-(int)(q>>i&255));
                if (difference>most) most=difference;
            }
            out[x]=(unsigned char)(most<20 ? 0 : most>36 ? 255 : (most-19)*15);
        }
    }
    constexpr int reach=3;
    memset(spread.data,0,width*height);
    for (int i=-reach;i<=reach;++i) {
        int less=abs(i)>1 ? (abs(i)-1)*80 : 0,from=i<0 ? -i : 0,to=width-(i>0 ? i : 0);
        for (int y=0;y<height;++y) keepLargest(&spread[y*width+from],&changed[y*width+from+i],to-from,less);
    }
    memset(changed.data,0,width*height);
    for (int i=-reach;i<=reach;++i) {
        int less=abs(i)>1 ? (abs(i)-1)*80 : 0;
        for (int y=i<0 ? -i : 0;y<height-(i>0 ? i : 0);++y) keepLargest(&changed[y*width],&spread[(y+i)*width],width,less);
    }
}

static void enlarge(cairo_surface_t *quick,cairo_surface_t *image,int startX,int startY,int width,int height,bool masked,const ToneCurve &tones) {
    int wide=cairo_image_surface_get_width(quick),high=cairo_image_surface_get_height(quick);
    int stepX=(int)(((long long)wide<<16)/width),stepY=(int)(((long long)high<<16)/height);
    for (int y=0;y<height;++y) {
        int v=y*stepY+stepY/2-32768;
        if (v<0) v=0;
        int top=v>>16,low=top+1<high ? top+1 : top,down=v>>8&255;
        const unsigned *upper=row(quick,top),*lower=row(quick,low);
        const unsigned char *above=masked ? &changed[top*wide] : nullptr,*below=masked ? &changed[low*wide] : nullptr;
        unsigned *out=row(image,startY+y)+startX;
        for (int x=0;x<width;++x) {
            int u=x*stepX+stepX/2-32768;
            if (u<0) u=0;
            int left=u>>16,next=left+1<wide ? left+1 : left,across=u>>8&255;
            int weight=256;
            if (masked) {
                if (!(above[left]|above[next]|below[left]|below[next])) continue;
                int a=above[left]*(256-across)+above[next]*across,b=below[left]*(256-across)+below[next]*across;
                weight=(a*(256-down)+b*down)>>16;
                weight+=weight>>7;
            }
            unsigned result=0xff000000u,old=out[x];
            for (int i=0;i<3;++i) {
                int shift=i*8;
                int a=(upper[left]>>shift&255)*(256-across)+(upper[next]>>shift&255)*across;
                int b=(lower[left]>>shift&255)*(256-across)+(lower[next]>>shift&255)*across;
                int value=(a*(256-down)+b*down)>>16;
                if (tones.ready) value=tones.values[i][value];
                if (weight<256) value=(value*weight+(int)(old>>shift&255)*(256-weight))>>8;
                result|=(unsigned)value<<shift;
            }
            out[x]=result;
        }
    }
    cairo_surface_mark_dirty(image);
}

static bool changedRooms(const Plan &before,const Plan &after,int level,Rect &region) {
    if ((before.spaces.count==after.spaces.count && !(before.links==after.links)) || !(before.plot==after.plot) ||
        !(before.appearance==after.appearance) || !(before.entrance==after.entrance)) return false;
    double x=HUGE_VAL,y=HUGE_VAL,endX=-HUGE_VAL,endY=-HUGE_VAL;
    for (int side=0;side<2;++side) {
        const Plan &from=side ? after : before,&to=side ? before : after;
        for (int i=0;i<from.spaces.count;++i) {
            const Space &room=from.spaces[i];
            int other=findSpace(to,room.id);
            if (room.floor!=level || (other>=0 && room==to.spaces[other])) continue;
            x=fmin(x,room.bounds.x);y=fmin(y,room.bounds.y);
            endX=fmax(endX,right(room.bounds));endY=fmax(endY,bottom(room.bounds));
        }
    }
    if (endX<=x || endY<=y) return false;
    region=inset({x,y,endX-x,endY-y},-2);
    return true;
}

static bool sameSize(cairo_surface_t *a,cairo_surface_t *b) {
    return cairo_image_surface_get_width(a)==cairo_image_surface_get_width(b) && cairo_image_surface_get_height(a)==cairo_image_surface_get_height(b);
}

static void coverMovedRooms(const Plan &before,const Plan &after,int level,const PictureView &part,cairo_surface_t *quick) {
    int width=cairo_image_surface_get_width(quick),height=cairo_image_surface_get_height(quick);
    double across=width/part.frame.w,down=height/part.frame.h;
    for (int side=0;side<2;++side) {
        const Plan &from=side ? after : before,&to=side ? before : after;
        for (int i=0;i<from.spaces.count;++i) {
            const Space &room=from.spaces[i];
            int other=findSpace(to,room.id);
            if (room.floor!=level || (other>=0 && to.spaces[other].floor==level && sameBounds(room.bounds,to.spaces[other].bounds))) continue;
            Rect r=screenRect(room.bounds);
            int left=(int)limit((r.x-part.frame.x)*across,0,width),end=(int)limit((right(r)-part.frame.x)*across,0,width);
            int top=(int)limit((r.y-part.frame.y)*down,0,height),low=(int)limit((bottom(r)-part.frame.y)*down,0,height);
            for (int y=top;y<low && end>left;++y) memset(&changed[y*width+left],255,end-left);
        }
    }
}

static void softenEdges(cairo_surface_t *quick) {
    constexpr int reach=16;
    int width=cairo_image_surface_get_width(quick),height=cairo_image_surface_get_height(quick);
    for (int y=0;y<height;++y) {
        unsigned char *line=&changed[y*width];
        int fromEnd=y<height-1-y ? y : height-1-y;
        if (fromEnd<reach) for (int x=0;x<width;++x) line[x]=(unsigned char)(line[x]*fromEnd/reach);
        for (int x=0;x<reach && x<width;++x) {
            line[x]=(unsigned char)(line[x]*x/reach);
            line[width-1-x]=(unsigned char)(line[width-1-x]*x/reach);
        }
    }
}

static PictureSource editSource;
static PictureView editView;
static bool drawEdit(cairo_surface_t *target,const FloorView &shown,const Plan &plan,int level,const PictureView &view) {
    static cairo_surface_t *quick,*reference;
    int width=cairo_image_surface_get_width(screenPicture.image),height=cairo_image_surface_get_height(screenPicture.image);
    bool similar=shown.image && shown.quick && shown.source.level==level && sameView(shown.view,view) && sameSize(shown.image,screenPicture.image);
    Rect region;
    if (similar && changedRooms(shown.source.plan,plan,level,region)) {
        region=screenRect(region);
        double grid=24,x=fmax(view.frame.x,floor(region.x/grid)*grid),y=fmax(view.frame.y,floor(region.y/grid)*grid);
        Rect box={x,y,fmin(right(view.frame),ceil(right(region)/grid)*grid)-x,fmin(bottom(view.frame),ceil(bottom(region)/grid)*grid)-y};
        if (box.w>4 && box.h>4 && box.w*box.h<view.frame.w*view.frame.h*.7) {
            PictureView next={box,view.origin,view.scale,view.ratio};
            int startX=(int)round((box.x-view.frame.x)*view.ratio),startY=(int)round((box.y-view.frame.y)*view.ratio);
            int partWidth=(int)floor(box.w*view.ratio),partHeight=(int)floor(box.h*view.ratio);
            if (!reference || !sameView(editView,next) || !sameSource(editSource,shown.source.plan,level)) {
                if (!drawQuick(target,reference,shown.source.plan,level,next)) return false;
                editView=next;
                editSource=shown.source;
                roomTones=planTones;
                calibrate(shown.image,startX,startY,partWidth,partHeight,reference,roomTones);
            }
            if (!drawQuick(target,quick,plan,level,next)) return false;
            findChanges(reference,quick);
            coverMovedRooms(shown.source.plan,plan,level,next,quick);
            softenEdges(quick);
            if (!duplicate(shown.image,screenPicture.image)) return false;
            enlarge(quick,screenPicture.image,startX,startY,partWidth,partHeight,true,roomTones);
            return true;
        }
    }
    if (!drawQuick(target,quick,plan,level,view)) return false;
    similar=similar && sameSize(shown.quick,quick);
    if (similar) {
        findChanges(shown.quick,quick);
        if (!duplicate(shown.image,screenPicture.image)) return false;
    }
    enlarge(quick,screenPicture.image,0,0,width,height,similar,planTones);
    return true;
}

static bool placePicture(cairo_surface_t *target,const FloorView &from,const PictureView &view,const Plan &plan,int level) {
    double scale=view.scale/from.view.scale;
    Rect cover={view.origin.x+(from.view.frame.x-from.view.origin.x)*scale-view.frame.x,
                view.origin.y+(from.view.frame.y-from.view.origin.y)*scale-view.frame.y,
                from.view.frame.w*scale,from.view.frame.h*scale};
    copyCanvas(target,screenPicture.image,view,view.ratio);
    if (cover.x>1.5 || cover.y>1.5 || right(cover)<view.frame.w-1.5 || bottom(cover)<view.frame.h-1.5) {
        static cairo_surface_t *quick;
        if (!drawQuick(target,quick,plan,level,view)) return false;
        enlarge(quick,screenPicture.image,0,0,cairo_image_surface_get_width(screenPicture.image),cairo_image_surface_get_height(screenPicture.image),false,planTones);
    }
    cairo_t *out=cairo_create(screenPicture.image);
    cairo_translate(out,cover.x*view.ratio,cover.y*view.ratio);
    cairo_scale(out,scale*view.ratio/from.view.ratio,scale*view.ratio/from.view.ratio);
    cairo_set_source_surface(out,from.image,0,0);
    cairo_pattern_set_filter(cairo_get_source(out),CAIRO_FILTER_BILINEAR);
    cairo_paint(out);
    cairo_destroy(out);
    cairo_surface_flush(screenPicture.image);
    return true;
}

static void acceptPicture(cairo_surface_t *target,FloorView &floor,bool current,int width,int height) {
    if (!current && screenPicture.image && sameView(screenPicture.view,pending.view) && duplicate(screenPicture.image,screenPicture.previous))
        screenPicture.fade=now();
    if (!sized(floor.image,width,height)) return;
    copyCanvas(target,floor.image,pending.view,pending.view.ratio);
    if (!drawTrace(floor.image,{0,0,(double)width,(double)height})) drawInto(floor.image,pending.source.plan,pending.source.level,pending.view,pending.view.ratio,FullPicture);
    cairo_surface_mark_dirty(floor.image);
    if (!current) {
        floor.source=pending.source;
        floor.view=pending.view;
        cairo_surface_t *quick=floor.quick;floor.quick=pending.quick;pending.quick=quick;
    }
    calibrate(floor.image,0,0,width,height,floor.quick,planTones);
}

static void refine(cairo_surface_t *target,FloorView &floor,bool &current,int width,int height) {
    if (pending.started && pending.trace!=traceKey()) {
        pending.started=false;
        pending.waiting=true;
        pending.since=now();
    }
    if (pending.started) {
        bool finished=false;
        int version=traceVersion(finished);
        if (version>pending.version && (version>=3 || finished)) {
            acceptPicture(target,floor,current,width,height);
            pending.version=version;
            current=true;
        }
        floor.complete=current && finished && version==pending.version;
        return;
    }
    if ((current && floor.complete) || now()-pending.since<100) return;
    pending.waiting=false;
    if (!drawQuick(target,pending.quick,pending.source.plan,pending.source.level,pending.view)) return;
    pending.version=0;
    if (simulatesLight()) {
        if (!sized(screenPicture.image,width,height)) return;
        drawInto(screenPicture.image,pending.source.plan,pending.source.level,pending.view,pending.view.ratio,SimulatedPicture);
        pending.trace=traceKey();
        pending.started=pending.trace!=0;
    } else {
        acceptPicture(target,floor,current,width,height);
        floor.complete=current=true;
    }
}

bool floorPictureFading() {return screenPicture.fade && now()-screenPicture.fade<(unsigned long long)fadeTime;}

bool floorPictureWaiting() {
    if (!pending.waiting) return false;
    if (now()-pending.since>=100) {pending.waiting=false;app.dirty=true;}
    return true;
}

void releaseFloorPictures() {
    cairo_surface_t **images[]={&floors[0].image,&floors[0].quick,&floors[1].image,&floors[1].quick,&floors[2].image,&floors[2].quick,
        &floors[3].image,&floors[3].quick,&held.image,&pending.quick,&screenPicture.image,&screenPicture.previous};
    for (cairo_surface_t **image:images) {
        if (*image) cairo_surface_destroy(*image);
        *image=nullptr;
    }
}

bool drawFloorPicture(const Plan &plan,int level) {
    cairo_surface_t *target=cairo_get_target(pen);
    if (!plan.spaces.count || cairo_surface_get_type(target)!=CAIRO_SURFACE_TYPE_IMAGE) return false;
    Rect land=screenRect({0,0,plan.plot.width,depth(plan.plot)});
    Rect canvas=app.view.canvas;
    double x=floor(fmax(land.x,canvas.x)),y=floor(fmax(land.y,canvas.y));
    PictureView view={{x,y,ceil(fmin(right(land),right(canvas)))-x,ceil(fmin(bottom(land),bottom(canvas)))-y},app.view.origin,app.view.scale,1};
    if (view.frame.w<4 || view.frame.h<4) return false;
    double unused=0;
    cairo_user_to_device_distance(pen,&view.ratio,&unused);
    cairo_surface_flush(target);
    int width=(int)ceil(view.frame.w*view.ratio),height=(int)ceil(view.frame.h*view.ratio);
    FloorView &floor=floors[level&3];
    cairo_surface_t *image=nullptr;
    if (app.exporting || pictureSamples) {
        if (!sized(screenPicture.image,width,height)) return false;
        copyCanvas(target,screenPicture.image,view,view.ratio);
        if (!(simulatesLight() && drawInto(screenPicture.image,plan,level,view,view.ratio,SimulatedPicture)) &&
            !drawInto(screenPicture.image,plan,level,view,view.ratio,FullPicture)) return false;
        screenPicture.source.level=-1;
        image=screenPicture.image;
    } else {
        bool content=floor.image && sameSource(floor.source,plan,level),current=content && sameView(floor.view,view);
        if (!sameSource(pending.source,plan,level) || !sameView(pending.view,view)) {
            stopTrace();
            pending.source.plan=plan;pending.source.level=level;pending.source.room=app.room.id;pending.source.furniture=app.furniture;
            pending.view=view;
            pending.since=now();
            pending.waiting=true;
            pending.started=false;
        }
        refine(target,floor,current,width,height);
        if (current) image=floor.image;
        else {
            bool shown=screenPicture.image && sameSource(screenPicture.source,plan,level);
            if (!content && shown && !sameView(screenPicture.view,view) && !(held.image && sameSource(held.source,plan,level)) &&
                duplicate(screenPicture.image,held.image)) {
                held.source=screenPicture.source;
                held.view=screenPicture.view;
            }
            if (!sized(screenPicture.image,width,height)) return false;
            image=screenPicture.image;
            if (content) {
                if (!placePicture(target,floor,view,plan,level)) return false;
            } else if (held.image && sameSource(held.source,plan,level)) {
                if (!placePicture(target,held,view,plan,level)) return false;
            } else if (!drawEdit(target,floor,plan,level,view)) return false;
        }
        if (current) screenPicture.source.level=-1;
        else {
            screenPicture.source=pending.source;
            screenPicture.view=view;
        }
    }
    cairo_save(pen);
    Point p[6];
    int count=outline(plan.plot,false,p);
    for (int i=0;i<count;++i) {
        Point corner=screen(p[i]);
        if (i) cairo_line_to(pen,corner.x,corner.y);
        else cairo_move_to(pen,corner.x,corner.y);
    }
    cairo_close_path(pen);cairo_clip(pen);
    cairo_translate(pen,view.frame.x,view.frame.y);
    cairo_scale(pen,1/view.ratio,1/view.ratio);
    cairo_set_source_surface(pen,image,0,0);
    cairo_pattern_set_filter(cairo_get_source(pen),CAIRO_FILTER_NEAREST);
    cairo_paint(pen);
    if (!app.exporting && floorPictureFading() && image!=screenPicture.image) {
        cairo_set_source_surface(pen,screenPicture.previous,0,0);
        cairo_pattern_set_filter(cairo_get_source(pen),CAIRO_FILTER_NEAREST);
        cairo_paint_with_alpha(pen,1-(now()-screenPicture.fade)/(double)fadeTime);
    }
    cairo_restore(pen);
    return true;
}
