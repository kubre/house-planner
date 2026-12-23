#include "drafting.h"
#include <time.h>

static constexpr Rect sheet={36,36,1428,988};
static constexpr double titleHeight=76;
static constexpr int scales[]={20,25,50,100,200,250,500,1000,2000};
static constexpr Color black=0x111111,grey=0x4c5357;

static void sheetFrame(const char *title,int page,double ratio) {
    char number[16],scale[40];
    snprintf(number,sizeof(number),"%02d",page);
    snprintf(scale,sizeof(scale),ratio ? "1:%.0f" : "Table",ratio);
    namePage(title,scale);
    fill({0,0,1500,1060},0xffffff);
    border(sheet,black,1.8);
    double top=bottom(sheet)-titleHeight;
    line(sheet.x,top,right(sheet),top,black,1.4);
    const double columns[]={620,980,1130,1290};
    for (double x:columns) line(x,top,x,bottom(sheet),black,.7);
    auto cell=[&](double x,double w,const char *name,const char *value) {
        label(name,x+10,top+16,10,grey);
        label(value,x+10,top+45,17,black,true,0,w-20);
    };
    cell(sheet.x,620-sheet.x,"PROJECT",app.plan.name);
    label("Concept drawing. An architect and an engineer must check it before you build.",sheet.x+10,top+65,10,grey);
    cell(620,360,"DRAWING",title);
    char text[64];
    if (ratio) snprintf(text,sizeof(text),"1:%.0f at A3",ratio);
    else snprintf(text,sizeof(text),"Not to scale");
    cell(980,150,"SCALE",text);
    time_t now=time(nullptr);
    strftime(text,sizeof(text),"%d %b %Y",localtime(&now));
    cell(1130,160,"DATE",text);
    cell(1290,right(sheet)-1290,"SHEET",number);
    label(app.plan.metric ? "Dimensions in mm. Levels in m." : "Dimensions in feet and inches.",1300,top+65,10,grey);
}

static Rect pageExtent(const Draft &d) {
    Rect r=draftExtent(d);
    double scale=drawingUnitsPerFoot/d.ratio;
    return {r.x*scale,r.y*scale,r.w*scale,r.h*scale};
}

template<typename Build>
static bool fitDraft(Draft &d,double width,double height,int smallest,Build build) {
    for (int ratio:scales) {
        if (ratio<smallest) continue;
        d.ratio=ratio;
        d.lines.count=d.arcs.count=d.areas.count=d.notes.count=0;
        build(d);
        Rect r=pageExtent(d);
        if (r.w<=width && r.h<=height) return true;
    }
    return false;
}

static void placeDraft(const Draft &d,Rect frame) {
    Rect r=pageExtent(d);
    drawDraft(d,{midX(frame)-midX(r),midY(frame)-midY(r)});
}

static void northArrow(double x,double y) {
    const SunStudy &sun=app.plan.plot.sun;
    if (!sun.northSet) {
        label("North not set",x+34,y,13,grey,false,1);
        return;
    }
    double angle=sun.north*pi/180;
    auto at=[&](double u,double v) {return Point{x+u*cos(angle)-v*sin(angle),y+u*sin(angle)+v*cos(angle)};};
    ring(x,y,25,black,1);
    Point left[]={at(0,-25),at(-9,16),at(0,9)},half[]={at(0,-25),at(9,16),at(0,9)};
    poly(left,3,black);
    poly(half,3,black,1);
    Point name=at(0,-37);
    label("N",name.x,name.y,15,black,true,.5);
}

static double tableRow(double x,double y,const double *widths,const char *const *cells,int count,bool heading) {
    double total=0;
    for (int i=0;i<count;++i) total+=widths[i];
    if (heading) fill({x,y,total,30},0xe4e7e8);
    double at=x;
    for (int i=0;i<count;++i) {
        label(cells[i],at+9,y+15,heading ? 12 : 13,black,heading,0,widths[i]-16);
        line(at,y,at,y+30,grey,.6);
        at+=widths[i];
    }
    line(at,y,at,y+30,grey,.6);
    line(x,y,at,y,grey,.6);
    line(x,y+30,at,y+30,grey,.6);
    return y+30;
}

