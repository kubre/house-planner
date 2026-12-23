#include "rendering.h"
#include <pthread.h>
#include <time.h>
#include <unistd.h>

static Scene scene;
static TraceScene recorded;
static Plan example;
static Appearance exampleSource;
static cairo_surface_t *exampleImage;
static cairo_surface_t *designPictures[pageSize];
static Plan picturedDesigns[pageSize];
static unsigned long long designPictured;
static bool designsWaiting;
static cairo_surface_t *comparedPictures[2];
static Plan picturedComparison[2];
static cairo_surface_t *motionImage;
static cairo_surface_t *sunImage;
static cairo_surface_t *styleImages,*homeImages;
static constexpr int sampleWidth=218,sampleHeight=164,homePictureHeight=112;
static Plan picturedHome;
const ExteriorStyle exteriorStyles[homeStyleCount]={
    {"White",Ivory,FlatRoof,SmoothPlaster,MatchingRoof},
    {"Timber",Ivory,FlatRoof,WoodCladding,ZincRoof},
    {"Brick",Sandstone,FlatRoof,FiredBrick,MatchingRoof},
    {"Clay tile",Ivory,GableRoof,SmoothPlaster,TileRoof},
    {"Stone",Sandstone,HipRoof,LimestoneCladding,ZincRoof},
    {"Charcoal",Charcoal,SingleSlope,WoodCladding,ZincRoof}
};

void surfaceFinish(SurfaceFinish finish) {
    scene.finish=static_cast<unsigned>(finish)<<24;
}

static int roomLight(const Space &room,double base) {
    Rect r=room.bounds;
    scene.zones.append()={room.id,room.floor,(float)r.x,(float)r.y,(float)r.w,(float)r.h,(float)base,{},0,0,0,enclosed(room),room.decor.lighting};
    return scene.zones.count;
}

void pointLight(double x,double y,double z,double power) {
    if (!scene.zones.count || !scene.space) return;
    RoomLight &zone=scene.zones[(scene.space<0 ? scene.editingZone : scene.space)-1];
    if (zone.lighting==LightsOff) return;
    if (!zone.count) zone.firstLamp=scene.lamps.count;
    if (zone.lighting==DimLight) power*=.35;
    if (zone.lighting==BrightLight) power*=1.42;
    scene.lamps.append()={(float)(scene.x+x*scene.u-y*scene.v),(float)(scene.y+x*scene.v+y*scene.u),
                          (float)(scene.z+z),(float)power};
    ++zone.count;
}

void entranceLight(double x,double y,double z) {
    if (scene.light==Daylight || scene.casting) return;
    scene.porch={(float)(scene.x+x*scene.u-y*scene.v),(float)(scene.y+x*scene.v+y*scene.u),
                 (float)(scene.z+z),scene.light==Sunset ? .56f : 1.f};
}

static Color tone(Color c, double f) {
    unsigned r=(unsigned)limit(((c>>16)&255)*f,0,255);
    unsigned g=(unsigned)limit(((c>>8)&255)*f,0,255);
    unsigned b=(unsigned)limit((c&255)*f+(1-f)*14,0,255);
    return 0xff000000|(r<<16)|(g<<8)|b;
}

static Color shade(Color c, double f) {
    return scene.recording ? c&0xffffff : tone(c,f);
}

static Vertex projectRelative(double a,double b,double c) {
    if (scene.recording) return {a+scene.centerX,b+scene.centerY,c+scene.centerZ};
    if (scene.perspective) {
        double forward=a*scene.sine-b*scene.cosine;
        return {a*scene.cosine+b*scene.sine,forward*scene.rise-c*scene.run,forward*scene.run+c*scene.rise};
    }
    double across=a*scene.cosine-b*scene.sine;
    double away=a*scene.sine+b*scene.cosine;
    return {scene.offsetX+across*scene.scale,scene.offsetY+(away*scene.rise-c*scene.run)*scene.scale,
            away*scene.run+c*scene.rise};
}

static Vertex projected(double x,double y,double z) {
    return projectRelative(scene.x+x*scene.u-y*scene.v-scene.centerX,
                           scene.y+x*scene.v+y*scene.u-scene.centerY,scene.z+z-scene.centerZ);
}

static Position faceNormal(const Vertex &a,double slopeX,double slopeY) {
    double x=-slopeX*scene.scale,y=-slopeY*scene.scale;
    double z=scene.perspective ? (a.x-scene.offsetX)*slopeX+(a.y-scene.offsetY)*slopeY-a.z : 1;
    double length=sqrt(x*x+y*y+z*z);
    if (length<1e-12) return {0,0,1};
    double along=y*scene.rise+z*scene.run;
    double worldY=along*scene.cosine-x*scene.sine;
    return {(float)((x*scene.cosine+along*scene.sine)/length),
            (float)((scene.perspective ? -worldY : worldY)/length),
            (float)((z*scene.rise-y*scene.run)/length)};
}

struct Aperture {
    Vertex corners[4];
};

static Records<Aperture,2> apertures;

static Records<OpeningPlane> openingPlanesInView;

struct WallTop {
    int room,side;
    double base,top;
};

static Records<WallTop> wallTops;

void openingPlanes(const Space &room,int side,const RoomWall &wall,const Opening *entry,double height,bool outside,double face) {
    if (scene.casting || app.walk.active || app.exporting || !enclosed(room)) return;
    bool door=entry && entry->side==side;
    const WindowOpening &w=wall.window;
    if (!door && !w.width && !wall.doors.count) return;
    double facing=scene.perspective ? scene.eyeY : scene.cosine*scene.u-scene.sine*scene.v;
    if (outside && facing>=0) return;
    double offset=outside ? face : wall.depth*.5;
    double plane=side%2 ? scene.x-offset*scene.v : scene.y+offset*scene.u;
    auto add=[&](double left,double width,double low,double top,bool entrance,int other=0,bool cut=false) {
        double a=side%2 ? scene.y : scene.x;
        double direction=side%2 ? scene.v : scene.u;
        double b=a+direction*left,c=b+direction*width;
        openingPlanesInView.append()={{room.id,(Side)side,entrance,other},plane,
            fmin(b,c)-.13,fmax(b,c)+.13,scene.z+low-.11,scene.z+top+.13,cut};
    };
    if (w.width) {
        if (height<=w.sill+.32) {
            add(w.start,w.width,height-.13,height+.12,false,0,true);
            block(w.start,0,height-.18,w.width,wall.depth,.26,0x475659);
            block(w.start,-.005,height-.135,w.width,wall.depth+.01,.161,0x81c8d7);
            block(w.start,wall.depth*.18,height+.08,w.width,wall.depth*.64,.04,0x97dade);
            for (int i=0;i<=w.panes;++i)
                block(w.start+i*w.width/w.panes-.048,-.009,height-.18,.096,wall.depth+.018,.31,0x475659);
        } else add(w.start,w.width,w.sill,fmin(w.head,height),false);
    }
    if (door) {
        double center=localPoint(room.bounds,entry->center,side).x;
        add(center-entry->width*.5,entry->width,0,fmin(7.52,height),true);
    }
    for (int i=0;i<wall.doors.count;++i) {
        const DoorSpan &gap=wall.doors[i];
        if (gap.other && gap.type!=NoPartition) add(gap.start,gap.end-gap.start,0,fmin(7.1,height),false,gap.other);
    }
}

static void foliageRow(const Triangle &face,int index,int y,int first,int last,double x,double line,float depth) {
    const FoliagePlane &plane=scene.foliage[face.foliage-1];
    float u=(x-scene.offsetX)/scene.scale,v=(line-scene.offsetY)/scene.scale;
    float a=u*plane.across.x+v*plane.across.y;
    float b=u*plane.up.x+v*plane.up.y;
    float stepA=plane.across.x/scene.scale,stepB=plane.up.x/scene.scale;
    if (scene.perspective) {a+=plane.across.z;b+=plane.up.z;}
    else {
        a+=plane.across.z*depth;b+=plane.up.z*depth;
        stepA+=face.change*plane.across.z;stepB+=face.change*plane.up.z;
    }
    float *sun=scene.casting ? scene.sun.depth.data+y*scene.width : nullptr;
    Sample *row=sun ? nullptr : scene.samples+y*scene.width;
    for (int i=first;i<last;++i,depth+=face.change,a+=stepA,b+=stepB) {
        if (depth<(sun ? sun[i] : row[i].depth)) continue;
        float scale=scene.perspective ? 1/depth : 1;
        int s=(int)(a*scale+plane.left),t=(int)(b*scale+plane.bottom);
        if ((unsigned)s>=foliageWidth || (unsigned)t>=foliageWidth) continue;
        unsigned tone=plane.pattern[t*foliageWidth+s];
        if (!tone) continue;
        if (sun) {sun[i]=depth;continue;}
        unsigned color=face.color;
        color=(((color&0xff00ff)*tone)>>8&0xff00ff)|(((color&0xff00)*tone)>>8&0xff00);
        row[i]={depth,index,color|(LeafSurface<<24)};
    }
}

static void rasterRows(const Triangle &triangle,int start,int end,int count,int index) {
    const Vertex &a=triangle.a,&b=triangle.b,&c=triangle.c;
    double slope=triangle.slope,depth=triangle.depth;
    float dz=triangle.change;
    double interval=1./count;
    for (int y=start;y<end;++y) {
        double line=(y+.5)*interval;
        double offset=sampleColumn(count,y&(count-1));
        double left=a.x+(line-a.y)*slope;
        double z=a.z+(line-a.y)*depth;
        double other=line<b.y ? a.x+(line-a.y)*(b.x-a.x)/(b.y-a.y) :
                                b.x+(line-b.y)*(c.x-b.x)/(c.y-b.y);
        int first=(int)fmax(0,ceil(fmin(left,other)-offset));
        int last=(int)fmin(scene.width,ceil(fmax(left,other)-offset));
        if (triangle.shaft) {
            double low=scene.width,high=0;
            for (int i=0;i<4;++i) {
                const Vertex *corners=apertures[triangle.shaft-1].corners;
                Vertex p=corners[i],q=corners[(i+1)%4];
                if ((p.y>line)==(q.y>line)) continue;
                double v=p.x+(line-p.y)*(q.x-p.x)/(q.y-p.y);
                low=fmin(low,v);high=fmax(high,v);
            }
            if (low>first+offset) first=(int)ceil(low-offset);
            if (high<last+offset) last=(int)ceil(high-offset);
        }
        if (first>=last) continue;
        float value=(float)(z+(first+offset-left)*dz);
        if (triangle.foliage) {
            foliageRow(triangle,index,y,first,last,first+offset,line,value);
            continue;
        }
        if (scene.casting) {
            float *row=scene.sun.depth.data+y*scene.width;
            for (int x=first;x<last;++x,value+=dz) if (value>row[x]) row[x]=value;
            continue;
        }
        Sample *row=scene.samples+y*scene.width;
        if (triangle.dim) {
            unsigned amount=triangle.dim;
            for (int x=first;x<last;++x,value+=dz) {
                if (fabs(row[x].depth-value)>(scene.perspective ? .075*value*value : .05)) continue;
                unsigned pixel=row[x].color;
                row[x].color=(pixel&0xff000000)|((((pixel&0xff00ff)*amount)>>8)&0xff00ff)|((((pixel&0xff00)*amount)>>8)&0xff00);
            }
        } else {
            for (int x=first;x<last;++x,value+=dz) {
                if (value<row[x].depth) continue;
                row[x]={value,index,triangle.color};
            }
        }
    }
}

static constexpr int bandLimit=160;
static Records<int> bandFaces[bandLimit];
static int bandHeight;

static void raster(Vertex a, Vertex b, Vertex c, Color color, double dim) {
    if ((a.x<0 && b.x<0 && c.x<0) || (a.x>=scene.width && b.x>=scene.width && c.x>=scene.width)) return;
    if (a.y>b.y) {Vertex v=a;a=b;b=v;}
    if (b.y>c.y) {Vertex v=b;b=c;c=v;}
    if (a.y>b.y) {Vertex v=a;a=b;b=v;}
    if (c.y<=a.y || c.y<0 || a.y>=scene.height) return;
    int count=scene.casting ? 1 : scene.sampleCount;
    int start=(int)fmax(0,ceil(a.y*count-.5)),end=(int)fmin(scene.height*count,ceil(c.y*count-.5));
    if (start>=end) return;
    double slope=(c.x-a.x)/(c.y-a.y),depth=(c.z-a.z)/(c.y-a.y);
    double distance=b.x-a.x-(b.y-a.y)*slope;
    if (fabs(distance)<1e-8) return;
    double change=(b.z-a.z-(b.y-a.y)*depth)/distance;
    Triangle t={a,b,c,start,end,scene.space,scene.shaft ? apertures.count : 0,
                (color&0xffffff)|scene.finish,dim>0 ? (unsigned)(256*(1-dim)) : 0,slope,depth,(float)change,{},scene.curve,
                scene.finish==(LeafSurface<<24) ? scene.foliage.count : 0};
    if (scene.casting) rasterRows(t,start,end,1,0);
    else {
        t.normal=faceNormal(a,change,depth-change*slope);
        int rows=bandHeight*count;
        for (int band=start/rows;band<=(end-1)/rows;++band) bandFaces[band].append()=scene.triangles.count;
        scene.triangles.append()=t;
    }
}

static void drawRows(int first,int last) {
    int count=scene.sampleCount;
    int begin=first*count,end=last*count;
    for (int i=begin*scene.width;i<end*scene.width;++i) scene.samples[i].depth=-1e8f;
    const Records<int> &faces=bandFaces[first/bandHeight];
    for (int i=0;i<faces.count;++i) {
        int index=faces[i];
        const Triangle &t=scene.triangles[index];
        rasterRows(t,t.start<begin ? begin : t.start,t.end>end ? end : t.end,count,index);
    }
}

struct RowWork {
    int next;
    void (*process)(int,int);
};

static void *drawBands(void *argument) {
    RowWork &work=*(RowWork *)argument;
    int rows=bandHeight;
    for (;;) {
        int start=__atomic_fetch_add(&work.next,rows,__ATOMIC_RELAXED);
        if (start>=scene.height) return nullptr;
        work.process(start,start+rows>scene.height ? scene.height : start+rows);
    }
}

static void parallelRows(int workers,void (*process)(int,int)) {
    pthread_t threads[7];
    RowWork work={0,process};
    int count=0;
    while (count<workers-1 && pthread_create(threads+count,nullptr,drawBands,&work)==0) ++count;
    drawBands(&work);
    for (int i=0;i<count;++i) pthread_join(threads[i],nullptr);
}

#ifdef __EMSCRIPTEN__
static constexpr int processorCount=1;
#else
static const long processorCount=sysconf(_SC_NPROCESSORS_ONLN);
#endif

static bool traced,sampled,live,glided;
static int firstMover=-1;
static double liveSize=620000,quickSize=5500000;
int pictureSamples;

static void captureScene(const Plan &plan,double ground,double floor) {
    recorded.camera={scene.centerX,scene.centerY,scene.centerZ,scene.sine,scene.cosine,scene.rise,scene.run,
                     scene.scale,scene.offsetX,scene.offsetY,scene.perspective};
    recorded.zones=scene.zones;recorded.lamps=scene.lamps;
    recorded.light=scene.light;recorded.porch=scene.porch;
    const Sunlight &sun=scene.sun;
    recorded.sun={};
    if (sun.size && scene.light!=Night) recorded.sun={(float)(sun.sine*sun.run),(float)(sun.cosine*sun.run),(float)sun.rise};
    recorded.ground=ground;recorded.floor=floor;
    recorded.movers=firstMover<0 ? recorded.faces.count : firstMover;
    firstMover=-1;
    recorded.plan=&plan;
    recorded.ambient=&sun.ambient;recorded.ambientFloor=sun.size ? sun.level : -1;
    double pixels=(double)scene.width*scene.height,most=live && !simulatesQuickly() ? liveSize : live ? quickSize : app.exporting ? 3200000 : app.touch ? 600000 : simulatesQuickly() ? 5500000 : 2200000;
    double reduction=pixels>most ? sqrt(most/pixels) : 1;
    recorded.width=(int)ceil(scene.width*reduction);recorded.height=(int)ceil(scene.height*reduction);
    recorded.camera.scale*=reduction;recorded.camera.offsetX*=reduction;recorded.camera.offsetY*=reduction;
    recorded.ceilings=scene.perspective && scene.zones.count;
    recorded.overhead=scene.overhead;
    cairo_surface_t *out=cairo_get_target(pen);
    Rect area={(double)scene.left,(double)scene.top,(double)scene.width,(double)scene.height};
    if (live) {traced=liveScene(recorded,out,area);return;}
    int samples=pictureSamples ? pictureSamples : app.exporting ? 48 : 0;
    if (samples) traced=tracePicture(recorded,out,area,samples);
    else traced=traceScene(recorded,scene.overhead || app.touch || !(app.walk.active || glided) ? 0 : liveSize) && drawTrace(out,area);
}

static void finishScene(const Plan &plan,double ground=-.94,double floor=0) {
    if (scene.recording) {captureScene(plan,ground,floor);return;}
    int workers=scene.width*scene.height<85000 ? 1 : (int)fmin(processorCount,app.touch ? 4 : 8);
    parallelRows(workers,drawRows);
    parallelRows(workers,[](int start,int end){illuminate(scene,start,end);});
}

static Vertex onScreen(Vertex v) {
    double inverse=1/v.z;
    return {scene.offsetX+v.x*scene.scale*inverse,scene.offsetY+v.y*scene.scale*inverse,inverse};
}

static void record(Vertex a,Vertex b,Vertex c,Color color) {
    auto point=[](Vertex v) {return Position{(float)v.x,(float)v.y,(float)v.z};};
    int zone=scene.space<0 ? scene.editingZone : scene.space;
    recorded.faces.append()={point(a),point(b),point(c),(color&0xffffff)|scene.finish,scene.zones.count ? zone : 0,scene.curve,
        scene.finish==(LeafSurface<<24) ? recorded.leaves.count : 0,scene.shaft ? ShaftLayer : scene.layer};
}

static void triangle(Vertex a, Vertex b, Vertex c, Color color, double dim=0) {
    if (scene.recording) {
        if (!dim) record(a,b,c,color);
        return;
    }
    if (scene.casting && (dim || scene.light==Night)) return;
    if (!scene.perspective) {raster(a,b,c,color,dim);return;}
    constexpr double nearPlane=.085;
    if (a.z<nearPlane && b.z<nearPlane && c.z<nearPlane) return;
    if (a.z>=nearPlane && b.z>=nearPlane && c.z>=nearPlane) {
        raster(onScreen(a),onScreen(b),onScreen(c),color,dim);
        return;
    }
    Vertex input[]={a,b,c},polygon[4];
    int count=0;
    Vertex previous=c;
    for (Vertex point:input) {
        if ((previous.z<nearPlane)!=(point.z<nearPlane)) {
            double t=(nearPlane-previous.z)/(point.z-previous.z);
            polygon[count++]=onScreen({previous.x+t*(point.x-previous.x),previous.y+t*(point.y-previous.y),nearPlane});
        }
        if (point.z>=nearPlane) polygon[count++]=onScreen(point);
        previous=point;
    }
    for (int i=2;i<count;++i) raster(polygon[0],polygon[i-1],polygon[i],color,dim);
}

static void face(Vertex a, Vertex b, Vertex c, Vertex d, Color color, double dim=0) {
    triangle(a,b,c,color,dim);
    triangle(a,c,d,color,dim);
}

void foliage(Vertex center,Vertex across,Vertex up,Color material,int variant) {
    auto corner=[&](int x,int y) {
        return projected(center.x+x*across.x+y*up.x,center.y+x*across.y+y*up.y,center.z+x*across.z+y*up.z);
    };
    Vertex a=corner(-1,-1),b=corner(1,-1),c=corner(1,1),d=corner(-1,1);
    if (scene.recording) {
        auto half=[](Vertex p,Vertex q) {return Position{(float)((q.x-p.x)*.5),(float)((q.y-p.y)*.5),(float)((q.z-p.z)*.5)};};
        recorded.leaves.append()={{(float)((a.x+c.x)*.5),(float)((a.y+c.y)*.5),(float)((a.z+c.z)*.5)},half(a,b),half(a,d),variant&3};
        surfaceFinish(LeafSurface);
        face(a,b,c,d,material);
        surfaceFinish(PlainSurface);
        return;
    }
    if (scene.perspective && a.z<.085 && b.z<.085 && c.z<.085 && d.z<.085) return;
    Vertex middle=projected(center.x,center.y,center.z);
    if (!scene.perspective) {
        middle.x=(middle.x-scene.offsetX)/scene.scale;
        middle.y=(middle.y-scene.offsetY)/scene.scale;
    }
    auto axis=[&](Vertex span,float &offset) {
        Vertex p=projectRelative(span.x*scene.u-span.y*scene.v,span.x*scene.v+span.y*scene.u,span.z);
        if (!scene.perspective) {
            p.x=(p.x-scene.offsetX)/scene.scale;
            p.y=(p.y-scene.offsetY)/scene.scale;
        }
        double factor=(foliageWidth*.5)/(p.x*p.x+p.y*p.y+p.z*p.z);
        offset=foliageWidth*.5-(p.x*middle.x+p.y*middle.y+p.z*middle.z)*factor;
        return Position{(float)(p.x*factor),(float)(p.y*factor),(float)(p.z*factor)};
    };
    FoliagePlane &plane=scene.foliage.append();
    plane.across=axis(across,plane.left);
    plane.up=axis(up,plane.bottom);
    plane.pattern=foliagePattern(variant);
    surfaceFinish(LeafSurface);
    face(a,b,c,d,material);
    surfaceFinish(PlainSurface);
}

