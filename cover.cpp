#include "planner.h"

static double drawView(Rect r) {
    constexpr double detail=1.5;
    const View view=app.view;
    const ModelView mode=app.modelView;
    const FileType exporting=app.exporting;
    const LightMode light=app.light;
    const double azimuth=app.azimuth,elevation=app.elevation,zoom=app.modelZoom;
    const Point offset=app.modelOffset;
    bool home=flat(app.plan.plot);
    cairo_surface_t *picture=cairo_image_surface_create(CAIRO_FORMAT_RGB24,(int)(r.w*detail),(int)(r.h*detail));
    cairo_t *page=pen;
    pen=cairo_create(picture);
    cairo_scale(pen,detail,detail);
    fill({0,0,r.w,r.h},canvas);
    app.view.canvas={0,0,r.w,r.h};
    app.modelView=home ? FloorCutaway : StreetView;
    app.exporting=ModelImage;
    app.light=Daylight;
    app.azimuth=.37+(FrontSide-app.plan.plot.mainRoad)*pi*.5;
    app.elevation=home ? .87 : .43;
    app.modelZoom=1;
    app.modelOffset={};
    if (collectingSheets()) quickModel(app.plan,0,app.modelView);
    else drawModel(app.plan,0,app.modelView);
    cairo_destroy(pen);
    pen=page;
    cairo_save(pen);
    cairo_translate(pen,r.x,r.y);
    cairo_scale(pen,1/detail,1/detail);
    cairo_set_source_surface(pen,picture,0,0);
    cairo_paint(pen);
    cairo_restore(pen);
    cairo_surface_destroy(picture);
    app.view=view;app.modelView=mode;app.exporting=exporting;app.light=light;
    app.azimuth=azimuth;app.elevation=elevation;app.modelZoom=zoom;app.modelOffset=offset;
    return bottom(r);
}

static void fact(double x,double y,const char *name,const char *value) {
    label(name,x,y,15,muted);
    label(value,x,y+25,21,ink,true,0,236);
}

void drawCover() {
    const Plan &plan=app.plan;
    const Plot &p=plan.plot;
    bool home=flat(p);
    fill({0,0,1500,1060},paper);
    double y=drawView({0,0,1500,620})+52;
    drawMark(46,y-24,44);
    label(plan.name,104,y,30,ink,true,0,420);
    double built=0;
    int beds=0,baths=0,cars=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (enclosed(s)) built+=area(s.bounds);
        beds+=s.kind==Bedroom;
        baths+=s.kind==Bath;
        cars+=s.kind==Parking;
    }
    char width[32],length[32],text[80];
    siteLength(width,sizeof(width),p.width);
    siteLength(length,sizeof(length),depth(p));
    y+=62;
    snprintf(text,sizeof(text),"%s × %s",width,length);
    fact(46,y,home ? "Flat" : "Plot",text);
    squareText(text,sizeof(text),home ? flatArea(plan) : p.area,plan.metric);
    fact(296,y,home ? "Flat area" : "Plot area",text);
    y+=72;
    squareText(text,sizeof(text),built,plan.metric);
    fact(46,y,"Built area",text);
    int roof=roofFloor(plan),floors=roof<0 ? plan.floors : roof;
    if (floors>1) snprintf(text,sizeof(text),"Ground + %d",floors-1);
    else snprintf(text,sizeof(text),"One");
    fact(296,y,"Floors",text);
    y+=72;
    snprintf(text,sizeof(text),"%d",beds);
    fact(46,y,"Bedrooms",text);
    snprintf(text,sizeof(text),"%d",baths);
    fact(171,y,"Baths",text);
    if (cars) fact(296,y,"Parking","Yes");
    int shown=plan.floors<4 ? plan.floors : 4;
    double slot=(1454-560)/double(shown);
    for (int f=0;f<shown;++f) {
        Rect r={560+f*slot,646,slot-14,286};
        miniature(plan,r,f,true);
        char title[48];
        floorTitle(title,sizeof(title),f);
        label(home ? "Floor plan" : title,midX(r),bottom(r)+20,15,ink,true,.5,r.w);
    }
    line(46,989,1454,989,edge,1.5);
    label("Concept only. Confirm boundaries, structure and local rules before you build.",46,1021,15,muted);
    label("House Planner",1454,1021,15,pine,true,1);
}