static void siteDistance(char *out,int size,double feet) {
    if (app.plan.metric) siteLength(out,size,feet);
    else shortDistance(out,size,feet,false);
}

static int boundaryWindows(const Plan &plan) {
    const Plot &p=plan.plot;
    const double edges[]={0,p.width,depth(p),0};
    int count=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!enclosed(s)) continue;
        RoomWall walls[4];
        roomWindows(plan,s,walls);
        for (int side=0;side<4;++side)
            count+=walls[side].window.width && p.sides[side]!=Road && fabs(wallLine(s.bounds,side)-edges[side])<mm(500);
    }
    return count;
}

static bool openStairWindow(const Plan &plan) {
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind!=Stairs || !enclosed(s)) continue;
        RoomWall walls[4];
        roomWindows(plan,s,walls);
        for (const RoomWall &wall:walls) if (wall.window.width && wall.window.sill<storeyHeight*.5+mm(900)) return true;
    }
    return false;
}

static void areaTable(double x,double y) {
    const Plan &plan=app.plan;
    const Plot &p=plan.plot;
    BuildingUse use=buildingUse(plan);
    double unit=squareUnit(plan);
    const double widths[]={226,122,122};
    char used[32],most[32];
    auto row=[&](const char *name,const char *value,const char *allowed) {
        const char *cells[]={name,value,allowed};
        y=tableRow(x,y,widths,cells,3,false);
    };
    label("AREA STATEMENT",x,y,16,black,true);
    y+=16;
    const char *heading[]={"Item","Design","Allowed"};
    y=tableRow(x,y,widths,heading,3,true);
    snprintf(used,sizeof(used),"%.2f %s",p.area*unit,areaUnit());
    row("Plot area",used,"");
    for (int f=0;f<plan.floors;++f) {
        double total=0;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor==f && enclosed(s)) total+=area(s.bounds);
        }
        if (total<epsilon) continue;
        char name[60];
        floorTitle(name,sizeof(name),f);
        size_t length=strlen(name);
        snprintf(name+length,sizeof(name)-length,", built area");
        snprintf(used,sizeof(used),"%.2f %s",total*unit,areaUnit());
        row(name,used,"");
    }
    snprintf(used,sizeof(used),"%.1f %%",use.cover);
    snprintf(most,sizeof(most),p.coverLimit>0 ? "%.1f %%" : "No limit set",p.coverLimit);
    row("Ground coverage",used,most);
    snprintf(used,sizeof(used),"%.2f",use.ratio);
    snprintf(most,sizeof(most),p.ratioLimit>0 ? "%.2f" : "No limit set",p.ratioLimit);
    row("Floor area ratio (FSI)",used,most);
    siteDistance(used,sizeof(used),use.height);
    if (p.heightLimit>0) siteDistance(most,sizeof(most),p.heightLimit);
    else snprintf(most,sizeof(most),"No limit set");
    row("Building height",used,most);
    Rect built=builtExtent(plan);
    if (!built.w) built={0,0,p.width,depth(p)};
    const double gaps[]={built.y,p.width-right(built),depth(p)-bottom(built),built.x};
    const Side order[]={FrontSide,BackSide,LeftSide,RightSide};
    for (Side side:order) {
        char name[40];
        snprintf(name,sizeof(name),"%s open space",sideNames[side]);
        siteDistance(used,sizeof(used),gaps[side]);
        double least=requiredSetback(p,side);
        if (least>0) {
            char value[24];
            siteDistance(value,sizeof(value),least);
            snprintf(most,sizeof(most),"Min %s",value);
        } else snprintf(most,sizeof(most),"No limit set");
        row(name,used,most);
    }
    char text[120];
    if (p.place && rulebook(p.place)) {
        snprintf(text,sizeof(text),"Rules: %s",rulebookTitle(p));
        label(text,x,y+18,12,grey,false,0,470);
        y+=22;
    }
    if (int count=boundaryWindows(plan)) {
        snprintf(text,sizeof(text),count==1 ? "1 window stands on a plot line." : "%d windows stand on a plot line.",count);
        label(text,x,y+20,13,black,true,0,470);
        label("Most local rules ask for an open gap there. Check before you build.",x,y+38,12,grey,false,0,470);
    }
}