static void surface(double x, double y, double z, double w, double d, Color material, double dim=0) {
    face(projected(x,y,z),projected(x+w,y,z),projected(x+w,y+d,z),projected(x,y+d,z),material|0xff000000,dim);
}

void shadow(double x, double y, double z, double w, double d, double strength) {
    if (scene.casting || scene.recording) return;
    if (scene.sun.size && scene.sun.level>=0 && scene.sun.ambient.scale && !scene.following && scene.space) {
        int room=scene.space<0 ? scene.editingZone : scene.space;
        if (room<=scene.zones.count && scene.zones[room-1].enclosed && scene.zones[room-1].floor==scene.sun.level) return;
    }
    for (int i=1;i<=3;++i) {
        double delta=.096*i;
        surface(x-delta*.23,y-delta*.38,z,w+delta*1.35,d+delta*1.55,0,strength*(4-i)/6);
    }
}

void treeShadow(double x, double y, double radius) {
    if (scene.recording) return;
    double cx=x+.21*radius,cy=y+.12*radius;
    Vertex center=projected(cx,cy,.006);
    for (int band=0;band<5;++band) {
        double r=radius*(.65+.085*band);
        Vertex a=projected(cx+r,cy,.006);
        for (int j=1;j<=16;++j) {
            Vertex b=projected(cx+r*cos(j*pi/8),cy+r*sin(j*pi/8),.006);
            triangle(center,a,b,0,.054);
            a=b;
        }
    }
}

void modelOrigin(Rect r, int turn, double z) {
    scene.x=turn==1 || turn==2 ? right(r) : r.x;
    scene.y=turn>=2 ? bottom(r) : r.y;
    scene.z=z;
    scene.u=turn==0 ? 1 : turn==2 ? -1 : 0;
    scene.v=turn==1 ? 1 : turn==3 ? -1 : 0;
    if (scene.perspective) {
        scene.eyeX=(scene.centerX-scene.x)*scene.u+(scene.centerY-scene.y)*scene.v;
        scene.eyeY=(scene.centerY-scene.y)*scene.u-(scene.centerX-scene.x)*scene.v;
    }
}

static double illumination(double nx, double ny, double nz) {
    double dx=nx*scene.u-ny*scene.v,dy=nx*scene.v+ny*scene.u;
    if (scene.casting || (scene.sun.size && scene.sun.level<0 && !scene.zones.count)) return 1;
    int room=scene.space<0 ? scene.editingZone : scene.space;
    if (room && room<=scene.zones.count && scene.zones[room-1].enclosed) return 1;
    if (scene.perspective) return .865+.155*nz-.105*dx+.062*dy;
    return .745+(.28*nz-.17*dx+.105*dy);
}

void panel(Vertex a,Vertex b,Vertex c,Vertex d,Color material) {
    if (!scene.casting && (!scene.sun.size || scene.sun.level>=0)) {
        Vertex u={b.x-a.x,b.y-a.y,b.z-a.z},v={d.x-a.x,d.y-a.y,d.z-a.z};
        Vertex n={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
        double length=sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
        if (length>1e-9) material=shade(material,illumination(n.x/length,n.y/length,n.z/length));
    }
    face(projected(a.x,a.y,a.z),projected(b.x,b.y,b.z),projected(c.x,c.y,c.z),projected(d.x,d.y,d.z),material);
}

static void roundSurface(Vertex center,Vertex extent,Vertex radius,double lean=0) {
    if (scene.casting) return;
    Position middle={(float)(scene.x+center.x*scene.u-center.y*scene.v),
                     (float)(scene.y+center.x*scene.v+center.y*scene.u),(float)(scene.z+center.z)};
    if (scene.v) {
        double x=extent.x;extent.x=extent.y;extent.y=x;
        x=radius.x;radius.x=radius.y;radius.y=x;
    }
    Position core={(float)(extent.x-radius.x),(float)(extent.y-radius.y),(float)(extent.z-radius.z)};
    Position curvature={(float)(1/(radius.x*radius.x)),(float)(1/(radius.y*radius.y)),
                        radius.z ? (float)(1/(radius.z*radius.z)) : 0};
    Records<RoundSurface> &curves=scene.recording ? recorded.curves : scene.curves;
    curves.append()={middle,core,curvature,(float)(-lean*scene.v),(float)(lean*scene.u)};
    scene.curve=curves.count;
}

static void solid(const Point *points, int count, double z, double height, Color top, Color side) {
    Vertex a[24],b[24];
    for (int i=0;i<count;++i) {
        a[i]=projected(points[i].x,points[i].y,z);
        b[i]=projected(points[i].x,points[i].y,z+height);
    }
    int start=count==6 ? 2 : 0;
    bool below=!scene.recording && scene.perspective && scene.centerZ<scene.z+z;
    const Vertex *end=below ? a : b;
    Color cap=below ? shade(top,.82) : top;
    for (int i=1;i<count-1;++i) triangle(end[start],end[(start+i)%count],end[(start+i+1)%count],cap);
    if (height<=0) return;
    if (scene.recording) for (int i=1;i<count-1;++i) triangle(a[start],a[(start+i)%count],a[(start+i+1)%count],cap);
    for (int i=0;i<count;++i) {
        int j=(i+1)%count;
        double x=points[j].x-points[i].x,y=points[j].y-points[i].y;
        double length=hypot(x,y);
        if (length<epsilon) continue;
        double sign=(scene.perspective || a[j].x<a[i].x ? 1 : -1)/length;
        face(a[i],a[j],b[j],b[i],shade(side,illumination(y*sign,-x*sign,0)));
    }
}

void block(double x, double y, double z, double w, double d, double h, Color material, double radius) {
    if (w<=0 || d<=0 || h<0) return;
    if (scene.fillAmbient && h>.055 && w>.042 && d>.042) {
        fillBlock(scene.sun.ambient,scene.x+x*scene.u-y*scene.v,scene.y+x*scene.v+y*scene.u,scene.z+z,
                  w*scene.u-d*scene.v,w*scene.v+d*scene.u,h);
    }
    if (radius>0) {
        Point points[16];
        double r=fmin(radius,.5*fmin(w,d));
        for (int i=0;i<4;++i) {
            double cx=x+(i==0 || i==3 ? r : w-r),cy=y+(i<2 ? r : d-r);
            for (int j=0;j<4;++j) {
                double angle=pi*(1+i*.5+j/6.);
                points[i*4+j]={cx+r*cos(angle),cy+r*sin(angle)};
            }
        }
        if (r>.065) roundSurface({x+w*.5,y+d*.5,z+h*.5},{w*.5,d*.5,h*.5},{r,r,0});
        solid(points,16,z,h,material,material);
        scene.curve=0;
        return;
    }
    if (scene.recording) {
        double least=fmin(w,fmin(d,h));
        if (scene.furnishing && least>.045 && fabs(scene.u*scene.v)<epsilon) {
            double r=fmin(.028,least*.3);
            roundSurface({x+w*.5,y+d*.5,z+h*.5},{w*.5,d*.5,h*.5},{r,r,r});
        }
        Vertex p[8];
        for (int i=0;i<8;++i) p[i]=projected(x+(i&1 ? w : 0),y+(i&2 ? d : 0),z+(i&4 ? h : 0));
        face(p[4],p[5],p[7],p[6],material);
        if (h>0) {
            face(p[0],p[1],p[3],p[2],material);
            face(p[0],p[1],p[5],p[4],material);
            face(p[2],p[3],p[7],p[6],material);
            face(p[0],p[2],p[6],p[4],material);
            face(p[1],p[3],p[7],p[5],material);
        }
        scene.curve=0;
        return;
    }
    double across=scene.sine*scene.u+scene.cosine*scene.v;
    double depth=scene.cosine*scene.u-scene.sine*scene.v;
    if (scene.perspective) {across=scene.eyeX-x-w*.5;depth=scene.eyeY-y-d*.5;}
    double front=depth>0 ? y+d : y,end=across>0 ? x+w : x;
    if (h>0) {
        face(projected(x,front,z),projected(x+w,front,z),projected(x+w,front,z+h),projected(x,front,z+h),
             shade(material,illumination(0,depth>0 ? 1 : -1,0)));
        face(projected(end,y,z),projected(end,y+d,z),projected(end,y+d,z+h),projected(end,y,z+h),
             shade(material,illumination(across>0 ? 1 : -1,0,0)));
    }
    if (scene.perspective && scene.centerZ<scene.z+z) surface(x,y,z,w,d,shade(material,.76));
    else surface(x,y,z+h,w,d,material);
}

void cushion(double x,double y,double z,double w,double d,double h,Vertex radius,double lean,Color material) {
    if (w<=0 || d<=fabs(lean) || h<=0) return;
    Vertex center={x+w*.5,y+d*.5,z+h*.5};
    Vertex size={w*.5,(d-fabs(lean))*.5,h*.5};
    radius={fmin(size.x,radius.x),fmin(size.y,radius.y),fmin(size.z,radius.z)};
    if (scene.fillAmbient) {
        double a=x+.23*radius.x,b=y+.23*radius.y;
        double width=w-.46*radius.x,depth=d-.46*radius.y;
        fillBlock(scene.sun.ambient,scene.x+a*scene.u-b*scene.v,scene.y+a*scene.v+b*scene.u,scene.z+z,
                  width*scene.u-depth*scene.v,width*scene.v+depth*scene.u,h);
    }
    roundSurface(center,size,radius,lean/h);
    Vertex last[16];
    constexpr double sine[]={0,.5,.8660254037844386,1};
    for (int row=0;row<8;++row) {
        int index=row<4 ? row : 7-row;
        double horizontal=sine[index];
        double rise=(row<4 ? -1 : 1)*(size.z-radius.z+radius.z*sine[3-index]);
        Vertex ring[16];
        for (int i=0;i<16;++i) {
            int corner=i/4,j=i%4;
            double u=corner%2 ? sine[j] : sine[3-j];
            double v=corner%2 ? sine[3-j] : sine[j];
            double a=(corner==0 || corner==3 ? -1 : 1)*(size.x-radius.x+radius.x*horizontal*u);
            double b=(corner<2 ? -1 : 1)*(size.y-radius.y+radius.y*horizontal*v);
            ring[i]=projected(center.x+a,center.y+b+lean*rise/h,center.z+rise);
        }
        if (row) for (int i=0;i<16;++i) {
            int next=(i+1)%16;
            face(last[i],last[next],ring[next],ring[i],material);
        }
        if (row==0 || row==7) face(ring[0],ring[4],ring[8],ring[12],material);
        for (int i=0;i<16;++i) last[i]=ring[i];
    }
    scene.curve=0;
}

void archLintel(double start,double width,double lintel,double height,Color paint) {
    double radius=fmin(width*.5,1.28);
    if (height<=lintel-radius) return;
    double previousX=start,previousZ=lintel-radius;
    double top=fmin(height,lintel);
    Color wall=shade(paint,illumination(0,1,0));
    for (int i=1;i<=36;++i) {
        double angle=i*pi/36;
        double x=start+width*(.5-.5*cos(angle)),z=lintel-radius+radius*sin(angle);
        if (top>previousZ || top>z) {
            double a=fmin(previousZ,top),b=fmin(z,top);
            Vertex first=projected(previousX,.145,a),last=projected(x,.145,b);
            face(first,last,projected(x,.145,top),projected(previousX,.145,top),wall);
            face(first,last,projected(x,0,b),projected(previousX,0,a),shade(paint,.76));
            rod(previousX,.146,a,x,.146,b,.052,0xe1cfb6);
        }
        previousX=x;previousZ=z;
    }
}

void mirrorPanel(double x,double y,double z,double w,double h,MirrorShape shape,Color material) {
    if (shape==RectangularMirror) {
        block(x-w*.5,y-.012,z,w,.012,h,material);
        return;
    }
    double radius=w*.5;
    bool arch=shape==ArchMirror;
    double center=arch ? z+h-radius : z+h*.5;
    if (arch) block(x-radius,y-.012,z,w,.012,center-z,material);
    Color panel=shade(material,illumination(0,1,0));
    Vertex origin=projected(x,y,center),previous=projected(x+radius,y,center);
    for (int i=1;i<=(arch ? 20 : 40);++i) {
        Vertex next=projected(x+radius*cos(i*pi/20),y,center+radius*sin(i*pi/20));
        triangle(origin,previous,next,panel);
        previous=next;
    }
}

void cylinder(double x, double y, double z, double radius, double height, Color material) {
    if (radius<=0 || height<0) return;
    if (scene.fillAmbient && radius>.062 && height>.055) {
        double half=radius*.836;
        fillBlock(scene.sun.ambient,scene.x+x*scene.u-y*scene.v-half,scene.y+x*scene.v+y*scene.u-half,scene.z+z,
                  2*half,2*half,height);
    }
    int sides=radius>1.5 ? 24 : 16;
    Point points[24];
    for (int i=0;i<sides;++i) points[i]={x+radius*cos(i*2*pi/sides),y+radius*sin(i*2*pi/sides)};
    if (radius>.036) roundSurface({x,y,z+height*.5},{radius,radius,height*.5},{radius,radius,0});
    solid(points,sides,z,height,material,material);
    scene.curve=0;
}

bool showWallFixtures() {
    return scene.casting || scene.perspective || scene.cosine*scene.u-scene.sine*scene.v>.03;
}

bool inFrontOfWalker(Rect bounds,double top) {
    if (!scene.following) return false;
    double start=.38;
    double end=(top-scene.centerZ+personHeight*.51-1.25)*scene.run/scene.rise;
    if (end<=start) return false;
    auto intersects=[&](double low,double high,double direction) {
        if (fabs(direction)<epsilon) return low<=0 && high>=0;
        double a=low/direction,b=high/direction;
        start=fmax(start,fmin(a,b));
        end=fmin(end,fmax(a,b));
        return end>start;
    };
    Rect r=inset(bounds,-.54);
    return intersects(r.x-scene.centerX,right(r)-scene.centerX,scene.sine) &&
           intersects(r.y-scene.centerY,bottom(r)-scene.centerY,scene.cosine);
}

void rod(double x,double y,double z,double endX,double endY,double endZ,double radius,Color material) {
    double dx=endX-x,dy=endY-y,dz=endZ-z,span=hypot(dx,dy);
    if (span<epsilon) {
        cylinder(x,y,fmin(z,endZ),radius,fabs(dz),material);
        return;
    }
    if (scene.fillAmbient && radius>.052 && span<.38 && fabs(dz)>.24) {
        double a=(x+endX)*.5,b=(y+endY)*.5;
        fillBlock(scene.sun.ambient,scene.x+a*scene.u-b*scene.v-radius,scene.y+a*scene.v+b*scene.u-radius,
                  scene.z+fmin(z,endZ),2*radius,2*radius,fabs(dz));
    }
    double length=hypot(span,dz);
    double u=dx/span,v=dy/span,tilt=dz/length,rise=span/length;
    Vertex a[8],b[8];
    for (int i=0;i<8;++i) {
        double ca=cos(i*pi*.25),sa=sin(i*pi*.25);
        double px=radius*(v*ca+u*tilt*sa),py=radius*(-u*ca+v*tilt*sa),pz=-radius*rise*sa;
        a[i]=projected(x+px,y+py,z+pz);
        b[i]=projected(endX+px,endY+py,endZ+pz);
    }
    for (int i=0;i<8;++i) {
        double c=cos((i+.5)*pi*.25),s=sin((i+.5)*pi*.25);
        int j=(i+1)%8;
        face(a[i],a[j],b[j],b[i],shade(material,illumination(v*c+u*tilt*s,-u*c+v*tilt*s,-rise*s)));
    }
    for (int i=1;i<7;++i) {
        triangle(a[0],a[i],a[i+1],shade(material,illumination(-dx/length,-dy/length,-tilt)));
        triangle(b[0],b[i],b[i+1],shade(material,illumination(dx/length,dy/length,tilt)));
    }
}

void profile(double x,double y,double z,double width,double depth,double upperX,double upperY,
             double upperZ,double upperWidth,double upperDepth,Color material) {
    Vertex low=projected(x+width,y,z),high=projected(upperX+upperWidth,upperY,upperZ);
    for (int i=1;i<=16;++i) {
        double a=i*pi/8,c=cos(a),s=sin(a);
        Vertex bottom=projected(x+c*width,y+s*depth,z);
        Vertex top=projected(upperX+c*upperWidth,upperY+s*upperDepth,upperZ);
        double nx=cos(a-pi/16),ny=sin(a-pi/16);
        double dz=(x-upperX)*nx+(y-upperY)*ny+(width-upperWidth)*nx*nx+(depth-upperDepth)*ny*ny;
        double normal=atan2(dz,upperZ-z);
        face(low,bottom,top,high,shade(material,illumination(nx*cos(normal),ny*cos(normal),sin(normal))));
        low=bottom;high=top;
    }
}

void ovalRim(double x,double y,double z,double rx,double ry,double width,double height,Color material) {
    Vertex outer=projected(x+rx,y,z),inner=projected(x+rx-width,y,z);
    Vertex outerTop=projected(x+rx,y,z+height),innerTop=projected(x+rx-width,y,z+height);
    for (int i=1;i<=32;++i) {
        double c=cos(i*pi/16),s=sin(i*pi/16);
        double a=x+rx*c,b=y+ry*s;
        Vertex p=projected(a,b,z),q=projected(a-width*c,b-width*s,z);
        Vertex pt=projected(a,b,z+height),qt=projected(a-width*c,b-width*s,z+height);
        face(outer,p,pt,outerTop,shade(material,illumination(c,s,0)));
        face(inner,q,qt,innerTop,shade(material,.8*illumination(-c,-s,0)));
        face(outerTop,pt,qt,innerTop,material|0xff000000);
        outer=p;inner=q;outerTop=pt;innerTop=qt;
    }
}

void recessedBowl(Rect opening,double rim,double depth,double radius,Color material) {
    radius=fmin(radius,.44*fmin(opening.w,opening.h));
    double lip=fmin(fmin(radius*.21,mm(7)),fmin(opening.w,opening.h)*.041);
    const struct {double inset,drop,curve,reflection;} sections[]={
        {0,0,0,1.07},
        {lip,0,radius,1.18},
        {lip*1.8,lip*.34,radius,1.06},
        {lip*2.2,lip,radius,.96},
        {lip*2.7,depth*.77,radius,.78},
        {lip*3.5,depth*.91,radius,.76},
        {lip*5.1,depth*.98,radius,.8},
        {lip*7,depth,radius,.89}
    };
    constexpr int divisions=6,count=(divisions+1)*4;
    Vertex edge[count];
    for (const auto &section:sections) {
        Rect r=inset(opening,section.inset);
        double curve=fmin(section.curve,.5*fmin(r.w,r.h));
        Vertex row[count];
        for (int corner=0;corner<4;++corner) {
            double x=corner==0 || corner==3 ? r.x+curve : right(r)-curve;
            double y=corner<2 ? r.y+curve : bottom(r)-curve;
            for (int k=0;k<=divisions;++k) {
                double angle=(corner+2+k/(double)divisions)*pi*.5;
                row[corner*(divisions+1)+k]=projected(x+curve*cos(angle),y+curve*sin(angle),rim-section.drop);
            }
        }
        if (section.inset>0) {
            for (int i=0;i<count;++i) {
                int j=(i+1)%count;
                face(edge[i],edge[j],row[j],row[i],shade(material,section.reflection));
            }
        }
        for (int i=0;i<count;++i) edge[i]=row[i];
    }
    for (int i=1;i<count-1;++i) triangle(edge[0],edge[i],edge[i+1],shade(material,.86));
}

void ellipsoid(double x, double y, double z, double rx, double ry, double rz, Color material, int sides) {
    if (rx<=0 || ry<=0 || rz<=0) return;
    if (scene.fillAmbient && rz>.056 && rx>.067 && ry>.067) {
        double a=rx*.72,b=ry*.72;
        fillBlock(scene.sun.ambient,scene.x+(x-a)*scene.u-(y-b)*scene.v,scene.y+(x-a)*scene.v+(y-b)*scene.u,
                  scene.z+z-rz*.86,2*(a*scene.u-b*scene.v),2*(a*scene.v+b*scene.u),1.72*rz);
    }
    constexpr int maxSides=24;
    roundSurface({x,y,z},{rx,ry,rz},{rx,ry,rz});
    Vertex last[maxSides],row[maxSides];
    if (sides>maxSides) sides=maxSides;
    int bands=sides/2;
    for (int j=0;j<=bands;++j) {
        double angle=pi*(j/(double)bands-.5);
        double horizontal=cos(angle),vertical=sin(angle);
        for (int i=0;i<sides;++i) {
            double a=2*pi*i/sides;
            row[i]=projected(x+rx*horizontal*cos(a),y+ry*horizontal*sin(a),z+rz*vertical);
        }
        if (j) {
            double normal=angle-pi*.5/bands;
            for (int i=0;i<sides;++i) {
                int k=(i+1)%sides;
                double a=2*pi*(i+.5)/sides;
                double light=illumination(cos(a)*cos(normal),sin(a)*cos(normal),sin(normal));
                face(last[i],last[k],row[k],row[i],shade(material,light));
            }
        }
        for (int i=0;i<sides;++i) last[i]=row[i];
    }
    scene.curve=0;
}

static void useSiteEdge(const SiteEdge &edge,double z) {
    scene.x=edge.origin.x;
    scene.y=edge.origin.y;
    scene.u=edge.along.x;
    scene.v=edge.along.y;
    scene.z=z;
    if (scene.perspective) {
        Point eye=edge.local({scene.centerX,scene.centerY});
        scene.eyeX=eye.x;scene.eyeY=eye.y;
    }
}

static void buildingFace(double length,double height,double clearance) {
    if (height<3.7 || length<3 || clearance<epsilon) return;
    if (scene.recording ? false : scene.perspective ? scene.eyeY<0 : scene.cosine*scene.u-scene.sine*scene.v<=0) return;
    int bays=(int)limit(floor(length/6.5),1,24);
    int levels=(int)limit(round(height/storeyHeight),1,1000);
    double span=length/bays,rise=height/levels;
    double width=fmin(4.6,span*.58);
    int first=scene.perspective ? (int)fmax(0,floor((scene.centerZ-80)/rise)) : 0;
    int stop=(int)fmin(levels,first+24);
    double reveal=fmin(.22,clearance*.45);
    for (int i=first;i<stop;++i) {
        double z=rise*i;
        block(0,-.03,z+rise-.62,length,reveal+.03,.29,0xa9a599);
        for (int j=0;j<bays;++j) {
            double x=(j+.5)*span-width*.5;
            double sill=z+rise*.28,h=rise*.47;
            if (!i && !j && bays>=3) {
                double w=fmin(width,3.15);
                block(x-.16,-.018,0,w+.32,reveal,7.62,0x575b56);
                surfaceFinish(TimberSurface);
                block(x,0,.16,w,reveal*1.1,7.26,0xab7f5e);
                surfaceFinish(PlainSurface);
                block(x+w-.28,0,2.9,.086,reveal*1.45,1.05,0x505554);
                continue;
            }
            block(x-.12,-.02,sill-.11,width+.24,reveal*.57+.02,h+.22,0x5c6564);
            surfaceFinish(WindowSurface);
            block(x,0,sill,width,reveal*.72,h,0x6b807f);
            surfaceFinish(PlainSurface);
            block(x+width*.5-.048,0,sill,.096,reveal*.93,h,0xc9c8bd);
            block(x-.25,0,sill-.14,width+.5,reveal*1.8,.18,0xd3d2c8);
            block(x-.31,0,sill+h+.21,width+.62,reveal*2,.14,0x858d88);
        }
    }
}

static void nearbyBuilding(const Plot &plot,int side,double length) {
    const Boundary &boundary=plot.surroundings[side];
    double height=boundary.houseHeight;
    Rect r=houseFootprint(plot,side,length);
    double face=bottom(r);
    if (scene.casting) {
        if (scene.z+height>0) block(r.x,r.y,-.5,r.w,r.h,height+.5,0);
        return;
    }
    double direction=scene.cosine*scene.u-scene.sine*scene.v;
    if (!scene.recording && scene.perspective && scene.eyeY<face) return;
    double road=plot.sides[side]==Road ? boundary.roadWidth : 0;
    double lawn=r.h+boundary.houseGap+1;
    block(0,-road-lawn,-.93,length,lawn,.875,0xb6c7a2);
    block(r.x-.27,r.y-.31,-.075,r.w+.54,r.h+.31,.18,0x818886);
    if (!scene.perspective && direction<-.03 && (!app.sitePanel || app.modelView!=HouseExterior)) return;
    Color tones[]={0xddcfbc,0xeae2d3,0xd9d3c8,0xddd5c6};
    surfaceFinish(PlasterSurface);
    block(r.x,r.y,-.53,r.w,r.h,height+.33,tones[side]);
    surfaceFinish(PlainSurface);
    block(r.x,r.y,height-.2,r.w,r.h,.2,0xb7b8aa);
    surfaceFinish(StoneSurface);
    block(r.x+.32,r.y+.32,height,r.w-.64,r.h-.64,.015,0x949e9d);
    surfaceFinish(PlainSurface);
    SiteEdge edge=siteEdge(plot,side);
    Point corners[]={edge.at(r.x,face),edge.at(right(r),face),edge.at(right(r),r.y),edge.at(r.x,r.y)};
    for (int i=0;i<4;++i) {
        Point a=corners[i],b=corners[(i+1)%4];
        double span=i%2 ? r.h : r.w;
        useSiteEdge({a,{(b.x-a.x)/span,(b.y-a.y)/span},span},0);
        buildingFace(span,height,i ? 3 : -face);
    }
    useSiteEdge(edge,0);
}

static void boundaryTrees(double length) {
    double radius=limit(length*.11,1.4,3.6);
    int count=(int)limit(length/(radius*2),1,28);
    for (int i=0;i<count;++i) modelTree(length*(i+.5)/count,-radius-1,radius,i%3);
}

static void approachSurface(RoadApproach approach,double length,double width,bool forward,bool street,double adjacent) {
    double edge=forward ? length : 0;
    double step=forward ? 1 : -1;
    double end=street ? 420 : approach.length;
    double bend=approach.bendLength();
    int count=bend ? 12 : 0;
    double previous=edge-step*approach.offset,offset=0;
    for (int i=1;i<=count+1;++i) {
        double distance=i>count ? end : bend*i/count-approach.offset;
        double x=edge+step*distance;
        double inset=approach.inset(distance);
        auto strip=[&](double a,double b,double c,double d,double z,double height,Color material) {
            Point points[]={{previous,a},{x,b},{x,c},{previous,d}};
            solid(points,4,z,height,material,material);
        };
        surfaceFinish(RoadSurface);
        strip(-width+offset,-width+inset,-inset,-offset,-.72,.63,0x656b70);
        surfaceFinish(PlainSurface);
        strip(-offset-.42,-inset-.42,-inset,-offset,-.1,.12,0xc0bfae);
        if ((adjacent || approach.offset) && (previous-edge)*step<adjacent && inset>0) {
            double reach=fmin(distance,adjacent);
            double far=edge+step*reach;
            Point panel[]={{previous,0},{far,0},{far,-approach.inset(reach)},{previous,-offset}};
            solid(panel,4,-.94,.83,0xb6caba,0x91a496);
        }
        if (street) {
            strip(-width+offset-3.2,-width+inset-3.2,-width+inset,-width+offset,-.81,.86,0xdcd8ca);
            strip(-width+offset-.36,-width+inset-.36,-width+inset,-width+offset,.05,.036,0xbab9b1);
            strip(-offset-.77,-inset-.77,-inset-.42,-offset-.42,-.085,0,0x52585b);
        } else strip(-width+offset,-width+inset,-width+inset+.24,-width+offset+.24,-.1,.12,0xcad1c9);
        previous=x;
        offset=inset;
    }
    for (double x=3;x<fmin(end,128);x+=8) {
        double span=fmin(4,end-x);
        surface(forward ? edge+x : edge-x-span,-width*.5,-.081,span,.25,0xf0f1e5);
    }
}

static void plotMarkers(const Plot &plot,bool inside) {
    Point corners[6];
    int count=outline(plot,inside,corners);
    for (int i=0;i<count;++i) {
        Point a=corners[i],b=corners[(i+1)%count];
        double length=hypot(b.x-a.x,b.y-a.y);
        if (length<epsilon) continue;
        useSiteEdge({a,{(b.x-a.x)/length,(b.y-a.y)/length},length},0);
        if (inside) {
            double step=length/limit(round(length/1.7),1,64);
            for (double x=0;x<length-epsilon;x+=step)
                surface(x,-.112,.036,step*.62,.224,0xb34912);
            block(-.09,-.09,.036,.18,.18,.49,0xb34912);
            block(-.09,-.09,.526,.18,.18,.16,0xfff9eb);
        } else {
            bool boundary=plot.shape!=Corner && layoutBoundary(plot,i);
            Color marking=boundary ? 0xc4402d : 0x00636a;
            surface(0,-.13,.015,length,.26,marking);
            surface(0,-.044,.023,length,.088,0xfff7df);
            block(-.087,-.087,.01,.174,.174,1.57,marking);
            block(-.087,-.087,1.58,.174,.174,.34,0xfff9eb);
            block(-.087,-.087,1.92,.174,.174,.38,marking);
            block(-.106,-.106,2.3,.212,.212,.11,0xfff9eb);
        }
    }
    modelOrigin({},0,0);
}

static void yardModel(const Plan &plan,bool cutaway) {
    const Plot &p=plan.plot;
    for (int side=0;side<4;++side) {
        const Boundary &b=p.surroundings[side];
        if (!b.surface && !b.fence && !b.tankPosition && !b.overhangMM) continue;
        YardLayout yard;
        yardLayout(plan,side,yard);
        useSiteEdge(siteEdge(p,side),0);
        Rect strip=yard.strip;
        if (strip.w && b.surface==ConcretePaving) {
            surfaceFinish(StoneSurface);
            surface(strip.x,0,.009,strip.w,strip.h,0xd8d4c8);
            surfaceFinish(PlainSurface);
        } else if (strip.w) {
            surfaceFinish(GrassSurface);
            surface(strip.x,0,.008,strip.w,strip.h,0x93b579);
            surfaceFinish(PlainSurface);
            double margin=b.fence ? mm(190) : .05;
            double d=fmin(strip.h-margin-.04,1.25);
            int count=(int)limit(strip.w/2.5,1,30);
            double width=strip.w/count;
            for (int i=0;i<count && d>.35;++i) {
                double x=strip.x+i*width;
                Rect bed={x,margin,width,d};
                if (yard.tank.w && overlaps(yard.tank,bed)) continue;
                bool gate=false;
                for (int j=0;j<yard.gates.count;++j)
                    if (x<right(yard.gates[j]) && x+width>yard.gates[j].x) gate=true;
                if (!gate && p.sides[side]!=Road && width>.7) plantingBed(x+.04,margin,.018,width-.08,d,i%2==0);
            }
        }
        if (yard.tank.w) {
            Rect t=yard.tank;
            block(t.x,t.y,.009,t.w,t.h,.018,0xb7bdb7);
            double x=midX(t),y=midY(t);
            cylinder(x,y,.027,.91,.028,0x506266);
            cylinder(x,y,.055,.80,.008,0x839493);
            for (int j=-2;j<=2;++j) block(x-.41,y+j*.21,.063,.82,.042,.01,0x475b60);
        }
        for (int i=0;!cutaway && i<yard.shades.count;++i) {
            Rect r=yard.shades[i];
            block(r.x,r.y,9.48,r.w,r.h,.48,0xf0e3d2);
            block(r.x,r.y,9.96,r.w,r.h,.085,0x586462);
        }
        for (int i=0;i<yard.walls.count;++i) {
            Rect r=yard.walls[i];
            double h=cutaway ? mm(475) : plotWallHeight;
            surfaceFinish(PlasterSurface);
            block(r.x,0,0,r.w,r.h,h,0xe8ded2);
            surfaceFinish(PlainSurface);
            block(r.x,0,h,r.w,r.h,.13,0x4f595b);
            if (b.fence!=EntryGate) continue;
            double post=fmin(.72,r.w*.5);
            for (int end=0;end<2;++end) {
                double x=end ? right(r)-post : r.x;
                block(x,0,0,post,r.h+.075,h+.55,0x374347);
                block(x+.05,.005,h+.55,post-.1,r.h,.12,0xd2a278);
            }
        }
        if (!cutaway && b.fence==EntryGate) for (int i=0;i<yard.gates.count;++i) {
            Rect r=yard.gates[i];
            double width=fmin(fmin(r.w*.48,5.5),setback(p,side)-.06);
            if (width<.3) continue;
            for (int n=0;n<2;++n) {
                double x=n ? right(r) : r.x;
                int bars=(int)ceil(width/.24);
                for (int j=0;j<bars;++j) {
                    double step=width/bars;
                    block(x+(n ? -.12 : .02),.06+j*step,.13,.1,step*.78,4.52,0x97623e);
                }
                block(x+(n ? -.155 : 0),.06,.13,.155,width,.12,0x344146);
                block(x+(n ? -.155 : 0),.06,4.6,.155,width,.12,0x344146);
            }
        }
    }
    modelOrigin({},0,0);
}

static void flatSlab(const Plan &plan) {
    const Plot &p=plan.plot;
    constexpr Color top=0xdad7cc;
    modelOrigin({},0,0);
    surfaceFinish(PlainSurface);
    if (p.shape==Taper) {
        Point points[6];
        int count=outline(p,false,points);
        solid(points,count,-.55,.55,top,top);
        return;
    }
    Records<double> xs,ys;
    auto mark=[](Records<double> &marks,double value) {
        int i=marks.count;
        marks.append()=value;
        for (;i>0 && marks[i-1]>value;--i) marks[i]=marks[i-1];
        marks[i]=value;
    };
    auto edges=[&](Rect r) {
        mark(xs,r.x);mark(xs,right(r));
        mark(ys,r.y);mark(ys,bottom(r));
    };
    edges({0,0,p.width,depth(p)});
    if (p.shape==Corner) {
        Point cut=cutPoint(p,false);
        mark(xs,cut.x);mark(ys,cut.y);
    }
    for (int i=0;i<plan.spaces.count;++i) if (plan.spaces[i].kind==Cutout) edges(plan.spaces[i].bounds);
    for (int row=1;row<ys.count;++row) {
        double y=ys[row-1],h=ys[row]-y;
        if (h<epsilon) continue;
        double start=0;
        bool open=false;
        for (int column=1;column<xs.count;++column) {
            Point middle={(xs[column-1]+xs[column])*.5,y+h*.5};
            bool gap=xs[column]-xs[column-1]>epsilon && !onPlot(p,middle,false);
            for (int i=0;i<plan.spaces.count && !gap;++i)
                gap=plan.spaces[i].kind==Cutout && contains(plan.spaces[i].bounds,middle);
            if (!gap && !open) start=xs[column-1];
            if (gap && open) block(start,y,-.55,xs[column-1]-start,h,.55,top);
            open=!gap;
        }
        if (open) block(start,y,-.55,p.width-start,h,.55,top);
    }
}

static void plotBase(const Plan &plan, bool ground,bool context=false,bool cutaway=false) {
    const Plot &p=plan.plot;
    if (flat(p)) {flatSlab(plan);return;}
    Point points[6];
    int count=outline(p,false,points);
    modelOrigin({},0,0);
    solid(points,count,-.94,.8,0xb5bf9d,0xc2b192);
    if (scene.perspective || scene.recording || (context && !plan.spaces.count)) surfaceFinish(GrassSurface);
    solid(points,count,-.14,.14,0xb2cb95,0x8fa77e);
    surfaceFinish(PlainSurface);
    if (!ground) return;
    yardModel(plan,cutaway);
    if (!plan.spaces.count && (scene.perspective || scene.following)) {
        plotMarkers(p,false);
        if (hasSetbacks(p)) plotMarkers(p,true);
    }
    Opening entry={};
    int entrance=frontEntry(plan,entry);
    if (entrance) {
        Rect path=entryPath(p,entry);
        double length=entry.vertical ? path.w : path.h;
        int stones=(int)limit(length/1.35,1,22);
        double step=length/stones;
        for (int i=0;i<stones;++i) {
            if (entry.vertical) block(path.x+step*i,path.y,0,step*.92,path.h,.06,0xf1eddf,.07);
            else block(path.x,path.y+step*i,0,path.w,step*.92,.06,0xf1eddf,.07);
        }
        const Space &garden=plan.spaces[findSpace(plan,entrance)];
        Rect walk[2];
        if (garden.kind==Garden && gardenWalk(plan,garden,entry,walk)) {
            surfaceFinish(StoneSurface);
            for (int j=0;j<2;++j) {
                Rect r=walk[j];
                double length=j ? r.h : r.w;
                int count=(int)limit(round(length/1.46),1,64);
                double step=length/count;
                for (int k=0;k<count;++k) {
                    if (j) block(r.x,r.y+step*k,.18,r.w,step-.05,.055,0xe9dfca,.034);
                    else block(r.x+step*k,r.y,.18,step-.05,r.h,.055,0xe9dfca,.034);
                }
            }
            surfaceFinish(PlainSurface);
        }
    }
    for (int i=0;i<plan.spaces.count;++i) {
        Side road;
        Rect path=driveway(plan,plan.spaces[i],&road);
        if (path.h<=epsilon || path.w<=epsilon) continue;
        surface(path.x,path.y,.014,path.w,path.h,0xd4d4c8);
        double span=road%2 ? path.h : path.w;
        double step=fmax(2,span/36);
        for (double x=step*.5;x<span;x+=step) {
            if (road%2) surface(path.x,path.y+x,.018,path.w,.04,0xb8bdad);
            else surface(path.x+x,path.y,.018,.04,path.h,0xb8bdad);
        }
    }
    if (plan.spaces.count && !p.surroundings[BackSide].surface && !p.surroundings[BackSide].tankPosition && p.shape==Rectangle && p.back>=3 && p.sides[BackSide]!=Road) {
        double radius=fmin(2.9,p.back*.42);
        modelTree(radius+1,radius+.35,radius,1);
        if (p.width>=15) modelTree(p.width-radius-.8,radius+.43,radius*.82,0);
    }
    for (int side=0;side<4 && !scene.overhead;++side) {
        if (p.sides[side]==OpenLand && !(context && adjacentDepth(p,side))) continue;
        SiteEdge boundary=siteEdge(p,side);
        useSiteEdge(boundary,0);
        double length=boundary.length;
        if (p.sides[side]==OpenLand) {
            double depth=adjacentDepth(p,side);
            block(0,-depth,-.94,length,depth,.83,0xb6caba);
            surface(0,-.1,-.097,length,.1,0x69877c);
            continue;
        }
        if (nearbyHouse(p,side)) nearbyBuilding(p,side,length);
        if (p.sides[side]==Trees) boundaryTrees(length);
        if (p.sides[side]==Road) {
            double d=p.surroundings[side].roadWidth;
            int before=(side+3)%4,after=(side+1)%4;
            double first=p.sides[before]==Road ? p.surroundings[before].roadWidth : 0;
            double last=p.sides[after]==Road ? p.surroundings[after].roadWidth : 0;
            bool street=scene.perspective || (scene.following && plan.spaces.count);
            bool startCap=layoutBoundary(p,before),endCap=layoutBoundary(p,after);
            RoadApproach approach=roadApproach(p,side);
            bool extended=approach.side>=0;
            double start=startCap || extended ? 0 : street ? -420 : first ? -first : -.6;
            double end=length+(endCap || extended ? 0 : street ? 420 : last ? last : .6);
            if (extended) {
                approachSurface(approach,length,d,approach.side==after,street,context ? adjacentDepth(p,approach.side) : 0);
                if (approach.side==after) end-=approach.offset;
                else start+=approach.offset;
            }
            surfaceFinish(RoadSurface);
            block(start,-d,-.72,end-start,d,.63,0x656b70);
            surfaceFinish(PlainSurface);
            double interval=8;
            for (double x=street && !startCap && !extended ? -127 : 1;x<fmin(endCap || extended ? length-.3 : end-.3,length+128);x+=interval) {
                if ((x<0 && first && x>-first-5) || (x+4>length && last && x<length+last)) continue;
                surface(x,-d*.5,-.081,fmin(interval*.5,(extended ? length : end)-x),.25,0xf0f1e5);
            }
            double nearLeft=extended || (street && !first) ? start : 0,nearRight=extended || (street && !last) ? end : length;
            block(nearLeft,-.42,-.1,nearRight-nearLeft,.42,.12,0xc0bfae);
            if (startCap) block(start,-d,-.1,.42,d-.42,.12,0xc0bfae);
            if (endCap) block(end-.42,-d,-.1,.42,d-.42,.12,0xc0bfae);
            if (street) {
                double left=fmax(-120,nearLeft),right=fmin(length+120,nearRight);
                surface(left,-.77,-.085,right-left,.35,0x52585b);
                for (double x=left+.71;x<right;x+=3) surface(x,-.42,.024,.026,.42,0x77776e);
            }
            if (!street) block(start,-d,-.1,end-start,.24,.12,0xcad1c9);
            else {
                double a=p.sides[(side+3)%4]==Road ? 0 : start;
                double b=p.sides[(side+1)%4]==Road ? length : end;
                double width=p.surroundings[side].oppositeHouse ? fmin(p.surroundings[side].houseGap,3.2) : 3.2;
                block(a,-d-width,-.81,b-a,width,.86,0xdcd8ca);
                if (width>.36) block(a,-d-.36,.05,b-a,.36,.036,0xbab9b1);
                for (double x=fmax(-120,a);width>.37 && x<fmin(b-.06,length+120);x+=3) surface(x,-d-width,.068,.033,width-.37,0xaaa89d);
            }
        }
    }
}

static void floorSurface(const Space &s, double z, bool upper) {
    if (s.kind==Cutout) return;
    Rect r=s.bounds;
    modelOrigin(r,0,z);
    if (!upper) shadow(0,0,0,r.w,r.h,.25);
    Color floor=floorMaterial(s);
    block(0,0,upper ? -.55 : .025,r.w,r.h,upper ? .55 : .165,0xe8e4d5);
    double top=upper ? 0 : .19;
    bool tile=tiledFloor(s.kind,s.decor.floor);
    bool lawn=s.kind==Garden && s.decor.floor==StandardFloor;
    surfaceFinish(lawn ? GrassSurface : s.decor.floor==Terrazzo ? ChipSurface : s.decor.floor==Marble ? MarbleSurface : tile ? StoneSurface : OakSurface);
    surface(0,0,top+.015,r.w,r.h,floor);
    if (lawn) {
        for (double y=0;y<r.h;y+=3.8) surface(0,y,top+.018,r.w,fmin(1.9,r.h-y),0xa5c786);
        surfaceFinish(PlainSurface);
        return;
    }
    surfaceFinish(PlainSurface);
    double step=tile ? (s.kind==Parking ? 3.25 : mm(600)) : .75;
    if (scene.casting || step*scene.scale<3) return;
    for (double x=step;x<r.w;x+=step) surface(x,0,top+.021,.028,r.h,tone(floor,.87));
    if (tile) {
        for (double y=step;y<r.h;y+=step) surface(0,y,top+.021,r.w,.028,tone(floor,.87));
    } else {
        for (int i=0;i*step<r.w;++i) {
            double width=fmin(step,r.w-i*step);
            if (i%3==1) {
                surfaceFinish(OakSurface);
                surface(i*step,0,top+.019,width,r.h,tone(floor,.964));
                surfaceFinish(PlainSurface);
            }
            for (double y=1+i%3*2.6;y<r.h;y+=8.3) surface(i*step,y,top+.023,width,.024,tone(floor,.88));
        }
    }
}

static void wallPicture(Span space,WallArt art) {
    if (space.end<=space.start) return;
    double center=(space.start+space.end)*.5,z=mm(1660);
    if (art==WallMirror) {
        double w=fmin(space.end-space.start,mm(840));
        mirrorPanel(center,.227,z-w*.5,w,w,RoundMirror,0xb08958);
        surfaceFinish(MirrorSurface);
        mirrorPanel(center,.232,z-w*.5+.076,w-.152,w-.152,RoundMirror,0x9bb7c1);
        surfaceFinish(PlainSurface);
        return;
    }
    int count=art==SunPrints ? 2 : 1;
    double width=fmin(space.end-space.start,mm(art==LeafPrint ? 630 : 1330));
    double w=(width-.12*(count-1))/count,h=fmin(mm(800),w*(art==LandscapePrint ? .61 : 1.38));
    for (int i=0;i<count;++i) {
        double x=center-width*.5+i*(w+.12),bottom=z-h*.5;
        block(x,.148,bottom,w,.077,h,0x684835);
        block(x+.048,.225,bottom+.048,w-.096,.008,h-.096,0xfff7e5);
        double a=x+w*.103,b=bottom+h*.115,u=w*.794,v=h*.77;
        auto oval=[&](double px,double pz,double rx,double rz,double angle,double y,Color ink) {
            double c=cos(angle),s=sin(angle);
            double cx=a+px*u,cz=b+pz*v;
            Vertex origin=projected(cx,y,cz);
            Vertex previous=projected(cx+c*rx,y,cz+s*rx);
            for (int j=1;j<=24;++j) {
                double dx=cos(j*pi/12)*rx,dz=sin(j*pi/12)*rz;
                Vertex next=projected(cx+c*dx-s*dz,y,cz+s*dx+c*dz);
                triangle(origin,previous,next,shade(ink,illumination(0,1,0)));
                previous=next;
            }
        };
        if (art==LandscapePrint) {
            block(a,.233,b,u,.002,v,0xf2d7a8);
            oval(.72,.69,v*.151,v*.151,0,.239,0xd76a49);
            constexpr Color tones[]={0xcd8a62,0x95604d,0x567876,0x2c4d52};
            for (int layer=0;layer<4;++layer) {
                double y=.242+.004*layer;
                auto hill=[&](double f) {
                    return projected(a+u*f,y,b+v*(.59-layer*.137+.069*sin(7*f+layer*2)+.028*cos(19*f-layer)));
                };
                Vertex prior=hill(0);
                for (int j=1;j<=22;++j) {
                    Vertex next=hill(j/22.);
                    face(projected(a+u*(j-1)/22,y,b),prior,next,projected(a+u*j/22,y,b),
                         shade(tones[layer],illumination(0,1,0)));
                    prior=next;
                }
            }
        } else if (art==SunPrints) {
            block(a,.233,b,u,.003,v,i ? 0xe6b68d : 0x334e51);
            Color ink=i ? 0x354f55 : 0xf3d198;
            oval(.5,.68,u*.291,u*.291,0,.24,ink);
            for (int j=0;j<6;++j) {
                double length=u*(.35+.086*j);
                block(a+(u-length)*.5,.241,b+v*(.067+j*.061),length,.004,.026,ink);
            }
        } else {
            oval(.36,.77,u*.284,u*.284,0,.236,0xe7ae7b);
            rod(a+u*.47,.246,b,a+u*.55,.246,b+.847*v,.015,0x3f5e52);
            for (int j=0;j<7;++j) {
                double sign=j%2 ? -1 : 1;
                oval(.485+j*.009+sign*.163,.198+j*.103,u*.238,u*.084,sign*.82,.25+.002*j,
                     j%2 ? 0x365748 : 0x738568);
            }
        }
    }
}

static double cutHeight(bool distant,bool interior,Rect bounds,double z) {
    if (!scene.following) return interior ? 1.9 : distant ? 4.8 : 1.05;
    if (!distant) return .42;
    if (interior) return 1.42;
    return inFrontOfWalker(bounds,z+8.15) ? .6 : 8.15;
}

static WallFittings walls(const Plan &plan, const Space &s, double z, const Opening *entry) {
    if (guarded(s)) {terraceRail(plan,s,z);return {};}
    if (!enclosed(s)) return {};
    Rect r=s.bounds;
    RoomWall sides[4];
    roomWalls(plan,s,entry,sides,true);
    WallFittings mounts;
    if (s.kind==Bath) {
        for (int i=0;i<4;++i) {
            if (sides[i].shower) {mounts.wetSide=i;mounts.shower=sides[i].shower;break;}
        }
        if (s.decor.layout==BathTub) {
            mounts.wetSide=roomTurn(s);
            for (int i=0;i<s.decor.count;++i)
                if (s.decor.pieces[i].article==BathBody) mounts.wetSide=(mounts.wetSide+s.decor.pieces[i].turn)%4;
        }
    }
    bool trim=scene.casting || (scene.perspective && scene.sun.size && scene.sun.level>=0);
    Rect limits=trim ? projectionBounds(plan.plot,r,1.33) : Rect{};
    for (int side=0;side<4;++side) {
        modelOrigin(r,side,z);
        double length=side%2 ? r.h : r.w;
        bool distant=scene.cosine*scene.u-scene.sine*scene.v>0;
        const RoomWall &sideWall=sides[side];
        if (trim && sideWall.exposed.count) exteriorOpeningTrim(sideWall,wallClearance(r,limits,side));
        bool interior=sideWall.adjacentRoom>=0;
        Rect cut=scene.following ? turnBounds(r,{0,0,length,sideWall.depth},side) : Rect{};
        double height=cutHeight(distant,interior,cut,z);
        if (!scene.following && app.room.id==s.id && !scene.perspective) {
            double direction=scene.cosine*scene.u-scene.sine*scene.v;
            height=direction>.6 || (hasFittings(s.kind) && direction>.03) ? 7.98 : direction>.01 ? 3.85 : .54;
        }
        WallFinish finish=s.decor.finishes[side];
        if (!scene.casting) wallTops.append()={s.id,side,z,z+height};
        openingPlanes(s,side,sideWall,entry,scene.perspective ? 9.45 : height,false);
        const WindowOpening &window=sideWall.window;
        if (window.width && !scene.casting) {
            float light=window.cover==RollerShade ? .14f : window.cover==SlattedBlind ? .54f :
                        window.cover==Drapes ? .78f : 1.f;
            if (window.frosted) light*=.58f;
            if (nearbyHouse(plan.plot,side)) {
                const Boundary &b=plan.plot.surroundings[side];
                double height=b.houseHeight-s.floor*storeyHeight-(window.sill+window.head)*.5-.205;
                if (height>0) {
                    SiteEdge edge=siteEdge(plan.plot,side);
                    double along=window.start+window.width*.5;
                    Point center={scene.x+scene.u*along,scene.y+scene.v*along};
                    Point local=edge.local(center);
                    Rect building=houseFootprint(plan.plot,side,edge.length);
                    double distance=local.y-bottom(building);
                    double angle=atan2(right(building)-local.x,distance)-atan2(building.x-local.x,distance);
                    light*=1-.82*angle/pi*height/hypot(distance,height);
                }
            }
            RoomLight &zone=scene.zones[scene.space-1];
            zone.windows[zone.openingCount++]={(float)(window.start+window.width*.5),
                (float)(window.width*.5),(float)((window.sill+window.head)*.5),
                (float)((window.head-window.sill)*.5),light,side};
        }
        auto face=[&](double depth) {
            modelOrigin(turnBounds(r,{0,depth-.145,0,0},side),side,z);
        };
        double x=0;
        for (int i=0;i<=sideWall.doors.count;++i) {
            bool hasDoor=i<sideWall.doors.count;
            double end=hasDoor ? sideWall.doors[i].start : length;
            wallSections(sideWall,x,end,[&](double x,double end,double depth) {
                face(depth);
                bool hasWindow=window.width && window.start>=x && window.start+window.width<=end;
                WallView view=scene.perspective || scene.casting ? FullWall : interior ? CutPartition : CutOutsideWall;
                interiorWall(x,end-x,height,hasWindow ? &window : nullptr,s,view,finish,depth);
                if (s.kind==Bath && (scene.perspective || distant) && end-x>.06) {
                    double top=side==mounts.wetSide ? 7.6 : 4.22;
                    if (!scene.perspective) top=fmin(top,height);
                    if (hasWindow && top>window.sill-.09) {
                        double b=window.start+window.width;
                        wallTiles(x,.147,.39,window.start-x,top-.39,s.decor);
                        wallTiles(window.start,.147,.39,window.width,window.sill-.48,s.decor);
                        wallTiles(b,.147,.39,end-b,top-.39,s.decor);
                    } else wallTiles(x,.147,.39,end-x,top-.39,s.decor);
                }
            });
            if (hasDoor) {
                const DoorSpan &gap=sideWall.doors[i];
                x=fmax(x,gap.end);
                bool full=scene.perspective || scene.casting;
                double top=full ? 9.45 : height;
                double depth=sideWall.depth;
                if (gap.other && sideWall.partitionDepth && enclosed(plan.spaces[findSpace(plan,gap.other)]))
                    depth=sideWall.partitionDepth;
                face(depth);
                doorFrame(end,x-end,wallColor(s,finish),gap.type,top,depth);
                if (!gap.other) {
                    bool open=app.walk.active && !flat(plan.plot);
                    if (!open) entranceLeaf(end,x-end,top,plan.entrance.style,true,full);
                    if (!scene.casting && (open || plan.entrance.style==GlazedEntrance)) {
                        RoomLight &zone=scene.zones[scene.space-1];
                        zone.windows[zone.openingCount++]={(float)((x+end)*.5),(float)((x-end)*.5-(open ? .055 : .4)),
                            open ? 3.675f : 3.815f,open ? 3.675f : 3.068f,open ? 1.f : .81f,side};
                    }
                }
            }
        }
        if (s.decor.art[side]!=BareWall && (scene.perspective || height>6.9)) {
            face(sideWall.depth);
            wallPicture(artSpace(plan,s,side,sideWall),s.decor.art[side]);
        }
    }
    if (s.kind==Kitchen) {
        const WindowOpening &window=sides[roomTurn(s)].window;
        mounts.kitchenWindow={window.start,window.start+window.width};
    }
    return mounts;
}

static bool stairModel(const Plan &plan,const Space &s,double z) {
    modelOrigin(s.bounds,roomTurn(s),z);
    bool up=linkedFlight(plan,s,1)>=0;
    bool down=linkedFlight(plan,s,-1)>=0;
    StairRun run=stairRun(plan,s);
    if (down) {
        if (!scene.perspective) {
            scene.shaft=true;
            double w=run.width,d=run.depth;
            if (scene.recording) {
                Rect opening=turnBounds(s.bounds,{0,0,w,d},roomTurn(s));
                recorded.shafts.append()={(float)opening.x,(float)opening.y,(float)opening.w,(float)opening.h};
            }
            apertures.append()={{projected(0,0,0),projected(w,0,0),projected(w,d,0),projected(0,d,0)}};
            block(0,0,-storeyHeight-.12,w,d,.12,0xafa08d);
            for (int i=0;i<2;++i) {
                block(i ? w-.08 : 0,0,-storeyHeight,.08,d,storeyHeight,0xbdb3a8);
                block(0,i ? d-.08 : 0,-storeyHeight,w,.08,storeyHeight,0xc7bcac);
            }
        }
        drawStairFlight(run,false);
        scene.shaft=false;
        if (scene.overhead) {
            Rect c=run.clear;
            Color floor=floorMaterial(s);
            surface(0,0,0,c.x,run.depth,floor);surface(right(c),0,0,run.width-right(c),run.depth,floor);
            surface(c.x,0,0,c.w,c.y,floor);surface(c.x,bottom(c),0,c.w,run.depth-bottom(c),floor);
        }
        drawStairLanding(run,!up);
    }
    if (up || !down) drawStairFlight(run,true);
    return up || !down;
}

static bool wallColumn(const Plan &plan,Rect post,int level,double z) {
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        Rect b=room.bounds;
        if (room.floor!=level || !enclosed(room) || !overlaps(b,post)) continue;
        double height=storeyHeight;
        int face=-1;
        bool partition=false;
        for (int side=0;side<4;++side) {
            Point p=localPoint(b,{midX(post),midY(post)},side);
            bool shared=fabs(p.y)<epsilon;
            if (!shared && fabs(p.y-(side%2 ? post.w : post.h)*.5)>epsilon) continue;
            double direction=side==BackSide ? scene.cosine : side==RightSide ? -scene.sine :
                             side==FrontSide ? -scene.cosine : scene.sine;
            double h=cutHeight(direction>0,shared,post,z);
            if (h<height) {height=h;face=side;partition=shared;}
        }
        if (face<0) continue;
        for (int j=scene.zones.count-1;j>=0;--j) {
            if (scene.zones[j].id==room.id) {scene.space=j+1;break;}
        }
        Rect r=inset(post,.001);
        double w=face%2 ? r.h : r.w,d=face%2 ? r.w : r.h;
        modelOrigin(turnBounds(r,{0,d-.145,0,0},face),face,z-.001);
        WallView view=scene.perspective ? FullWall : partition ? CutPartition : CutOutsideWall;
        interiorWall(0,w,height,nullptr,room,view,room.decor.finishes[face],d);
        scene.space=0;
        return true;
    }
    return false;
}