static const char *openingName(const OpeningType &t) {
    if (t.window) return t.sill>=1400 ? "High window" : t.height>=1800 ? "Tall window" : "Window";
    if (t.entrance) return "Main door";
    if (t.outside) return "Outside door";
    if (t.sliding) return "Sliding door";
    return t.form==PocketDoor ? "Pocket door" : t.form==Archway ? "Arch opening" : t.form==OpenPassage ? "Open passage" : "Framed opening";
}

static int openingSheets(int page,const Records<OpeningType> &types) {
    constexpr int capacity=26;
    const double widths[]={66,196,112,112,112,82};
    const char *heading[]={"Mark","Type","Width","Height","Sill","Number"};
    int indexes[2][64],counts[2]={};
    for (int i=0;i<types.count;++i) {
        int group=types[i].window;
        if (counts[group]<64) indexes[group][counts[group]++]=i;
    }
    for (int from=0;from<counts[0] || from<counts[1];from+=capacity) {
        sheetFrame("Door and window schedule",++page,0);
        for (int group=0;group<2;++group) {
            if (from>=counts[group]) continue;
            double x=group ? 764 : 56;
            label(group ? "WINDOWS" : "DOORS",x,72,16,black,true);
            double y=tableRow(x,88,widths,heading,6,true);
            for (int i=from;i<counts[group] && i<from+capacity;++i) {
                const OpeningType &t=types[indexes[group][i]];
                char size[3][32],mark[14],total[14];
                openingTag(mark,types,indexes[group][i]);
                shortDistance(size[0],32,mm(t.width),app.plan.metric);
                shortDistance(size[1],32,mm(t.height),app.plan.metric);
                if (t.window) shortDistance(size[2],32,mm(t.sill),app.plan.metric);
                else size[2][0]=0;
                snprintf(total,sizeof(total),"%d",t.count);
                const char *cells[]={mark,openingName(t),size[0],size[1],size[2],total};
                y=tableRow(x,y,widths,cells,6,false);
            }
        }
        label("Widths and heights are structural openings. Heights are measured from the finished floor. On the plans, an inside door without a size stands against the cross wall.",56,910,13,grey);
        if (openStairWindow(app.plan)) label(app.plan.metric ? "Windows beside stairs and landings need a fixed guard to 1000 mm above the step or landing." :
                                            "Windows beside stairs and landings need a fixed guard to 3' 6\" above the step or landing.",56,930,13,black,true);
        finishPage();
    }
    return page;
}

static void columnTable(const ColumnLayout &layout,double x,double y) {
    const Plan &plan=app.plan;
    Records<ColumnType> types;
    columnTypes(layout,types);
    const double widths[]={60,166,160,84};
    const char *heading[]={"Mark","Size","Holds up to","Number"};
    label("COLUMNS",x,y,16,black,true);
    y=tableRow(x,y+16,widths,heading,4,true);
    for (int i=0;i<types.count && i<16;++i) {
        char mark[14],sides[2][32],size[72],floor[60],total[14];
        snprintf(mark,sizeof(mark),"C%d",i+1);
        shortDistance(sides[0],32,mm(types[i].width),plan.metric);
        shortDistance(sides[1],32,mm(types[i].length),plan.metric);
        snprintf(size,sizeof(size),"%s x %s",sides[0],sides[1]);
        floorTitle(floor,sizeof(floor),types[i].top);
        snprintf(total,sizeof(total),"%d",types[i].count);
        const char *cells[]={mark,size,floor,total};
        y=tableRow(x,y,widths,cells,4,false);
    }
    label("Dashed boxes are beams. Grey is the floor above.",x,y+20,12,grey,false,0,470);
    label("Columns stand on the grid lines. A shift is written beside the mark.",x,y+108,12,grey,false,0,470);
    label("Above the floor named in the table, walls carry the load.",x,y+88,12,black,true,0,470);
    label("These are concept positions. A structural engineer must",x,y+44,12,black,true,0,470);
    label("design the columns, beams, steel and foundations.",x,y+61,12,black,true,0,470);
}