static void drawColumns(const Plan &plan,int level,double z,bool cutaway) {
    if (level+1>=plan.floors) return;
    ColumnLayout layout;
    supportColumns(plan,layout);
    for (int i=0;i<layout.columns.count;++i) {
        const SupportColumn &column=layout.columns[i];
        if (level>=column.top) continue;
        Rect r=column.bounds;
        if (level>=0 && !scene.casting && wallColumn(plan,r,level,z)) continue;
        if (level<0) r=inset(r,.001);
        modelOrigin(r,0,z);
        double h=level<0 ? column.top*storeyHeight : storeyHeight;
        if (cutaway) h=scene.following && inFrontOfWalker(r,z+3.4) ? .62 : 3.4;
        surfaceFinish(PlasterSurface);
        block(0,0,0,r.w,r.h,h,wallColors[plan.appearance.finish]);
        surfaceFinish(PlainSurface);
        block(-.002,-.002,0,r.w+.004,r.h+.004,fmin(h,.54),0x596865);
        if (cutaway) block(0,0,h,r.w,r.h,.02,0x596865);
    }
    if (level>=0) return;
    surfaceFinish(PlasterSurface);
    for (int i=0;i<layout.beams.count;++i) {
        Rect r=layout.beams[i];
        modelOrigin(r,0,0);
        block(0,0,storeyHeight-mm(400),r.w,r.h,mm(400),wallColors[plan.appearance.finish]);
    }
    surfaceFinish(PlainSurface);
}

static Rect pictureLand;

static bool outsidePicture(const Space &room) {
    return scene.overhead && !scene.recording && !overlaps(inset(room.bounds,-1),pictureLand);
}

static void drawLevel(const Plan &plan, int level, double z, int focus=0) {
    bool upper=level>0;
    int first=scene.zones.count;
    double floorHeight=z+(upper ? .015 : .205);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level || (focus && s.id!=focus) || outsidePicture(s)) continue;
        scene.space=roomLight(s,floorHeight);
        if (s.kind!=Stairs || linkedFlight(plan,s,-1)<0) floorSurface(s,z,upper);
    }
    Opening door={};
    int entry=upper ? 0 : frontEntry(plan,door);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level || (focus && s.id!=focus) || outsidePicture(s)) continue;
        scene.space=++first;
        WallFittings mounts=walls(plan,s,floorHeight,s.id==entry ? &door : nullptr);
        if (s.kind==Stairs) {stairModel(plan,s,floorHeight);continue;}
        if (enclosed(s)) {
            modelOrigin(s.bounds,roomTurn(s),floorHeight);
            roomDetails(s,false,true);
        }
        if (!focus && !app.furniture) continue;
        scene.editing=focus!=0 && !app.exporting;
        if (scene.editing) scene.editingZone=scene.space;
        scene.furnishing=true;
        furnishModel(plan,s,floorHeight,mounts);
        scene.furnishing=scene.editing=false;
    }
    scene.space=0;
    if (!focus) drawColumns(plan,level,floorHeight,true);
}

static int roofPolygon(Point *points,Rect area,double width,double depth,RoofForm form) {
    double end=form==SingleSlope ? bottom(area) : fmin(bottom(area),depth*.5);
    if (end<=area.y+epsilon) return 0;
    points[0]={area.x,area.y};points[1]={right(area),area.y};
    points[2]={right(area),end};points[3]={area.x,end};
    if (form!=HipRoof) return 4;
    Point first[8];
    int count=4;
    for (int edge=0;edge<2 && count;++edge) {
        Point *from=edge ? first : points,*out=edge ? points : first;
        auto margin=[&](Point p) {return (edge ? width-p.x : p.x)-p.y;};
        Point a=from[count-1];
        double previous=margin(a);
        int n=0;
        for (int i=0;i<count;++i) {
            Point b=from[i];
            double current=margin(b);
            if ((previous<0)!=(current<0)) {
                double t=previous/(previous-current);
                out[n++]={a.x+t*(b.x-a.x),a.y+t*(b.y-a.y)};
            }
            if (current>=0) out[n++]=b;
            previous=current;a=b;
        }
        count=n;
    }
    return count;
}

static constexpr double roofOverhang=.62;

static void roofSection(Rect room,Rect eaves,double width,double depth,double slope,Appearance style,bool turn) {
    Color roof=roofColor(style),wall=wallColors[style.finish];
    auto rise=[&](Point p) {return .09+(p.y+roofOverhang)*slope;};
    for (int fascia=0;fascia<2;++fascia) {
        Point points[8];
        int n=roofPolygon(points,fascia ? eaves : room,width,depth,style.roof);
        if (n<3) continue;
        Vertex top[8];
        for (int i=0;i<n;++i) {
            Point a=points[i],b=points[(i+1)%n];
            double dx=b.x-a.x,dy=b.y-a.y;
            double h=rise(a),k=rise(b);
            top[i]=projected(a.x,a.y,h+.2);
            double length=hypot(dx,dy);
            if (length<epsilon) continue;
            bool hip=fabs(dx)>epsilon && fabs(dy)>epsilon;
            bool ridge=style.roof!=SingleSlope && fabs(dy)<epsilon && fabs(a.y-depth*.5)<epsilon;
            if (hip || ridge) {
                if (!fascia) continue;
                constexpr double radius=.091;
                if (hip) {
                    if (fabs(dx)<=2*radius) continue;
                    double t=radius/fabs(dx);
                    a={a.x+dx*t,a.y+dy*t};
                    b={b.x-dx*t,b.y-dy*t};
                }
                rod(a.x,a.y,rise(a)+.225,b.x,b.y,rise(b)+.225,radius,tone(roof,1.08));
                continue;
            }
            Color paint=shade(fascia ? roof : wall,illumination(dy/length,-dx/length,0));
            face(projected(a.x,a.y,fascia ? h : 0),projected(b.x,b.y,fascia ? k : 0),
                 projected(b.x,b.y,k+(fascia ? .2 : 0)),projected(a.x,a.y,h+(fascia ? .2 : 0)),paint);
        }
        if (!fascia) continue;
        double normal=1/hypot(1,slope);
        Color panel=shade(roof,illumination(0,-slope*normal,normal));
        bool tiles=style.cover==TileRoof || (style.cover==MatchingRoof && (style.finish==Clay || style.finish==Sandstone));
        surfaceFinish(tiles ? (turn ? TileRoofAlongY : TileRoofAlongX) : (turn ? ZincRoofAlongY : ZincRoofAlongX));
        for (int i=1;i<n-1;++i) triangle(top[0],top[i],top[i+1],panel);
        surfaceFinish(PlainSurface);
    }
}

static void drawRoof(Rect frame,Rect room,int level,Appearance style,double height,const Plot &plot) {
    int count=style.roof==SingleSlope ? 1 : style.roof==GableRoof ? 2 : 4;
    int start=style.roof==SingleSlope ? (plot.mainRoad+2)%4 : frame.w<frame.h ? 1 : 0;
    Rect eaves=projectionBounds(plot,room,roofOverhang);
    for (int i=0;i<count;++i) {
        int turn=(start+i*(count==2 ? 2 : 1))%4;
        double w=turn%2 ? frame.h : frame.w,d=turn%2 ? frame.w : frame.h;
        double span=style.roof==SingleSlope ? d : fmin(w,d)*.5;
        auto local=[&](Rect r) {
            Point p=localPoint(frame,{midX(r),midY(r)},turn);
            double width=turn%2 ? r.h : r.w,depth=turn%2 ? r.w : r.h;
            return Rect{p.x-width*.5,p.y-depth*.5,width,depth};
        };
        modelOrigin(frame,turn,storeyHeight*(level+1)+.2);
        roofSection(local(room),local(eaves),w,d,height/span,style,turn%2);
    }
}

static void roofExtent(const Plan &plan,int &highest,Rect &roof,double &roofHeight) {
    highest=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor<highest) continue;
        if (s.floor>highest) {highest=s.floor;roof={};}
        if (plan.appearance.roof==FlatRoof || !enclosed(s)) continue;
        Rect r=s.bounds;
        if (!roof.w) roof=r;
        else {
            double x=fmin(roof.x,r.x),y=fmin(roof.y,r.y);
            roof={x,y,fmax(right(roof),right(r))-x,fmax(bottom(roof),bottom(r))-y};
        }
    }
    roofHeight=fmin(6.2,fmin(roof.w,roof.h)*.19);
}

static void drawExterior(const Plan &plan, int highest, Rect roof, double roofHeight,int openLevel=-1) {
    Opening door={};
    int entry=frontEntry(plan,door);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (enclosed(s) || s.floor==openLevel) continue;
        scene.space=openLevel>=0 ? 0 : s.id;
        double z=storeyHeight*s.floor+(s.floor ? .19 : 0);
        double top=z+(s.floor ? .015 : .205);
        if (s.kind==Stairs) {
            modelOrigin(s.bounds,roomTurn(s),top);
            bool up=linkedFlight(plan,s,1)>=0,down=linkedFlight(plan,s,-1)>=0;
            if (down) drawStairLanding(stairRun(plan,s),!up);
            else floorSurface(s,z,s.floor>0);
            modelOrigin(s.bounds,roomTurn(s),top);
            if (up || !down) drawStairFlight(stairRun(plan,s),true);
        } else {
            floorSurface(s,z,s.floor>0);
            scene.furnishing=true;
            furnishModel(plan,s,top);
            scene.furnishing=false;
        }
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!enclosed(s) && (!guarded(s) || s.floor==openLevel)) continue;
        scene.space=openLevel>=0 ? 0 : s.id;
        if (s.floor==1 && !scene.sun.size) {
            Rect r=s.bounds;
            modelOrigin(r,0,0);
            surface(0,0,.21,r.w,r.h,0,.2);
            surface(0,0,.02,r.w,r.h,0,.2);
        }
        exteriorRoom(plan,s,highest,s.id==entry ? &door : nullptr,s.floor==openLevel);
        if (roofHeight && s.floor==highest && enclosed(s)) drawRoof(roof,s.bounds,s.floor,plan.appearance,roofHeight,plan.plot);
    }
    scene.space=0;
    drawColumns(plan,-1,.205,false);
}

static void interiorShadows(const Plan &plan,int level,bool furniture) {
    Opening door={};
    int entry=level ? 0 : frontEntry(plan,door);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level) continue;
        if (enclosed(s)) {
            modelOrigin(s.bounds,0,0);
            surface(0,0,9.45,s.bounds.w,s.bounds.h,0);
        }
        WallFittings mounts=walls(plan,s,0,s.id==entry ? &door : nullptr);
        if (s.kind==Stairs) {
            modelOrigin(s.bounds,roomTurn(s),0);
            if (linkedFlight(plan,s,1)>=0 || linkedFlight(plan,s,-1)<0) drawStairFlight(stairRun(plan,s),true);
        } else if (furniture) furnishModel(plan,s,0,mounts);
    }
    scene.space=0;
    drawColumns(plan,level,0,false);
}

static void siteShadows(const Plan &plan,int level,double lift=0) {
    const Plot &p=plan.plot;
    if (flat(p)) return;
    double base=storeyHeight*level+.205-lift;
    for (int side=0;side<4;++side) {
        bool house=nearbyHouse(p,side);
        if (!house && p.sides[side]!=Trees) continue;
        SiteEdge boundary=siteEdge(p,side);
        useSiteEdge(boundary,-base);
        if (house) nearbyBuilding(p,side,boundary.length);
        else if (level<1) boundaryTrees(boundary.length);
    }
    if (p.shape==Rectangle && p.back>=3 && p.sides[BackSide]!=Road && !level) {
        modelOrigin({},0,-base);
        double radius=fmin(2.9,p.back*.42);
        modelTree(radius+1,radius+.35,radius,1);
        if (p.width>=15) modelTree(p.width-radius-.8,radius+.43,radius*.82,0);
    }
    if (level+1>=plan.floors) return;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor<=level || s.kind==Garden || s.kind==Parking) continue;
        modelOrigin(s.bounds,0,storeyHeight*(s.floor-level)+lift);
        block(0,0,-.55,s.bounds.w,s.bounds.h,enclosed(s) ? storeyHeight+.55 : .55,0);
    }
}

static void sunBlockers(const Plan &plan,int level,double floor) {
    if (!scene.recording || scene.light==Night) return;
    scene.layer=CanopyLayer;
    siteShadows(plan,level,floor);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level || !enclosed(s)) continue;
        modelOrigin(s.bounds,0,floor);
        surface(0,0,9.45,s.bounds.w,s.bounds.h,0);
    }
    modelOrigin({},0,0);
    scene.layer=VisibleLayer;
}

static void castSunlight(const Plan &plan,int level,int highest=0,Rect roof={},double roofHeight=0) {
    SunPosition direction=sunPosition(plan.plot.sun,scene.light==Sunset);
    if (direction.elevation<=0) scene.light=Night;
    if (level<0 && scene.light==Night) return;
    Sunlight &sun=scene.sun;
    int width=scene.width,height=scene.height;
    int size=app.exporting ? 1536 : app.touch ? 768 : 1152;
    sun.size=size;
    bool furniture=level<0 || app.furniture || app.room.id;
    bool openEntrance=level==0 && app.walk.active && !flat(plan.plot);
    bool same=level==sun.level && furniture==sun.furniture && openEntrance==sun.openEntrance && samePlan(sun.source,plan);
    if (same && (scene.light==Night || (sun.depth.count==size*size && scene.light==sun.light))) return;
    if (sunImage) {cairo_surface_destroy(sunImage);sunImage=nullptr;}
    sun.level=level;
    sun.furniture=furniture;
    sun.openEntrance=openEntrance;
    if (!same) {
        if (plan.spaces.count<=512 && plan.links.count<=1024) sun.source=plan;
        else sun.source={};
    }
    sun.light=scene.light;
    double w=plan.plot.width,d=depth(plan.plot),h=storeyHeight*(highest+1)+roofHeight;
    double elevation=direction.elevation;
    sun.depth.resize(scene.light==Night ? 0 : size*size);
    for (int i=0;i<sun.depth.count;++i) sun.depth[i]=-1e8f;
    bool recording=scene.recording;
    scene.recording=false;
    scene.casting=true;
    scene.perspective=false;
    scene.width=scene.height=size;
    scene.centerX=sun.x=w*.5;scene.centerY=sun.y=d*.5;scene.centerZ=sun.z=h*.5;
    scene.offsetX=scene.offsetY=size*.5;
    scene.sine=sun.sine=direction.towards.x;scene.cosine=sun.cosine=direction.towards.y;
    scene.rise=sun.rise=sin(elevation);scene.run=sun.run=cos(elevation);
    double across=w*fabs(scene.cosine)+d*fabs(scene.sine);
    double along=w*fabs(scene.sine)+d*fabs(scene.cosine);
    scene.scale=sun.scale=size/(fmax(across,along*scene.rise+h*scene.run)+6);
    if (level<0) {
        plotBase(plan,true);
        drawExterior(plan,highest,roof,roofHeight);
    } else {
        if (scene.light!=Night) siteShadows(plan,level);
        if (!same) {
            prepareAmbient(sun.ambient,w,d);
            scene.fillAmbient=sun.ambient.scale>0;
        }
        interiorShadows(plan,level,furniture);
        if (scene.fillAmbient) {
            diffuseAmbient(sun.ambient);
            scene.fillAmbient=false;
        }
    }
    scene.casting=false;
    scene.recording=recording;
    scene.width=width;scene.height=height;
}

void drawSunOnPlan(const Plan &plan,int level) {
    if (app.exporting || !app.sitePanel || app.siteTab<SunTab || app.ruler.active || app.model) return;
    const Plot &plot=plan.plot;
    Rect bounds=screenRect({0,0,plot.width,depth(plot)});
    if (!overlaps(bounds,app.view.canvas)) return;
    scene.light=Daylight;
    scene.following=false;
    scene.space=0;
    castSunlight(plan,level);
    cairo_save(pen);
    if (level) {
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor!=level) continue;
            Rect r=screenRect(s.bounds);
            cairo_rectangle(pen,r.x,r.y,r.w,r.h);
        }
    } else {
        Point shape[6];
        int count=outline(plot,false,shape);
        for (int i=0;i<count;++i) {
            Point p=screen(shape[i]);
            if (i) cairo_line_to(pen,p.x,p.y);
            else cairo_move_to(pen,p.x,p.y);
        }
        cairo_close_path(pen);
    }
    cairo_clip(pen);
    if (scene.light==Night) fill(bounds,0x203757,0,.34);
    else {
        if (!sunImage) {
            double scale=(app.touch ? 320 : 560)/fmax(plot.width,depth(plot));
            int w=(int)ceil(plot.width*scale),h=(int)ceil(depth(plot)*scale);
            sunImage=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,w,h);
            if (cairo_surface_status(sunImage)!=CAIRO_STATUS_SUCCESS) {
                cairo_surface_destroy(sunImage);sunImage=nullptr;
                cairo_restore(pen);
                return;
            }
            unsigned *pixels=(unsigned *)cairo_image_surface_get_data(sunImage);
            int stride=cairo_image_surface_get_stride(sunImage)/4;
            float dx=plot.width/w,dy=depth(plot)/h;
            for (int y=0;y<h;++y) {
                unsigned *row=pixels+y*stride;
                for (int x=0;x<w;++x) {
                    float lit=floorSunlight(scene.sun,(x+.5f)*dx,(y+.5f)*dy);
                    unsigned alpha=44.5f+lit*116,red=8+lit*152,green=17+lit*91,blue=25;
                    row[x]=(alpha<<24)|(red<<16)|(green<<8)|blue;
                }
            }
            cairo_surface_mark_dirty(sunImage);
        }
        cairo_translate(pen,bounds.x,bounds.y);
        cairo_scale(pen,bounds.w/cairo_image_surface_get_width(sunImage),bounds.h/cairo_image_surface_get_height(sunImage));
        cairo_set_source_surface(pen,sunImage,0,0);
        cairo_pattern_set_filter(cairo_get_source(pen),CAIRO_FILTER_BILINEAR);
        cairo_paint(pen);
    }
    cairo_restore(pen);
}

double sunlitFloor(const Space &room) {
    if (scene.light==Night) return 0;
    if (!sunImage || room.floor!=scene.sun.level || room.kind==Stairs) return -1;
    Rect r=clearInside(walkPlan(),room);
    const Plot &plot=walkPlan().plot;
    int width=cairo_image_surface_get_width(sunImage),height=cairo_image_surface_get_height(sunImage);
    double sx=width/plot.width,sy=height/depth(plot);
    int startX=(int)limit(round(r.x*sx),0,width),endX=(int)limit(round(right(r)*sx),0,width);
    int startY=(int)limit(round(r.y*sy),0,height),endY=(int)limit(round(bottom(r)*sy),0,height);
    if (endX-startX<3 || endY-startY<3) return -1;
    int stride=cairo_image_surface_get_stride(sunImage)/4;
    const unsigned *pixels=(const unsigned *)cairo_image_surface_get_data(sunImage);
    int sum=0;
    for (int y=startY;y<endY;++y) {
        const unsigned *row=pixels+y*stride;
        for (int x=startX;x<endX;++x) sum+=(row[x]>>24)-44;
    }
    return area(r)*sum/(116.*(endX-startX)*(endY-startY));
}

static int walkingPick(Point mouse,Position &place) {
    if (!recorded.width || !scene.width) return -1;
    double x=(mouse.x*scene.ratioX-scene.left+.5)*recorded.width/scene.width,y=(mouse.y*scene.ratioY-scene.top+.5)*recorded.height/scene.height;
    return livePick(recorded,x,y,place);
}

static const Sample *modelSample(Point mouse) {
    int x=(int)(mouse.x*scene.ratioX)-scene.left,y=(int)(mouse.y*scene.ratioY)-scene.top;
    if (!scene.samples || x<0 || x>=scene.width || y<0 || y>=scene.height) return nullptr;
    const Sample *sample=scene.samples+(y*scene.sampleCount+(scene.sampleCount-1)/2)*scene.width+x;
    return sample->depth<-1e7f || (unsigned)sample->face<(unsigned)scene.triangles.count ? sample : nullptr;
}

static void modelRay(double column,double row,Vertex &origin,Vertex &ray) {
    double x=(column-scene.offsetX)/scene.scale;
    double y=(row-scene.offsetY)/scene.scale;
    double c=scene.cosine,s=scene.sine;
    origin={scene.centerX,scene.centerY,scene.centerZ};
    if (scene.perspective) {
        double forward=scene.run+y*scene.rise;
        ray={c*x+s*forward,s*x-c*forward,scene.rise-y*scene.run};
    } else {
        ray={s*scene.run,c*scene.run,scene.rise};
        origin.x+=x*c+y*s*scene.rise;
        origin.y+=-x*s+y*c*scene.rise;
        origin.z-=y*scene.run;
    }
}

int modelSurface(Point mouse,Point &location,double &z) {
    const Sample *pixel=modelSample(mouse);
    if (!pixel || pixel->depth<-1e7f || scene.scale<=0) return 0;
    int space=scene.triangles[pixel->face].space;
    if (space<=0) return 0;
    int sample=(scene.sampleCount-1)/2;
    double x=floor(mouse.x*scene.ratioX)-scene.left+sampleColumn(scene.sampleCount,sample);
    double y=floor(mouse.y*scene.ratioY)-scene.top+(sample+.5)/scene.sampleCount;
    Vertex origin,ray;
    modelRay(x,y,origin,ray);
    double distance=scene.perspective ? 1./pixel->depth : pixel->depth;
    z=origin.z+distance*ray.z;
    if (space<=scene.zones.count) space=scene.zones[space-1].id;
    else if (fabs(scene.triangles[pixel->face].normal.z)>.01) return 0;
    location={origin.x+distance*ray.x,origin.y+distance*ray.y};
    return space;
}

int wallSurface(Point mouse,Point &location) {
    double z;
    int id=modelSurface(mouse,location,z);
    for (int i=0;i<scene.zones.count;++i)
        if (scene.zones[i].id==id) return z-scene.zones[i].base<.15 || z-scene.zones[i].base>9.46 ? 0 : id;
    return id;
}

OpeningPick modelOpening(Point mouse) {
    const Sample *pixel=modelSample(mouse);
    if (!pixel || !openingPlanesInView.count || scene.scale<=0) return {};
    Vertex origin,ray;
    modelRay(mouse.x*scene.ratioX-scene.left,mouse.y*scene.ratioY-scene.top,origin,ray);
    OpeningPick result={};
    double best=-1e20;
    for (int i=0;i<openingPlanesInView.count;++i) {
        const OpeningPlane &p=openingPlanesInView[i];
        bool vertical=p.pick.side%2;
        double along=vertical ? ray.x : ray.y;
        double cross=p.coordinate-(vertical ? origin.x : origin.y);
        double distance;
        if (p.cut) {
            double dz=p.top-origin.z;
            double square=along*along+ray.z*ray.z;
            double gap=cross*ray.z-dz*along;
            double radius=limit((app.touch ? 10 : 5)*scene.ratioY/scene.scale,.36,.93);
            if (square<epsilon || gap*gap>radius*radius*square) continue;
            distance=(cross*along+dz*ray.z)/square;
        } else {
            if (fabs(along)<epsilon) continue;
            distance=cross/along;
            double height=origin.z+ray.z*distance;
            if (height<p.bottom || height>p.top) continue;
        }
        if (scene.perspective && distance<.085) continue;
        double depth=scene.perspective ? 1/distance : distance;
        if (depth<=best) continue;
        double at=vertical ? origin.y+ray.y*distance : origin.x+ray.x*distance;
        if (at<p.start || at>p.end) continue;
        if (pixel->depth>depth) {
            double inFront=scene.perspective ? distance-1/pixel->depth : pixel->depth-depth;
            if (inFront>.37) continue;
        }
        best=depth;
        result=p.pick;
    }
    return result;
}

bool selectedOpening(OpeningPick pick) {
    if (pick.other) return app.wall.first && ((pick.room==app.wall.first && pick.other==app.wall.second) ||
                                             (pick.room==app.wall.second && pick.other==app.wall.first));
    return pick.room && !app.room.wallRoom && pick.room==app.room.id && pick.side==app.room.windowSide && pick.entrance==app.room.entrance;
}

bool modelPoint(Point at,double z,Point &point) {
    Vertex p=projectRelative(at.x-scene.centerX,at.y-scene.centerY,z-scene.centerZ);
    if (scene.perspective) {
        if (p.z<.085) return false;
        p.x=scene.offsetX+scene.scale*p.x/p.z;
        p.y=scene.offsetY+scene.scale*p.y/p.z;
    }
    point={(scene.left+p.x)/scene.ratioX,(scene.top+p.y)/scene.ratioY};
    return true;
}

static bool projectOpening(const OpeningPlane &plane,double at,double z,Point &point) {
    return modelPoint(plane.pick.side%2 ? Point{plane.coordinate,at} : Point{at,plane.coordinate},z,point);
}

const OpeningPlane *visibleOpening(OpeningPick pick) {
    for (int i=0;i<openingPlanesInView.count;++i) {
        const OpeningPick &other=openingPlanesInView[i].pick;
        if (other.room==pick.room && other.side==pick.side && other.entrance==pick.entrance && other.other==pick.other)
            return &openingPlanesInView[i];
    }
    return nullptr;
}

bool openingCorners(const OpeningPlane &plane,double inset,Point (&corners)[4]) {
    for (int i=0;i<4;++i)
        if (!projectOpening(plane,i%2 ? plane.end-inset : plane.start+inset,i/2 ? plane.bottom+inset : plane.top-inset,corners[i])) return false;
    return true;
}

double modelScale() {return scene.perspective ? 12 : scene.scale/scene.ratioX;}

void wallHeight(const Space &room,int side,double &base,double &top) {
    for (int i=0;i<wallTops.count;++i)
        if (wallTops[i].room==room.id && wallTops[i].side==side) {base=wallTops[i].base;top=wallTops[i].top;return;}
    base=exteriorView(app.modelView) ? storeyHeight*room.floor+.205 : room.floor ? .015 : .205;
    top=base+(enclosed(room) ? storeyHeight-.2 : guarded(room) ? 3.3 : .08);
}

void markDoorPosition(const Space &room,Opening door,int other) {
    if (app.room.outside || app.exporting || app.ruler.active || app.drag!=NoDrag) return;
    Point center,corners[4];
    if (app.room.flat) {
        center=screen(door.center);
        double w=door.width*.5*app.view.scale;
        double dx=door.vertical ? 5 : w,dy=door.vertical ? w : 5;
        for (int i=0;i<4;++i)
            corners[i]={center.x+(i==0 || i==3 ? -dx : dx),center.y+(i<2 ? -dy : dy)};
    } else {
        Side side=(Side)app.room.windowSide;
        double axis=door.vertical ? door.center.y : door.center.x;
        double depth=wallFaces(walkPlan(),room).depth[side];
        double plane=(door.vertical ? door.center.x : door.center.y)+(side==BackSide || side==LeftSide ? depth : -depth);
        double base=app.room.inside ? room.floor*storeyHeight+.205 : room.floor ? .015 : .205;
        OpeningPlane proposed={{room.id,side,false,other},plane,axis-door.width*.5,axis+door.width*.5,base,base+7.1,false};
        if (!projectOpening(proposed,axis,base+3.55,center)) return;
        Point point;
        if (wallSurface(center,point)!=room.id || fabs(localPoint(room.bounds,point,side).y)>depth+.06) return;
        for (int i=0;i<4;++i) {
            double at=i==0 || i==3 ? proposed.start : proposed.end;
            if (!projectOpening(proposed,at,i<2 ? proposed.top : base,corners[i])) return;
        }
    }
    double radius=app.touch ? 20 : 14;
    Rect button={center.x-radius,center.y-radius,2*radius,2*radius};
    Rect frame=app.view.canvas;
    if (!contains(inset(frame,radius),center) || center.y<frame.y+55+radius) return;
    for (int i=0;i<app.targetCount;++i) if (overlaps(button,app.targets[i].r)) return;
    cairo_save(pen);
    clip({frame.x,frame.y+55,frame.w,frame.h-55});
    poly(corners,4,pine,0,.15);
    poly(corners,4,paper,3,.78);
    dash(6,4);
    poly(corners,4,pine,1.8);
    cairo_restore(pen);
    circle(center.x,center.y,radius,pine);
    ring(center.x,center.y,radius,paper,1.6);
    icon(AddIcon,center.x,center.y,paper,18);
    target(button,AddDoorway,other,"Add this doorway");
}