static int finishSheets(int page) {
    constexpr int capacity=26,columns=10;
    const double widths[columns]={52,196,170,140,198,136,122,116,116,142};
    const char *heading[]={"No.","Room","Floor","Walls","Feature wall","Woodwork","Worktop","Wall tiles","Metal","Ceiling light"};
    const char *floors[]={"","Light oak planks","Dark oak planks","Limestone tiles","Marble tiles","Terrazzo"};
    const char *paints[]={"Off-white","Chalk","Sand","Celadon","Mist","Rose"};
    const char *features[]={"","Moss paint","Blue paint","Clay paint","Oak slats","Limestone"};
    const char *tops[]={"To match","Quartz","Granite","Wood","Terrazzo"},*tiles[]={"To match","Jade","Marble","Clay","Navy"};
    const char *metals[]={"To match","Chrome","Brass","Matt black"};
    const char *lamps[]={"","Downlights","Woven shade","Globe cluster","Linear pendant"};
    const Plan &plan=app.plan;
    int row=0;
    double y=0;
    for (int f=0;f<plan.floors;++f) for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=f || !enclosed(s.kind) || s.kind==Stairs) continue;
        const Decor &d=s.decor;
        bool fitted=hasFittings(s.kind);
        char reference[12],name[96],level[48];
        snprintf(reference,sizeof(reference),"%02d",s.id);
        floorTitle(level,sizeof(level),f);
        if (plan.floors>1) snprintf(name,sizeof(name),"%s, %s",spaceName(s),level);
        else snprintf(name,sizeof(name),"%s",spaceName(s));
        const char *texts[]={reference,name,d.floor ? floors[d.floor] : tiledFloor(s.kind,d.floor) ? "Tiles to match" : "Oak planks",
                             paints[d.paint],"",materials[d.palette].name,fitted ? tops[d.worktop] : "",fitted ? tiles[d.tile] : "",
                             fitted ? metals[d.metal] : "",lamps[ceilingLamp(s)]};
        Color colours[]={0,0,floorMaterial(s),wallPaint(s),0,materials[d.palette].cabinet,
                         worktopColor(d.worktop,d.palette),tileColor(d.tile,d.palette),hardwareColor(d.metal,d.palette)};
        int side=0;
        while (side<4 && !d.finishes[side]) ++side;
        do {
            if (row%capacity==0) {
                if (row) finishPage();
                sheetFrame("Finishes schedule",++page,0);
                label("FINISHES",56,72,16,black,true);
                y=tableRow(56,88,widths,heading,columns,true);
            }
            ++row;
            char feature[96];
            if (side<4) {
                snprintf(feature,sizeof(feature),"%s, %s",features[d.finishes[side]],sideNames[side]);
                texts[4]=feature;
                colours[4]=wallColor(s,d.finishes[side]);
            }
            const char *cells[columns];
            double at=56;
            for (int j=0;j<columns;++j) {
                bool sample=j>1 && j<9 && texts[j][0];
                cells[j]=sample ? "" : texts[j];
                if (sample) {
                    Rect swatch={at+9,y+8,14,14};
                    fill(swatch,colours[j]);
                    border(swatch,grey,.6);
                    label(texts[j],at+30,y+15,13,black,false,0,widths[j]-36);
                }
                at+=widths[j];
            }
            y=tableRow(56,y,widths,cells,columns,false);
            for (int j=1;j<columns;++j) texts[j]="";
            while (++side<4 && !d.finishes[side]) {}
        } while (side<4);
    }
    if (!row) return page;
    label("Room numbers match the coloured plans. \"To match\" means the colour shown. Choose the exact product and shade from samples.",56,y+22,13,grey);
    finishPage();
    return page;
}