void markOpening() {
    if (app.drag!=MoveOpening && app.drag!=MoveDoor) app.opening.axis={};
    for (int i=0;i<openingPlanesInView.count;++i) {
        const OpeningPlane &plane=openingPlanesInView[i];
        if (!selectedOpening(plane.pick)) continue;
        Point center;
        double mid=(plane.start+plane.end)*.5,z=(plane.top+plane.bottom)*.5;
        if (!projectOpening(plane,mid,z,center)) continue;
        if (!selectedOpening(modelOpening(center))) {
            bool visible=false;
            for (int j=0;j<4 && !visible;++j) {
                Point edge;
                double at=.14*mid+.86*(j%2 ? plane.end : plane.start);
                double height=.14*z+.86*(j/2 ? plane.top : plane.bottom);
                visible=projectOpening(plane,at,height,edge) && selectedOpening(modelOpening(edge));
            }
            if (!visible) continue;
        }
        Point corners[4];
        if (!openingCorners(plane,0,corners)) return;
        double span=plane.end-plane.start;
        Point axis={(corners[1].x-corners[0].x+corners[3].x-corners[2].x)/(2*span),
                    (corners[1].y-corners[0].y+corners[3].y-corners[2].y)/(2*span)};
        if (hypot(axis.x,axis.y)<1.5) return;
        if (app.drag!=MoveOpening && app.drag!=MoveDoor) app.opening.axis=axis;
        cairo_save(pen);
        clip(app.view.canvas);
        for (int j=0;j<4;++j) {
            Point c=corners[j];
            for (int dir=1;dir<=2;++dir) {
                Point target=corners[j^dir];
                double dx=target.x-c.x,dy=target.y-c.y;
                double fraction=fmin(.27,13/fmax(1,hypot(dx,dy)));
                line(c.x,c.y,c.x+dx*fraction,c.y+dy*fraction,graphite,4.5,.79);
                line(c.x,c.y,c.x+dx*fraction,c.y+dy*fraction,app.blocked ? 0xff9954 : highlight,2.6);
            }
        }
        if (!plane.pick.other) {
            Point left,right;
            if (projectOpening(plane,plane.start+.13,z,left) && projectOpening(plane,plane.end-.13,z,right))
                openingHandles(left,right);
        }
        cairo_restore(pen);
        return;
    }
}

int modelSpace(Point mouse) {
    Position place;
    int seen=app.walk.active ? walkingPick(mouse,place) : -1;
    if (seen>=0) return seen && seen<=recorded.zones.count ? recorded.zones[seen-1].id : 0;
    const Sample *pixel=modelSample(mouse);
    if (!pixel || pixel->depth<-1e7f) return 0;
    int target=scene.triangles[pixel->face].space;
    return target>0 && target<=scene.zones.count ? scene.zones[target-1].id : target;
}

Point modelDistance(Point change) {
    if (scene.scale<=0 || scene.rise<=0) return {};
    double across=change.x*scene.ratioX/scene.scale;
    double along=change.y*scene.ratioY/(scene.scale*scene.rise);
    return {across*scene.cosine+along*scene.sine,along*scene.cosine-across*scene.sine};
}

void identifyFurniture(int index,double width,double depth) {
    if (!scene.editing) return;
    scene.space=-1-index;
    if (app.room.item!=index+1 || scene.perspective) return;
    Color material=app.blocked ? 0xeb6334 : 0x008e97;
    for (int i=0;i<2;++i) {
        double x=i ? width+.045 : -.128,y=i ? depth+.045 : -.128;
        block(x,-.115,.088,.083,depth+.23,.025,material);
        block(-.115,y,.088,width+.23,.083,.025,material);
        for (int j=0;j<2;++j) cylinder(x+.042,j ? depth+.08 : -.08,.083,.119,.047,material);
    }
}

void releaseModel() {
    stopTrace();
    releaseStages();
    releaseFloorPictures();
    for (auto &image:designPictures) {
        if (image) cairo_surface_destroy(image);
        image=nullptr;
    }
    for (auto &image:comparedPictures) {
        if (image) cairo_surface_destroy(image);
        image=nullptr;
    }
    free(scene.samples);
    for (auto &faces:bandFaces) faces.release();
    scene.triangles.count=apertures.count=0;
    openingPlanesInView.count=0;
    scene={};
    if (sunImage) cairo_surface_destroy(sunImage);
    sunImage=nullptr;
    if (exampleImage) cairo_surface_destroy(exampleImage);
    exampleImage=nullptr;
    if (motionImage) cairo_surface_destroy(motionImage);
    motionImage=nullptr;
    if (styleImages) cairo_surface_destroy(styleImages);
    styleImages=nullptr;
    if (homeImages) cairo_surface_destroy(homeImages);
    homeImages=nullptr;
}

const Plan &houseExample(HomeOptions options) {
    const Plan &source=app.plan;
    if (example.plot!=source.plot || !(example.requirements==options) ||
        !(exampleSource==source.appearance)) {
        exampleSource=source.appearance;
        if (exampleImage) cairo_surface_destroy(exampleImage);
        exampleImage=nullptr;
        if (!designHome(source,options,example)) {
            example.floors=0;
            example.spaces.count=example.links.count=0;
            example.plot=source.plot;
            example.appearance=source.appearance;
            example.requirements=options;
        }
    }
    example.metric=source.metric;
    if (strcmp(example.name,source.name)) snprintf(example.name,sizeof(example.name),"%s",source.name);
    return example;
}

static bool housePicture(const Plan &plan,cairo_surface_t *&picture,Rect frame,int width,int height,ModelView view) {
    if (!plan.floors) return false;
    if (!picture) {
        cairo_t *original=pen;
        picture=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,width,height);
        pen=cairo_create(picture);
        bool furniture=app.furniture;
        app.furniture=true;
        bool drawn=drawModel(plan,0,view,true);
        app.furniture=furniture;
        cairo_destroy(pen);
        pen=original;
        if (!drawn) {
            cairo_surface_destroy(picture);
            picture=nullptr;
            return false;
        }
    }
    double scale=fmin(frame.w/width,frame.h/height);
    cairo_save(pen);
    cairo_translate(pen,midX(frame)-width*scale*.5,midY(frame)-height*scale*.5);
    cairo_scale(pen,scale,scale);
    cairo_set_source_surface(pen,picture,0,0);
    cairo_pattern_set_filter(cairo_get_source(pen),CAIRO_FILTER_GOOD);
    cairo_paint(pen);
    cairo_restore(pen);
    return true;
}

bool drawHouseExample(Rect frame) {
    return housePicture(example,exampleImage,frame,480,384,HouseExterior);
}

bool drawDesignPicture(int index,Rect frame) {
    const Plan &plan=designs[index].plan;
    if (showingHistory || !plan.spaces.count) return false;
    cairo_surface_t *&picture=designPictures[index];
    if (!samePlan(picturedDesigns[index],plan,false)) {
        if (picture) cairo_surface_destroy(picture);
        picture=nullptr;
        picturedDesigns[index]=plan;
    }
    if (!index) designsWaiting=false;
    if (!picture) {
        if (now()-designPictured<12) {designsWaiting=true;return false;}
        bool drawn=housePicture(plan,picture,frame,268,206,plan.floors==1 ? FloorCutaway : HouseExterior);
        designPictured=now();
        return drawn;
    }
    return housePicture(plan,picture,frame,268,206,plan.floors==1 ? FloorCutaway : HouseExterior);
}

bool drawComparedHome(int side,const Plan &plan,Rect frame) {
    cairo_surface_t *&picture=comparedPictures[side];
    if (!samePlan(picturedComparison[side],plan,false)) {
        if (picture) cairo_surface_destroy(picture);
        picture=nullptr;
        picturedComparison[side]=plan;
    }
    return plan.spaces.count && housePicture(plan,picture,frame,720,560,plan.floors==1 ? FloorCutaway : HouseExterior);
}

static bool quickPicture;

static bool movingScene() {
    return quickPicture || app.drag==Orbit || app.drag==Pan || app.drag==MoveFurniture || app.drag==MoveOpening || app.drag==MoveDoor || app.drag==PullWall ||
           (app.walk.active && (app.walk.moving || app.walk.approaching || app.walk.trip.climbing || (app.walk.turning && app.walk.moved)));
}

static bool prepareScene(cairo_surface_t *out, Rect view) {
    if (cairo_surface_get_type(out)!=CAIRO_SURFACE_TYPE_IMAGE) return false;
    int pixelsWide=cairo_image_surface_get_width(out),pixelsHigh=cairo_image_surface_get_height(out);
    double sx=1,sy=1;
    cairo_user_to_device_distance(pen,&sx,&sy);
    double originX=view.x,originY=view.y;
    cairo_user_to_device(pen,&originX,&originY);
    int left=(int)ceil(originX),top=(int)ceil(originY);
    int width=(int)fmin(pixelsWide-left,view.w*sx),height=(int)fmin(pixelsHigh-top,view.h*sy);
    if (width<1 || height<1 || left<0 || top<0 || (long long)width*height>24000000) return false;
    int pixels=width*height;
    int count=movingScene() && !app.exporting ? (processorCount==1 || quickPicture ? 2 : 4) : 8;
    int budget=app.touch ? 5400000 : 9600000;
    while (count>1 && pixels*count>budget) count/=2;
    if (pixels*count>scene.capacity) {
        Sample *memory=(Sample *)realloc(scene.samples,sizeof(Sample)*pixels*count);
        if (!memory && count>1) {
            count=1;
            memory=(Sample *)realloc(scene.samples,sizeof(Sample)*pixels);
        }
        if (!memory) return false;
        scene.samples=memory;
        scene.capacity=pixels*count;
    }
    scene.width=width;scene.height=height;scene.sampleCount=count;
    bandHeight=(height+bandLimit-1)/bandLimit;
    if (bandHeight<24) bandHeight=24;
    for (int i=0;i*bandHeight<height;++i) bandFaces[i].count=0;
    scene.left=left;scene.top=top;scene.ratioX=sx;scene.ratioY=sy;
    scene.stride=cairo_image_surface_get_stride(out)/4;
    scene.image=(unsigned *)cairo_image_surface_get_data(out)+top*scene.stride+left;
    apertures.count=openingPlanesInView.count=wallTops.count=0;
    scene.curve=0;
    if (scene.recording) recorded.faces.count=recorded.curves.count=recorded.leaves.count=recorded.shafts.count=0;
    else {
        scene.triangles.count=scene.curves.count=scene.foliage.count=0;
        sampled=false;
    }
    scene.horizon=-1;
    scene.space=0;
    scene.zones.count=scene.lamps.count=0;
    scene.light=app.light;
    scene.sun.size=0;
    scene.porch={};
    surfaceFinish(PlainSurface);
    return true;
}

void prepareStylePictures(const Plan &plan,const Space &room) {
    if (app.room.stylePictures && styleImages) return;
    if (!styleImages) styleImages=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,sampleWidth,sampleHeight*paletteCount);
    if (cairo_surface_status(styleImages)!=CAIRO_STATUS_SUCCESS) return;
    cairo_t *original=pen;
    pen=cairo_create(styleImages);
    color(0xeff2ef);
    cairo_paint(pen);
    cairo_surface_flush(styleImages);
    Space sample=room;
    Opening entry={};
    bool front=!room.floor && frontEntry(plan,entry)==room.id;
    double angle=.35-roomTurn(room)*pi*.5;
    double tilt=hasFittings(room.kind) ? .71 : .86;
    double span=sample.bounds.w*fabs(cos(angle))+sample.bounds.h*fabs(sin(angle));
    double depth=sample.bounds.w*fabs(sin(angle))+sample.bounds.h*fabs(cos(angle));
    for (int i=0;i<paletteCount;++i) {
        applyStyle(sample.decor,sample.kind,styleChoice(room.kind,(Palette)i));
        if (!prepareScene(styleImages,{0,double(sampleHeight*i),sampleWidth,sampleHeight})) break;
        scene.perspective=false;
        scene.light=Daylight;
        scene.sine=sin(angle);scene.cosine=cos(angle);
        scene.rise=sin(tilt);scene.run=cos(tilt);
        scene.centerX=midX(sample.bounds);scene.centerY=midY(sample.bounds);scene.centerZ=3.84;
        scene.offsetX=sampleWidth*.5;scene.offsetY=sampleHeight*.5;
        scene.scale=fmin((sampleWidth-6)/(span+.3),(sampleHeight-6)/(depth*scene.rise+8*scene.run));
        scene.space=roomLight(sample,.015);
        floorSurface(sample,0,true);
        WallFittings mounts=walls(plan,sample,.015,front ? &entry : nullptr);
        furnishModel(plan,sample,.015,mounts);
        finishScene(plan);
    }
    cairo_surface_mark_dirty(styleImages);
    cairo_destroy(pen);
    pen=original;
    app.room.stylePictures=true;
}

static void drawSample(Rect r,cairo_surface_t *images,int height,int index) {
    cairo_save(pen);
    clip(r,2);
    fill(r,0xeff2ef);
    double scale=height==sampleHeight ? fmin(r.w/sampleWidth,r.h/height) : fmax(r.w/sampleWidth,r.h/height);
    cairo_translate(pen,midX(r)-sampleWidth*.5*scale,midY(r)-height*.5*scale);
    cairo_scale(pen,scale,scale);
    cairo_set_source_surface(pen,images,0,-height*index);
    cairo_pattern_set_filter(cairo_get_source(pen),CAIRO_FILTER_GOOD);
    cairo_rectangle(pen,0,0,sampleWidth,height);
    cairo_fill(pen);
    cairo_restore(pen);
}

void drawStylePicture(Rect r,int index) {
    if (styleImages && app.room.stylePictures) drawSample(r,styleImages,sampleHeight,index);
}

static void landscape(const Plan &plan,bool street=false) {
    modelOrigin({},0,0);
    scene.space=0;
    scene.horizon=scene.triangles.count;
    double w=plan.plot.width,h=depth(plan.plot);
    double level=flat(plan.plot) ? -32 : 0;
    surfaceFinish(GrassSurface);
    surface(-640,-640,level-.24,w+1280,h+1280,0x8da268);
    surfaceFinish(PlainSurface);
    SiteEdge roads[4];
    for (int i=0;i<4;++i) if (plan.plot.sides[i]==Road) roads[i]=siteEdge(plan.plot,i);
    for (int side=0;side<4;++side) {
        modelOrigin({0,0,w,h},side,level);
        double length=side%2 ? h : w;
        if (street && scene.eyeY<0) continue;
        double along=street ? length*.5 : limit(scene.eyeX,0,length);
        int cell=(int)floor(along/12);
        double offset=nearbyHouse(plan.plot,side) ? neighbourDistance(plan.plot,side)+34 :
                      plan.plot.sides[side]==Road ? plan.plot.surroundings[side].roadWidth+17 : 33;
        for (int i=cell-6;i<=cell+6;++i) {
            double x=i*12+cos(i*2.37+side)*2.5;
            double radius=5.6+sin(x*2+side)*1.8;
            double y=-offset-cos(x+side)*5;
            if (street && scene.eyeY<3 && (scene.eyeX-x)*(scene.eyeX-x)+(scene.eyeY-y)*(scene.eyeY-y)<1600) continue;
            Vertex p=projected(x,y,1.35*radius);
            double reach=radius*1.95;
            if (!scene.recording && (p.z+reach<.085 || (p.x-reach)*scene.scale>(scene.width-scene.offsetX)*(p.z+reach) ||
                (p.x+reach)*scene.scale<-scene.offsetX*(p.z+reach))) continue;
            Point base={scene.x+scene.u*x-scene.v*y,scene.y+scene.v*x+scene.u*y};
            bool onRoad=false;
            for (int j=0;j<4;++j) if (plan.plot.sides[j]==Road) {
                double distance=-roads[j].local(base).y;
                if (distance>-radius && distance<plan.plot.surroundings[j].roadWidth+radius) onRoad=true;
            }
            if (onRoad) continue;
            scene.z=level-.24;
            treeShadow(x-.21*radius,y-.12*radius,radius);
            scene.z=level;
            modelTree(x,y,radius,(i+6+side)%3,true);
        }
    }
}


static void daylightSky(Rect frame,double horizon) {
    cairo_save(pen);
    clip(frame);
    cairo_pattern_t *sky=cairo_pattern_create_linear(0,horizon-frame.h*.76,0,horizon);
    if (scene.light==Night) {
        cairo_pattern_add_color_stop_rgb(sky,0,.05,.086,.183);
        cairo_pattern_add_color_stop_rgb(sky,1,.229,.307,.447);
    } else if (scene.light==Sunset) {
        cairo_pattern_add_color_stop_rgb(sky,0,.43,.46,.69);
        cairo_pattern_add_color_stop_rgb(sky,.57,.96,.686,.49);
        cairo_pattern_add_color_stop_rgb(sky,1,1,.881,.716);
    } else {
        cairo_pattern_add_color_stop_rgb(sky,0,.37,.65,.85);
        cairo_pattern_add_color_stop_rgb(sky,.67,.74,.865,.924);
        cairo_pattern_add_color_stop_rgb(sky,1,.985,.958,.87);
    }
    cairo_set_source(pen,sky);cairo_paint(pen);cairo_pattern_destroy(sky);
    if (scene.sun.size && scene.light!=Night) {
        const Sunlight &sun=scene.sun;
        Vertex v=projectRelative(sun.sine*sun.run,sun.cosine*sun.run,sun.rise);
        if (v.z>.1) {
            Vertex p=onScreen(v);
            double x=frame.x+p.x/scene.ratioX,y=frame.y+p.y/scene.ratioY;
            double radius=scene.scale*.36/(scene.ratioY*v.z);
            if (contains(inset(frame,-radius),{x,y})) {
                cairo_pattern_t *halo=cairo_pattern_create_radial(x,y,0,x,y,radius);
                cairo_pattern_add_color_stop_rgba(halo,0,1,1,.98,1);
                cairo_pattern_add_color_stop_rgba(halo,.017,1,1,.96,1);
                cairo_pattern_add_color_stop_rgba(halo,.078,1,.94,.72,.59);
                cairo_pattern_add_color_stop_rgba(halo,.28,1,.86,.64,.29);
                cairo_pattern_add_color_stop_rgba(halo,1,1,.89,.7,0);
                cairo_set_source(pen,halo);cairo_paint(pen);cairo_pattern_destroy(halo);
            }
        }
    }
    double scale=scene.scale/scene.ratioY;
    if (horizon>frame.y && horizon<bottom(frame)+scale*.29) {
        double angle=atan2(scene.sine,scene.cosine);
        for (int layer=0;layer<2;++layer) {
            cairo_move_to(pen,frame.x,bottom(frame));
            double step=fmax(2,frame.w/390);
            for (double x=frame.x;x<=right(frame)+step;x+=step) {
                double u=(x-frame.x-scene.offsetX/scene.ratioX)/scale;
                double a=angle+atan(u*scene.run)+layer*1.34;
                double h=.056+.017*cos(7*a)+.011*sin(21*a)+.003*sin(53*a)+.002*cos(137*a);
                double y=horizon-h*scale*sqrt(1+u*u)*(layer ? .54 : 1);
                cairo_line_to(pen,x,y);
            }
            cairo_line_to(pen,right(frame),bottom(frame));
            cairo_close_path(pen);
            Color ridge=scene.light==Night ? 0x29384c : scene.light==Sunset ? 0xb19085 : 0x94aca7;
            color(ridge,layer ? .58 : .29);
            cairo_fill(pen);
        }
    }
    cairo_restore(pen);
    cairo_surface_flush(cairo_get_target(pen));
}

static void fitSite(const Plot &plot,double height,double zoom) {
    bool spacing=!height && app.touch && !app.exporting && app.sitePanel && app.siteTab==SetbacksTab && plot.shape==Rectangle;
    bool compact=spacing && scene.height<240*scene.ratioY;
    double left=0,rightmost=0,top=0,base=0;
    auto include=[&](Point point,double z) {
        double x=point.x-scene.centerX,y=point.y-scene.centerY;
        double across=scene.cosine*x-scene.sine*y;
        double depth=scene.rise*(scene.sine*x+scene.cosine*y)+scene.run*scene.centerZ;
        left=fmin(left,across);rightmost=fmax(rightmost,across);
        top=fmin(top,depth-z*scene.run);base=fmax(base,depth+scene.run);
    };
    for (int side=0;side<4;++side) {
        SiteEdge boundary=siteEdge(plot,side);
        include(boundary.origin,height);
        if (spacing || flat(plot)) continue;
        const Boundary &b=plot.surroundings[side];
        double adjacent=adjacentDepth(plot,side);
        if (adjacent) {
            include(boundary.at(0,-adjacent),0);
            include(boundary.at(boundary.length,-adjacent),0);
        }
        if (plot.sides[side]==Trees) {
            include(boundary.at(0,-8),10);
            include(boundary.at(boundary.length,-8),10);
        }
        if (plot.sides[side]==Road) {
            int before=(side+3)%4,after=(side+1)%4;
            RoadApproach approach=roadApproach(plot,side);
            double first=approach.side==before ? approach.length : plot.sides[before]==Road ? plot.surroundings[before].roadWidth : .6;
            double last=approach.side==after ? approach.length : plot.sides[after]==Road ? plot.surroundings[after].roadWidth : .6;
            include(boundary.at(-first,-b.roadWidth),0);
            include(boundary.at(boundary.length+last,-b.roadWidth),0);
        }
        if (nearbyHouse(plot,side)) {
            Rect r=houseFootprint(plot,side,boundary.length);
            for (int i=0;i<4;++i) include(boundary.at(i%2 ? 0 : boundary.length,i<2 ? r.y-1 : bottom(r)),b.houseHeight);
        }
    }
    double xMargin=spacing ? 54 : app.touch ? 7 : 21;
    double topMargin=compact ? 25 : spacing ? 66 : app.touch ? 56 : app.sitePanel || !height || !exteriorView(app.modelView) ? 53 : 136;
    double bottomMargin=compact ? 16 : spacing ? 37 : app.touch ? 8 : 90;
    double width=scene.width-2*xMargin*scene.ratioX;
    double depth=scene.height-(topMargin+bottomMargin)*scene.ratioY;
    scene.scale=fmin(width/(rightmost-left+2),fmax(20,depth)/(base-top+2))*zoom;
    scene.offsetX-=(left+rightmost)*scene.scale*.5;
    scene.offsetY+=((topMargin-bottomMargin)*scene.ratioY-(top+base)*scene.scale)*.5;
}

static void siteLabels(const Plan &plan,Rect view) {
    const Plot &p=plan.plot;
    bool vacant=!plan.spaces.count;
    if (!vacant && p.shape!=Rectangle) return;
    bool small=app.touch && !app.exporting;
    bool spacing=app.sitePanel && app.siteTab==SetbacksTab;
    bool compact=small && spacing && view.h<240;
    double font=small ? 11.5 : 14;
    Rect placed[9];
    int count=0;
    auto project=[](Point point) {
        Vertex v=projected(point.x,point.y,0);
        return Point{(v.x+scene.left)/scene.ratioX,(v.y+scene.top)/scene.ratioY};
    };
    auto tag=[&](Point point,int side,const char *name,Color tint,const char *detail=nullptr,Action action=SelectBoundary) {
        if (!vacant) {
            Vertex v=projected(point.x,point.y,0);
            if (v.x<0 || v.y<0 || v.x>=scene.width || v.y>=scene.height) return;
            int y=(int)v.y*scene.sampleCount+scene.sampleCount/2;
            if (scene.samples[y*scene.width+(int)v.x].depth>v.z+1) return;
        }
        Point a=project(point);
        double w=fmin(small ? 98 : 188,textWidth(name,font,true)+18);
        if (detail) w=fmax(w,textWidth(detail,font-1,false)+18);
        double h=font+11+(detail ? font+4 : 0);
        if (side<0) {
            Rect inner=envelope(p);
            double across=(w+4)*scene.ratioX/scene.scale;
            double along=(h+4)*scene.ratioY/(scene.scale*scene.rise);
            if (across*fabs(scene.cosine)+along*fabs(scene.sine)>inner.w ||
                across*fabs(scene.sine)+along*fabs(scene.cosine)>inner.h) return;
        }
        bool distance=action==SelectSetback;
        Point anchor=a;
        if (distance && vacant && (small || view.w<800)) {
            Rect inner=envelope(p);
            Point center=project({midX(inner),midY(inner)});
            double dx=a.x-center.x,dy=a.y-center.y;
            if (compact) {
                double offset=(fabs(dx)<epsilon ? dy<0 : dx<0) ? -1 : 1;
                a.x=center.x+offset*(view.w-w-20)*.5;
                a.y=(fabs(dy)<epsilon ? dx>0 : dy<0) ? view.y+70 : bottom(view)-21;
            } else {
                double scale=fmax(fabs(dx)/(w*.5+9),fabs(dy)/(h*.5+9));
                if (scale>epsilon) {a.x+=dx/scale;a.y+=dy/scale;}
            }
        }
        Rect r={a.x-w*.5,a.y-h*.5,w,h};
        if (!contains(view,{r.x,r.y}) || !contains(view,{right(r),bottom(r)})) return;
        Rect bounds=inset(r,small ? -6 : -2);
        if (small && bounds.y<view.y+51 && (bounds.x<view.x+102 || right(bounds)>right(view)-130)) return;
        for (int i=0;i<count;++i) if (overlaps(bounds,placed[i])) return;
        placed[count++]=bounds;
        bool active=side>=0 && app.sitePanel && app.siteSide==side && !app.exporting &&
                    (app.siteTab==SetbacksTab)==distance;
        if (anchor.x!=a.x || anchor.y!=a.y) {
            line(anchor.x,anchor.y,a.x,a.y,paper,3);
            line(anchor.x,anchor.y,a.x,a.y,tint,1.2);
            circle(anchor.x,anchor.y,2.5,tint);
        }
        fill(r,active || side<0 ? pine : paper,4,.94);
        if (distance && !active) border(r,tint,1,4);
        label(name,a.x,r.y+(font+11)*.5,font,active || side<0 ? paper : tint,true,.5,w-10);
        if (detail) label(detail,a.x,bottom(r)-font*.5-5,font-1,paper,false,.5);
        if (side>=0 && (vacant || app.sitePanel) && !app.exporting && app.drag==NoDrag && !app.hand)
            target(bounds,action,side,distance ? "Edit this setback" : "Edit this side");
    };
    modelOrigin({},0,0);
    cairo_save(pen);
    clip(view);
    bool gaps=vacant && hasSetbacks(p);
    if (gaps) {
        Point corners[6];
        int n=outline(p,true,corners);
        for (int i=0;i<n;++i) corners[i]=project(corners[i]);
        poly(corners,n,0xfff4db,0,.49);
        dash(small ? 5 : 8,small ? 3 : 5);
        poly(corners,n,0xa74210,small ? 1.8 : 2.4);
        dash();
    }
    if (p.shape!=Rectangle) {
        cairo_restore(pen);
        return;
    }
    if (vacant) {
        if (spacing) {
            Side side=app.siteSide;
            SiteEdge edge=siteEdge(p,side);
            double gap=setback(p,side),guide=fmin(requiredSetback(p,side),side%2 ? p.width : depth(p));
            Rect inner=envelope(p);
            Point center=edge.local({midX(inner),midY(inner)});
            double span=(side%2 ? inner.h : inner.w)*.5;
            Point a=project(edge.at(center.x-span,gap)),b=project(edge.at(center.x+span,gap));
            if (fabs(gap-guide)>epsilon && (gap<guide || estimatedLimit(p,side))) {
                Point c=project(edge.at(center.x+span,guide)),d=project(edge.at(center.x-span,guide));
                Point strip[]={a,b,c,d};
                Color mark=gap<guide ? warning : pine;
                poly(strip,4,mark,0,.3);
                line(c.x,c.y,d.x,d.y,paper,3.5);
                dash(6,4);
                line(c.x,c.y,d.x,d.y,mark,2);
                dash();
            }
            line(a.x,a.y,b.x,b.y,gap<epsilon ? 0x276294 : pine,3.2);
        }
        for (int i=0;i<4;++i) {
            SiteEdge edge=siteEdge(p,i);
            bool boundary=layoutBoundary(p,i);
            auto extent=[&](int side) {
                if (!boundary) return 0.;
                return p.sides[side]==Road ? p.surroundings[side].roadWidth : adjacentDepth(p,side);
            };
            Point a=project(edge.at(-extent((i+3)%4),0)),b=project(edge.at(edge.length+extent((i+1)%4),0));
            line(a.x,a.y,b.x,b.y,boundary ? 0xc5453a : pine,2.2);
        }
        for (int i=0;i<4;++i) {
            Point a=project(siteEdge(p,i).origin);
            circle(a.x,a.y,3.5,paper);
            ring(a.x,a.y,3.5,pine,1.5);
        }
        Rect inside=envelope(p);
        Point center={midX(inside),midY(inside)};
        if (small || ((!app.sitePanel || spacing) && !app.exporting)) tag(center,-1,plan.name,pine);
        else {
            char area[60],amount[28];
            number(amount,sizeof(amount),p.area*squareUnit(plan),3);
            snprintf(area,sizeof(area),"%s %s",amount,areaUnit());
            if (gaps) {
                char detail[72],name[136],inner[36];
                squareText(inner,sizeof(inner),buildableArea(p),plan.metric);
                snprintf(name,sizeof(name),"%s  ·  %s",plan.name,area);
                snprintf(detail,sizeof(detail),"%s%s inside",estimatedSetbacks(p) ? "≈ " : "",inner);
                tag(center,-1,name,pine,detail);
            } else tag(center,-1,plan.name,pine,area);
        }
    }
    if ((spacing || (gaps && !app.sitePanel)) && !app.exporting) {
        Rect inner=envelope(p);
        for (int i=0;i<4;++i) {
            int side=spacing ? (app.siteSide+i)%4 : i;
            double gap=setback(p,side);
            if (gap<epsilon && !closedBoundary(p,side) && !p.surroundings[side].estimatedMinimum && !shortSetback(p,side)) continue;
            SiteEdge edge=siteEdge(p,side);
            double position=edge.local({midX(inner),midY(inner)}).x;
            char text[48];
            setbackLabel(text,sizeof(text),p,side);
            tag(edge.at(position,gap*.5),side,text,gap<epsilon ? 0x276294 : warning,nullptr,SelectSetback);
        }
    }
    for (int side=0;!compact && side<4;++side) {
        SiteEdge edge=siteEdge(p,side);
        double adjacent=adjacentDepth(p,side);
        char text[85];
        if (p.sides[side]==Road) {
            char width[38];
            double feet=p.surroundings[side].roadWidth;
            siteLength(width,sizeof(width),feet);
            snprintf(text,sizeof(text),"%s road",width);
            tag(edge.at(edge.length*.5,-feet*.5),side,text,ink);
        } else if (adjacent) {
            snprintf(text,sizeof(text),"Plot %d",p.surroundings[side].plotNumber);
            tag(edge.at(edge.length*.5,-adjacent*.5),side,text,muted);
        } else if (layoutBoundary(p,side) && vacant && !small) {
            tag(edge.at(edge.length*.5,-edge.length*.21),side,"Layout boundary",0xa33f35);
        }
    }
    cairo_restore(pen);
}

static void streetCamera(Rect view,const Plan &plan,double roofLine) {
    double sx=scene.ratioX,sy=scene.ratioY;
    double top=app.exporting==ModelImage ? 55 : app.touch ? 54 : app.room.outside ? 63 : 147;
    double base=app.exporting==ModelImage ? 76 : app.touch ? 31 : app.room.outside ? 52 : 102;
    double width=fmax(70.,scene.width-(app.touch ? 38 : 130)*sx);
    double height=fmax(54,view.h-top-base)*sy;
    double lens=fmax(width*1.11,height*.9);
    double vertical=fmax(10,roofLine+.65);
    double along=0,across=0;
    for (int i=0;i<plan.spaces.count;++i) {
        Rect r=plan.spaces[i].bounds;
        double x=midX(r)-scene.centerX,y=midY(r)-scene.centerY;
        double a=fabs(scene.sine),b=fabs(scene.cosine);
        along=fmax(along,x*scene.sine+y*scene.cosine+(r.w*a+r.h*b)*.5);
        across=fmax(across,fabs(x*scene.cosine-y*scene.sine)+(r.w*b+r.h*a)*.5);
    }
    double road=scene.centerX*fabs(scene.sine)+scene.centerY*fabs(scene.cosine);
    if (!plan.spaces.count) {
        along=road;
        across=scene.centerX*fabs(scene.cosine)+scene.centerY*fabs(scene.sine);
    }
    double nearest=fmax(road+10-along,lens*fmax((across+.6)*2/width,vertical/height));
    double distance=along+nearest;
    scene.perspective=true;
    scene.centerX+=distance*scene.sine;
    scene.centerY+=distance*scene.cosine;
    scene.centerZ=fmax(1.4,eyeHeight+(app.elevation-.43)*fmax(12.,roofLine));
    scene.scale=lens*app.modelZoom;
    scene.sine=-scene.sine;
    scene.rise=0;
    scene.run=1;
    scene.offsetX=scene.width*.5+app.modelOffset.x*sx;
    scene.offsetY=top*sy+height*.5+(vertical*.5-scene.centerZ)*scene.scale/nearest+app.modelOffset.y*sy;
    daylightSky(view,view.y+scene.offsetY/sy);
}

static double floorSpacing(const Plan &plan) {
    double reach=0,below=0;
    for (int floor=0;floor<plan.floors;++floor) {
        double back=1e9,front=-1e9;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor!=floor) continue;
            double middle=midX(s.bounds)*scene.sine+midY(s.bounds)*scene.cosine;
            double half=(s.bounds.w*fabs(scene.sine)+s.bounds.h*fabs(scene.cosine))*.5;
            back=fmin(back,middle-half);front=fmax(front,middle+half);
        }
        if (floor && front>back) reach=fmax(reach,front-below);
        if (front>back) below=back;
    }
    return fmax(12,reach*scene.rise/scene.run+4);
}

static bool modelScene(const Plan &plan,int level,ModelView mode,bool miniature,Rect view) {
    bool all=mode!=FloorCutaway;
    bool exterior=exteriorView(mode);
    int focus=!all && !miniature && (!app.exporting || app.exporting==ViewImage) ? app.room.id : 0;
    cairo_surface_t *out=cairo_get_target(pen);
    if (!prepareScene(out,view)) return false;
    scene.perspective=false;
    if (miniature) scene.light=Daylight;
    double sx=scene.ratioX,sy=scene.ratioY;
    int width=scene.width,height=scene.height,left=scene.left,top=scene.top;
    bool sample=&plan==&picturedHome;
    double angle=miniature ? .49+(FrontSide-plan.plot.mainRoad)*pi*.5 : app.azimuth,tilt=miniature ? (sample && !all ? .87 : .43) : app.elevation;
    scene.sine=sin(angle);scene.cosine=cos(angle);
    scene.rise=sin(tilt);scene.run=cos(tilt);
    Rect frame={0,0,plan.plot.width,depth(plan.plot)};
    int visible=0;
    bool ground=!all && !level && !focus && !miniature && !app.exporting && !app.sitePanel && !flat(plan.plot);
    if (sample || ground || (!all && (level>0 || focus))) {
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (sample && exterior ? !enclosed(s) : s.floor!=level || (focus && s.id!=focus)) continue;
            Rect r=s.bounds;
            if (!visible++) frame=r;
            else {
                double x=fmin(frame.x,r.x),y=fmin(frame.y,r.y);
                frame={x,y,fmax(right(r),right(frame))-x,fmax(bottom(r),bottom(frame))-y};
            }
        }
    }
    if (visible && !focus && !miniature && !app.exporting) {
        if (app.holdFrame) frame=app.modelFrame;
        else app.modelFrame=frame;
    }
    if (ground) visible=0;
    double w=fmax(frame.w,focus ? 4 : 10),h=fmax(frame.h,focus ? 4 : 10);
    double span=w*fabs(scene.cosine)+h*fabs(scene.sine);
    double recession=w*fabs(scene.sine)+h*fabs(scene.cosine);
    int highest=plan.floors-1;
    Rect roof={};
    double roofHeight=0;
    if (exterior) roofExtent(plan,highest,roof,roofHeight);
    if (!miniature && (!all || exterior)) {
        if (exterior) castSunlight(plan,-1,highest,roof,roofHeight);
        else castSunlight(plan,level);
        scene.sine=sin(angle);scene.cosine=cos(angle);
        scene.rise=sin(tilt);scene.run=cos(tilt);
    }
    if (mode==StreetView) {
        scene.centerX=midX(frame);scene.centerY=midY(frame);
        streetCamera(view,plan,storeyHeight*(highest+1)+roofHeight);
        plotBase(plan,true);
        drawExterior(plan,highest,roof,roofHeight);
        landscape(plan,true);
        finishScene(plan);
        cairo_surface_mark_dirty_rectangle(out,left,top,width,height);
        return true;
    }
    double step=exterior ? storeyHeight : all ? floorSpacing(plan) : 0;
    double stack=step*highest;
    double vertical=(recession+4)*scene.rise+(stack+(exterior ? 13+roofHeight : 8))*scene.run;
    bool touch=app.touch && (!app.exporting || app.exporting==ViewImage);
    bool outsideTools=exterior && !app.room.outside && !app.exporting;
    double topTools=all && !miniature && app.touch && !app.exporting ? 44 : 0;
    bool fitted=all && !app.room.outside && !app.exporting && !miniature && !flat(plan.plot);
    scene.scale=sample ? fmin((view.w-12)/span,(view.h-8)/((recession+(all ? 2 : 0))*scene.rise+(all ? stack+storeyHeight+roofHeight : 4)*scene.run)) :
                  miniature ? fmin((view.w-16)/(span+3),(view.h-18)/vertical) :
                            fmin((view.w-(touch ? 24 : 86))*sx/(span+5),(view.h-(touch ? 32+topTools : outsideTools ? 221 : 177))*sy/vertical)*app.modelZoom;
    if (focus) {
        double height=(recession+1)*scene.rise+8*scene.run;
        double top=touch ? 51 : 41;
        scene.scale=fmin((view.w-24)*sx/(span+1),fmax(30,view.h-24-top)*sy/height)*app.modelZoom;
    } else if (all) {
        double margin=0;
        if (!flat(plan.plot)) for (Surrounding side:plan.plot.sides) {
            if (side==Neighbour) margin=14;
            if (side==Trees) margin=fmax(margin,7);
        }
        if (margin) {
            double spanScale=(span+5)/(span+margin*2);
            double depthScale=vertical/(vertical+margin*scene.rise);
            scene.scale*=fmin(1,fmax(spanScale,depthScale));
        }
    }
    scene.centerX=midX(frame);scene.centerY=midY(frame);
    scene.centerZ=(stack+roofHeight)*.5+(exterior ? 5 : focus ? 4.03 : visible ? 2.25 : 1.4);
    scene.offsetX=width*.5+(miniature ? 0 : app.modelOffset.x*sx);
    scene.offsetY=height*.5+(miniature ? 0 : app.modelOffset.y*sy);
    if (focus) scene.offsetY+=(touch ? 25.5 : 20.5)*sy;
    if (outsideTools && !touch && !miniature) scene.offsetY+=27*sy;
    scene.offsetY+=topTools*.5*sy;
    bool context=!miniature && !flat(plan.plot) && (!plan.spaces.count || (app.sitePanel && (exterior || !level) && !app.exporting));
    if (context || fitted) {
        if (!touch && outsideTools) scene.offsetY-=27*sy;
        fitSite(plan.plot,plan.spaces.count ? stack+(exterior ? 12+roofHeight : 8) : 0,app.modelZoom);
    }
    cairo_save(pen);clip(view);
    if (!miniature) {
        cairo_pattern_t *background=cairo_pattern_create_linear(view.x,view.y,view.x,bottom(view));
        cairo_pattern_add_color_stop_rgb(background,0,.92,.943,.925);
        cairo_pattern_add_color_stop_rgb(background,1,.976,.977,.959);
        cairo_set_source(pen,background);cairo_paint(pen);cairo_pattern_destroy(background);
    }
    if (!focus && !scene.recording && (all || level==0)) {
        Point p[6];
        int n=outline(plan.plot,false,p);
        modelOrigin({},0,0);
        for (int j=12;j>0;--j) {
            for (int i=0;i<n;++i) {
                Vertex v=projected(p[i].x,p[i].y,flat(plan.plot) ? -.6 : -1);
                Point point={(v.x+left)/sx+3,(v.y+top)/sy+7};
                if (i==0) cairo_move_to(pen,point.x,point.y);
                else cairo_line_to(pen,point.x,point.y);
            }
            cairo_close_path(pen);
            color(0x405039,.018);cairo_set_line_width(pen,j*2.4);cairo_stroke_preserve(pen);
            if (j==1) {color(0x3b503e,.12);cairo_fill(pen);}
            else cairo_new_path(pen);
        }
    }
    cairo_restore(pen);
    cairo_surface_flush(out);
    if (!visible || (sample && exterior)) plotBase(plan,all || level==0,context,!exterior);
    if (exterior) drawExterior(plan,highest,roof,roofHeight);
    else if (all) {
        for (int i=0;i<plan.floors;++i) drawLevel(plan,i,i*step);
    } else {
        drawLevel(plan,level,0,focus);
        if (!miniature) sunBlockers(plan,level,level ? .015 : .205);
    }
    finishScene(plan,!visible ? -.94 : level ? -.56 : .02,level ? .015 : .205);
    cairo_surface_mark_dirty_rectangle(out,left,top,width,height);
    if (context && (!scene.recording || traced)) {
        bool recording=scene.recording;
        scene.recording=false;
        siteLabels(plan,view);
        scene.recording=recording;
    }
    return true;
}