static int quantitySheet(int page) {
    struct Item {const char *name;double Quantities::*amount;int power;bool structure;};
    static constexpr Item items[]={
        {"Walls",&Quantities::wallVolume,3,false},{"Inside wall faces",&Quantities::insideWall,2,false},
        {"Outside wall faces",&Quantities::outsideWall,2,false},{"Ceilings",&Quantities::ceiling,2,false},
        {"Floors, dry rooms",&Quantities::dryFloor,2,false},{"Floors, kitchen and wet rooms",&Quantities::wetFloor,2,false},
        {"Floors, stairs",&Quantities::stairFloor,2,false},{"Floors, balconies and terraces",&Quantities::openFloor,2,false},
        {"Windows",&Quantities::window,2,false},{"Railings",&Quantities::railing,1,false},
        {"Slab above",&Quantities::slab,2,true},{"Columns",&Quantities::columnVolume,3,true},
        {"Plot wall, length",&Quantities::plotWallLength,1,true},{"Plot wall",&Quantities::plotWallVolume,3,true}
    };
    constexpr int most=8;
    const Plan &plan=app.plan;
    int floors=plan.floors<=most ? plan.floors : 0;
    Quantities measured[most];
    double totals[sizeof(items)/sizeof(items[0])]={},widths[most+3];
    char names[most][60],values[most+1][24];
    const char *cells[most+3]={"Item","Unit"};
    widths[0]=270;widths[1]=66;
    for (int f=0;f<plan.floors;++f) {
        const Quantities q=measureFloor(plan,f);
        if (f<floors) {
            measured[f]=q;
            floorTitle(names[f],sizeof(names[f]),f);
            cells[f+2]=names[f];
        }
        int index=0;
        for (const Item &item:items) totals[index++]+=q.*item.amount;
    }
    for (int i=0;i<=floors;++i) widths[i+2]=118;
    cells[floors+2]="Total";
    sheetFrame("Quantities",++page,0);
    label("QUANTITIES",56,72,16,black,true);
    double y=tableRow(56,88,widths,cells,floors+3,true);
    int index=0;
    for (const Item &item:items) {
        double total=totals[index++];
        if (total<epsilon || (item.structure && flat(plan.plot))) continue;
        double unit=plan.metric ? pow(.3048,item.power) : 1;
        cells[0]=item.name;
        cells[1]=item.power==3 ? (plan.metric ? "m³" : "ft³") : item.power==2 ? areaUnit() : plan.metric ? "m" : "ft";
        for (int i=0;i<=floors;++i) {
            double amount=i<floors ? measured[i].*item.amount : total;
            snprintf(values[i],sizeof(values[i]),amount<epsilon ? "-" : "%.1f",amount*unit);
            cells[i+2]=values[i];
        }
        y=tableRow(56,y,widths,cells,floors+3,false);
    }
    label("Measured from this design. Door and window openings are taken out. Waste is not added.",56,y+22,13,grey);
    label("Beams, foundations, steel, roof covering, roof edge walls, gates and services are not included.",56,y+42,13,grey);
    finishPage();
    return page;
}

int drawingSheets(int page) {
    const Plan &plan=app.plan;
    if (!plan.spaces.count) return page;
    constexpr Rect body={sheet.x+18,sheet.y+14,sheet.w-36,sheet.h-titleHeight-28};
    Draft d;
    bool home=flat(plan.plot);
    if (!home && fitDraft(d,body.w-520,body.h,50,[&](Draft &out) {siteDraft(out,plan);})) {
        sheetFrame("Site plan and area statement",++page,d.ratio);
        placeDraft(d,{body.x,body.y,body.w-500,body.h});
        areaTable(right(body)-476,body.y+150);
        northArrow(right(body)-50,body.y+58);
        finishPage();
    }
    Records<OpeningType> types;
    openingTypes(plan,types);
    for (int f=0;f<plan.floors;++f) {
        char title[64];
        floorTitle(title,sizeof(title),f);
        size_t length=strlen(title);
        snprintf(title+length,sizeof(title)-length," plan");
        if (!fitDraft(d,body.w,body.h,50,[&](Draft &out) {floorDraft(out,plan,f,types);})) continue;
        sheetFrame(title,++page,d.ratio);
        placeDraft(d,body);
        northArrow(right(body)-34,body.y+48);
        finishPage();
    }
    if (!home) {
        ColumnLayout layout;
        supportColumns(plan,layout);
        if (layout.columns.count && fitDraft(d,body.w-520,body.h,50,[&](Draft &out) {columnDraft(out,plan,layout);})) {
            sheetFrame("Column layout",++page,d.ratio);
            placeDraft(d,{body.x,body.y,body.w-500,body.h});
            columnTable(layout,right(body)-476,body.y+150);
            northArrow(right(body)-50,body.y+58);
            finishPage();
        }
        for (int i=0;i<2;++i) {
            if (!fitDraft(d,body.w,body.h,50,[&](Draft &out) {sectionDraft(out,plan,i);}) || !d.lines.count) continue;
            char title[32];
            snprintf(title,sizeof(title),"Section %c-%c",'A'+i,'A'+i);
            sheetFrame(title,++page,d.ratio);
            placeDraft(d,body);
            finishPage();
        }
        const Side order[]={FrontSide,RightSide,BackSide,LeftSide};
        Draft views[4];
        for (int ratio:scales) {
            if (ratio<50) continue;
            Rect extents[4];
            double widest=0,pairs[2],tallest=0,heights[2];
            for (int i=0;i<4;++i) {
                views[i]={};
                views[i].ratio=ratio;
                elevationDraft(views[i],plan,order[i]);
                extents[i]=pageExtent(views[i]);
                widest=fmax(widest,extents[i].w);
                tallest=fmax(tallest,extents[i].h);
            }
            for (int i=0;i<2;++i) {
                pairs[i]=extents[2*i].w+extents[2*i+1].w;
                heights[i]=fmax(extents[2*i].h,extents[2*i+1].h);
            }
            bool paired=fmax(pairs[0],pairs[1])<=body.w-30 && tallest<=body.h;
            bool together=paired && heights[0]+heights[1]<=body.h-24;
            if (!paired && (ratio<100 || widest>body.w || tallest>body.h)) continue;
            double spare=body.h-heights[0]-heights[1];
            for (int i=0;i<4;++i) {
                if (!i || !paired || (i==2 && !together)) {
                    char title[40];
                    if (together) snprintf(title,sizeof(title),"Elevations");
                    else if (paired) snprintf(title,sizeof(title),"%s and %s elevations",sideNames[order[i]],i ? "left" : "right");
                    else snprintf(title,sizeof(title),"%s elevation",sideNames[order[i]]);
                    sheetFrame(title,++page,ratio);
                }
                Rect frame=body;
                if (paired) {
                    double gap=(body.w-pairs[i/2])/3;
                    frame.x+=i%2 ? 2*gap+extents[i-1].w : gap;
                    frame.w=extents[i].w;
                }
                if (together) {
                    frame.y+=spare*(i/2 ? .67 : .33)+i/2*heights[0];
                    frame.h=heights[i/2];
                }
                placeDraft(views[i],frame);
                if (!paired || i==3 || (i==1 && !together)) finishPage();
            }
            break;
        }
    }
    return quantitySheet(finishSheets(openingSheets(page,types)));
}

bool writeCad(FILE *file) {
    const Plan &plan=app.plan;
    cairo_surface_t *surface=cairo_image_surface_create(CAIRO_FORMAT_A8,1,1);
    cairo_t *previous=pen;
    pen=cairo_create(surface);
    Records<OpeningType> types;
    openingTypes(plan,types);
    Draft d;
    double left=0;
    beginExchange(file);
    auto add=[&](double ratio,auto build) {
        d.ratio=ratio;
        d.lines.count=d.arcs.count=d.areas.count=d.notes.count=0;
        build();
        if (d.lines.count) left=addExchange(file,d,left);
    };
    bool home=flat(plan.plot);
    if (!home) add(100,[&] {siteDraft(d,plan);});
    for (int f=0;f<plan.floors;++f) add(50,[&] {
        char title[64];
        floorTitle(title,sizeof(title),f);
        size_t length=strlen(title);
        snprintf(title+length,sizeof(title)-length," plan");
        floorDraft(d,plan,f,types);
        drawingTitle(d,title);
    });
    if (!home) {
        ColumnLayout layout;
        supportColumns(plan,layout);
        if (layout.columns.count) add(50,[&] {
            columnDraft(d,plan,layout);
            drawingTitle(d,"Column layout");
        });
        for (int i=0;i<2;++i) add(50,[&] {sectionDraft(d,plan,i);});
        const Side order[]={FrontSide,RightSide,BackSide,LeftSide};
        for (Side side:order) add(50,[&] {elevationDraft(d,plan,side);});
    }
    endExchange(file);
    cairo_destroy(pen);
    cairo_surface_destroy(surface);
    pen=previous;
    return !ferror(file);
}