Point walkingFloorPoint(Point click,double level) {
    double x=click.x*scene.ratioX-scene.left-scene.offsetX;
    double y=click.y*scene.ratioY-scene.top-scene.offsetY+(level-scene.centerZ)*scene.run*scene.scale;
    Point change=modelDistance({x/scene.ratioX,y/scene.ratioY});
    return {scene.centerX+change.x,scene.centerY+change.y};
}

Point walkingTarget(Point click) {
    int x=(int)(click.x*scene.ratioX)-scene.left,y=(int)(click.y*scene.ratioY)-scene.top;
    Position place;
    if (app.walk.active && walkingPick(click,place)>=0)
        return {place.x,place.y};
    double along=4,across=0;
    if (scene.samples && x>=0 && y>=0 && x<scene.width && y<scene.height) {
        double inverse=scene.samples[(y*scene.sampleCount+(scene.sampleCount-1)/2)*scene.width+x].depth;
        double depth=inverse>.01 ? 1/inverse : 4;
        double side=(x+.5-scene.offsetX)/scene.scale;
        double down=(y+.5-scene.offsetY)/scene.scale;
        along=(scene.run+down*scene.rise)*depth;
        across=side*depth;
    }
    return {scene.centerX+along*scene.sine+across*scene.cosine,
            scene.centerY+across*scene.sine-along*scene.cosine};
}

static void destinationMark(const WalkView &view,double z) {
    if (!view.approaching || app.exporting) return;
    modelOrigin({},0,(view.level ? z : .205)+.047);
    Point p=view.destination;
    ovalRim(p.x,p.y,0,.41,.41,.13,.016,0xf9faf5);
    ovalRim(p.x,p.y,.017,.38,.38,.072,.012,0x007e83);
    cylinder(p.x,p.y,.012,.14,.026,0x007e83);
    if (!view.follow) return;
    Point a=view.position;
    for (int i=view.route.count-1;i>=0;--i) {
        Point b=view.route[i];
        double d=hypot(b.x-a.x,b.y-a.y);
        int count=(int)fmin(80,ceil(d/.55));
        for (int j=1;j<count;++j) {
            double f=(double)j/count;
            cylinder(a.x+(b.x-a.x)*f,a.y+(b.y-a.y)*f,0,.061,.019,0x007e83);
        }
        a=b;
    }
}

static void followPerson(const Plan &plan,const WalkView &view,Rect frame,cairo_surface_t *out) {
    int level=view.trip.climbing ? plan.spaces[view.trip.lower].floor : view.level;
    castSunlight(plan,level);
    scene.following=true;
    scene.perspective=false;
    scene.sine=-sin(view.yaw);scene.cosine=cos(view.yaw);
    scene.rise=sin(view.tilt);scene.run=cos(view.tilt);
    double z=(level ? .015 : .205)+view.height-(level*storeyHeight+.205);
    scene.centerX=view.position.x;scene.centerY=view.position.y;
    scene.centerZ=z+personHeight*.51;
    scene.scale=fmin(scene.width/13.6,scene.height/12.4)*view.zoom;
    scene.offsetX=scene.width*.5;scene.offsetY=scene.height*.545;
    bool site=!plan.spaces.count;
    if (site) {
        scene.offsetY=scene.height*.5;
        fitSite(plan.plot,personHeight,1);
        double zoom=fmax(view.zoom,scene.height*.039/(personHeight*scene.scale));
        double follow=limit(fabs(zoom-1),0,1);
        scene.offsetX+=(scene.width*.5-scene.offsetX)*follow;
        scene.offsetY+=(scene.height*.5-scene.offsetY)*follow;
        scene.scale*=zoom;
    }
    fill(frame,0xe7efec);
    cairo_surface_flush(out);
    if (!level) plotBase(plan,true,site,true);
    drawLevel(plan,level,0);
    scene.space=0;
    for (int i=0;i<scene.zones.count;++i) if (scene.zones[i].id==view.room) {scene.space=i+1;break;}
    double floor=level ? .015 : .205;
    int zone=scene.space;
    sunBlockers(plan,level,floor);
    scene.space=zone;
    if (scene.recording) firstMover=recorded.faces.count;
    destinationMark(view,z);
    scene.x=view.position.x;scene.y=view.position.y;scene.z=z+.023;
    scene.u=cos(view.bearing);scene.v=sin(view.bearing);
    drawPerson(view.stride,view.motion);
    scene.following=false;
    finishScene(plan,level ? -.56 : -.94,floor);
    cairo_surface_mark_dirty_rectangle(out,scene.left,scene.top,scene.width,scene.height);
}

static void eyeLevel(const Plan &plan,int level) {
    double base=storeyHeight*level+.19;
    int first=scene.zones.count;
    Opening door={};
    int entry=level ? 0 : frontEntry(plan,door);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level) continue;
        scene.space=roomLight(s,base+.015);
        if (s.kind!=Stairs || linkedFlight(plan,s,-1)<0) floorSurface(s,level ? base : 0,level>0);
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level) continue;
        scene.space=++first;
        WallFittings mounts=walls(plan,s,base+.015,s.id==entry ? &door : nullptr);
        modelOrigin(s.bounds,roomTurn(s),base+.015);
        bool up=s.kind==Stairs && stairModel(plan,s,base+.015);
        roomDetails(s,up);
        if (s.kind!=Stairs && (app.furniture || app.room.id)) {
            scene.editing=app.room.inside && !app.walk.active && app.room.id==s.id;
            if (scene.editing) scene.editingZone=scene.space;
            scene.furnishing=true;
            furnishModel(plan,s,base+.015,mounts);
            scene.furnishing=scene.editing=false;
        }
    }
    scene.space=0;
    drawColumns(plan,level,base+.015,false);
}

bool interiorScene(const Plan &plan,Rect frame,const WalkView &view) {
    cairo_surface_t *out=cairo_get_target(pen);
    if (!prepareScene(out,frame)) return false;
    if (view.follow && view.active) {followPerson(plan,view,frame,out);return true;}
    int current=findSpace(plan,view.room);
    bool outside=current<0 || !enclosed(plan.spaces[current]);
    int highest=0;
    Rect roof={};
    double roofHeight=0;
    if (outside) {
        roofExtent(plan,highest,roof,roofHeight);
        castSunlight(plan,-1,highest,roof,roofHeight);
    } else castSunlight(plan,view.level);
    scene.perspective=true;
    scene.sine=sin(view.yaw);scene.cosine=cos(view.yaw);
    scene.rise=sin(view.pitch);scene.run=cos(view.pitch);
    scene.centerX=view.position.x;scene.centerY=view.position.y;
    scene.centerZ=view.height+eyeHeight;
    scene.offsetX=scene.width*.5;scene.offsetY=scene.height*.5;
    if (!view.active && app.room.inside && (app.room.windowSide>=0 || app.wall.first))
        scene.offsetY+=scene.height*app.room.openingShiftY;
    double lens=interiorFocalLength(scene.width,scene.height);
    if (!plan.spaces.count) lens=fmin(lens,scene.width*.7);
    scene.scale=lens*view.lens;
    double horizon=frame.y+(scene.offsetY+tan(view.pitch)*scene.scale)/scene.ratioY;
    daylightSky(frame,horizon);
    plotBase(plan,true);
    if (outside) drawExterior(plan,highest,roof,roofHeight,view.level);
    if (view.trip.climbing) {
        eyeLevel(plan,plan.spaces[view.trip.lower].floor);
        eyeLevel(plan,plan.spaces[view.trip.upper].floor);
    } else {
        eyeLevel(plan,view.level);
        if (current>=0 && plan.spaces[current].kind==Stairs) {
            const Space &s=plan.spaces[current];
            if (linkedFlight(plan,s,-1)>=0) eyeLevel(plan,view.level-1);
            if (linkedFlight(plan,s,1)>=0) eyeLevel(plan,view.level+1);
        }
    }
    if (!outside) sunBlockers(plan,view.level,storeyHeight*view.level+.205);
    landscape(plan);
    if (scene.recording) firstMover=recorded.faces.count;
    destinationMark(view,view.height);
    finishScene(plan);
    cairo_surface_mark_dirty_rectangle(out,scene.left,scene.top,scene.width,scene.height);
    return true;
}

template<typename Draw>
static bool drawMotion(Rect frame,double maximum,Draw draw) {
    double w=frame.w,h=frame.h;
    cairo_user_to_device_distance(pen,&w,&h);
    if (processorCount==1) maximum=fmin(maximum,app.walk.active ? 182000 : 252000);
    if (w*h<=maximum) return draw(frame);
    double scale=sqrt(maximum/(w*h));
    int width=(int)ceil(w*scale),height=(int)ceil(h*scale);
    if (motionImage && (width!=cairo_image_surface_get_width(motionImage) || height!=cairo_image_surface_get_height(motionImage))) {
        cairo_surface_destroy(motionImage);
        motionImage=nullptr;
    }
    if (!motionImage) motionImage=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,width,height);
    if (cairo_surface_status(motionImage)!=CAIRO_STATUS_SUCCESS) return draw(frame);
    cairo_t *target=pen;
    pen=cairo_create(motionImage);
    cairo_scale(pen,width/frame.w,height/frame.h);
    bool valid=draw({0,0,frame.w,frame.h});
    cairo_destroy(pen);
    pen=target;
    if (!valid) return false;
    scene.left=(int)round(frame.x*scene.ratioX);
    scene.top=(int)round(frame.y*scene.ratioY);
    cairo_save(pen);
    clip(frame);
    cairo_translate(pen,frame.x,frame.y);
    cairo_scale(pen,frame.w/width,frame.h/height);
    cairo_set_source_surface(pen,motionImage,0,0);
    cairo_pattern_set_filter(cairo_get_source(pen),CAIRO_FILTER_BILINEAR);
    cairo_pattern_set_extend(cairo_get_source(pen),CAIRO_EXTEND_PAD);
    cairo_paint(pen);
    cairo_restore(pen);
    return true;
}

template<typename Draw>
static bool drawMoving(Rect frame,double maximum,Draw draw) {
    if (processorCount==1 || app.touch || !(app.walk.active || app.drag==Orbit || app.drag==Pan)) {
        stopTrace();
        return drawMotion(frame,maximum,draw);
    }
    timespec start,end;
    clock_gettime(CLOCK_MONOTONIC,&start);
    scene.recording=live=glided=true;
    traced=sampled=false;
    bool valid=draw(frame) && traced;
    scene.recording=live=false;
    clock_gettime(CLOCK_MONOTONIC,&end);
    double spent=(end.tv_sec-start.tv_sec)*1000.+(end.tv_nsec-start.tv_nsec)*1e-6;
    if (simulatesQuickly()) {
        if (spent>15 || spent<10) quickSize=limit(quickSize*limit(12.5/spent,.85,1.1),900000,5500000);
    } else if (spent>38 || spent<22) liveSize=limit(liveSize*limit(30/spent,.85,1.1),260000,1500000);
    return valid;
}

template<typename Draw>
static bool develop(Rect frame,Draw draw) {
    if (scene.recording || processorCount==1) return draw(frame);
    scene.recording=true;
    traced=false;
    bool valid=draw(frame),fresh=sampled || app.walk.active;
    scene.recording=glided=false;
    if (traced && valid && (fresh || pictureSamples || app.exporting)) return true;
    bool shown=traced && valid;
    valid=draw(frame);
    sampled=valid;
    if (!valid || !shown) return valid;
    scene.recording=true;
    valid=draw(frame);
    scene.recording=false;
    return valid;
}

static int homePictures,pictureLevel;
static bool picturesWanted;

bool homePicturesWaiting() {
    if (app.menu==BrowsePlans) return designsWaiting;
    return picturesWanted && homePictures<homeStyleCount && app.model && !app.room.id && !app.walk.active;
}

bool furnishedFloor(const Plan &plan,int level) {
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor==level && enclosed(s.kind) && s.kind!=Stairs && s.kind!=Passage) return true;
    }
    return false;
}

static void prepareHomePictures(const Plan &plan,int level) {
    Appearance &look=picturedHome.appearance;
    look.finish=plan.appearance.finish;look.roof=plan.appearance.roof;
    look.cladding=plan.appearance.cladding;look.cover=plan.appearance.cover;
    if (!homeImages) homeImages=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,sampleWidth,homePictureHeight*homeStyleCount);
    if (cairo_surface_status(homeImages)!=CAIRO_STATUS_SUCCESS) {homePictures=homeStyleCount;return;}
    bool changed=!samePlan(picturedHome,plan,false) || pictureLevel!=level;
    if (!changed && homePictures>=homeStyleCount) return;
    cairo_t *original=pen;
    pen=cairo_create(homeImages);
    if (changed) {
        picturedHome=plan;pictureLevel=level;homePictures=0;
        color(0xeff2ef);cairo_paint(pen);
    }
    cairo_surface_flush(homeImages);
    unsigned long long start=now();
    while (homePictures<homeStyleCount && now()-start<25) {
        Rect frame={0,double(homePictureHeight*homePictures),sampleWidth,homePictureHeight};
        if (level<0) {
            const ExteriorStyle &style=exteriorStyles[homePictures];
            look.finish=style.finish;look.roof=style.roof;look.cladding=style.cladding;look.cover=style.cover;
        } else styleHome(picturedHome,(Palette)homePictures);
        bool drawn=modelScene(picturedHome,fmax(level,0),level<0 ? HouseExterior : FloorCutaway,true,frame);
        if (level>=0) picturedHome.spaces=plan.spaces;
        homePictures=drawn ? homePictures+1 : homeStyleCount;
    }
    cairo_destroy(pen);
    pen=original;
}

void drawHomePicture(Rect r,int index) {
    if (homeImages) drawSample(r,homeImages,homePictureHeight,index);
}

bool quickModel(const Plan &plan,int level,ModelView mode) {return modelScene(plan,level,mode,false,app.view.canvas);}

bool drawModel(const Plan &plan,int level,ModelView mode,bool miniature) {
    if (miniature) {
        cairo_surface_t *out=cairo_get_target(pen);
        Rect frame={0,0,(double)cairo_image_surface_get_width(out),(double)cairo_image_surface_get_height(out)};
        return modelScene(plan,level,mode,true,frame);
    }
    if (!app.exporting) {
        bool outside=exteriorView(mode);
        bool trial=app.menu==HouseIdeas;
        picturesWanted=!app.room.id && (outside ? plan.spaces.count && !flat(plan.plot) && !(app.touch ? app.exteriorColours : trial) :
                                                  !trial && mode==FloorCutaway && furnishedFloor(plan,level));
        if (picturesWanted && !movingScene()) prepareHomePictures(plan,outside ? -1 : level);
    }
    auto draw=[&](Rect frame){return modelScene(plan,level,mode,false,frame);};
    if (!movingScene() || app.exporting) return develop(app.view.canvas,draw);
    return drawMoving(app.view.canvas,app.touch ? 412000 : 865000,draw);
}

void drawPlotDistances(const Plot &plot,Rect frame) {
    if (!scene.samples || app.exporting) return;
    Point corners[6];
    int count=outline(plot,false,corners);
    Rect placed[6];
    int used=0;
    bool compact=frame.w<660;
    double font=compact ? 11 : 13;
    Rect person={};
    if (!scene.perspective) {
        double w=personHeight*scene.scale*.45/scene.ratioX;
        double h=personHeight*scene.scale/scene.ratioY;
        person={(scene.left+scene.offsetX)/scene.ratioX-w*.5,(scene.top+scene.offsetY)/scene.ratioY-h*.5,w,h};
    }
    auto covered=[&](Rect box) {
        if (overlaps(box,app.walk.mapBounds)) return true;
        if (!scene.perspective && overlaps(box,person)) return true;
        for (int i=0;i<app.targetCount;++i)
            if (overlaps(box,app.targets[i].r)) return true;
        if (app.touch && overlaps(box,{17,bottom(frame)-146,122,122})) return true;
        if (app.touch && !app.walk.follow && !app.walk.moved &&
            overlaps(box,{right(frame)-163,bottom(frame)-106,153,30})) return true;
        for (int j=0;j<used;++j) if (overlaps(box,placed[j])) return true;
        return false;
    };
    for (int i=0;i<count;++i) {
        Point a=corners[i],b=corners[(i+1)%count];
        Vertex point=projectRelative((a.x+b.x)*.5-scene.centerX,(a.y+b.y)*.5-scene.centerY,.03-scene.centerZ);
        if (scene.perspective) {
            if (point.z<.1) continue;
            point=onScreen(point);
        }
        double x=(scene.left+point.x)/scene.ratioX,y=(scene.top+point.y)/scene.ratioY;
        if (!contains(inset(frame,4),{x,y}) || covered({x-4,y-4,8,8})) continue;
        char length[40],title[36]={};
        siteLength(length,sizeof(length),hypot(a.x-b.x,a.y-b.y));
        bool boundary=plot.shape!=Corner && layoutBoundary(plot,i);
        if (plot.shape!=Corner) {
            int number=plot.surroundings[i].plotNumber;
            if (boundary) snprintf(title,sizeof(title),"Layout edge");
            else if (plot.sides[i]!=Road && number) snprintf(title,sizeof(title),"By plot %d",number);
            else snprintf(title,sizeof(title),"%s",sideNames[i]);
        }
        double width=fmax(textWidth(length,font+1,true),textWidth(title,font,true))+18;
        double height=title[0] ? 2*font+13 : font+12;
        double shift=limit((x-midX(frame))*.2,-22,22);
        double left=limit(x+shift-width*.5,frame.x+5,right(frame)-width-5);
        double offset=scene.perspective && !compact ? 26 : 15;
        bool below=y>frame.y+frame.h*(scene.perspective ? .5 : .63);
        double above=y-offset-height,under=y+offset;
        double gap=frame.h<360 ? 9 : offset;
        double start=x-gap-width,end=x+gap;
        Point vertical={left,below ? under : above};
        Point horizontal={x>midX(frame) ? end : start,y-height*.5};
        double dx=b.x-a.x,dy=b.y-a.y;
        bool side=!scene.perspective && fabs(dx*scene.cosine-dy*scene.sine)<fabs(dx*scene.sine+dy*scene.cosine);
        Point candidates[]={side ? horizontal : vertical,side ? vertical : horizontal,
                            {left,below ? above : under},{x>midX(frame) ? start : end,y-height*.5},
                            {x-width*.5,above},{x-width*.5,under},
                            {horizontal.x,y-height},{horizontal.x,y}};
        Rect r={};
        for (Point origin:candidates) {
            Rect box={origin.x,origin.y,width,height};
            if (box.x<frame.x+4 || right(box)>right(frame)-4 || box.y<frame.y+4 || bottom(box)>bottom(frame)-4) continue;
            if (covered(inset(box,-5))) continue;
            r=box;
            break;
        }
        if (!r.w) continue;
        placed[used++]=r;
        Color tint=boundary ? 0xac382b : pine;
        line(x,y,midX(r),midY(r),paper,3);
        line(x,y,midX(r),midY(r),tint,1.35);
        circle(x,y,3.7,paper);
        circle(x,y,2.4,tint);
        fill(r,paper,4);
        border(r,tint,1,4);
        if (title[0]) label(title,midX(r),r.y+font*.5+5,font,tint,true,.5);
        label(length,midX(r),bottom(r)-font*.5-6,font+1,ink,true,.5);
    }
}

static bool floorPicture(const Plan &plan,int level,cairo_surface_t *out,Rect frame,Point origin,double scale) {
    if (!prepareScene(out,frame)) return false;
    scene.perspective=false;
    scene.light=Daylight;
    scene.sine=0;scene.cosine=1;scene.rise=1;scene.run=0;
    scene.centerX=scene.centerY=0;scene.centerZ=0;
    scene.scale=scale*scene.ratioX;
    scene.offsetX=(origin.x-frame.x)*scene.ratioX;scene.offsetY=(origin.y-frame.y)*scene.ratioY;
    pictureLand={(frame.x-origin.x)/scale,(frame.y-origin.y)/scale,frame.w/scale,frame.h/scale};
    scene.overhead=true;
    if (!level) plotBase(plan,true,false,true);
    drawLevel(plan,level,0);
    finishScene(plan,level ? -.56 : .02,level ? .015 : .205);
    scene.overhead=false;
    cairo_surface_mark_dirty(out);
    return true;
}

bool simulatesLight() {return processorCount>1;}

bool quickFloor(const Plan &plan,int level,cairo_surface_t *out,Rect frame,Point origin,double scale,bool rough) {
    quickPicture=rough;
    bool valid=floorPicture(plan,level,out,frame,origin,scale);
    quickPicture=false;
    return valid;
}

bool recordFloor(const Plan &plan,int level,cairo_surface_t *out,Rect frame,Point origin,double scale) {
    scene.recording=true;
    traced=false;
    bool valid=floorPicture(plan,level,out,frame,origin,scale);
    scene.recording=false;
    return valid && traced;
}

bool drawInteriorView(const Plan &plan,Rect frame) {
    const WalkView &v=app.walk;
    auto draw=[&](Rect r){return interiorScene(plan,r,v);};
    if (app.exporting || !movingScene()) return develop(frame,draw);
    return drawMoving(frame,app.touch ? 342000 : 465000,draw);
}
