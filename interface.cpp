#include "planner.h"
#include "fittings.h"
#include "model.h"

void button(Rect r, Action action, int value, Icon glyph, const char *title,
            bool active, bool solid, bool framed, const char *tip) {
    bool hover=contains(r,app.mouse);
    bool disabled=action==None;
    Color c=disabled ? 0xbcc7c1 : solid ? paper : active ? pine : ink;
    if (solid || active || hover || framed) {
        fill(r,solid ? (hover ? 0x005563 : pine) : active ? mint : hover && !disabled ? 0xeaf0f3 : paper,3);
        if (framed && !solid) border(r,active || (hover && !disabled) ? pine : edge,1,3);
    }
    bool hasText=title && title[0];
    double offset=hasText && glyph!=NoIcon ? fmin(textWidth(title,13,true),r.w-36)/2+3 : 0;
    icon(glyph,midX(r)-offset,midY(r),c,18);
    if (hasText) label(title,midX(r)+(glyph!=NoIcon ? 11 : 0),midY(r),13,c,true,.5,r.w-(glyph!=NoIcon ? 34 : 10));
    target(r,action,value,tip);
}

static void field(Rect r, Field id, const char *title, double value, const char *suffix, const char *words=nullptr) {
    bool active=app.field==id;
    if (title) label(title,r.x,r.y-15,12.5,muted,true);
    fill(r,active ? 0xfbfffc : 0xfafbf9,8);
    border(r,active || contains(r,app.mouse) ? pine : 0xd9e1dc,active ? 1.7 : 1,8);
    char buffer[48];
    number(buffer,sizeof(buffer),value,2);
    const char *string=active ? app.input : words ? words : buffer;
    if (active && lengthField(id) && strspn(app.input,"0123456789. ")!=strlen(app.input)) suffix=nullptr;
    double suffixWidth=suffix ? textWidth(suffix,13)+10 : 0;
    double max=r.w-suffixWidth-23;
    double size=id==Area ? 18 : 15;
    if (active) {
        double length=fmin(max,textWidth(string,size,true));
        if (app.replace) fill({r.x+10,midY(r)-11,length+4,22},0xc7e8db,3);
        else line(r.x+13+length,midY(r)-10,r.x+13+length,midY(r)+10,pine,1.4);
    }
    label(string,r.x+12,midY(r),size,ink,true,0,max);
    if (suffix) label(suffix,right(r)-12,midY(r),13,muted,false,1);
    target(r,EditField,id);
}

static void landField(Rect r,Field id,const char *title,double feet) {
    char length[36];
    lengthText(length,sizeof(length),feet,app.plan.metric);
    field(r,id,title,0,app.field==id ? lengthUnit() : nullptr,length);
}

void itemLengthField(Rect r,Field id,double value) {
    if (app.field==id) {
        field(r,id,nullptr,0,nullptr);
        return;
    }
    char length[36];
    shortDistance(length,sizeof(length),value,walkPlan().metric);
    button(r,EditField,id,r.w>107 ? PencilIcon : NoIcon,length,false,false,true,"Set exact size");
}

static void checkbox(double x, double y, double w, bool checked, const char *title, Action action) {
    fill({x,y-10,20,20},checked ? pine : paper,6);
    border({x,y-10,20,20},checked ? pine : 0xc5d2ca,1.3,6);
    if (checked) icon(CheckIcon,x+10,y,paper,15);
    label(title,x+30,y,14,ink,false,0,w-30);
    target({x-2,y-16,w+4,32},action);
}

static void units(double x, double y) {
    fill({x,y-16,101,32},canvas,3);
    for (int i=0;i<2;++i) {
        Rect tab={x+3+i*47.5,y-14,47.5,28};
        if (app.plan.metric==i) {fill(tab,paper,3);border(tab,edge,1,3);}
        label(i ? "m²" : "ft²",midX(tab),midY(tab),14,app.plan.metric==i ? pine : muted,true,.5);
        target(tab,i ? SetMetres : SetFeet);
    }
}

static void choice(Rect r, int index, bool active) {
    const char *names[]={"Square","Wide","Deep","Tapered","L-shape"};
    bool hover=contains(r,app.mouse);
    fill(r,active ? mint : hover ? canvas : paper,3);
    border(r,active || hover ? pine : edge,active ? 1.5 : 1,3);
    double x=midX(r),y=r.y+(r.h-20)/2;
    double w=index==0 ? 26 : index==2 ? 21 : 37;
    double h=index==2 ? (r.h<65 ? 27 : 32) : index==1 ? 21 : 26;
    Point points[6]={{x-w/2,y-h/2},{x+w/2,y-h/2},{x+w/2,y+h/2},{x-w/2,y+h/2}};
    if (index==3) {points[0].x+=7;points[1].x-=7;}
    if (index==4) {
        points[1]={x+1,y-13};points[2]={x+1,y-1};points[3]={x+w/2,y-1};
        points[4]={x+w/2,y+13};points[5]={x-w/2,y+13};
    }
    poly(points,index==4 ? 6 : 4,active ? 0x9accd1 : 0xd4e1e6);
    poly(points,index==4 ? 6 : 4,active ? pine : 0x5c7681,1.65);
    label(names[index],x,bottom(r)-(r.h<65 ? 12 : 16),13,active ? pine : ink,true,.5);
    target(r,ChooseProportions,index);
}

static double shapeButtons(double x, double y, double w, double tileHeight, const Plot &p) {
    double ratio=p.width/depth(p);
    int activeShape=p.shape==Corner ? 4 : p.shape==Taper ? 3 : ratio>1.05 ? 1 : ratio<.95 ? 2 : 0;
    for (int i=0;i<3;++i) choice({x+i*(w+9)/3,y,(w-18)/3,tileHeight},i,i==activeShape);
    y+=tileHeight+9;
    for (int i=0;i<2;++i) choice({x+i*(w+9)/2,y,(w-9)/2,tileHeight},i+3,i+3==activeShape);
    return y+tileHeight;
}

static double flatPanel(double x,double y,double w) {
    const Plot &p=app.plan.plot;
    double u=unit(app.plan),third=(w-16)/3;
    label("Flat size",x,y+14,18,ink,true);
    units(x+w-101,y+14);
    y+=68;
    landField({x,y,third,42},Width,"Width",p.width);
    landField({x+third+8,y,third,42},Depth,"Depth",depth(p));
    field({x+2*(third+8),y,third,42},Area,"Area",p.area*u*u,areaUnit());
    y+=50;
    const int feet[]={450,650,900,1200},metres[]={40,60,85,110};
    char value[36];
    for (int i=0;i<4;++i) {
        int amount=app.plan.metric ? metres[i] : feet[i];
        snprintf(value,sizeof(value),"%d",amount);
        button({x+i*(w+7)/4,y,(w-21)/4,30},ChooseArea,amount,NoIcon,value,fabs(p.area*u*u-amount)<epsilon,false,true);
    }
    y+=46;
    line(x,y,x+w,y,edge);y+=21;
    label("SHAPE",x,y,11.5,muted,true);
    if (p.shape==Corner) button({x+w-143,y-15,143,30},PickCorner,(p.corner+1)%4,RotateIcon,"Move corner",true);
    y=shapeButtons(x,y+21,w,54,p)+21;
    if (p.shape!=Rectangle) {
        double half=(w-12)/2;
        y+=18;
        field({x,y,p.shape==Corner ? half : w,38},CutWidth,p.shape==Corner ? "Cut width" : "Narrow back by",p.cutWidth*100,"%");
        if (p.shape==Corner) field({x+half+12,y,half,38},CutDepth,"Cut depth",p.cutDepth*100,"%");
        y+=56;
    }
    line(x,y,x+w,y,edge);
    const int sides[]={BackSide,LeftSide,RightSide,FrontSide};
    for (int row=0;row<2;++row) {
        y+=21;
        label(row ? "SHARED WALLS" : "MAIN DOOR SIDE",x,y,11.5,muted,true);
        if (row) label("No windows here",x+w,y,12.5,muted,false,1);
        y+=17;
        for (int i=0;i<4;++i) {
            int side=sides[i];
            bool door=p.sides[side]==Road;
            Rect r={x+i*(w+7)/4,y,(w-21)/4,34};
            button(r,row && door ? None : row ? FlatWall : FlatEntrance,side,NoIcon,sideNames[side],
                   row ? p.sides[side]==Neighbour : door,false,true);
        }
        y+=39;
    }
    y+=10;
    button({x,y,w,38},QuickAdd,Cutout,PlotIcon,"Cut out a part",false,false,true,"Mark a part that is not yours, such as a lift or a duct");
    y+=46;
    double inside=flatArea(app.plan);
    if (inside<p.area) {
        char text[70];
        squareText(value,sizeof(value),inside,app.plan.metric);
        snprintf(text,sizeof(text),"%s without the cut-outs",value);
        label(text,x,y+8,13,muted);
        y+=24;
    }
    return y;
}

static double landPanel(double x, double y, double w) {
    Plot p=app.plan.plot;
    double u=unit(app.plan);
    bool compact=app.view.canvas.h<748;
    bool small=app.view.canvas.h<690;
    double half=(w-12)/2;
    label("Your land",x,y+14,18,ink,true);
    units(x+w-101,y+14);
    y+=62;
    landField({x,y,half,42},Width,"Width",p.width);
    landField({x+half+12,y,half,42},Depth,"Depth",depth(p));
    y+=52;
    Rect box={x,y,w,42};
    bool active=app.field==Area;
    fill(box,active ? paper : 0xf8fafb,3);
    border(box,active || contains(box,app.mouse) ? pine : 0xbfcbd3,active ? 1.6 : 1,3);
    char value[36];
    number(value,sizeof(value),p.area*u*u,3);
    const char *content=active ? app.input : value;
    double length=fmin(w-72,textWidth(content,21,true));
    if (active && app.replace) fill({x+13,midY(box)-17,length+5,34},0xbae4d2,4);
    if (active && !app.replace) line(x+17+length,midY(box)-15,x+17+length,midY(box)+15,pine,2);
    label(content,x+15,midY(box),21,ink,true,0,w-72);
    if (!active) label("Area",x+w-46,midY(box),13,muted,false,1);
    label(areaUnit(),x+w-16,midY(box),15,muted,false,1);
    target(box,EditField,Area);
    y+=49;
    int feet[]={900,1200,1500,2400},metres[]={80,100,150,200};
    for (int i=0;i<4;++i) {
        int amount=app.plan.metric ? metres[i] : feet[i];
        snprintf(value,sizeof(value),"%d",amount);
        Rect r={x+i*(w+7)/4,y,(w-21)/4,30};
        button(r,ChooseArea,amount,NoIcon,value,fabs(p.area*u*u-amount)<epsilon,false,true);
    }
    y+=46;
    line(x,y,x+w,y,edge);y+=21;
    label("LAND SHAPE",x,y,11.5,muted,true);
    if (p.shape==Corner) button({x+w-143,y-15,143,30},PickCorner,(p.corner+1)%4,RotateIcon,"Move corner",true);
    else {
        icon(LockIcon,x+w-86,y,pine,15);
        label("Area fixed",x+w,y,13,pine,true,1);
    }
    y+=compact ? 21 : 23;
    y=shapeButtons(x,y,w,compact ? 54 : 60,p)+(small ? 23 : 21);
    label("Deeper",x,y+(small ? 0 : 6),13,muted,true);
    label("Wider",x+w,y+(small ? 0 : 6),13,muted,true,1);
    if (!small) y+=34;
    double inset=small ? 60 : 8;
    app.slider={x+inset,y-14,w-2*inset,28};
    double pos=app.slider.x+app.slider.w*aspectPosition(p);
    fill({app.slider.x,y-3,app.slider.w,6},0xe2e9e3,3);
    fill({app.slider.x,y-3,pos-app.slider.x,6},pine,3);
    circle(pos,y,8,paper);ring(pos,y,7.5,pine,2.5);
    target({app.slider.x-8,y-16,app.slider.w+16,32},AdjustProportions);
    y+=small ? 21 : 33;
    if (p.shape!=Rectangle) {
        y+=12;
        field({x,y,p.shape==Corner ? half : w,38},CutWidth,p.shape==Corner ? "Cut width" : "Narrow back by",p.cutWidth*100,"%");
        if (p.shape==Corner) field({x+half+12,y,half,38},CutDepth,"Cut depth",p.cutDepth*100,"%");
        y+=50;
    }
    return y;
}

void setbackModes(Rect r) {
    const char *names[]={"Enforce","Warn","No rules"};
    const char *tips[]={"Stop anything outside the rules","Allow it and mark it","Build anywhere on your land"};
    double width=(r.w-8)/3;
    for (int i=0;i<3;++i) {
        bool active=app.plan.plot.setbackMode==i;
        button({r.x+i*(width+4),r.y,width,r.h},ChooseSetbackMode,i,NoIcon,names[i],false,active,!active,tips[i]);
    }
}

void sizeText(char *text,int size,double width,double depth) {
    if (app.plan.metric) {
        snprintf(text,size,"%.2f × %.2f m",width*metresPerFoot,depth*metresPerFoot);
        return;
    }
    char across[32],down[32];
    lengthText(across,sizeof(across),width,false);
    lengthText(down,sizeof(down),depth,false);
    snprintf(text,size,"%s × %s",across,down);
}

double houseForms(double x,double y,double w) {
    const char *names[]={"Detached",w<330 ? "Semi-detached" : "Semi","Row house","Old town"};
    const char *tips[]={"Open space on every side","Shares one side wall","Shares both side walls","In the crowded old part of town"};
    int choices=houseFormChoices(app.plan.plot),count=0;
    for (int i=0;i<houseFormCount;++i) if (choices&(1<<i)) ++count;
    if (!count) return y;
    int columns=w<330 ? 2 : count,placed=0;
    double width=(w+4)/columns;
    for (int i=0;i<houseFormCount;++i) {
        if (!(choices&(1<<i))) continue;
        button({x+placed%columns*width,y+placed/columns*39,width-4,35},ChooseHouseForm,i,NoIcon,names[i],
               app.plan.plot.form==i,false,true,tips[i]);
        ++placed;
    }
    return y+(placed+columns-1)/columns*39;
}

void sharedWall(Rect r) {
    const Plot &p=app.plan.plot;
    int shared=sharedSide(p),first=p.mainRoad%2 ? BackSide : LeftSide;
    label(p.surroundings[shared].plotMinimum<epsilon ? "Shared wall" : "Smaller gap",r.x,midY(r),14,ink,true);
    double width=(r.w-100)/2;
    for (int i=0;i<2;++i) {
        int side=i ? (first+2)%4 : first;
        button({r.x+100+i*width,r.y,width-(i ? 0 : 4),r.h},ShareSide,side,NoIcon,sideNames[side],shared==side,false,true,
               "Choose the side that touches your neighbour");
    }
}

double wrappedText(const char *text,double x,double y,double w,double size,Color c) {
    char part[80]="";
    while (*text) {
        size_t word=strcspn(text," "),used=strlen(part);
        char longer[148];
        snprintf(longer,sizeof(longer),"%.79s%s%.*s",part,used ? " " : "",word<64 ? (int)word : 64,text);
        if (used && textWidth(longer,size)>w) {
            label(part,x,y,size,c);
            y+=size+5;
            part[0]=0;
            continue;
        }
        snprintf(part,sizeof(part),"%.79s",longer);
        text+=word;
        while (*text==' ') ++text;
    }
    label(part,x,y,size,c);
    return y+size+5;
}

static double placeChecks(double x,double y,double w) {
    const Plan &plan=app.plan;
    const Plot &p=plan.plot;
    PlaceRules rules=placeRules(plan);
    BuildingUse use=buildingUse(plan);
    char text[80],a[32],b[32];
    if (rules.outside) y=wrappedText("This rulebook gives no gaps for this plot, road or height. Ask your local authority.",x,y+6,w,12.5,warning)+6;
    bool over=p.coverLimit && use.cover>p.coverLimit+.0001;
    if (p.coverLimit) {
        label("Ground cover",x,y+9,14,ink,true);
        snprintf(text,sizeof(text),"%.0f%% of %g%%",use.cover,p.coverLimit);
        label(text,x+w,y+9,14,over ? warning : pine,true,1);
        fill({x,y+23,w,5},edge,2.5);
        fill({x,y+23,w*fmin(1,use.cover/p.coverLimit),5},over ? warning : 0x2f9a63,2.5);
        y+=43;
    }
    over=p.ratioLimit && use.ratio>p.ratioLimit+.0001;
    bool paid=p.ratioLimit>rules.basicRatio+.0001 && use.ratio>rules.basicRatio+.0001;
    label("Floor area (FSI)",x,y+9,14,ink,true);
    if (p.ratioLimit) snprintf(text,sizeof(text),"%.2f of %.4g",use.ratio,p.ratioLimit);
    else snprintf(text,sizeof(text),"%.2f, no limit",use.ratio);
    label(text,x+w,y+9,14,over ? warning : pine,true,1);
    if (p.ratioLimit) {
        fill({x,y+23,w,5},edge,2.5);
        fill({x,y+23,w*fmin(1,use.ratio/p.ratioLimit),5},over ? warning : paid ? 0xd88c3d : 0x2f9a63,2.5);
        y+=11;
    }
    y+=32;
    if (paid && !over) {
        snprintf(text,sizeof(text),"Above %.4g you pay the city for extra area.",rules.basicRatio);
        label(text,x,y,12,muted,false,0,w);
        y+=20;
    }
    over=p.heightLimit>0 && use.height>p.heightLimit+.0001;
    lengthText(a,sizeof(a),use.height,app.plan.metric);
    lengthText(b,sizeof(b),p.heightLimit,app.plan.metric);
    label("Height",x,y+9,14,ink,true);
    if (p.heightLimit) snprintf(text,sizeof(text),"%s of %s",a,b);
    else snprintf(text,sizeof(text),"%s, no limit",a);
    label(text,x+w,y+9,14,over ? warning : pine,true,1);
    if (p.heightLimit) {
        fill({x,y+23,w,5},edge,2.5);
        fill({x,y+23,w*fmin(1,use.height/p.heightLimit),5},over ? warning : 0x2f9a63,2.5);
    }
    if (use.parkingFree) {
        label("Measured above the parking floor.",x,y+(p.heightLimit ? 42 : 30),12,muted,false,0,w);
        y+=20;
    }
    y+=46;
    RuleCheck checks[ruleCheckLimit];
    int count=ruleChecks(plan,checks);
    for (int i=0;i<count;++i) {
        const RuleCheck &check=checks[i];
        bool broken=check.status==RuleBroken;
        circle(x+9,y+13,9,broken ? 0xfbe9df : 0xdff3e7);
        icon(broken ? CloseIcon : CheckIcon,x+9,y+13,broken ? warning : 0x2f9a63,13);
        label(check.name,x+27,y+6,13.5,ink,true,0,w-90);
        label(check.text,x+27,y+23,12,broken ? warning : muted,false,0,w-27);
        label(check.rule,x+w,y+6,11.5,muted,false,1);
        y+=39;
    }
    const Locality *place=findPlace(p.place);
    if (place->note[0]) y=wrappedText(place->note,x,y+8,w,12,ink)-4;
    int roads=0;
    for (Surrounding side:p.sides) roads+=side==Road;
    if (roads>1) y=wrappedText("Corner plot: the second road may need a wider gap.",x,y+8,w,12,ink)-4;
    y=wrappedText("Not checked: windows, ceiling height, flood lines, highways and heritage areas.",x,y+8,w,12,muted);
    char source[120];
    snprintf(source,sizeof(source),"Rules from %s. Confirm with your architect.",rulebookTitle(p));
    return wrappedText(source,x,y,w,12,muted);
}

static void limitRow(double x,double y,double w,Field id,const char *name,double limit,double used,const char *current,const char *value) {
    bool over=limit>0 && used>limit+.0001;
    label(name,x,y+10,14,ink,true);
    label(current,x,y+29,12,over ? warning : muted,over,0,w-170);
    Rect amount={x+w-126,y+1,85,36};
    button({x+w-165,y+1,36,36},NudgeLimit,-(int)id,MinusIcon,nullptr,false,false,true);
    if (app.field==id) field(amount,id,nullptr,limit,nullptr);
    else {
        label(value,midX(amount),midY(amount),14.5,limit>0 ? pine : muted,true,.5,81);
        target(amount,EditField,id,"Set exact limit");
    }
    button({x+w-36,y+1,36,36},NudgeLimit,id,AddIcon,nullptr,false,false,true);
    if (limit<=0) return;
    fill({x,y+43,w,5},edge,2.5);
    fill({x,y+43,w*fmin(1,used/limit),5},over ? warning : 0x2f9a63,2.5);
}

double buildingLimits(double x,double y,double w) {
    const Plan &plan=app.plan;
    const Plot &p=plan.plot;
    BuildingUse use=buildingUse(plan);
    char current[64],value[32];
    snprintf(current,sizeof(current),"Now %.0f%%",use.cover);
    if (p.coverLimit) snprintf(value,sizeof(value),"%g%%",p.coverLimit);
    limitRow(x,y,w,CoverLimit,"Cover",p.coverLimit,use.cover,current,p.coverLimit ? value : "No limit");
    snprintf(current,sizeof(current),"Now %.2f",use.ratio);
    if (p.ratioLimit) snprintf(value,sizeof(value),"%g",p.ratioLimit);
    limitRow(x,y+58,w,RatioLimit,"FSI (FAR)",p.ratioLimit,use.ratio,current,p.ratioLimit ? value : "No limit");
    char height[32];
    shortDistance(height,sizeof(height),use.height,plan.metric);
    snprintf(current,sizeof(current),"Now %s",height);
    if (p.heightLimit) shortDistance(value,sizeof(value),p.heightLimit,plan.metric);
    limitRow(x,y+116,w,HeightLimit,"Height",p.heightLimit,use.height,current,p.heightLimit ? value : "No limit");
    return y+174;
}

static double marginPanel(double x, double y, double w) {
    const Plot &p=app.plan.plot;
    bool free=p.setbackMode==IgnoreSetbacks;
    label("Building rules",x,y+14,18,ink,true);
    units(x+w-101,y+14);
    const Locality *place=findPlace(p.place);
    bool ruled=rulebook(p.place);
    Rect where={x,y+40,w,42};
    fill(where,contains(where,app.mouse) ? canvas : paper,8);
    border(where,contains(where,app.mouse) ? pine : 0xd9e1dc,1,8);
    icon(LandIcon,x+20,midY(where),pine,18);
    bool empty=!place && p.setbackMode==EnforceSetbacks && !hasSetbacks(p) && !hasBuildingLimits(p);
    label(place ? place->name : empty ? "Find your city or state" : "Custom rules",x+38,midY(where),14.5,ink,true,0,w-70);
    icon(PencilIcon,right(where)-17,midY(where),pine,16);
    target(where,BrowsePlaces,0,"Search your state or city");
    y+=52;
    if (ruled) {
        double end=houseForms(x,y+40,w);
        bool choices=end>y+40;
        y=end-40;
        const char *forms[]={"Open space on every side.","Shares one side wall.","Shares both side walls.","In the crowded old part of town."};
        const char *wide=p.form==RowHouse ? "Road over 12 m, so detached gaps apply." : "Road over 15 m, so detached gaps apply.";
        bool allowed=houseFormAllowed(p,p.form);
        bool open=true;
        for (const Boundary &b:p.surroundings) open=open && b.plotMinimum>0;
        if (choices && p.form==Detached && !open) y+=7;
        else if (choices) {
            label(allowed ? forms[p.form] : wide,x,y+50,12.5,allowed ? muted : warning,false,0,w);
            y+=28;
        }
        if (sharedSide(p)>=0) {
            sharedWall({x,y+40,w,36});
            y+=44;
        }
    } else if (place) {
        label("No rules here yet. Add your own below.",x,y+45,12.5,muted,false,0,w);
        y+=26;
    }
    if (empty) label("Or set your own rules here.",x,y+48,12.5,muted,false,0,w);
    else setbackModes({x,y+40,w,38});
    const char *effects[]={"The app stops anything outside your rules.","You can break a rule. The app marks it.",
                           "Build anywhere on your land."};
    if (!empty) label(effects[p.setbackMode],x,y+96,12.5,muted,false,0,w);
    y+=empty ? 74 : 121;
    label(free ? "Guide lines" : "Space to leave",x,y+8,14,ink,true);
    y+=25;
    Field edges[]={Front,Back,Left,Right};
    const char *names[]={"Front","Back","Left","Right"};
    bool unknown=ruled && placeRules(app.plan).outside;
    for (int i=0;i<4;++i) {
        Field fieldId=edges[i];
        bool selected=app.activeEdge==fieldId;
        if (selected) fill({x-5,y-2,w+10,40},mint,9);
        label(names[i],x,y+(ruled ? 11 : 18),15,selected ? pine : ink,selected);
        if (ruled) {
            char least[32],text[48];
            const Side sides[]={FrontSide,BackSide,LeftSide,RightSide};
            double minimum=requiredSetback(p,sides[i]);
            lengthText(least,sizeof(least),minimum,app.plan.metric);
            snprintf(text,sizeof(text),"%s%s",minimum>epsilon ? free ? "Rule: " : "At least " : unknown ? "No rule found" : "No gap needed",minimum>epsilon ? least : "");
            label(text,x,y+28,12,muted,false,0,w-170);
        }
        target({x-5,y,w-165,36},SelectEdge,fieldId);
        button({x+w-165,y,36,36},NudgeGap,-(int)fieldId,MinusIcon,nullptr,false,false,true);
        if (app.field==fieldId) field({x+w-124,y,83,36},fieldId,nullptr,gapValue(p,fieldId)*unit(app.plan),nullptr);
        else {
            char description[48];
            lengthText(description,sizeof(description),gapValue(p,fieldId),app.plan.metric);
            label(description,x+w-82.5,y+18,15,pine,true,.5,79);
            target({x+w-124,y,83,36},EditField,fieldId,"Set exact distance");
        }
        button({x+w-36,y,36,36},NudgeGap,fieldId,AddIcon,nullptr,false,false,true);
        y+=41;
    }
    y+=13;
    if (!ruled) {
        checkbox(x,y,w,app.matchGaps,"Same on all sides",MatchGaps);
        y+=30;
    }
    if (free) return y;
    line(x,y,x+w,y,edge);
    y+=14;
    if (ruled) return placeChecks(x,y,w);
    y=buildingLimits(x,y,w);
    label("Get these numbers from your local authority.",x,y+5,12,muted,false,0,w);
    return y+22;
}

static void roomTile(Rect r, Kind kind, Action action, bool active) {
    bool hover=contains(r,app.mouse);
    fill(r,active ? mint : hover ? canvas : paper,3);
    border(r,active || hover ? pine : edge,active ? 1.6 : 1,3);
    double side=fmin(40,r.h-12);
    Rect thumb={r.x+7,midY(r)-side*.5,side,side};
    fill(thumb,types[kind].fill,2);
    double scale=side/(kind==Parking ? 16.5 : fmax(types[kind].width,types[kind].depth));
    cairo_save(pen);clip(thumb,2);drawContents(kind,thumb,scale,0);cairo_restore(pen);
    if (kind==Custom) {dash(3,3);border(inset(thumb,1),pine,1.4);dash();}
    label(kind==Custom ? "Open area" : types[kind].name,right(thumb)+8,midY(r),13,active ? pine : ink,true,0,r.w-side-21);
    target(r,action,kind);
}

static void scaleFigure(double x,double base,double height,Color c) {
    double u=height/100;
    circle(x,base-93*u,7*u,c);
    fill({x-10*u,base-85*u,20*u,39*u},c,5*u);
    for (int sign=-1;sign<=1;sign+=2) {
        line(x+sign*9*u,base-80*u,x+sign*14*u,base-49*u,c,5*u);
        line(x+sign*5*u,base-48*u,x+sign*7*u,base-4*u,c,8*u);
    }
}

static double stairScale(double x,double y,double w,const Plan &plan,const Space &stairs) {
    StairRun run=stairRun(plan,stairs);
    double length=(run.risers-1)*run.tread;
    double scale=fmin((w-28)/(length+3),82/fmax(personHeight,run.risers*run.rise));
    double base=y+90,start=x+14+scale*2.3;
    bool shortStep=run.tread<mm(250)-epsilon;
    scaleFigure(x+14+scale,base,scale*personHeight,pine);
    line(x,base,x+w,base,muted,1);
    for (int i=0;i<run.risers;++i) {
        double a=start+i*run.tread*scale,b=base-(i+1)*run.rise*scale;
        double width=i==run.risers-1 ? scale*.7 : run.tread*scale;
        fill({a,b,width,base-b},0xe5edea);
        line(a,b+scale*run.rise,a,b,ink,1.4);
        line(a,b,a+width,b,shortStep ? warning : ink,1.4);
    }
    char detail[100],width[30];
    shortDistance(width,sizeof(width),run.flight,plan.metric);
    snprintf(detail,sizeof(detail),"%s wide   ·   %s",width,run.folded ? "Two flights" : "Straight");
    label(detail,x,base+18,13,ink,true,0,w);
    stairNotes(detail,sizeof(detail),run,plan.metric);
    label(detail,x,base+38,12.5,shortStep ? warning : muted,true,0,w);
    if (!shortStep) return base+58;
    double needed=mm(250)*(run.risers-1)+2*(run.folded ? limit(run.flight,mm(780),mm(860)) : mm(860));
    shortDistance(width,sizeof(width),needed,plan.metric);
    snprintf(detail,sizeof(detail),"Aim for %s clear length",width);
    label(detail,x,base+59,13,warning,true,0,w);
    return base+79;
}

void stairMap(Rect map,const Plan &plan,const Space &stairs) {
    const char *names[]={"Back left","Back","Back right","Left","Centre","Right","Front left","Front","Front right"};
    const Rect bounds=stairs.bounds;
    miniature(plan,map,stairs.floor);
    double scale=fmin((map.w-20)/plan.plot.width,(map.h-17)/depth(plan.plot));
    double left=midX(map)-plan.plot.width*scale*.5,top=midY(map)-depth(plan.plot)*scale*.5;
    Rect marker={left+bounds.x*scale,top+bounds.y*scale,bounds.w*scale,bounds.h*scale};
    fill(marker,pine,1,.55);
    border(marker,pine,1.7);
    for (int i=0;i<9;++i) {
        double col=plan.plot.width*scale/3,row=depth(plan.plot)*scale/3;
        Rect cell={left+(i%3)*col,top+(i/3)*row,col,row};
        if (contains(cell,app.mouse)) {
            fill(cell,pine,2,.16);
            border(cell,pine,1.4,2);
        }
        circle(midX(cell),midY(cell),4,paper);
        circle(midX(cell),midY(cell),2.5,pine);
        target(cell,PositionStairs,i,names[i]);
    }
}

static double stairPositions(double x, double y, double w, const Plan &plan, const Space &stairs) {
    stairControls({x,y,w,86},stairs);
    y+=107;
    label("Move stairs",x,y,14,ink,true);
    bool sample=app.floorSample.action==PositionStairs && app.sampleFits;
    const Plan &shown=sample ? (app.menu==HouseIdeas ? app.before : proposedHome) : plan;
    Rect bounds=shown.spaces[findSpace(shown,stairs.id)].bounds;
    char size[56];
    sizeText(size,sizeof(size),bounds.w,bounds.h);
    bool resized=bounds.w!=stairs.bounds.w || bounds.h!=stairs.bounds.h;
    label(size,x+w,y,13,resized ? warning : muted,true,1,w-109);
    y+=17;
    Rect map={x,y,w,126};
    stairMap(map,shown,shown.spaces[findSpace(shown,stairs.id)]);
    y=bottom(map)+15;
    if (resized) label("Resize to fit",x,y,12,warning,true);
    if (app.menu!=HouseIdeas) return y+6;
    const Space &chosen=shown.spaces[findSpace(shown,stairs.id)];
    StairRun run=stairRun(shown,chosen);
    char detail[110];
    stairNotes(detail,sizeof(detail),run,plan.metric);
    label(detail,x,y+26,12.5,ink,true,0,w);
    if (run.tread<mm(250)-epsilon) {
        label("Pick a position to fit longer steps.",x,y+47,12.5,warning,true,0,w);
        y+=21;
    }
    return y+53;
}

void sizeBasisButton(Rect r) {
    bool clear=app.insideSizes;
    button(r,SizeBasis,0,NoIcon,nullptr,clear,false,true,clear ? "Measure to outer faces and partition centres" : "Measure inside the walls");
    label(clear ? "Inside" : "Plan size",midX(r)-8,midY(r),12.5,pine,true,.5,r.w-25);
    icon(RotateIcon,right(r)-12,midY(r),pine,14);
}

static void roomSizes(Rect row,const Space &s) {
    const Plan &plan=walkPlan();
    double width=(row.w-22)*.327;
    double x=row.x;
    Field fields[]={SpaceWidth,SpaceDepth,Size};
    Rect size=roomMeasurement(s);
    double values[]={size.w,size.h,area(size)*squareUnit(plan)};
    const char *tips[]={"Set room width","Set room depth","Set room area"};
    for (int i=0;i<3;++i) {
        Rect r={x,row.y,i==2 ? right(row)-x : width,row.h};
        if (app.field==fields[i]) field(r,fields[i],nullptr,values[i],nullptr);
        else {
            char text[48];
            if (i==2) squareText(text,sizeof(text),area(size),plan.metric);
            else shortDistance(text,sizeof(text),values[i],plan.metric);
            bool over=contains(r,app.mouse);
            fill(r,over ? mint : canvas,3);
            border(inset(r,.5),over ? pine : edge,1,3);
            label(text,midX(r),midY(r),12.5,pine,true,.5,r.w-5);
            target(r,EditField,fields[i],tips[i]);
        }
        x=right(r)+(i ? 6 : 16);
        if (!i) label("×",right(r)+8,midY(r),13,muted,true,.5);
    }
}

static double partitionRows(const Space &room,double x,double y,double w) {
    bool first=true;
    const char *sides[]={"Back","Right","Front","Left"};
    for (int i=0;i<app.plan.spaces.count;++i) {
        const Space &other=app.plan.spaces[i];
        if (room.floor!=other.floor || room.id==other.id || (!enclosed(room) && !enclosed(other))) continue;
        Span span;
        int side=sharedWallSide(room.bounds,other.bounds,span);
        if (side<0 || sharedLength(room.bounds,other.bounds)<2-epsilon) continue;
        if (first) {
            line(x,y,x+w,y,edge);
            label(flat(app.plan.plot) ? "Inside walls" : "Shared walls",x,y+20,14,ink,true);
            y+=35;
            first=false;
        }
        int index=linkIndex(app.plan,room.id,other.id);
        const char *state=index<0 ? "Wall" : app.plan.links[index].door.type==NoPartition ? "No wall" : "Doorway";
        Rect row={x,y,w,36};
        if (contains(row,app.mouse)) fill(row,mint,3);
        label(sides[side],x+4,y+18,12,muted,false,0,44);
        label(spaceName(other),x+53,y+18,13,ink,true,0,w-143);
        label(state,x+w-23,y+18,12,pine,true,1,65);
        line(x+w-13,y+14,x+w-9,y+18,pine,1.6);
        line(x+w-9,y+18,x+w-13,y+22,pine,1.6);
        target(row,EditPartition,other.id,"Edit this wall or doorway");
        y+=36;
    }
    return first ? y : y+10;
}

void balconyControls(Rect r) {
    double x=r.x,y=r.y,w=r.w;
    label("Balcony",x,y+15,17,ink,true);
    button({right(r)-38,y-4,38,37},BalconyPanel,0,CloseIcon,nullptr);
    const BalconyPlacement &placement=app.balconyPreview;
    bool metric=app.plan.metric;
    char text[120],one[32];
    lengthText(one,sizeof(one),placement.clearance,metric);
    snprintf(text,sizeof(text),"Keep %s from the plot edge",one);
    if (app.plan.plot.setbackMode==IgnoreSetbacks) label("No rules",x,y+44,12,muted);
    else if (placement.warning) label("Outside balcony limits",x,y+44,13,warning,true,0,w);
    else label(text,x,y+44,12,muted,false,0,w);
    for (int i=0;i<4;++i) {
        int side=(FrontSide+i)%4;
        button({x+i*(w+4)/4,y+59,(w-12)/4,38},BalconySide,side,NoIcon,sideNames[side],app.balconySide==side,false,true);
    }
    const char *metres[]={"1 m","1.25 m","1.5 m","1.75 m","2 m"},*feet[]={"3′ 6″","4′","4′ 9″","5′ 6″","6′ 6″"};
    const int metreSizes[]={1000,1250,1500,1750,2000},footSizes[]={1067,1219,1448,1676,1981};
    for (int i=0;i<5;++i) {
        int size=metric ? metreSizes[i] : footSizes[i];
        button({x+i*(w+3)/5,y+102,(w-12)/5,38},BalconyDepth,size,NoIcon,metric ? metres[i] : feet[i],app.balconyDepth==size,false,true);
    }
    if (placement.error && !placement.balcony.w) {
        label(placement.error,x,y+163,13,warning,true,0,w);
        return;
    }
    if (placement.recess>epsilon) {
        lengthText(one,sizeof(one),placement.recess,metric);
        snprintf(text,sizeof(text),"Takes %s from the room",one);
        label(text,x,y+162,13,ink,true,0,w);
    } else if (placement.projection>epsilon) {
        lengthText(one,sizeof(one),placement.projection,metric);
        snprintf(text,sizeof(text),"%s past the building line",one);
        label(text,x,y+162,13,ink,true,0,w);
    }
    if (placement.error) {
        label(placement.error,x,y+198,13,warning,true,0,w);
        return;
    }
    button({x,y+182,w,41},AddBalcony,0,AddIcon,placement.recess>epsilon ? "Shorten room & add balcony" : "Add balcony",false,true);
}

static double roomStyles(double x,double y,double w,const Space &room) {
    label("Style",x,y+9,14,ink,true);
    button({x+w-117,y-6,117,30},StyleHome,room.decor.palette,HomeIcon,"Whole home",false,false,true,"Use this style in every room");
    y+=32;
    double step=(w+6)/paletteCount;
    for (int i=0;i<paletteCount;++i) {
        Rect r={x+i*step,y,step-6,34};
        InteriorStyle style=styleChoice(room.kind,(Palette)i);
        bool active=room.decor.palette==i,over=contains(r,app.mouse);
        Color bands[]={floorColors[style.floor],materials[i].cabinet,materials[i].textile};
        cairo_save(pen);
        clip(r,6);
        for (int j=0;j<3;++j) fill({r.x+j*r.w/3,r.y,r.w/3+.5,r.h},bands[j]);
        cairo_restore(pen);
        border(r,active ? pine : over ? ink : edge,active ? 2.6 : 1.2,6);
        target(r,StyleRoom,i,styleNames[i]);
    }
    return y+49;
}

int fittingFloorIdeas(int *ideas) {
    const int houses[]={2,7,4,3,5,6,1,8,0},flats[]={3,4,1,2,5,0};
    bool home=flat(app.plan.plot);
    int count=0;
    for (int i=0;i<floorIdeaTotal(app.plan);++i) {
        int idea=home ? flats[i] : houses[i];
        if (floorPreview(idea).floors) ideas[count++]=idea;
    }
    return count;
}

void floorIdeaTile(Rect tile,int idea) {
    bool over=contains(tile,app.mouse);
    fill(tile,over ? mint : paper,5);
    miniature(floorPreview(idea),{tile.x+4,tile.y+4,tile.w-8,tile.h-28},app.level,true);
    border(tile,over ? pine : edge,over ? 1.8 : 1.2,5);
    label(flat(app.plan.plot) ? flatIdeas[idea] : floorIdeas[idea].name,midX(tile),bottom(tile)-12,tile.w<100 ? 11 : 12.5,over ? pine : ink,true,.5,tile.w-6);
    target(tile,FurnishFloor,idea);
}

static double floorIdeaTiles(double x,double y,double w) {
    int ideas[floorIdeaCount],shown=fittingFloorIdeas(ideas);
    double width=(w-8)/2;
    for (int i=0;i<shown;++i) floorIdeaTile({x+i%2*(width+8),y+i/2*104.,width,98},ideas[i]);
    if (!shown) {
        label(flat(app.plan.plot) ? "Too small for these. Add rooms yourself." : "Nothing fits around these stairs.",x,y+12,13,muted,false,0,w);
        return y+34;
    }
    return y+(shown+1)/2*104.+6;
}

static double roofPanel(double x,double y,double w) {
    label("Roof",x,y+14,18,ink,true);
    button({x+w-95,y-3,95,34},FloorActions,0,FloorIcon,"Floors",false,false,true);
    y+=48;
    if (roofPieceSelected()) {
        fill({x-8,y-4,w+16,94},canvas,6);
        y=roofItemControls(x,y+6,w,36)+20;
    }
    roofTiles({x,y,w,262},2,8);
    y+=284;
    checkbox(x,y,w,roofStairsCovered(),"Room over the stairs",CoverStairs);
    y+=30;
    button({x,y,w,36},ChooseInterior,largestTerrace(),NoIcon,"Plants and seating",false,false,true);
    return y+46;
}

static double spacePanel(double x, double y, double w) {
    int index=findSpace(app.plan,app.selected);
    double half=(w-12)/2;
    if (index>=0 && !app.replacing && !app.dividing) {
        const Space &s=app.plan.spaces[index];
        if (app.balconyRoom==s.id) {
            balconyControls({x,y,w,228});
            return y+228;
        }
        bool inside=enclosed(s) || deck(s.kind);
        double nameWidth=w-(inside ? 136 : 60);
        label(spaceName(s),x,y+14,18,ink,true,0,nameWidth);
        target({x,y,nameWidth,30},EditField,Name);
        if (inside && app.field!=Name) sizeBasisButton({x+w-127,y-3,86,34});
        button({x+w-34,y-3,34,34},SpacesTab,0,CloseIcon,nullptr,false,false,true);
        if (app.field==Name) field({x,y-6,w-44,40},Name,nullptr,0,nullptr,spaceName(s));
        char description[126];
        if (inside) {
            Rect other=app.insideSizes ? s.bounds : clearInside(walkPlan(),s);
            char width[36],depth[36];
            shortDistance(width,sizeof(width),other.w,app.plan.metric);
            shortDistance(depth,sizeof(depth),other.h,app.plan.metric);
            snprintf(description,sizeof(description),"%s    %s × %s",app.insideSizes ? "Plan size" : "Clear inside",width,depth);
        } else floorTitle(description,sizeof(description),s.floor);
        if (s.kind==Parking && !carFits(s.bounds))
            label(app.plan.metric ? "Car needs at least 2.44 × 4.58 m here." : "Car needs at least 8 × 15 ft here.",x,y+49,14,warning,true,0,w);
        else if (const char *problem=furnitureWarning(walkPlan(),s)) label(problem,x,y+49,14,warning,true,0,w);
        else if (app.roomActions) label(description,x,y+49,13,muted,false,0,w);
        else y-=24;
        RoomUse use=roomUse(walkPlan(),s);
        if (use.text[0] && !furnitureWarning(walkPlan(),s)) {
            circle(x+7,y+68,7,use.good ? 0x217a4b : warning);
            if (use.good) icon(CheckIcon,x+7,y+68,paper,10);
            else label("!",x+7,y+68,11,paper,true,.5);
            label(use.text,x+22,y+68,14,use.good ? 0x217a4b : warning,true,0,w-22);
            y+=23;
        }
        y+=71;
        if (s.kind==Stairs) {
            y=stairScale(x,y-5,w,app.plan,s);
            y=stairPositions(x,y+4,w,app.plan,s);
        }
        roomSizes({x,y,w,34},s);
        y+=47;
        if (s.kind==Stairs && app.roomActions) {
            int above=linkedFlight(app.plan,s,1),below=linkedFlight(app.plan,s,-1);
            if (s.floor==app.plan.floors-1)
                button({x,y,w,36},NewFloor,0,AddIcon,"Add floor above",false,false,true);
            else if (above>=0)
                button({x,y,w,36},ChangeFloor,s.floor+1,FloorIcon,"Go to floor above",false,false,true);
            else button({x,y,w,36},AddStairs,s.floor+1,StairIcon,"Connect floor above",false,true);
            y+=41;
            if (below>=0) {
                button({x,y,w,36},ChangeFloor,s.floor-1,FloorIcon,"Go to floor below",false,false,true);
                y+=41;
            }
            button({x,y,half,36},ToggleWalls,0,NoIcon,s.wallFree ? "Add walls" : "Remove walls",s.wallFree,false,true);
            button({x+half+12,y,half,36},FurnishRoom,0,CubeIcon,"Stairs in 3D",false,false,true);
            y+=44;
        } else if (s.kind==Cutout) {
            y=wrappedText("Not part of your flat. Rooms cannot use this space.",x,y+6,w,13,muted)+6;
        } else if (s.kind!=Stairs) {
            button({x,y,w,38},FurnishRoom,0,CubeIcon,furnishingTitle(s.kind),false,true,false,"Or double-click the room");
            y+=53;
            if (enclosed(s.kind)) y=roomStyles(x,y+3,w,s);
            if (s.floor && enclosed(s) && app.plan.plot.shape==Rectangle) {
                button({x,y-8,w,38},BalconyPanel,1,AddIcon,"Balcony",false,false,true);
                y+=45;
            }
            y=partitionRows(s,x,y,w);
        }
        y+=2;
        line(x,y,x+w,y,edge);
        y+=10;
        button({x,y,half,35},Rotate,0,RotateIcon,"Rotate");
        button({x+half+12,y,half,35},RoomActions,0,MoreIcon,"More",app.roomActions);
        if (!app.roomActions && !app.swapSource && !app.linkSource) return y+44;
        y+=38;
        button({x,y,half,32},ChangeSize,-1,MinusIcon,"Smaller");
        button({x+half+12,y,half,32},ChangeSize,1,AddIcon,"Bigger");
        y+=49;
        checkbox(x,y,w,app.sharedWalls,"Resize adjacent rooms",ShareWalls);
        y+=26;
        button({x,y,w,35},StartLink,0,LinkIcon,app.linkSource ? "Cancel connection" : "Connect rooms",app.linkSource,false,true);
        y+=39;
        for (int i=0;i<app.plan.links.count;++i) {
            Link link=app.plan.links[i];
            if (link.a!=s.id && link.b!=s.id) continue;
            int other=link.a==s.id ? link.b : link.a;
            const Space &connected=app.plan.spaces[findSpace(app.plan,other)];
            if (s.kind!=Stairs && s.floor==connected.floor && (enclosed(s) || enclosed(connected)) &&
                sharedLength(s.bounds,connected.bounds)>=2-epsilon) continue;
            Rect jump={x,y,w-34,32};
            if (contains(jump,app.mouse)) fill(jump,mint,7);
            target(jump,FollowLink,other,"Go to this space");
            circle(x+7,y+16,5,types[connected.kind].ink);
            label(spaceName(connected),x+21,y+16,13,ink,true,0,w-111);
            label(levelName(connected.floor),x+w-36,y+16,12,muted,false,1);
            button({x+w-28,y+2,28,28},RemoveLink,other,CloseIcon,nullptr,false,false,false,"Remove connection");
            y+=33;
        }
        button({x,y,half,35},ChangeKind,0,SpacesIcon,"Change type");
        button({x+half+12,y,half,35},EditField,Name,PencilIcon,"Rename");
        y+=38;
        if (s.kind!=Stairs) {
            button({x,y,half,35},SplitRoom,0,PlotIcon,"Split room");
            button({x+half+12,y,half,35},Swap,0,RotateIcon,app.swapSource ? "Cancel swap" : "Swap",app.swapSource);
            y+=38;
            if (enclosed(s.kind) && !flat(app.plan.plot)) {
                button({x,y,w,35},ToggleWalls,0,NoIcon,s.wallFree ? "Restore all walls" : "Remove all walls",s.wallFree);
                y+=38;
            }
        }
        y+=8;
        line(x,y,x+w,y,edge);
        button({x,y+10,w,36},Remove,0,TrashIcon,"Delete space");
        return y+54;
    }
    bool adding=!app.replacing && !app.anchored && !app.dividing;
    bool home=flat(app.plan.plot);
    bool floors=adding && app.floorActions;
    if (adding && !floors && roofShown()) return roofPanel(x,y,w);
    label(floors ? home ? "Ready-made flats" : "Floors" : app.dividing ? "Split room" : app.replacing ? "Change type" : app.anchored ? "Add here" : "Add a space",x,y+14,18,ink,true,0,w-112);
    if (adding && (!home || floors)) button({x+w-95,y-3,95,34},FloorActions,0,floors ? AddIcon : FloorIcon,floors ? "Spaces" : "Floors",floors,false,true);
    y+=45;
    if (!floors) {
        if (app.dividing) {
            button({x,y,w,39},ChangeDivision,0,RotateIcon,"Turn the dividing wall",false,false,true);
            y+=47;
        }
        if (adding && app.level>0 && !stairConnection(app.plan,app.level-1)) {
            button({x,y,w,36},AddStairs,0,StairIcon,"Connect floors",true,false,true);
            y+=43;
        }
        bool furnished=false;
        for (int i=0;i<app.plan.spaces.count;++i)
            if (app.plan.spaces[i].floor==app.level && app.plan.spaces[i].kind!=Stairs && app.plan.spaces[i].kind!=Cutout) furnished=true;
        if (adding && furnished) {
            button({x,y,w,36},FloorActions,0,PlotIcon,"Other layouts",false,false,true);
            y+=46;
        } else if (adding) {
            label(home ? "Ready-made flats" : "Ready-made floors",x,y+7,13,muted,true);
            y=floorIdeaTiles(x,y+22,w);
            label("Or one space at a time",x,y+7,13,muted,true);
            y+=22;
        }
        double stride=limit((app.view.canvas.h-260)/5,66,89);
        const Kind houseSpaces[]={Hall,Kitchen,Bedroom,Dining,Bath,Stairs,Parking,Garden,Balcony,Office,Gym,Terrace,Utility,Passage,Custom};
        const Kind flatSpaces[]={Hall,Kitchen,Bedroom,Dining,Bath,Balcony,Office,Gym,Utility,Passage,Custom,Cutout};
        const Kind *order=flat(app.plan.plot) ? flatSpaces : houseSpaces;
        int choices=flat(app.plan.plot) ? 12 : 15;
        double col=w/3;
        for (int i=0;i<choices;++i) {
            Kind kind=order[i];
            const SpaceType &type=types[kind];
            Rect r={x+(i%3)*col,y+(i/3)*stride,col,stride-3};
            bool active=app.placing==kind,over=contains(r,app.mouse);
            if (active || over) fill(r,active ? mint : canvas,5);
            double scale=fmin((r.h-27)/type.depth,(col-22)/type.width);
            double width=scale*type.width,height=scale*type.depth;
            Rect picture={midX(r)-width*.5,midY(r)-10-height*.5,width,height};
            fill(picture,type.fill,2);
            drawContents(kind,picture,scale,0);
            if (kind==Custom) dash(3,3);
            border(picture,active || over ? pine : 0x8b999e,1,2);
            if (kind==Custom) dash();
            label(kind==Custom ? "Open area" : type.name,midX(r),bottom(r)-11,12.5,over ? pine : ink,over || active,.5,col-3);
            target(r,app.anchored ? AddHere : QuickAdd,kind);
        }
        y+=(choices+2)/3*stride+12;
        if (!adding) return y;
        line(x,y,x+w,y,edge);
        checkbox(x,y+28,w,app.drawing,"Draw to size",DrawSpace);
        y+=60;
        if (home) return y;
        button({x,y,w,36},HouseIdeas,0,HomeIcon,"House ideas",false,false,true);
        return y+48;
    }
    double occupied=0;
    bool furnished=false;
    for (int i=0;i<app.plan.spaces.count;++i) {
        const Space &s=app.plan.spaces[i];
        if (s.floor!=app.level) continue;
        occupied+=areaInsideSetbacks(app.plan.plot,s);
        if (s.kind!=Stairs) furnished=true;
    }
    double top=y;
    if (furnished) y=otherLayouts({x,y,w,254},2);
    if (y>top) y+=12;
    label(home ? "Replace these rooms" : furnished ? "Replace this floor" : "Ready-made floors",x,y+7,13,muted,true);
    y=floorIdeaTiles(x,y+22,w);
    if (home) {
        button({x,y,w,36},ClearFloor,0,TrashIcon,"Clear all rooms",false,false,true);
        return y+45;
    }
    if (furnished) {
        line(x,y,x+w,y,edge);
        y+=15;
        button({x,y,w,35},Arrange,0,PlotIcon,"Fit rooms",false,false,true);
        y+=43;
    }
    button({x,y,half,38},NewFloor,0,AddIcon,"Add floor",false,true);
    button({x+half+12,y,half,38},BrowseFloors,ChangeFloor,NoIcon,"All floors",false,false,true);
    y+=45;
    if (app.plan.spaces.count) {
        button({x,y,half,36},CopyFloor,0,CopyIcon,"Copy floor",false,false,true);
        button({x+half+12,y,half,36},RoofTerrace,0,StairIcon,roofFloor(app.plan)<0 ? "Add roof" : "Roof",false,false,true);
        y+=45;
    }
    char value[60];
    squareText(value,sizeof(value),fmax(0,availableArea(app.plan.plot)-occupied),app.plan.metric);
    label("Free on this floor",x,y+10,13,muted,true);
    label(value,x+w,y+10,14,pine,true,1);
    y+=38;
    button({x,y,w,36},ClearFloor,0,TrashIcon,"Clear floor",false,false,true);
    y+=45;
    if (app.plan.floors>1) {
        button({x,y,w,36},DeleteFloor,0,MinusIcon,"Remove this floor",false,false,true);
        y+=45;
    }
    button({x,y,w,36},StartOver,0,FileIcon,"Start with an empty plot",false,false,true);
    return y+60;
}

static void examplePanel(Rect panel) {
    HomeOptions options=startingHome(app.plan.plot,app.sampleGround<0 ? GardenAndParking : (GroundUse)app.sampleGround);
    const Plan &home=houseExample(options);
    bool compact=panel.h<155;
    Rect r={panel.x+14,panel.y+8,panel.w-28,panel.h-67};
    bool hover=contains(r,app.mouse);
    double modelWidth=r.w*(compact ? .36 : .48);
    if (home.floors) {
        fill(r,hover ? mint : canvas,3);
        if (hover) border(r,pine,1,3);
        Rect image={r.x+2,r.y+1,modelWidth,r.h-2};
        if (!drawHouseExample(image)) icon(HomeIcon,midX(image),midY(image),pine,38);
        double x=right(image)+4,w=right(r)-x-8;
        if (!compact) {
            label(layoutNames[options.variant],x,midY(r)-28,17,ink,true,0,w);
            char summary[64];
            snprintf(summary,sizeof(summary),"%d %s  ·  %d %s",options.bedrooms,options.bedrooms==1 ? "bedroom" : "bedrooms",
                     home.floors,home.floors==1 ? "floor" : "floors");
            label(summary,x,midY(r)-4,13,muted,false,0,w);
        }
        double y=midY(r)+(compact ? 0 : 26);
        icon(CubeIcon,x+9,y,pine,18);
        label("Try in 3D",x+25,y,14,pine,true,0,w-27);
        target(r,PreviewExterior);
    } else {
        label("Try another layout",midX(r),midY(r)-10,15,ink,true,.5,r.w-10);
        label("See what fits this land",midX(r),midY(r)+12,13,pine,false,.5,r.w-10);
        target(r,HouseIdeas);
    }
    double half=(r.w-8)/2;
    button({r.x,bottom(panel)-50,half,38},OpenSpaceTab,0,MarginIcon,"Rules",false,false,true);
    button({r.x+half+8,bottom(panel)-50,half,38},HouseIdeas,0,HomeIcon,"House ideas",false,true);
}

void drawPanel(double x, double y, double w, double h) {
    Rect panel={x,y,w,h};
    fill(panel,paper);line(right(panel)-.5,panel.y,right(panel)-.5,bottom(panel),edge);
    bool next=app.step!=Rooms || app.anchored || app.replacing || app.dividing;
    bool home=flat(app.plan.plot);
    bool ideas=app.step!=Rooms && !app.plan.spaces.count && !home;
    bool flexible=app.step!=Rooms && app.plan.mode!=Manual && !home;
    bool example=ideas && app.step==Land;
    double exampleHeight=limit(h-(h<650 ? 402 : 505),126,261);
    bool guide=!next && !app.selected && !app.floorActions;
    double bottomY=bottom(panel)-(example ? exampleHeight : ideas || flexible ? 126 : next ? 85 : guide ? 102 : 12);
    Rect body={x+1,y+4,w-2,bottomY-y-4};
    double top=body.y+10-app.scroll;
    int start=app.targetCount;
    cairo_save(pen);
    clip(body);
    double end=app.step==Land ? home ? flatPanel(x+15,top,w-30) : landPanel(x+15,top,w-30) :
               app.step==Margins ? marginPanel(x+15,top,w-30) : spacePanel(x+15,top,w-30);
    cairo_restore(pen);
    double length=end-top+15;
    app.panelScrollLimit=fmax(0,length-body.h);
    if (app.scroll>app.panelScrollLimit+.1) {
        app.scroll=app.panelScrollLimit;
        app.targetCount=start;
        drawPanel(x,y,w,h);
        return;
    }
    for (int i=start;i<app.targetCount;++i) {
        Rect &r=app.targets[i].r;
        if (r.y<body.y) {r.h-=body.y-r.y;r.y=body.y;}
        if (bottom(r)>bottomY) r.h=bottomY-r.y;
    }
    if (length>body.h) fill({right(panel)-8,body.y+app.scroll*body.h/length,3.5,body.h*body.h/length},0xb4c6ba,2);
    if (guide) {
        line(x,bottomY,right(panel),bottomY,edge);
        drawProgress({x+15,bottomY+13,w-30,76});
    }
    if (next) {
        line(x+22,bottomY,x+w-22,bottomY,edge);
        if (example) {examplePanel({x,bottomY,w,exampleHeight});return;}
        Action action=app.step==Land && !home ? OpenSpaceTab : SpacesTab;
        const char *name=app.step==Land ? home ? "Plan rooms" : "Set rules" : app.step==Margins ? (ideas ? "Place rooms myself" : "Edit rooms") : app.anchored || app.replacing || app.dividing ? "Cancel" : "Done";
        if (app.replacing || app.dividing) action=Dismiss;
        Rect r={x+21,bottomY+17,w-42,48};
        if (flexible) {
            checkbox(r.x+3,bottomY+28,r.w-6,app.plan.mode==FitToLand,"Fit rooms automatically",FitToPlot);
            r.y+=40;
        }
        if (ideas) {
            button(r,HouseIdeas,0,HomeIcon,"See house ideas",false,true);
            button({x+21,bottomY+71,w-42,39},action,0,NoIcon,name,false,false,true);
            return;
        }
        fill(r,contains(r,app.mouse) ? 0x005563 : pine,3);
        label(name,midX(r)-(app.step==Rooms ? 0 : 11),midY(r),15,paper,true,.5);
        if (app.step!=Rooms) {
            double a=midX(r)+textWidth(name,15,true)/2+9;
            line(a-6,midY(r),a+7,midY(r),paper,1.9);
            line(a+2,midY(r)-5,a+7,midY(r),paper,1.9);
            line(a+2,midY(r)+5,a+7,midY(r),paper,1.9);
        }
        target(r,action);
    }
}

static void gapReadout(const Plan &plan) {
    const char *names[]={"Front","Back","Left","Right"};
    char distance[28],area[36],text[150];
    lengthText(distance,sizeof(distance),gapValue(plan.plot,(Field)app.handle),plan.metric);
    squareText(area,sizeof(area),buildableArea(plan.plot),plan.metric);
    if (app.blocked) snprintf(text,sizeof(text),"%s is the last gap that fits",distance);
    else snprintf(text,sizeof(text),"%s   ·   %s      /      %s for your home",
                  app.matchGaps && !app.menu ? "All sides" : names[app.handle-Front],distance,area);
    double width=fmin(app.view.canvas.w-30,textWidth(text,15,true)+42);
    Rect bar={midX(app.view.canvas)-width/2,bottom(app.view.canvas)-69,width,45};
    fill(bar,app.blocked ? warning : pine,12);
    label(text,midX(bar),midY(bar),15,paper,true,.5,width-24);
}

void commandBar(double width, const char *mode) {
    fill({0,0,width,46},graphite);
    drawMark(8,5,36);
    label("House Planner",49,23,15,paper,true);
    line(171,12,171,34,0x495560);
    if (mode) label(mode,188,23,13,highlight,true);
}

void commandButton(Rect r, Action action, Icon glyph, const char *title, bool active, bool primary, const char *tip) {
    bool hover=action && contains(r,app.mouse);
    if (primary) fill(r,hover ? 0x9aeae0 : highlight,3);
    else if (active || hover) fill(r,active ? 0x344653 : 0x30404c,2);
    if (active) fill({r.x,bottom(r)-2,r.w,2},highlight);
    Color c=!action ? 0x697784 : primary ? 0x132d34 : active || hover ? paper : 0xe1e8eb;
    double offset=title && glyph!=NoIcon ? (textWidth(title,13,true)+6)/2 : 0;
    icon(glyph,midX(r)-offset,midY(r),active ? highlight : c,17);
    if (title) label(title,midX(r)+(glyph==NoIcon ? 0 : 11),midY(r),13,c,true,.5,r.w-(glyph==NoIcon ? 8 : 29));
    target(r,action,0,tip);
}

static void viewButtons(double x,double slot) {
    bool icons=slot>=70;
    commandButton({x,0,slot,46},ShowPlan,icons ? PlotIcon : NoIcon,"Plan",!app.model);
    commandButton({x+slot,0,slot,46},ShowModel,icons ? CubeIcon : NoIcon,"3D",app.model);
    commandButton({x+2*slot,0,slot,46},EnterWalk,icons ? EyeIcon : NoIcon,"Walk");
}

static void planStrip(double left, double width, double top, double h) {
    fill({left,top,width-left,h},paper);
    line(left,top+.5,width,top+.5,edge);
    line(left,top+h-.5,width,top+h-.5,edge);
}

static void sizeControl(double width, double y) {
    button({width-80,y,72,30},ToggleSizes,0,NoIcon,"Sizes",app.showSizes,false,true,"Show room width and depth");
}

static void stairControl(const Plan &plan, int level, double end, double y, double available) {
    if (available<36) return;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level || s.kind!=Stairs) continue;
        bool active=s.id==(app.menu==HouseIdeas ? app.ideaSelected : app.selected);
        double w=available>=120 ? 118 : 33;
        button({end-w,y,w,30},SelectStairs,s.id,StairIcon,w>40 ? "Move stairs" : nullptr,active,false,true,"Move stairs");
        break;
    }
}

static void toolbar(double width, double height, double left) {
    fill({0,0,width,46},graphite);
    drawMark(8,5,36);
    commandButton({48,6,94,34},BrowsePlans,FileIcon,"My plans");
    line(149,12,149,34,0x495560);
    double viewX=fmax(282.,width*.5-141);
    double titleWidth=fmin(240,viewX-168);
    if (titleWidth>=90) {
        if (app.field==ProjectName) field({160,6,titleWidth,34},ProjectName,nullptr,0,nullptr,app.plan.name);
        else {
            label(app.plan.name,166,23,14,paper,true,0,titleWidth-29);
            icon(PencilIcon,178+fmin(textWidth(app.plan.name,14,true),titleWidth-29),23,edge,15);
            target({160,6,titleWidth,34},EditField,ProjectName,"Rename plan");
        }
    }
    bool wide=width>=1060;
    double slot=wide ? 94 : 76;
    viewButtons(viewX,slot);
    double x=viewX+3*slot+8;
    double space=width-273-x;
    if (app.plan.spaces.count) {
        int problems=liveReview().count;
        commandButton({x,6,40,34},CheckPlan,CheckIcon,nullptr,false,false,"Check plan");
        if (problems) {
            char amount[12];
            snprintf(amount,sizeof(amount),"%d",problems);
            double w=fmax(17,textWidth(amount,11,true)+9);
            fill({x+31-w*.5,6,w,17},0xe0703a,8.5);
            label(amount,x+31,14.5,11,paper,true,.5);
        }
    }
    commandButton({x+40,6,40,34},PlanDetails,FileIcon,nullptr,false,false,"Plan details, sizes and construction");
    commandButton({width-273,6,34,34},canUndo() ? Undo : None,UndoIcon,nullptr,false,false,"Undo");
    commandButton({width-237,6,34,34},canRedo() ? Redo : None,RedoIcon,nullptr,false,false,"Redo");
    line(width-197,12,width-197,34,0x495560);
    bool kept=app.kept && app.saved;
    if (space>=178 && !kept && !app.saved)
        label("Not saved",width-283,23,12,0xffb27b,true,1);
    commandButton({width-188,6,86,34},SaveCopy,kept ? CheckIcon : SaveIcon,kept ? "Saved" : "Save",false,!kept,"Save a version in My plans");
    commandButton({width-98,6,90,34},Export,ExportIcon,"Export");
    bool home=flat(app.plan.plot);
    if (home && !app.model) {
        planStrip(0,left,46,42);
        for (int i=0;i<2;++i) {
            Rect tab={i*left*.5,47,left*.5,39};
            bool active=(app.step==Rooms)==(i==1);
            button(tab,i ? SpacesTab : PlotTab,0,NoIcon,i ? "Rooms" : "Flat",active);
            if (active) fill({tab.x,85,tab.w,3},pine);
        }
    }
    if (!home && (!app.model || app.sitePanel)) {
        planStrip(0,left,46,42);
        const char *names[]={"Land","Rules","Roads","Rooms"};
        const Action actions[]={PlotTab,OpenSpaceTab,EditRoads,SpacesTab};
        int current=app.sitePanel ? 2 : app.step==Land ? 0 : app.step==Margins ? 1 : 3;
        double start=0;
        for (int i=0;i<4;++i) {
            double span=(left-20)*.25+(i==1 ? 16 : i==3 ? 4 : 0);
            button({start,47,span,39},actions[i],0,NoIcon,names[i],current==i,false,false,i==2 ? "Roads, neighbours, yard and sun" : nullptr);
            if (i==current) fill({start,85,span,3},pine);
            if (i==1 && (firstShortSetback(app.plan.plot)>=0 ||
                (app.plan.plot.setbackMode==WarnSetbacks && exceededLimit(app.plan)) ||
                (app.plan.plot.setbackMode!=IgnoreSetbacks && ruleBroken(app.plan)))) circle(start+span-6,54,3,0xd88c3d);
            start+=span;
        }
    }
    if (app.model) return;
    if (app.drag==SetGap && app.moved) {gapReadout(app.plan);return;}
    if (app.anchored && app.step!=Rooms) return;
    bool start=showGroundChoices();
    bool narrow=start && width-left<910;
    if (app.step!=Rooms) planStrip(left,width,46,42);
    if (home) {
        if (app.step!=Rooms) label("Drag an edge or type the size. Click a side to share its wall.",midX(app.view.canvas),67,13,muted,true,.5,app.view.canvas.w-30);
        else if (app.selected || app.replacing || app.dividing || app.floorActions)
            button({width-118,54,106,32},SpacesTab,0,AddIcon,"Add room",false,true);
    } else if (app.step==Rooms) {
        bool roof=app.plan.spaces.count && roofFloor(app.plan)<0;
        double addWidth=36,roofWidth=roof ? 92 : 0;
        double floorWidth=fmin(96.,(width-left-214-addWidth-roofWidth)/app.plan.floors);
        bool browse=floorWidth<50 || app.plan.floors>7;
        double floorEnd=left+6+(browse ? 242 : app.plan.floors*floorWidth)+addWidth+roofWidth;
        card({left+5,49,floorEnd-left,38},6);
        if (browse) floorNavigation({left+6,51,236,32},ChangeFloor,app.level,app.plan.floors);
        else for (int i=0;i<app.plan.floors;++i) {
            Rect r={left+6+i*floorWidth,51,floorWidth-3,32};
            char name[12];
            if (floorWidth<63) snprintf(name,sizeof(name),i ? "%d" : "G",i);
            button(r,ChangeFloor,i,NoIcon,floorWidth<63 ? name : levelName(i),app.level==i,false,false,levelName(i));
        }
        double end=left+6+(browse ? 242 : app.plan.floors*floorWidth);
        button({end,51,addWidth-4,32},NewFloor,0,AddIcon,nullptr,false,false,false,"Add a floor");
        if (roof) button({end+addWidth,51,roofWidth-4,32},RoofTerrace,0,StairIcon,"Roof",false,false,false,"Add the roof, with stairs up to it");
        if (app.selected || app.sitePanel || app.replacing || app.dividing || app.floorActions)
            button({width-118,54,106,32},SpacesTab,0,AddIcon,"Add room",false,true);
    } else if (app.plan.spaces.count>0) {
        Rect levels={left+6,48,118,38};
        button(inset(levels,3),app.plan.floors>1 ? ChangeFloor : SpacesTab,
               (app.level+1)%app.plan.floors,FloorIcon,levelName(app.level),false,false,false,
               app.plan.floors>1 ? "View the next floor" : "Edit rooms");
        Rect ideas={width-142,48,136,38};
        button(inset(ideas,3),HouseIdeas,0,HomeIcon,"House ideas");
        char amount[32],message[120];
        bool land=app.step==Land;
        if (land) {
            number(amount,sizeof(amount),app.plan.plot.area*squareUnit(app.plan),3);
            snprintf(message,sizeof(message),"%s %s  ·  Click or drag an edge",amount,areaUnit());
        } else {
            squareText(amount,sizeof(amount),buildableArea(app.plan.plot),app.plan.metric);
            snprintf(message,sizeof(message),"%s%s inside setbacks",estimatedSetbacks(app.plan.plot) ? "≈ " : "",amount);
        }
        label(message,midX(app.view.canvas)-10,67,13,pine,true,.5,app.view.canvas.w-330);
    } else if (start) {
        double center=midX(app.view.canvas);
        const char *hint=narrow ? "Click or drag an edge" : "Click or drag an edge to reshape your land";
        char total[36],clearance[116];
        if (app.step==Margins) {
            number(total,sizeof(total),app.plan.plot.area*squareUnit(app.plan),3);
            snprintf(clearance,sizeof(clearance),narrow ? "%s %s  ·  Click an edge" : "%s %s of land  ·  Click or drag an edge to leave space outside",total,areaUnit());
            hint=clearance;
        }
        label(hint,center,67,13,muted,true,.5,width-left-(narrow ? 335 : 40));
        double tileWidth=fmin(113,(width-left-50)/4);
        double tileHeight=59;
        double y=height-66;
        planStrip(left,width,height-93,93);
        const char *help=app.sampleGround<0 ? "Try a ground floor" :
            app.sampleFits ? "Click to choose bedrooms and see all floors" : "Click to see what fits instead";
        label(help,center,y-14,12.5,app.sampleGround>=0 && !app.sampleFits ? warning : ink,true,.5);
        for (int i=0;i<4;++i) {
            Rect tile={center-2*tileWidth-15+i*(tileWidth+10),y,tileWidth,tileHeight};
            groundOption(tile,(GroundUse)i,true);
        }
    } else {
        const char *hint=app.sitePanel ? app.siteTab>=SunTab ? "Set north, latitude, date and solar time to preview sunlight." :
                         "Click a side to edit it. Drag a road to move it." :
                         app.step==Land ? "Click or drag an edge to reshape. Click the land to add a space." : "Click or drag an edge to leave space outside.";
        label(hint,midX(app.view.canvas),67,13,muted,true,.5,app.view.canvas.w-130);
    }
    if (app.step==Rooms && (app.activeEdge || app.anchored)) return;
    if (!start) {
        bool person=app.step==Rooms && !app.sitePanel && app.plan.spaces.count;
        card({left+9,height-49,person ? 286. : 190.,42},8);
        card({width-181,height-49,171,42},8);
    }
    double y=narrow ? 50 : height-(start ? 54 : 45);
    Rect tools={left+14,y,72,34};
    button({tools.x,tools.y,32,34},SelectTool,0,ArrowIcon,nullptr,!app.hand && app.placing==kindCount,false,false,"Select");
    button({tools.x+36,tools.y,32,34},HandTool,0,HandIcon,nullptr,app.hand,false,false,"Pan");
    double titleStart=right(tools)+8;
    if (!start) {
        button({titleStart,y+2,99,30},Measure,0,RulerIcon,"Measure",false,false,false,"Measure a size or distance");
        if (app.step==Rooms && !app.sitePanel && app.plan.spaces.count) {
            Rect person={left+197,y,93,34};
            if (contains(person,app.mouse) || app.drag==ScalePerson) fill(person,mint,4);
            scaleFigure(person.x+15,bottom(person)-4,26,pine);
            label(app.plan.metric ? "1.73 m" : "5′ 8″",person.x+34,y+17,13,pine,true);
            target(person,PlacePerson,0,"Drag onto the plan to walk from that spot");
        }
        int options=app.level ? 5 : 4;
        double x=width-190-3-39*options;
        if (x<left+300) x=left+302;
        if (app.step==Rooms && !app.sitePanel && !app.menu && !app.confirmation && app.drag==NoDrag &&
            app.messageUntil<=now() && !app.field && app.plan.spaces.count) {
            Rect gap={left+303,height-51,x-left-314,46};
            if (gap.w<330) gap={left+12,height-103,width-left-24,46};
            drawConcernStatus(gap);
        }
        double span=fmin(39,(width-189-x)/options);
        card({x-3,y-4,options*span+6,42},8);
        button({x+(options-1)*span,y,span,34},ToggleSound,0,SoundIcon,nullptr,!app.silent,false,false,app.silent ? "Turn sound on" : "Turn sound off");
        button({x,y,span,34},ToggleGrid,0,GridIcon,nullptr,app.grid,false,false,"Grid");
        button({x+span,y,span,34},ToggleFurniture,0,EyeIcon,nullptr,app.furniture,false,false,"Furniture");
        button({x+2*span,y,span,34},ToggleSizes,0,NoIcon,app.plan.metric ? "m" : "ft",app.showSizes,false,false,"Show room sizes");
        if (app.level) button({x+3*span,y,span,34},ToggleBelow,0,FloorIcon,nullptr,app.below,false,false,"Floor below");
    } else button({titleStart,y+2,34,30},Measure,0,RulerIcon,nullptr,false,false,true,"Measure a size or distance");
    Rect zoom={width-176,y,161,34};
    button({zoom.x,y,30,34},ZoomOut,0,MinusIcon,nullptr);
    char value[20];snprintf(value,sizeof(value),"%.0f%%",app.zoom*100);
    label(value,zoom.x+59,midY(zoom),12.5,ink,true,.5);
    button({zoom.x+86,y,30,34},ZoomIn,0,AddIcon,nullptr);
    line(zoom.x+121,y+5,zoom.x+121,y+29,edge);
    button({zoom.x+126,y,33,34},Fit,0,FitIcon,nullptr,false,false,false,"Fit plot");
}

void miniature(const Plan &plan, Rect frame, int level, bool close) {
    fill(frame,0xf2f5f6,3);
    bool small=fmin(frame.w,frame.h)<50;
    Rect shown={0,0,plan.plot.width,depth(plan.plot)};
    if (close) {
        double left=1e9,top=1e9,last=0,base=0;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor!=level) continue;
            left=fmin(left,s.bounds.x);top=fmin(top,s.bounds.y);
            last=fmax(last,right(s.bounds));base=fmax(base,bottom(s.bounds));
        }
        shown=inset({left,top,last-left,base-top},-1);
    }
    double scale=fmin((frame.w-(small || close ? 5 : 20))/shown.w,(frame.h-(small || close ? 5 : 17))/shown.h);
    double x=midX(frame)-midX(shown)*scale,y=midY(frame)-midY(shown)*scale;
    cairo_save(pen);
    clip(frame);
    Point points[6];
    for (int j=0;j<2 && !close;++j) {
        int n=outline(plan.plot,j,points);
        for (int i=0;i<n;++i) points[i]={x+points[i].x*scale,y+points[i].y*scale};
        poly(points,n,j ? 0xfffcf6 : 0xd5e7c9);poly(points,n,0x789380,1);
    }
    if (level<0) {
        level=plan.floors;
        for (int i=0;i<plan.spaces.count;++i) if (plan.spaces[i].floor<level) level=plan.spaces[i].floor;
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level) continue;
        Rect r={x+s.bounds.x*scale,y+s.bounds.y*scale,s.bounds.w*scale,s.bounds.h*scale};
        fill(r,types[s.kind].fill);
        drawContents(plan,s,r,scale);
        border(r,0x455c4e,1.2);
    }
    cairo_restore(pen);
}

static void finishSwatches(Rect row,Appearance style,bool roof) {
    const char *walls[]={"Ivory","Clay","Slate","Sand","Laurel","Charcoal"};
    const char *covers[]={"Match walls","Zinc","Clay tiles","Copper"};
    int count=roof ? int(roofCoverCount) : int(finishCount);
    double step=row.w/count;
    for (int i=0;i<count;++i) {
        Rect r={row.x+i*step,row.y,step,row.h};
        Color c=roof ? i ? coverColors[i] : roofColors[style.finish] : wallColors[i];
        bool active=roof ? style.cover==i : style.finish==i;
        if (active || contains(r,app.mouse)) fill(inset(r,1),active ? mint : canvas,4);
        double radius=fmin(11,step*.31);
        circle(midX(r),midY(r),radius,c);
        ring(midX(r),midY(r),radius,0x98a4a0,.8);
        if (active) ring(midX(r),midY(r),radius+2.4,pine,1.6);
        target(r,roof ? ChooseRoofCover : ChooseFinish,i,roof ? covers[i] : walls[i]);
    }
}

static void materialButtons(Rect row,Appearance style,bool roof) {
    const char *panels[]={"Timber","Plain","Brick","Stone"};
    const char *forms[]={"Flat","Gable","Hip","Shed"};
    Color colours[]={0xb17d53,wallColors[style.finish],0xb9664b,0xc6b9a6};
    double step=(row.w+4)*.25;
    for (int i=0;i<4;++i) {
        Rect r={row.x+i*step,row.y,step-4,row.h};
        bool active=roof ? style.roof==i : style.cladding==i;
        button(r,roof ? ChooseRoof : ChooseCladding,i,NoIcon,nullptr,active,false,true);
        bool tall=r.h>=40;
        double x=tall ? midX(r) : r.x+14,y=tall ? r.y+12 : midY(r);
        Color c=active ? pine : muted;
        if (roof) {
            line(x-8,y+6,x-8,y,c,1.4);
            line(x+8,y+6,x+8,y-(i==SingleSlope ? 5 : 0),c,1.4);
            if (i==GableRoof || i==HipRoof) {
                double ridge=i==HipRoof ? 4 : 0;
                line(x-10,y,x-ridge,y-5,c,1.9);
                line(x-ridge,y-5,x+ridge,y-5,c,1.9);
                line(x+ridge,y-5,x+10,y,c,1.9);
                if (ridge) line(x-9,y,x+9,y,c,1.2);
            } else line(x-10,y,x+10,y-(i==SingleSlope ? 6 : 0),c,1.9);
        } else {
            Rect swatch={x-9,y-6,18,12};
            fill(swatch,colours[i],1);
            if (i==WoodCladding)
                for (int j=-6;j<=6;j+=3) line(x+j,y-6,x+j,y+6,0x764629,.8);
            if (i==FiredBrick || i==LimestoneCladding) {
                for (int j=-2;j<=2;j+=4) line(x-9,y+j,x+9,y+j,paper,.8);
                for (int j=-6;j<=6;j+=6) line(x+j,y-2,x+j,y+2,paper,.7);
                for (int j=-3;j<=3;j+=6) line(x+j,y+2,x+j,y+6,paper,.7);
            }
            border(swatch,muted,.7,1,.6);
        }
        label(roof ? forms[i] : panels[i],tall ? x : x+13,tall ? bottom(r)-10 : y,12,
              active ? pine : ink,true,tall ? .5 : 0,r.w-(tall ? 4 : 28));
    }
}

bool plotWalled(const Plot &plot) {
    for (const Boundary &side:plot.surroundings) if (!side.fence) return false;
    return true;
}

static void plotWallButton(Rect r) {
    bool walled=plotWalled(app.plan.plot);
    button(r,TogglePlotWall,0,walled ? CheckIcon : AddIcon,"Plot wall and gate",walled,false,true);
}

static void homeStyleTile(Rect panel,int columns,int index,const char *name,Action action,bool active) {
    double w=(panel.w+6)/columns,h=(panel.h+6)/(homeStyleCount/columns);
    Rect r={panel.x+index%columns*w,panel.y+index/columns*h,w-6,h-6};
    fill(r,active ? mint : contains(r,app.mouse) ? 0xf1f6f7 : paper,4);
    drawHomePicture({r.x+4,r.y+4,r.w-8,r.h-24},index);
    label(name,midX(r),bottom(r)-10,12,active ? pine : ink,true,.5,r.w-6);
    border(inset(r,.5),active ? pine : edge,active ? 1.8 : 1,4);
    target(r,action,index);
}

void exteriorStyleTiles(Rect panel,int columns,Appearance style) {
    for (int i=0;i<homeStyleCount;++i) {
        const ExteriorStyle &choice=exteriorStyles[i];
        homeStyleTile(panel,columns,i,choice.name,ChooseExterior,
                      style.finish==choice.finish && style.roof==choice.roof && style.cladding==choice.cladding && style.cover==choice.cover);
    }
}

void interiorStyleTiles(Rect panel,int columns,const Plan &plan) {
    int shared=-1;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!enclosed(s.kind) || s.kind==Stairs) continue;
        if (shared<0) shared=s.decor.palette;
        else if (shared!=s.decor.palette) shared=paletteCount;
    }
    for (int i=0;i<homeStyleCount;++i) homeStyleTile(panel,columns,i,styleNames[i],StyleHome,shared==i);
}

void exteriorChoices(Rect panel,Appearance style) {
    Rect change={panel.x,bottom(panel)-38,panel.w,38};
    if (app.menu!=HouseIdeas) {
        change.w=(panel.w-6)*.5;
        plotWallButton({right(change)+6,change.y,change.w,38});
    }
    button(change,ExteriorColours,0,NoIcon,app.exteriorColours ? "Styles" : "Colours and roof",false,false,true);
    panel.h-=44;
    if (!app.exteriorColours) {
        exteriorStyleTiles(panel,3,style);
        return;
    }
    double step=panel.h/4;
    double x=panel.x,y=panel.y,w=panel.w;
    finishSwatches({x,y,w,step},style,false);
    materialButtons({x,y+step+1,w,step-3},style,false);
    materialButtons({x,y+step*2+2,w,step-3},style,true);
    finishSwatches({x,y+step*3+1,w,step-1},style,true);
}

static void exteriorControls(const Plan &plan) {
    double w=fmin(648,app.view.canvas.w-20);
    Rect bar={midX(app.view.canvas)-w*.5,89,w,87};
    card(bar,6);
    double x=bar.x+14,y=bar.y+6;
    double swatches=(w-340)*.75;
    double rightX=x+swatches+68;
    label("Walls",x,y+17,13,muted,true);
    label("Roof",x,y+57,13,muted,true);
    finishSwatches({x+43,y,swatches,35},plan.appearance,false);
    finishSwatches({x+43,y+40,swatches,35},plan.appearance,true);
    line(rightX-12,y,rightX-12,y+75,edge);
    materialButtons({rightX,y,right(bar)-rightX-10,35},plan.appearance,false);
    materialButtons({rightX,y+40,right(bar)-rightX-10,35},plan.appearance,true);
}

void lightButton(Rect area) {
    const char *names[]={"Day","Sunset","Night"};
    const Icon icons[]={SunIcon,DuskIcon,MoonIcon};
    button(area,ChangeLight,0,icons[app.light],area.w>=80 ? names[app.light] : nullptr,
           app.light!=Daylight,false,true,"Change the light");
}

static void cameraControls(double width, double height, double left, bool preview) {
    if (exteriorView(app.modelView)) {
        bool street=app.modelView==StreetView;
        button({left+12,54,129,30},ShowStreet,0,street ? CubeIcon : RoadIcon,street ? "Orbit view" : "Street view",false,false,true);
    }
    if (walkPlan().spaces.count)
        button({width-226,54,109,30},BrowseFloors,ChooseInterior,SpacesIcon,"Interiors",false,false,true,"Choose a room to furnish in 3D");
    lightButton({width-110,54,101,30});
    double y=height-70;
    Rect turn={left+14,y,142,46};
    card(turn,12);
    button({turn.x+5,y+5,42,36},TurnModel,-1,UndoIcon,nullptr,false,false,false,"Turn left");
    label("Turn",midX(turn),midY(turn),13,muted,true,.5);
    button({turn.x+95,y+5,42,36},TurnModel,1,RedoIcon,nullptr,false,false,false,"Turn right");
    Rect zoom={width-160,y,138,46};
    card(zoom,12);
    button({zoom.x+5,y+5,40,36},ZoomOut,0,MinusIcon,nullptr);
    button({zoom.x+47,y+5,40,36},ZoomIn,0,AddIcon,nullptr);
    button({zoom.x+91,y+5,40,36},Fit,0,FitIcon,nullptr,false,false,false,"Reset the view");
    if (preview && walkPlan().spaces.count) {
        int count=displayedHome().floors>1 ? 2 : 1;
        double slot=fmin(118,(zoom.x-right(turn)-16)/count);
        double x=(right(turn)+zoom.x-slot*count)*.5;
        bool wide=slot>103;
        button({x+3,y+1,slot-6,44},ShowExterior,0,wide ? HomeIcon : NoIcon,"Exterior",exteriorView(app.modelView),false,true);
        if (count==2) button({x+slot+3,y+1,slot-6,44},ToggleLevels,0,wide ? FloorIcon : NoIcon,"All floors",app.modelView==FloorStack,false,true);
    } else if (app.modelView!=StreetView) {
        const char *help=walkPlan().spaces.count ? "Drag a wall, window or door. Drag anywhere else to turn." :
                         "Drag to turn. Click a setback to change it.";
        double span=fmin(width-left-290,textWidth(help,13,true)+30);
        Rect hint={midX(app.view.canvas)-13-span*.5,midY(turn)-15,span,30};
        fill(hint,paper,4,.94);
        label(help,midX(hint),midY(hint),13,muted,true,.5,span-14);
    }
}

static void modelPanel(double width, double height, double panel, double left) {
    Rect r={0,46,panel,height-46};
    fill(r,paper);line(right(r)-.5,r.y,right(r)-.5,bottom(r),edge);
    double x=r.x+15,y=r.y+27,w=panel-30;
    bool home=flat(app.plan.plot);
    bool land=!app.plan.spaces.count && app.plan.floors==1;
    label(home ? "Flat in 3D" : land ? "Plot in 3D" : "3D view",x,y,18,ink,true);
    if (!home) button({x+w-87,y-17,87,34},EditRoads,0,RoadIcon,"Roads",false,false,true);
    if (home) {
        char summary[64];
        squareText(summary,sizeof(summary),flatArea(app.plan),app.plan.metric);
        label(summary,x,y+36,14,muted);
        miniature(app.plan,{x,y+62,w,w*.8},0,true);
        double top=y+72+w*.8,space=bottom(r)-125-top;
        if (space>=150 && furnishedFloor(app.plan,0)) interiorStyleTiles({x,top,w,fmin(space,300)},2,app.plan);
        checkbox(x,bottom(r)-111,w,app.furniture,"Show furniture",ToggleFurniture);
        line(x,bottom(r)-84,x+w,bottom(r)-84,edge);
        button({x,bottom(r)-66,w,46},ShowPlan,0,PlotIcon,"Back to floor plan",false,true);
        cameraControls(width,height,left,false);
        return;
    }
    if (land) {
        drawPlotSummary({x,y+46,w,bottom(r)-y-137});
        button({x,bottom(r)-66,w,46},SpacesTab,0,SpacesIcon,"Plan rooms",false,true);
        cameraControls(width,height,left,false);
        return;
    }
    char amount[36],summary[120];
    number(amount,sizeof(amount),app.plan.plot.area*squareUnit(app.plan),3);
    snprintf(summary,sizeof(summary),"%s %s of land    ·    %d %s",amount,areaUnit(),app.plan.floors,app.plan.floors>1 ? "floors" : "floor");
    label(summary,x,y+36,14,muted);
    y+=72;
    if (app.plan.spaces.count || app.plan.floors>1) {
        double size=app.plan.floors>1 ? (w-8)*.5 : w;
        button({x,y,size,42},ShowExterior,0,HomeIcon,"Exterior",exteriorView(app.modelView),false,true);
        if (app.plan.floors>1)
            button({x+size+8,y,size,42},ToggleLevels,0,FloorIcon,"All floors",app.modelView==FloorStack,false,true);
        y+=53;
    }
    int floors=app.plan.floors,first=0,last=floors;
    if (floors>7 || bottom(r)-142-y<floors*43) {
        floorNavigation({x,y,w,37},ChangeFloor,app.level,floors);
        y+=48;
        int visible=(int)limit(floor((bottom(r)-142-y)/68),1,floors);
        first=(int)limit(app.level-visible/2,0,floors-visible);
        last=first+visible;
    }
    bool rooms=app.modelView==FloorCutaway && furnishedFloor(app.plan,app.level);
    double step=fmin(exteriorView(app.modelView) || rooms ? 52 : 91,(bottom(r)-142-y)/(last-first));
    for (int i=first;i<last;++i) {
        Rect tile={x,y,w,step-fmin(10,step*.12)};
        bool selected=app.modelView==FloorCutaway && app.level==i;
        fill(tile,selected ? mint : contains(tile,app.mouse) ? 0xf2f6f3 : paper,10);
        border(tile,selected ? pine : edge,selected ? 1.8 : 1,10);
        double offset=15;
        if (step>64) {
            miniature(app.plan,{tile.x+7,tile.y+7,82,tile.h-14},i);
            offset=101;
        }
        char title[48];
        floorTitle(title,sizeof(title),i);
        label(title,x+offset,midY(tile)-(step>64 ? 10 : 0),14,selected ? pine : ink,true);
        if (step>64) {
            int count=0;
            for (int j=0;j<app.plan.spaces.count;++j) if (app.plan.spaces[j].floor==i) ++count;
            snprintf(title,sizeof(title),"%d %s",count,count==1 ? "space" : "spaces");
            label(title,x+offset,midY(tile)+12,13,muted);
        }
        if (selected) icon(CheckIcon,right(tile)-19,midY(tile),pine,18);
        target(tile,ChangeFloor,i);
        y+=step;
    }
    if (y+46<bottom(r)-135) {
        button({x,y,w,39},NewFloor,0,AddIcon,roofFloor(app.plan)<0 ? "Add floor above" : "Add floor below the roof",false,false,true);
        y+=46;
    }
    if (roofShown() && app.modelView==FloorCutaway && y+154<bottom(r)-135) {
        roofTiles({x,y,w,154},2,6);
        y+=163;
    } else if (app.plan.spaces.count && roofFloor(app.plan)<0 && y+44<bottom(r)-135) {
        button({x,y,w,39},RoofTerrace,0,StairIcon,"Add roof with stairs",false,false,true);
        y+=46;
    }
    if (y+44<bottom(r)-135 && app.modelView==FloorCutaway) {
        for (int i=0;i<app.plan.spaces.count;++i) {
            const Space &s=app.plan.spaces[i];
            if (s.floor!=app.level || s.kind!=Stairs) continue;
            button({x,y,w,39},ChooseInterior,s.id,StairIcon,"Edit stairs",false,false,true);
            y+=46;
            break;
        }
    }
    if (rooms) {
        double space=bottom(r)-130-y;
        if (space>=158) interiorStyleTiles({x,y+6,w,fmin(space-14,300)},space>=240 ? 2 : 3,app.plan);
    } else if (y+54<bottom(r)-135 && !exteriorView(app.modelView))
        button({x,y,w,39},BrowsePlans,1,FileIcon,"Example houses",false,false,true);
    if (exteriorView(app.modelView)) {
        if (app.plan.spaces.count && y+44<bottom(r)-135) {
            plotWallButton({x,y,w,39});
            y+=46;
        }
        double space=bottom(r)-130-y;
        if (app.plan.spaces.count && space>=150) exteriorStyleTiles({x,y+6,w,fmin(space-6,300)},space>=240 ? 2 : 3,app.plan.appearance);
        label("Exterior concept · Heights are estimates",x,bottom(r)-111,13,muted,true,0,w);
    }
    else checkbox(x,bottom(r)-111,w,app.furniture,"Show furniture",ToggleFurniture);
    line(x,bottom(r)-84,x+w,bottom(r)-84,edge);
    button({x,bottom(r)-66,w,46},ShowPlan,0,PlotIcon,"Back to floor plan",false,true);
    if (exteriorView(app.modelView)) exteriorControls(app.plan);
    cameraControls(width,height,left,false);
}

void groundOption(Rect r, GroundUse use, bool start) {
    const char *titles[]={"Garden + car","Parking","Garden","Living area"};
    bool active=!start && app.options.ground==use;
    bool hover=contains(r,app.mouse);
    fill(r,active ? mint : hover ? canvas : paper,3);
    border(r,active || hover ? pine : edge,active || hover ? 1.5 : 1,3);
    double size=fmin(start ? 39 : 36,r.h-24);
    Rect sample={midX(r)-size*.72,r.y+4,size*1.44,size};
    for (int i=0;i<2;++i) {
        if (use!=GardenAndParking && i==1) break;
        Kind kind=use==GardenAndParking ? (i ? Parking : Garden) : use==ParkingOnly ? Parking : use==GardenOnly ? Garden : Hall;
        Rect part=sample;
        if (use==GardenAndParking) {part.w*=.5;part.x+=i*part.w;}
        fill(part,types[kind].fill,4);
        cairo_save(pen);
        cairo_translate(pen,part.x,part.y);
        cairo_scale(pen,part.h/56,part.h/56);
        drawContents(kind,{0,0,part.w*56/part.h,56},kind==Parking ? 3.28 : 3.8,0);
        cairo_restore(pen);
    }
    if (active) {circle(right(r)-13,r.y+13,8,pine);icon(CheckIcon,right(r)-13,r.y+13,paper,12);}
    label(titles[use],midX(r),bottom(r)-11,12,active || hover ? pine : ink,true,.5,r.w-10);
    target(r,start ? StartHome : GroundChoice,use);
}

static void floorCountMenu(double width, double height, double panel) {
    app.targetCount=0;
    target({0,0,width,height},FloorOptions);
    Rect r={8,122,panel-16,app.ideaValid ? 362. : 274.};
    fill({0,46,panel,height-46},paper,19,.76);
    card(r,15);
    target(r,None);
    double x=r.x+15,w=r.w-30;
    label("How many floors?",x,r.y+28,19,ink,true,0,w-34);
    button({right(r)-44,r.y+11,32,32},FloorOptions,0,CloseIcon,nullptr);
    const HomeOptions &o=app.options;
    int first=o.ground==LivingRooms ? 1 : 2;
    label("Count the ground floor too.",x,r.y+55,13,muted,false,0,w);
    button({x,r.y+77,w,39},SetFloorCount,0,!o.floorCount ? CheckIcon : FloorIcon,
           "Let the planner decide",!o.floorCount,false,true);
    for (int i=0;i<3;++i) {
        int count=first+i;
        Rect tile={x+i*(w+7)/3,r.y+127,(w-14)/3,96};
        bool selected=o.floorCount==count;
        bool possible=i==0 || (i==1 ? o.bedrooms || o.office : o.bedrooms>=2);
        bool hover=possible && contains(tile,app.mouse);
        fill(tile,selected ? mint : hover ? canvas : paper,10);
        border(tile,selected || hover ? pine : edge,selected ? 1.8 : 1,10);
        double cx=midX(tile),base=bottom(tile)-35;
        for (int level=0;level<count;++level) {
            double y=base-level*11;
            Color material=!possible ? 0xeaeeeb : !level && first==2 ? 0xc4dbb0 : 0xf1e4c9;
            Color outline=possible ? 0x426356 : 0xc7d0c9;
            fill({cx-20,y-11,40,11},material);
            border({cx-20,y-11,40,11},outline,1.2);
            bool open=!level && first==2;
            for (int j=0;j<(open ? 2 : 3);++j)
                fill({cx-16+j*(open ? 17 : 12),y-8,open ? 14. : 8.,open ? 7. : 5.},possible ? open ? 0x78a273 : 0x73908c : 0xcbd5cf,1);
        }
        fill({cx-23,base-count*11-2,46,3},possible ? pine : edge,1);
        char name[20];
        snprintf(name,sizeof(name),"%d %s",count,count==1 ? "floor" : "floors");
        label(name,cx,bottom(tile)-16,13,possible ? selected ? pine : ink : muted,true,.5,tile.w-6);
        if (possible) target(tile,SetFloorCount,count);
    }
    const char *help=first==2 ? "Outdoor space uses the ground floor." : "Living space starts on the ground floor.";
    if (o.bedrooms<2) help="Add bedrooms for more floor choices.";
    label(help,x,r.y+245,13,muted,false,0,w);
    if (app.ideaValid) {
        button({x,r.y+265,w*.5-3,37},NewFloor,0,AddIcon,"Add floor",false,false,true);
        button({x+w*.5+3,r.y+265,w*.5-3,37},CopyFloor,0,CopyIcon,"Copy floor",false,false,true);
        button({x,r.y+311,w,37},RoofTerrace,0,StairIcon,roofFloor(proposedHome)<0 ? "Add roof with stairs" : "Go to the roof",false,true);
    }
}

static void individualFloorPanel(Rect panel) {
    fill(panel,paper);
    line(right(panel)-.5,panel.y,right(panel)-.5,bottom(panel),edge);
    double x=panel.x+15,y=panel.y+26,w=panel.w-30;
    label("Floors",x,y,18,ink,true);
    button({x+w-98,y-15,98,30},EditTrialLand,1,PlotIcon,"Edit land",false,false,true);
    y+=32;
    floorNavigation({x,y,w,38},PreviewFloor,app.ideaLevel,proposedHome.floors);
    y+=64;
    double areaUsed=0;
    int rooms=0;
    bool terrace=false;
    for (int i=0;i<proposedHome.spaces.count;++i) {
        const Space &s=proposedHome.spaces[i];
        if (s.floor!=app.ideaLevel) continue;
        if (s.kind==Terrace) terrace=true;
        areaUsed+=area(s.bounds);
        ++rooms;
    }
    char text[96],used[40];
    squareText(used,sizeof(used),areaUsed,proposedHome.metric);
    snprintf(text,sizeof(text),"%d %s    /    %s",rooms,rooms==1 ? "space" : "spaces",used);
    label(text,x,y,14,muted,true,0,w);
    y+=22;
    double h=fmin(147,panel.h-455);
    miniature(proposedHome,{x,y,w,h},app.ideaLevel);
    border({x,y,w,h},edge,1,3);
    y+=h+12;
    button({x,y,w,39},AddSpace,0,AddIcon,"Add a space",false,true);
    y+=48;
    button({x,y,w,38},terrace ? None : Arrange,0,PlotIcon,"Fit this floor",false,false,true);
    y+=60;
    line(x,y,x+w,y,edge);
    y+=21;
    label("ADD AT THE TOP",x,y,12,muted,true);
    y+=16;
    button({x,y,w*.5-3,39},NewFloor,0,AddIcon,"Empty",false,false,true);
    button({x+w*.5+3,y,w*.5-3,39},CopyFloor,0,CopyIcon,"Copy floor",false,false,true);
    y+=48;
    button({x,y,w,39},RoofTerrace,0,StairIcon,roofFloor(proposedHome)<0 ? "Roof with stairs" : "Go to the roof",false,false,true);
    y+=65;
    label("New floors keep the stairs in place.",x,y,13,muted,false,0,w);
}

static void ideaControls(Rect r) {
    fill(r,paper);line(right(r)-.5,r.y,right(r)-.5,bottom(r),edge);
    double x=r.x+15,y=r.y+25,w=r.w-30;
    bool compact=r.h<660;
    const HomeOptions &o=app.options;
    label("Layout",x,y,18,ink,true);
    button({x+w-98,y-15,98,30},EditTrialLand,1,PlotIcon,"Edit land",false,false,true);
    char text[100],value[36];
    number(value,sizeof(value),app.plan.plot.area*squareUnit(app.plan),3);
    snprintf(text,sizeof(text),"%s %s of land",value,areaUnit());
    label(text,x,y+33,14,muted,false,0,w-122);
    int levels=app.ideaValid ? displayedHome().floors : o.floorCount;
    if (levels) snprintf(text,sizeof(text),"%d %s",levels,levels==1 ? "floor" : "floors");
    else snprintf(text,sizeof(text),"Floors");
    Rect floorButton={x+w-115,y+22,115,29};
    fill(floorButton,o.floorCount ? mint : contains(floorButton,app.mouse) ? canvas : paper,8);
    icon(o.floorCount ? LockIcon : FloorIcon,floorButton.x+15,midY(floorButton),pine,16);
    label(text,floorButton.x+29,midY(floorButton),13,pine,true,0,68);
    double arrow=right(floorButton)-12;
    line(arrow-4,midY(floorButton)-2,arrow,midY(floorButton)+2,pine,1.6);
    line(arrow,midY(floorButton)+2,arrow+4,midY(floorButton)-2,pine,1.6);
    target(floorButton,FloorOptions);
    y+=55;
    line(x,y,x+w,y,edge);y+=21;
    label("GROUND FLOOR",x,y,11.5,muted,true);
    if (app.plan.spaces.count && app.ideaValid) {
        if (app.groundChange!=SameLayout) {
            Rect notice={x+w-118,y-13,118,26};
            bool stairs=app.groundChange==StairsAdded;
            fill(notice,stairs ? mint : 0xffefda,7);
            label(stairs ? "Stairs added" : app.ideaLevel ? "See changes" : "Layout changed",
                  midX(notice),y,12.5,stairs ? pine : 0x8d4a12,true,.5,110);
            if (app.ideaLevel) target(notice,PreviewFloor,0);
        } else label("Same layout",x+w,y,13,pine,true,1);
    }
    y+=16;
    double row=compact ? 54 : 62;
    for (int i=0;i<4;++i) {
        Rect tile={x+(i%2)*(w+6)/2,y+(i/2)*(row+5),(w-6)/2,row};
        groundOption(tile,(GroundUse)i);
    }
    y+=2*row+27;
    label("BEDROOMS",x,y,11.5,muted,true);
    y+=14;
    const char *counts[]={"None","1","2","3","4"};
    for (int i=0;i<5;++i) {
        Rect item={x+i*(w+5)/5,y,(w-20)/5,32};
        button(item,BedroomChoice,i,NoIcon,counts[i],false,o.bedrooms==i,true);
    }
    y+=52;
    label("EXTRA SPACES",x,y,11.5,muted,true);
    y+=14;
    bool extras[]={o.dining,o.office,o.balcony};
    Kind kinds[]={Dining,Office,Balcony};
    for (int i=0;i<3;++i) {
        Rect item={x+i*(w+5)/3,y,(w-10)/3,32};
        button(item,ToggleExtra,kinds[i],extras[i] ? CheckIcon : NoIcon,types[kinds[i]].name,extras[i],false,true);
    }
    y+=49;
    label(app.ideaValid && proposedHome.mode==Manual ? "A new layout may move your rooms." :
          "Hall, kitchen and bath included.",x,y,12,muted,false,0,w);
    if (!app.ideaValid) return;
    y+=19;
    line(x,y,x+w,y,edge);
    y+=24;
    double h=fmin(81,bottom(r)-y-40);
    label(app.upperLayouts ? "UPSTAIRS LAYOUTS" : "HOUSE LAYOUTS",x,y,11.5,muted,true,0,w-100);
    button({x+w-97,y-14,97,28},FlipHome,0,RotateIcon,"Flip sides",false,false,true,"Flip all floors");
    int rows=bottom(r)-y>=218 ? 2 : 1,columns=layoutCount/rows,shown=0;
    if (rows==2) h=fmin(81,(bottom(r)-y-66)/2);
    double size=(w+9)/columns;
    bool sameFloors=true;
    for (int i=0;i<layoutCount;++i)
        if (layouts[i].floors && layouts[i].floors!=displayedHome().floors) sameFloors=false;
    for (int i=0;i<layoutCount;++i) {
        const Plan &plan=layouts[i];
        if (!plan.floors) continue;
        Rect tile={x+shown%columns*size,y+22+shown/columns*(h+24),size-9,h};
        ++shown;
        int level=app.ideaLevel<plan.floors ? app.ideaLevel : plan.floors-1;
        miniature(plan,tile,level);
        bool active=app.activeLayout==i;
        border(tile,active || contains(tile,app.mouse) ? pine : edge,active ? 1.6 : 1,3);
        if (active) {
            circle(right(tile)-9,tile.y+9,8,pine);
            icon(CheckIcon,right(tile)-9,tile.y+9,paper,12);
        }
        char name[40];
        if (sameFloors) snprintf(name,sizeof(name),"%s",layoutNames[i]);
        else snprintf(name,sizeof(name),"%d %s",plan.floors,plan.floors==1 ? "floor" : "floors");
        if (rows==2) label(name,midX(tile),bottom(tile)+11,12,active ? pine : muted,true,.5,tile.w);
        target({tile.x,tile.y,tile.w,tile.h+19},ChooseLayout,i);
    }
    y+=(shown+columns-1)/columns*(h+24)+18;
    if (bottom(r)-y>=70) {
        line(x,y,x+w,y,edge);
        label("AREA",x,y+21,11.5,muted,true);
        const Plan &home=displayedHome();
        double indoor=0;
        for (int i=0;i<home.spaces.count;++i) if (enclosed(home.spaces[i])) indoor+=area(home.spaces[i].bounds);
        squareText(text,sizeof(text),indoor,home.metric);
        label("Inside all floors",x,y+45,13,ink);
        label(text,x+w,y+45,13,ink,true,1,w*.52);
        if (bottom(r)-y>=89) {
            squareText(text,sizeof(text),buildableArea(home.plot),home.metric);
            label("Available per floor",x,y+68,13,ink);
            label(text,x+w,y+68,13,ink,true,1,w*.5);
        }
    }
}

static void wallControls();
static bool doorPanel(Rect panel,const Plan &plan);
static void divisionPreview();

static void trialLandPanel(Rect r) {
    fill(r,paper);line(right(r)-.5,r.y,right(r)-.5,bottom(r),edge);
    double x=r.x+20,y=r.y+31,w=r.w-40;
    const Plot &plot=proposedHome.plot;
    bool compact=r.h<644;
    bool tight=r.h<570;
    label("Land",x,y,18,ink,true);
    if (plot.shape==Corner)
        button({x+w-140,y-15,140,31},PickCorner,(plot.corner+1)%4,RotateIcon,"Move corner",true);
    char value[40],text[86];
    number(value,sizeof(value),plot.area*squareUnit(proposedHome),3);
    snprintf(text,sizeof(text),"%s %s  ·  Area stays fixed",value,areaUnit());
    icon(LockIcon,x+7,y+29,pine,15);
    label(text,x+21,y+29,13,pine,true,0,w-21);
    y=shapeButtons(x,y+(compact ? 48 : 62),w,compact ? 56 : 69,plot)+(compact ? 8 : 14);
    double h=compact ? 34 : 40;
    button({x,y,(w-8)*.5,h},AdjustEdge,-1,MinusIcon,"Narrower",false,false,true);
    button({x+(w+8)*.5,y,(w-8)*.5,h},AdjustEdge,1,AddIcon,"Wider",false,false,true);
    y+=h+(compact ? 22 : 32);
    label("Setbacks",x,y,16,ink,true);
    squareText(value,sizeof(value),buildableArea(plot),proposedHome.metric);
    snprintf(text,sizeof(text),"%s inside",value);
    label(text,x+w,y,13,muted,false,1,w-106);
    y+=compact ? 17 : 23;
    const char *labels[]={"None","A little","More"};
    for (int i=0;i<3;++i) {
        Rect tile={x+i*(w+7)/3,y,(w-14)/3,compact ? 31. : 36.};
        button(tile,ChooseGap,i*6,NoIcon,labels[i],false,false,true);
    }
    y+=compact ? 39 : 48;
    const char *sides[]={"Front","Back","Left","Right"};
    for (int i=0;i<4;++i) {
        Field side=(Field)(Front+i);
        label(sides[i],x,y+16,14,ink);
        button({x+w-166,y,33,32},NudgeGap,-(int)side,MinusIcon,nullptr,false,false,true);
        Rect distance={x+w-127,y,88,32};
        if (app.field==side) field(distance,side,nullptr,0,nullptr);
        else {
            lengthText(text,sizeof(text),gapValue(plot,side),proposedHome.metric,3);
            if (contains(distance,app.mouse)) fill(distance,mint,3);
            label(text,midX(distance),midY(distance),14,pine,true,.5,84);
            target(distance,EditField,side,"Set exact distance");
        }
        button({x+w-33,y,33,32},NudgeGap,side,AddIcon,nullptr,false,false,true);
        y+=compact ? 37 : 45;
    }
    if (!tight && bottom(r)-y>97)
        label(!app.ideaValid || proposedHome.mode==FitToLand ? "Rooms fit the new shape automatically." : "Your walls move with the edges.",x,y+17,13,muted,false,0,w);
    button({x,bottom(r)-(tight ? 52 : 63),w,tight ? 37. : 44.},EditTrialLand,0,CheckIcon,"Back to house ideas",false,true);
}

static void trialRoomPanel(Rect r, const Space *room) {
    fill(r,paper);line(right(r)-.5,r.y,right(r)-.5,bottom(r),edge);
    double x=r.x+20,y=r.y+32,w=r.w-40;
    if (room && app.field==Name) field({x,y-19,w-47,38},Name,nullptr,0,nullptr,spaceName(*room));
    else if (room) {
        bool inside=enclosed(*room) || deck(room->kind);
        Rect name={x-5,y-18,w-(inside ? 129 : 42),32};
        if (contains(name,app.mouse)) fill(name,mint,4);
        label(spaceName(*room),x,y,18,ink,true,0,name.w-26);
        icon(PencilIcon,x+fmin(name.w-26,textWidth(spaceName(*room),18,true))+13,y,pine,15);
        if (inside) sizeBasisButton({x+w-127,y-17,86,29});
        target(name,EditField,Name);
    } else label(app.anchored ? "Add here" : "Add a space",x,y,22,ink,true,0,w-48);
    button({x+w-34,y-16,34,34},Dismiss,0,CloseIcon,nullptr,false,false,true);
    if (room) roomSizes({x,y+15,w,32},*room);
    else {
        char size[68];
        floorTitle(size,sizeof(size),app.ideaLevel,proposedHome);
        label(size,x,y+30,14,muted,false,0,w);
    }
    if (room) {
        y+=55;
        button({x,y,(w-8)*.5,39},ChangeKind,0,NoIcon,"Change type",false,app.replacing,true);
        button({x+(w+8)*.5,y,(w-8)*.5,39},SplitRoom,0,NoIcon,"Split in two",false,app.dividing,true);
        y+=58;
        if (app.dividing) {
            button({x,y-9,w,33},ChangeDivision,0,RotateIcon,"Turn the dividing wall",false,false,true);
            y+=35;
        } else {
            button({x,y-11,w,39},FurnishRoom,0,CubeIcon,furnishingTitle(room->kind),false,true);
            y+=42;
        }
    } else {
        y+=63;
        label(app.anchored ? "Pick a space for the marked spot." : "The planner will find space on this floor.",x,y,14,muted,false,0,w);
        y+=26;
        if (app.anchored) {
            button({x,y,w,37},AddSpace,0,PlotIcon,"Find space",true);
            y+=49;
        }
    }
    bool upper=!room && app.ideaLevel>0;
    double step=fmin(76,(bottom(r)-y-61)/(upper ? 6 : 7));
    int cell=0;
    const Kind ground[]={Garden,Parking,Hall,Kitchen,Bedroom,Office,Bath,Dining,Gym,Balcony,Utility,Passage,Terrace,Custom};
    const Kind residential[]={Bedroom,Office,Hall,Kitchen,Bath,Dining,Gym,Balcony,Utility,Garden,Parking,Passage,Terrace,Custom};
    const auto &order=app.ideaLevel ? residential : ground;
    for (Kind kind:order) {
        if (upper && (kind==Garden || kind==Parking)) continue;
        Rect item={x+(cell%2)*(w+10)*.5,y+(cell/2)*step,(w-10)*.5,step-6};
        roomTile(item,kind,ChooseRoomType,room && app.replacing && kind==room->kind);
        ++cell;
    }
    if (room) {
        button({x,bottom(r)-55,(w-8)/2,38},Remove,0,TrashIcon,"Remove",false,false,true);
        button({x+(w+8)/2,bottom(r)-55,(w-8)/2,38},Dismiss,0,CheckIcon,"Done",false,true);
    } else button({x,bottom(r)-55,w,38},Dismiss,0,NoIcon,"Back to house ideas",false,false,true);
}

static const char *sizePreview(char *text, size_t size) {
    if (!app.sampleFits) return "No room for this change. Try another layout.";
    bool trial=app.menu==HouseIdeas;
    const Plan &before=trial ? proposedHome : app.plan;
    const Plan &after=trial ? app.before : proposedHome;
    int index=findSpace(before,app.sampleSpace);
    const Space &room=before.spaces[index];
    char from[24],to[24];
    squareText(from,sizeof(from),area(roomMeasurement(room)),before.metric);
    squareText(to,sizeof(to),area(roomMeasurement(after.spaces[index])),before.metric);
    snprintf(text,size,"%s   ·   %s → %s   ·   Click to resize",spaceName(room),from,to);
    return text;
}

static void trialControls(double width, double height) {
    int index=findSpace(proposedHome,app.ideaSelected);
    if (index<0) return;
    const Space &s=proposedHome.spaces[index];
    double left=app.view.canvas.x+14;
    double w=fmin(515,width-left-14);
    double x=limit(midX(app.view.canvas)-w*.5,left,width-14-w);
    double y=height-47;
    double title=w-287;
    if (!app.replacing && (s.kind==Stairs || title>198))
        label(spaceName(s),x+13,y+25,14,ink,true,0,title-(s.kind==Stairs ? 14 : 123));
    if (!app.replacing && s.kind!=Stairs) {
        double size=fmin(title-9,101);
        button({x+title-size-5,y+6,size,38},ChangeKind,0,PencilIcon,"Change",true);
    }
    double a=x+title;
    if (app.replacing) {
        double size=(title+72)/2;
        button({x+5,y+6,size-4,38},ChangeSize,-1,MinusIcon,"Smaller",false,false,true);
        button({x+5+size,y+6,size-4,38},ChangeSize,1,AddIcon,"Bigger",true);
    } else {
        button({a,y+6,36,38},ChangeSize,-1,MinusIcon,nullptr,false,false,true);
        button({a+39,y+6,36,38},ChangeSize,1,AddIcon,nullptr,false,false,true);
    }
    button({a+83,y+6,92,38},Rotate,0,RotateIcon,"Rotate",false,false,true);
    if (s.kind!=Stairs) button({a+180,y+6,65,38},Swap,0,NoIcon,"Swap",app.ideaSwap,false,true);
    button({a+247,y+6,35,38},CloseSelection,0,CloseIcon,nullptr);
    bool alert=app.messageUntil>now();
    bool position=app.floorSample.action==PositionStairs;
    bool preview=app.floorSample.action==ChangeSize || position;
    if (app.ideaSwap || alert || preview) {
        char size[160];
        const char *message=position ? (app.sampleFits ? "Click to move stairs on linked floors." : "No clear route here. Try another position.") :
                            preview ? sizePreview(size,sizeof(size)) : "Click another room to swap.";
        double w=fmin(app.view.canvas.w-30,textWidth(message,13,true)+28);
        bool problem=preview && !app.sampleFits;
        if (alert && !preview) drawMessage(app.message,{midX(app.view.canvas),y-32},app.view.canvas.w-30,app.error);
        else {
            fill({midX(app.view.canvas)-w*.5,y-48,w,35},problem ? warning : preview ? pine : ink,9);
            label(message,midX(app.view.canvas),y-30,13,paper,true,.5,w-16);
        }
    }
}

static void changeSuggestions() {
    double x=midX(app.view.canvas),y=midY(app.view.canvas);
    int count=app.alternativeCount;
    double h=164+count*78;
    Rect r={x-225,y-h*.5,450,h};
    card(r,18);
    bool levels=count && app.options.floorCount && !layouts[0].requirements.floorCount &&
                layouts[0].requirements.bedrooms==app.options.bedrooms && layouts[0].requirements.ground==app.options.ground;
    label(levels ? "Try a different floor count" : "These rooms need more space",x,r.y+32,20,ink,true,.5);
    label(count ? "Try one of these options. The total area stays fixed." :
          "Try smaller setbacks or add one room at a time.",x,r.y+62,14,muted,false,.5,r.w-36);
    const HomeOptions &original=app.options;
    for (int i=0;i<count;++i) {
        const Plan &option=layouts[i];
        const HomeOptions &choice=option.requirements;
        Rect item={r.x+20,r.y+86+78*i,r.w-40,70};
        bool hover=contains(item,app.mouse);
        fill(item,hover ? mint : 0xf9fbf9,10);
        border(item,hover ? pine : edge,hover ? 1.6 : 1,10);
        miniature(option,{item.x+5,item.y+4,84,item.h-8});
        char beds[60];
        const char *title,*detail="Keep the plot and your other choices";
        int changes=(choice.ground!=original.ground)+(choice.bedrooms!=original.bedrooms)+
                    (choice.office!=original.office)+(choice.dining!=original.dining)+(choice.balcony!=original.balcony);
        if (choice.floorCount!=original.floorCount && changes==0) {
            snprintf(beds,sizeof(beds),"Try %d %s",option.floors,option.floors==1 ? "floor" : "floors");
            title=beds;
            detail="Keep your rooms and land. Let the planner decide.";
        } else if (fabs(option.plot.width-proposedHome.plot.width)>epsilon) {
            title=option.plot.width>proposedHome.plot.width ? "Try a wider plot" : "Try a deeper plot";
            detail="Keep all rooms and all four clearances";
        } else if (changes>1) {
            title=choice.bedrooms ? "Try a one-bedroom home" : "Try a studio";
            detail="Living area, kitchen and bath. No extras.";
        } else if (choice.ground!=original.ground && choice.ground!=LivingRooms)
            title=choice.ground==ParkingOnly ? "Keep parking, skip the garden" : "Keep the garden, skip parking";
        else if (choice.ground!=original.ground) {
            title="Start with living space downstairs";
            detail="Keep the rooms. No garden or parking.";
        } else if (choice.bedrooms!=original.bedrooms) {
            snprintf(beds,sizeof(beds),"Try %d %s",choice.bedrooms,choice.bedrooms==1 ? "bedroom" : "bedrooms");
            title=choice.bedrooms ? beds : "Leave out the bedroom";
        } else if (choice.office!=original.office) title="Leave out the office";
        else if (choice.balcony!=original.balcony) title="Leave out the balcony";
        else title="Leave out the dining room";
        label(title,item.x+98,item.y+24,14,ink,true,0,item.w-130);
        label(detail,item.x+98,item.y+46,12.5,muted,false,0,item.w-117);
        icon(ChevronIcon,right(item)-18,item.y+25,pine,14);
        target(item,ChooseLayout,i);
    }
    button({r.x+20,bottom(r)-58,200,39},EditTrialLand,!app.trialLand,NoIcon,app.trialLand ? "Change rooms" : "Adjust setbacks",false,false,true);
    bool changed=app.plan.plot!=proposedHome.plot;
    const char *manual=app.plan.spaces.count ? "Back to my rooms" : changed ? "Use this land only" : "Place rooms myself";
    button({x+5,bottom(r)-58,200,39},SpacesTab,0,NoIcon,manual,false,false,true);
}

static void floorTabs(double width, double left) {
    const Plan &home=displayedHome();
    double slot=fmin(171,(width-left-(app.model ? 235 : 170))/home.floors);
    Rect levels={left+4,46,slot*home.floors,47};
    fill({left,46,width-left,47},paper);
    line(left,92.5,width,92.5,edge);
    if (!app.model) {
        sizeControl(width,54);
        button({width-118,54,33,30},Measure,0,RulerIcon,nullptr,false,false,true,"Measure");
        double end=home.floors>7 || slot<57 ? left+263 : right(levels);
        stairControl(proposedHome,app.ideaLevel,width-123,54,width-123-end);
    }
    if (home.floors>7 || slot<57) {
        floorNavigation({left+8,52,255,35},PreviewFloor,displayedFloor(),home.floors);
        return;
    }
    Records<int> counts;
    if (slot>=104) {
        counts.clear(home.floors*kindCount);
        for (int i=0;i<home.spaces.count;++i) {
            const Space &s=home.spaces[i];
            ++counts[s.floor*kindCount+s.kind];
        }
    }
    for (int i=0;i<home.floors;++i) {
        bool active=displayedFloor()==i && (!app.model || app.modelView==FloorCutaway || home.floors==1);
        Rect tab={levels.x+i*slot,levels.y,slot,46};
        if (active || contains(tab,app.mouse)) fill(tab,active ? mint : canvas);
        if (active) fill({tab.x,bottom(tab)-2,tab.w,2},pine);
        else line(right(tab)-.5,tab.y+8,right(tab)-.5,bottom(tab)-8,edge);
        Color title=active ? pine : ink;
        if (slot<104) label(levelName(i,home),midX(tab),midY(tab),13,title,true,.5,tab.w-6);
        else {
            bool picture=slot>=151;
            if (picture) miniature(home,{tab.x+6,tab.y+5,44,36},i);
            double x=picture ? tab.x+57 : midX(tab);
            double textSpace=tab.w-(picture ? 62 : 10);
            double alignment=picture ? 0 : .5;
            char name[40];
            if (textSpace<91) snprintf(name,sizeof(name),"%s",levelName(i,home));
            else floorTitle(name,sizeof(name),i,home);
            label(name,x,midY(tab)-8,13,title,true,alignment,textSpace);
            const int *rooms=counts.data+i*kindCount;
            const char *detail="Empty";
            if (rooms[Bedroom]) {
                snprintf(name,sizeof(name),"%d %s%s",rooms[Bedroom],rooms[Bedroom]==1 ? "bedroom" : "bedrooms",
                         rooms[Hall] && textSpace>=98 ? " + hall" : "");
                detail=name;
            } else if (rooms[Garden]) detail=rooms[Parking] ? "Garden + car" : "Garden";
            else if (rooms[Parking]) detail="Parking";
            else if (rooms[Hall]) detail=rooms[Kitchen] ? "Hall + kitchen" : "Hall";
            else if (rooms[Office]) detail="Office";
            else {
                for (int kind=0;kind<kindCount;++kind) if (rooms[kind]) {detail=types[kind].name;break;}
            }
            label(detail,x,midY(tab)+10,12,active ? pine : muted,false,alignment,textSpace);
        }
        target(tab,PreviewFloor,i);
    }
}

static void homePreviewNote(double height) {
    const Plan &home=displayedHome();
    const HomeOptions &o=home.requirements;
    Target t=app.homeSample;
    char subject[54],message[148];
    if (!app.sampleFits) snprintf(message,sizeof(message),"Too little space here. Click to see other options.");
    else {
        if (t.action==ChooseLayout) snprintf(subject,sizeof(subject),"%s",layoutNames[t.value]);
        else if (t.action==GroundChoice) {
            const char *names[]={"Garden and parking","Parking","Garden","Living area"};
            snprintf(subject,sizeof(subject),"%s",names[o.ground]);
        } else if (t.action==ToggleExtra) {
            bool added=t.value==Dining ? o.dining : t.value==Office ? o.office : o.balcony;
            snprintf(subject,sizeof(subject),"%s %s",added ? "Add" : "Remove",types[t.value].name);
        } else snprintf(subject,sizeof(subject),"%d %s",o.bedrooms,o.bedrooms==1 ? "bedroom" : "bedrooms");
        snprintf(message,sizeof(message),"%s   ·   %d %s   ·   Click to try",subject,home.floors,home.floors==1 ? "floor" : "floors");
    }
    double w=fmin(app.view.canvas.w-24,textWidth(message,14,true)+38);
    Rect bar={midX(app.view.canvas)-w*.5,height-(app.model ? 109. : 44.),w,40};
    fill(bar,app.sampleFits ? pine : warning,10);
    label(message,midX(bar),midY(bar),14,paper,true,.5,w-24);
    border(t.r,app.sampleFits ? pine : warning,2.1,9);
}

static void houseIdeas(double width, double height, double panel, double left) {
    if (!app.ideaValid) app.targetCount=0;
    commandBar(width,"House ideas");
    if (app.ideaValid) commandButton({286,0,119,46},EditRoads,RoadIcon,"Roads & sun",app.sitePanel);
    if (app.ideaValid && firstShortSetback(proposedHome.plot)>=0) circle(400,10,4,0xffb27b);
    bool reshaped=proposedHome.plot!=app.plan.plot;
    if (app.ideaValid) {
        bool narrow=width<1100;
        double saveX=width-(narrow ? 341 : 403);
        commandButton({saveX,6,narrow ? 37. : 99.,34},SaveCopy,SaveIcon,narrow ? nullptr : "Save copy",false,false,"Keep this idea in My plans");
        double slot=fmin(94,(saveX-413)/3),x=limit(width*.5-141,409,saveX-4-3*slot);
        viewButtons(x,slot);
    }
    commandButton({width-298,6,33,34},canUndo() ? Undo : None,UndoIcon,nullptr,false,false,"Undo");
    commandButton({width-263,6,33,34},canRedo() ? Redo : None,RedoIcon,nullptr,false,false,"Redo");
    line(width-221,12,width-221,34,0x495560);
    commandButton({width-211,7,66,32},Cancel,NoIcon,"Cancel");
    commandButton({width-137,8,125,30},app.ideaValid ? UseHome : None,CheckIcon,reshaped ? "Use changes" : "Use this plan",false,app.ideaValid);
    int selected=findSpace(proposedHome,app.ideaSelected);
    bool changing=app.addingRoom || ((app.replacing || app.dividing) && selected>=0);
    Rect side={0,46,panel,height-46};
    bool editingDoor=!app.sitePanel && !app.model && doorPanel(side,proposedHome);
    if (app.sitePanel) drawSitePanel(side,proposedHome);
    else if (app.trialLand) trialLandPanel(side);
    else if (changing) trialRoomPanel(side,app.addingRoom ? nullptr : &proposedHome.spaces[selected]);
    else if (!app.model && selected>=0 && proposedHome.spaces[selected].kind==Stairs && !app.wall.first) {
        fill(side,paper);line(right(side)-.5,side.y,right(side)-.5,bottom(side),edge);
        double x=side.x+18,y=side.y+30,w=side.w-36;
        const Space &stairs=proposedHome.spaces[selected];
        label(spaceName(stairs),x,y,20,ink,true,0,w-40);
        button({x+w-30,y-15,30,30},CloseSelection,0,CloseIcon,nullptr);
        y=stairPositions(x,y+50,w,proposedHome,stairs);
        label("Linked stairs move together.",x,y,14,ink,true,0,w);
        label("Other rooms may change size or move.",x,y+22,13,muted,false,0,w);
        button({x,bottom(side)-56,w,38},CloseSelection,0,CheckIcon,"Done",false,true);
    }
    else if (!editingDoor) {
        if (app.individualFloors) individualFloorPanel(side);
        else ideaControls(side);
    }
    double center=midX(app.view.canvas);
    if (!app.ideaValid) {changeSuggestions();return;}
    if (app.model && !app.homeSample.action && app.messageUntil>now())
        drawMessage(app.message,{center,height-98},width-left-24,app.error);
    if (app.model && exteriorView(app.modelView)) {
        if (!app.sitePanel) exteriorControls(proposedHome);
        cameraControls(width,height,left,true);
        return;
    }
    floorTabs(width,left);
    if (app.model) {
        cameraControls(width,height,left,true);
        return;
    }
    if (app.homeSample.action) return;
    if (app.drag==SetGap && app.moved) {gapReadout(proposedHome);return;}
    if (app.activeEdge) {
        if (app.messageUntil>now()) drawMessage(app.message,{center,height-100},width-left-26,app.error);
        return;
    }
    fill({left,height-44,width-left,44},paper);
    line(left,height-43.5,width,height-43.5,edge);
    bool editing=app.replacing && !app.dividing && !app.addingRoom && app.floorSample.action!=ChooseRoomType;
    if (!app.ideaSelected || (changing && !editing) || width-left>840) {
        Rect zoom={left+5,height-45,136,46};
        button({zoom.x+4,zoom.y+5,40,36},ZoomOut,0,MinusIcon,nullptr);
        button({zoom.x+47,zoom.y+5,40,36},ZoomIn,0,AddIcon,nullptr);
        button({zoom.x+90,zoom.y+5,40,36},Fit,0,FitIcon,nullptr);
    }
    if (editing) {trialControls(width,height);return;}
    if (changing) {
        if (app.dividing && !app.floorSample.action) divisionPreview();
        if (app.anchored && !app.floorSample.action) {
            Point pin=screen(app.anchor);
            circle(pin.x,pin.y,15,pine);
            ring(pin.x,pin.y,15,paper,2);
            icon(AddIcon,pin.x,pin.y,paper,19);
        }
        const char *message=app.dividing ? "Choose a room for the shaded part." : "Point to a room type to try it here.";
        bool problem=false;
        if (app.floorSample.action) {
            int index=findSpace(app.before,app.sampleSpace);
            if (index<0) {
                message=!app.addingRoom ? "Try turning the wall." :
                        app.anchored ? "Try Find space." : "Try a different floor.";
                problem=true;
            }
            else {
                const Space &room=app.before.spaces[index];
                const char *issue=furnitureWarning(app.before,room);
                message=issue ? issue : app.addingRoom ? (app.sampleMovesRooms ? "Add and refit this floor." : "Click to add it here.") :
                        "Click the picture to keep this change.";
                problem=issue!=nullptr;
            }
        } else if (app.messageUntil>now()) {message=app.message;problem=app.error;}
        label(message,center,height-22,13,problem ? warning : pine,true,.5,width-left-313);
        return;
    }
    if (app.drag==NoDrag && (app.wall.first || !hit(app.mouse).action)) wallControls();
    if (app.ideaSelected) {trialControls(width,height);return;}
    double y=height-22;
    if (app.messageUntil>now()) drawMessage(app.message,{center,height-72},width-left-24,app.error);
    {
        bool compact=width-left<730;
        const Concern *first=app.review.count ? &app.review.concerns[0] : nullptr;
        bool door=first && first->problem==NoDoor && first->neighbor>=0;
        bool entrance=first && first->problem==NoEntrance && proposedHome.entrance.mode!=AutomaticEntrance;
        bool repair=entrance || door || app.repairLayout>=0;
        double end=width-9;
        if (repair) {
            char fix[64];
            if (entrance) snprintf(fix,sizeof(fix),"Restore entry");
            else if (door) snprintf(fix,sizeof(fix),"Add a doorway");
            else {
                int count=layouts[app.repairLayout].floors;
                snprintf(fix,sizeof(fix),"Fit rooms on %d %s",count,count==1 ? "floor" : "floors");
            }
            button({end-170,height-37,170,30},ApplyRepair,0,door ? LinkIcon : PlotIcon,fix,false,true);
            end-=178;
        }
        button({compact ? center-64 : end-128,height-37,128,30},AddSpace,0,AddIcon,"Add a space",true);
        if (compact) return;
        double start=left+150,space=end-140-start;
        center=start+space*.5;
        if (repair && first) {
            char problem[180];
            concernText(problem,sizeof(problem),proposedHome,*first);
            label(problem,center,y,13,warning,true,.5,space);
            return;
        }
        int spaces=0;
        double occupied=0;
        for (int i=0;i<proposedHome.spaces.count;++i) {
            const Space &s=proposedHome.spaces[i];
            if (s.floor!=app.ideaLevel) continue;
            occupied+=area(s.bounds);
            ++spaces;
        }
        char summary[110],amount[36];
        squareText(amount,sizeof(amount),occupied,proposedHome.metric);
        snprintf(summary,sizeof(summary),"%d spaces    ·    %s on this floor",spaces,amount);
        label(summary,center,y-8,12.5,ink,true,.5,space);
        label(app.trialLand ? "Drag an arrow to adjust the gap." : "Drag a wall to resize. Click a room to change it.",center,y+8,12,muted,false,.5,space);
    }
}

static void comparePlans(double width, double height) {
    const SavedDesign &saved=designs[app.comparedPlan];
    const Plan &copy=saved.plan;
    fill({0,0,width,72},paper);
    drawMark(24,18,36);
    label("Compare plans",72,36,21,ink,true);
    button({width-456,15,119,42},BrowsePlans,0,FileIcon,showingHistory ? "History" : showingExamples ? "Examples" : "My plans",false,false,true);
    button({width-325,15,137,42},Cancel,0,NoIcon,"Keep current",false,false,true);
    button({width-176,15,154,42},SelectPlan,app.comparedPlan,CheckIcon,showingHistory ? "Restore" : "Open copy",false,true);
    line(0,71.5,width,71.5,edge);
    int count=copy.floors>app.plan.floors ? copy.floors : app.plan.floors;
    bool pictured=app.comparisonFloor<0;
    double slot=fmin(146,(width-62)/(count+1));
    Rect levels={(width-slot*(count+1))*.5-5,89,slot*(count+1)+10,49};
    if (count>7 || slot<75) {
        floorNavigation({width*.5-179,94,278,39},CompareFloor,pictured ? 0 : app.comparisonFloor,count,!pictured);
        button({width*.5+105,94,74,39},CompareFloor,pictured ? 0 : -1,NoIcon,"3D",pictured,false,true);
    } else {
        card(levels,12);
        for (int i=0;i<=count;++i)
            button({levels.x+5+i*slot,levels.y+5,slot,39},CompareFloor,i<count ? i : -1,NoIcon,i<count ? levelName(i) : "3D",
                   app.comparisonFloor==(i<count ? i : -1));
    }
    Rect panel={22,154,(width-62)*.5,height-206};
    double scale=fmin((panel.w-104)/fmax(app.plan.plot.width,copy.plot.width),
                      (panel.h-212)/fmax(depth(app.plan.plot),depth(copy.plot)));
    for (int i=0;i<2;++i) {
        const Plan &plan=i ? copy : app.plan;
        card(panel,17);
        label(i ? showingHistory ? "History" : showingExamples ? "Example" : "Saved copy" : "Current plan",panel.x+22,panel.y+25,13,pine,true);
        if (i) label(saved.date,right(panel)-22,panel.y+25,13,muted,false,1);
        label(plan.name,panel.x+22,panel.y+52,21,ink,true,0,panel.w-44);
        int bedrooms=0,baths=0;
        for (int j=0;j<plan.spaces.count;++j) {
            if (plan.spaces[j].kind==Bedroom) ++bedrooms;
            if (plan.spaces[j].kind==Bath) ++baths;
        }
        char summary[160],amount[28];
        number(amount,sizeof(amount),plan.plot.area*squareUnit(app.plan),3);
        snprintf(summary,sizeof(summary),"%s %s   ·   %d %s   ·   %d %s   ·   %d %s",amount,areaUnit(),
                 plan.floors,plan.floors==1 ? "floor" : "floors",bedrooms,bedrooms==1 ? "bedroom" : "bedrooms",baths,baths==1 ? "bath" : "baths");
        label(summary,panel.x+22,panel.y+82,14,muted,false,0,panel.w-44);
        Rect frame={panel.x+10,panel.y+102,panel.w-20,panel.h-112};
        fill(frame,canvas,10);
        if (pictured) drawComparedHome(i,plan,frame);
        else if (app.comparisonFloor<plan.floors) drawComparisonFloor(plan,app.comparisonFloor,frame,scale);
        else label("This plan has no floor at this level.",midX(frame),midY(frame),15,muted,true,.5,frame.w-35);
        panel.x+=panel.w+18;
    }
    label(app.error && app.messageUntil>now() ? app.message : pictured ? "" : "Both plans use the same scale.",width*.5,height-26,14,muted,false,.5);
}

static void plansMenu(double width, double height) {
    app.targetCount=0;
    fill({0,0,width,height},ink,0,.33);
    Rect r={width*.5-393,height*.5-278,786,556};
    card(r,20);
    label(showingHistory ? "History" : showingExamples ? "Examples" : "My plans",r.x+28,r.y+36,22,ink,true);
    button({r.x+150,r.y+16,104,40},BrowsePlans,showingExamples ? 0 : 1,NoIcon,showingExamples ? "My plans" : "Examples",false,false,true);
    button({r.x+261,r.y+16,96,40},BrowsePlans,showingHistory ? 0 : 2,NoIcon,showingHistory ? "My plans" : "History",false,false,true);
    button({right(r)-64,r.y+17,38,38},Cancel,0,CloseIcon,nullptr);
    bool kept=app.kept && !(app.field==ProjectName && !app.replace);
    button({right(r)-219,r.y+16,147,40},SaveCopy,0,kept ? CheckIcon : SaveIcon,kept ? "In My plans" : "Save version",kept,!kept);
    button({r.x+364,r.y+16,98,40},BlankPlan,0,AddIcon,"New plan",false,false,true);
    button({r.x+469,r.y+16,91,40},BlankFlat,0,AddIcon,"New flat",false,false,true,"Plan the inside of an apartment");
    label("Plan name",r.x+28,r.y+76,14,ink,true);
    field({r.x+116,r.y+58,251,35},ProjectName,nullptr,0,nullptr,app.plan.name);
    const char *status=app.saved ? "Draft on this device" : "Draft not saved";
#ifdef __EMSCRIPTEN__
    if (app.saved) status="Draft in this browser";
#endif
    label(showingHistory ? "Restore an earlier edit" : showingExamples ? "Open an example" : status,
          right(r)-28,r.y+76,14,app.saved ? muted : warning,false,1,350);
    line(r.x+28,r.y+102,right(r)-28,r.y+102,edge);
    int index=designPage*pageSize;
    if (!designCount) {
        miniature(app.plan,{midX(r)-175,r.y+133,350,191});
        label(app.plan.name,midX(r),r.y+350,18,ink,true,.5,500);
        label(showingHistory ? "No earlier edits" : "No saved versions yet",midX(r),r.y+380,14,muted,false,.5);
    }
    for (int i=0;i<pageSize && index+i<designCount;++i) {
        const SavedDesign &design=designs[i];
        Rect tile={r.x+28+(i%3)*248,r.y+122+(i/3)*180,234,166};
        bool over=contains(tile,app.mouse);
        fill(tile,over ? 0xf9fffb : paper,12);
        border(tile,over ? pine : edge,over ? 1.8 : 1,12);
        if (design.plan.floors<1) {
            label("Cannot open file",midX(tile),midY(tile),13,warning,true,.5);
            continue;
        }
        if (drawDesignPicture(i,{tile.x+1,tile.y+2,125,98})) {
            miniature(design.plan,{tile.x+131,tile.y+10,93,79},design.plan.floors>1 ? 1 : 0);
        } else if (design.plan.floors==1) miniature(design.plan,{tile.x+7,tile.y+7,tile.w-14,86});
        else {
            miniature(design.plan,{tile.x+7,tile.y+7,108,86},0);
            miniature(design.plan,{tile.x+119,tile.y+7,108,86},1);
        }
        label(design.plan.name,tile.x+12,tile.y+110,14,ink,true,0,tile.w-86);
        char floors[36];
        if (!design.plan.spaces.count) {
            char area[28];
            number(area,sizeof(area),design.plan.plot.area*squareUnit(design.plan),3);
            snprintf(floors,sizeof(floors),"%s %s",area,design.plan.metric ? "m²" : "ft²");
        } else if (flat(design.plan.plot)) snprintf(floors,sizeof(floors),"Flat");
        else snprintf(floors,sizeof(floors),"%d %s",design.plan.floors,design.plan.floors==1 ? "floor" : "floors");
        label(floors,right(tile)-12,tile.y+110,12.5,muted,false,1);
        label(design.date,tile.x+12,tile.y+141,12,muted,false,0,118);
        target(tile,SelectPlan,i);
        button({right(tile)-93,tile.y+126,83,31},ComparePlan,i,NoIcon,"Compare",true);
    }
    line(r.x+28,r.y+484,right(r)-28,r.y+484,edge);
    button({r.x+28,r.y+501,160,38},OpenPlan,0,FileIcon,"Open a plan file",false,false,true);
    if (designCount>pageSize) {
        double last=right(r)-28;
        if (index>0) button({last-187,r.y+501,89,38},VersionPage,designPage-1,NoIcon,"Newer",false,false,true);
        if (index+pageSize<designCount) button({last-89,r.y+501,89,38},VersionPage,designPage+1,NoIcon,"Older",false,false,true);
    }
    if (now()<app.messageUntil) label(app.message,midX(r),r.y+519,13,app.error ? warning : pine,true,.5,345);
}

void placeMenu(double width,double height) {
    app.targetCount=0;
    bool phone=app.touch;
    if (app.field==PlaceSearch && strcmp(app.input,app.placeQuery)) {
        snprintf(app.placeQuery,sizeof(app.placeQuery),"%s",app.input);
        app.placeTop=0;
    }
    Rect r={0,0,width,height-(app.field ? 250 : 0)};
    if (phone) fill({0,0,width,height},paper);
    else {
        fill({0,0,width,height},ink,0,.33);
        double h=fmin(566,height-24);
        r={midX(r)-230,(height-h)*.5,460,h};
        card(r,20);
    }
    bool shallow=r.h<330;
    double edgeSpace=phone ? 14 : 26,x=r.x+edgeSpace,w=r.w-2*edgeSpace,y=r.y+(phone ? 8 : 20);
    if (!shallow) label("Where is your plot?",x,y+20,20,ink,true,0,w-46);
    button({right(r)-edgeSpace-38,y,38,40},Cancel,0,CloseIcon,nullptr);
    if (!shallow) y+=50;
    Rect search={x,y,shallow ? w-46 : w,42};
    field(search,PlaceSearch,nullptr,0,nullptr,app.placeQuery);
    if (!app.placeQuery[0]) label("Search your state or city",search.x+16,midY(search),15,muted,false,0,search.w-30);
    y+=50;
    double row=phone ? 46 : 44;
    const Locality *places[placeLimit];
    int count=searchPlaces(app.placeQuery,places,placeLimit);
    bool tight=r.h<200;
    int visible=tight ? 1 : (int)limit(floor((r.y+r.h-y-52)/row)-1,1,placeLimit);
    app.placeTop=limit(app.placeTop,0,fmax(0,count-visible));
    int first=(int)app.placeTop;
    if (!count) {
        label("Not listed. Search your state, or choose Custom.",x+12,y+18,13.5,muted,false,0,w-24);
        y+=row;
    }
    int rows=count-first<visible ? count-first : visible;
    for (int i=0;i<(tight ? rows : rows+1);++i) {
        const Locality *place=i<rows ? places[first+i] : nullptr;
        int code=place ? place->code : 0;
        Rect line={x,y,w,row-4};
        bool active=app.placeQuery[0] && place && !i && !first,hover=contains(line,app.mouse);
        fill(line,active ? mint : hover ? canvas : paper,8);
        if (active || !place) border(line,active || hover ? pine : 0xd9e1dc,1,8);
        const char *state=app.plan.plot.place==code ? "In use" : !place ? "Add your own rules" : rulebook(code) ? "Rules ready" : "No rules yet";
        double tag=textWidth(state,12.5)+24;
        char name[120]="Custom";
        if (place) matchedName(name,sizeof(name),app.placeQuery,*place);
        label(name,x+12,midY(line),15,active ? pine : ink,active,0,w-tag-14);
        label(state,right(line)-12,midY(line),12.5,place && rulebook(code) ? 0x2f7a55 : muted,false,1);
        target(line,SelectPlace,code);
        y+=row;
    }
    if (tight || count<=visible) return;
    char text[40];
    snprintf(text,sizeof(text),"%d to %d of %d",first+1,first+visible<count ? first+visible : count,count);
    double bottomRow=bottom(r)-46;
    label(text,x+12,bottomRow+19,12.5,muted);
    if (first>0) button({x+w-180,bottomRow,86,38},PlacePage,first>visible ? first-visible : 0,NoIcon,"Back",false,false,true);
    if (first+visible<count) button({x+w-86,bottomRow,86,38},PlacePage,first+visible,NoIcon,"More",false,false,true);
}

static void exportMenu(double width) {
    app.targetCount=0;
    constexpr int count=5;
    Rect r={width-319,65,299,49+count*59};
    card(r,14);
    label("Drawings and files",r.x+18,r.y+23,15,ink,true);
    bool site=!app.plan.spaces.count && app.plan.floors==1;
    const char *title[count]={"Drawing set","Presentation",site ? "Site plan" : "Floor plan","3D image","Editable plan"};
    const char *detail[count]={"Every sheet, as PDF or CAD",site ? "Add rooms first" : "The whole house in one picture",site ? "Land and surroundings" : "Current floor in PNG format",app.model && exteriorView(app.modelView) ? "Exterior at this angle" :
        app.model && app.modelView==FloorStack ? "All floors at this angle" : "Current floor, centred to fit","Reopen from My plans"};
    const char *format[count]={"PDF","PNG","PNG","PNG","HOUSE"};
    FileType types[count]={Document,CoverImage,Picture,ModelImage,Editable};
    for (int i=0;i<count;++i) {
        Rect option={r.x+7,r.y+42+i*59,r.w-14,57};
        if (contains(option,app.mouse)) fill(option,mint,9);
        fill({option.x+10,option.y+9,48,39},0xe3eee6,8);
        label(format[i],option.x+34,midY(option),11,pine,true,.5,42);
        label(title[i],option.x+70,option.y+18,14,ink,true);
        label(detail[i],option.x+70,option.y+38,12.5,muted);
        if (types[i]==Document) target(option,ViewDrawings);
        else if (types[i]!=CoverImage || app.plan.spaces.count) target(option,ExportFile,types[i]);
    }
}

static Rect nearPoint(Point p, double width, double height) {
    Rect bounds=app.view.canvas;
    double x=p.x+28+width<right(bounds)-18 ? p.x+28 : p.x-28-width;
    return {limit(x,bounds.x+12,right(bounds)-width-12),limit(p.y-height*.5,bounds.y+81,bottom(bounds)-height-82),width,height};
}

static void edgeControls() {
    Field side=app.activeEdge;
    bool trial=app.menu==HouseIdeas;
    bool margins=(trial || app.step!=Land) && side>=Front && side<=Right;
    bool cut=side==CutWidth;
    bool width=side==Left || side==Right || side==Width;
    const Plot &p=trial ? proposedHome.plot : app.plan.plot;
    const char *edgeName=side==Front ? "Front" : side==Back ? "Back" : side==Left ? "Left" : "Right";
    Rect r=nearPoint(app.edgeAnchor,264,margins ? 156 : cut ? 102 : 151);
    bool bar=trial || app.step==Rooms;
    if (bar) {
        double w=fmin(680,app.view.canvas.w-28);
        r={midX(app.view.canvas)-w/2,bottom(app.view.canvas)-74,w,56};
    }
    if (showGroundChoices()) r.y=fmin(r.y,bottom(app.view.canvas)-r.h-140);
    card(r,14);
    target(r,Dismiss);
    char title[64],amount[32];
    if (cut) {
        snprintf(title,sizeof(title),"%s",p.shape==Taper ? "Taper" : "Cut corner");
    } else {
        double value=margins ? gapValue(p,side) : width ? p.width : depth(p);
        lengthText(amount,sizeof(amount),value,app.plan.metric);
        snprintf(title,sizeof(title),"%s  ·  %s",margins ? edgeName : width ? "Width" : "Depth",amount);
    }
    bool small=bar && r.w<615;
    double x=r.x+12,y=r.y+(bar ? 8 : 46);
    double titleWidth=bar ? (small ? 132 : 171) : r.w-79;
    double middle=bar ? midY(r) : r.y+23;
    label(title,x+2,middle,small ? 13 : 15,ink,true,0,titleWidth-(bar && !trial ? 34 : 4));
    if (!trial)
        button({bar ? x+titleWidth-34 : right(r)-67,middle-16,31,32},EditField,margins || cut ? side : width ? Width : Depth,
               PencilIcon,nullptr,false,false,false,"Enter a measurement");
    button({right(r)-36,middle-16,30,32},Dismiss,0,CloseIcon,nullptr);
    if (bar) x+=titleWidth;
    double available=right(r)-x-42;
    if (margins) {
        int imperial[]={0,20,30,50},metric[]={0,5,10,15};
        double nudge=bar ? (small ? 55 : 87) : 116;
        double stride=bar ? (available-2*nudge-6)/4 : 61;
        for (int i=0;i<4;++i) {
            int d=app.plan.metric ? metric[i] : imperial[i];
            number(amount,sizeof(amount),d*.1,1);
            snprintf(title,sizeof(title),"%s %s",amount,lengthUnit());
            bool active=fabs(d*.1-gapValue(p,side)*unit(app.plan))<epsilon;
            button({x+stride*i,y,stride-5,40},SetEdgeGap,d,NoIcon,d ? title : "None",active,false,true);
        }
        if (bar) x+=stride*4;
        else y+=51;
        button({x,y,nudge,40},NudgeGap,-(int)side,small ? NoIcon : MinusIcon,"Less",false,false,true);
        button({x+nudge+6,y,nudge,40},NudgeGap,side,small ? NoIcon : AddIcon,"More",false,true);
    } else {
        double step=bar ? (available-14)*.3 : 116;
        button({x,y,step,40},AdjustEdge,-1,MinusIcon,cut ? "Smaller" : width ? "Narrower" : "Shorter",false,false,true);
        button({x+step+7,y,step,40},AdjustEdge,1,AddIcon,cut ? "Larger" : width ? "Wider" : "Deeper",false,true);
        if (!cut) {
            if (side==Width || side==Depth) snprintf(title,sizeof(title),"Adjust setbacks");
            else snprintf(title,sizeof(title),"Leave space on the %s",side==Left ? "left" : side==Right ? "right" : side==Front ? "front" : "back");
            Rect adjust=bar ? Rect{x+step*2+14,y,available-2*step-14,40} : Rect{x,y+51,240,40};
            button(adjust,LeaveSpace,0,NoIcon,title,true);
        }
    }
}

static void placementBar() {
    const Kind ground[]={Garden,Parking,Hall,Stairs,Bedroom,Kitchen};
    const Kind upper[]={Hall,Bedroom,Kitchen,Bath,Dining,Balcony};
    const Kind *kinds=app.level ? upper : ground;
    Rect canvas=app.view.canvas;
    bool large=showGroundChoices();
    double h=large ? 81 : 58;
    double w=fmin(114,(canvas.w-82)/7);
    double x=midX(canvas)-(7*w+48)/2;
    double y=bottom(canvas)-h-(large ? 20 : 12);
    label("What goes here?",midX(canvas),113,19,ink,true,.5);
    button({right(canvas)-116,95,96,36},Dismiss,0,CloseIcon,"Cancel",false,false,true);
    for (int i=0;i<7;++i) {
        Rect tile={x+i*(w+8),y,w,h};
        bool hover=contains(tile,app.mouse);
        fill({tile.x,y+3,w,h},ink,11,.1);
        fill(tile,hover ? mint : paper,11);
        border(tile,hover ? pine : 0xb3c9bc,hover ? 1.8 : 1.2,11);
        double side=large ? 43 : 29;
        Rect picture={midX(tile)-side*.65,y+(large ? 9 : 5),1.3*side,side};
        if (i==6) icon(MoreIcon,midX(tile),midY(picture),pine,26);
        else {
            Kind kind=kinds[i];
            fill(picture,types[kind].fill,6);
            cairo_save(pen);
            clip(picture,6);
            if (kind==Parking) {picture.x=midX(picture)-side*.5;picture.w=side;}
            drawContents(kind,picture,side/(kind==Parking ? 16.5 : fmax(types[kind].width,types[kind].depth)),0);
            cairo_restore(pen);
        }
        label(i==6 ? "More" : types[kinds[i]].name,midX(tile),bottom(tile)-(large ? 16 : 12),13.5,
              hover ? pine : ink,true,.5,w-8);
        if (i==6) target(tile,MoreSpaces);
        else target(tile,AddHere,kinds[i]);
    }
}

static void markedSpot() {
    if (app.step!=Rooms) placementBar();
    Target over=hit(app.mouse);
    Point pin=screen(app.anchor);
    const char *problem=nullptr;
    cairo_save(pen);
    clip(app.view.canvas);
    if (over.action==AddHere) {
        Kind kind=(Kind)over.value;
        Rect room=placeAt(app.plan,app.level,kind,app.anchor);
        problem=room.w<1-epsilon ? "Choose a larger spot" : furnitureWarning(kind,room);
        Rect g=screenRect(room);
        if (room.w>=1-epsilon) {
            fill(g,types[kind].fill);
            if (app.furniture) {
                cairo_save(pen);
                clip(g);
                drawContents(kind,g,app.view.scale,furnitureTurns(kind,room,0));
                cairo_restore(pen);
            }
            dash(6,4);border(g,problem ? warning : pine,2.5);dash();
        }
    }
    if (over.action==AddHere && !problem) {
        circle(pin.x,pin.y,5,pine);
        ring(pin.x,pin.y,5,paper,1.8);
    } else {
        Color c=problem ? warning : pine;
        circle(pin.x,pin.y,22,c,.14);
        circle(pin.x,pin.y,15,c);ring(pin.x,pin.y,15,paper,2);
        icon(AddIcon,pin.x,pin.y,paper,19);
        if (problem) {
            double w=textWidth(problem,13,true)+20;
            double x=limit(pin.x-w*.5,app.view.canvas.x+5,right(app.view.canvas)-w-5);
            fill({x,pin.y-56,w,30},warning,8);
            label(problem,x+w*.5,pin.y-41,13,paper,true,.5);
        }
    }
    cairo_restore(pen);
}

void doorControls(Rect panel,const Plan &plan,const Space &a,const Space &b,int link) {
    double x=panel.x,y=panel.y,w=panel.w;
    DoorChoice choice=plan.links[link].door;
    Opening door=opening(plan,a,b,choice);
    char title[128];
    snprintf(title,sizeof(title),"%s  /  %s",spaceName(a),spaceName(b));
    label(title,x,y+14,14,ink,true,0,w-38);
    button({right(panel)-36,y-6,40,39},Dismiss,0,CloseIcon,nullptr);
    y+=34;
    double column=(w+4)*.25;
    const char *names[]={"Frame","Open","Arch","Pocket"};
    bool removable=removableWall(plan,a,b);
    if (choice.type==NoPartition) {
        button({x,y,w,40},ToggleDoor,0,NoIcon,"Restore solid wall",false,false,true);
        label("Restore a doorway",x,y+67,14,ink,true);
        y+=86;
    }
    for (int i=0;i<NoPartition;++i) {
        Rect r={x+i*column,y,column-4,49};
        bool selected=choice.type==i;
        button(r,DoorForm,i,NoIcon,nullptr,selected,false,true);
        Color c=selected ? pine : muted;
        double cx=midX(r),cy=y+6;
        if (i==Archway) {
            cairo_arc(pen,cx,cy+9,9,pi,2*pi);
            color(c);cairo_set_line_width(pen,2);cairo_stroke(pen);
        } else line(cx-10,cy,cx+10,cy,c,i==WoodFrame ? 3 : 1.4);
        for (int k=-1;k<=1;k+=2) {
            line(cx+k*9,cy+(i==Archway ? 9 : 0),cx+k*9,cy+19,c,i==WoodFrame ? 3 : 1.5);
            if (i==PocketDoor) fill({cx+(k==-1 ? -8 : 4),cy+2,4,17},0xb98254);
        }
        label(names[i],cx,y+36,12.5,c,true,.5,r.w-4);
    }
    y+=54;
    if (choice.type==NoPartition) return;
    const char *positions[]={door.vertical ? "Back" : "Left","Centre",door.vertical ? "Front" : "Right","Auto"};
    const int values[]={0,500,1000,-1};
    for (int i=0;i<4;++i)
        button({x+i*column,y,column-4,40},DoorPosition,values[i],NoIcon,positions[i],choice.position==values[i],false,true);
    y+=45;
    button({x,y,42,41},DoorWidth,-1,MinusIcon,nullptr,false,false,true,"Narrow the opening");
    button({right(panel)-42,y,42,41},DoorWidth,1,AddIcon,nullptr,false,false,true,"Widen the opening");
    button({right(panel)-86,y,40,41},DoorWidth,0,UndoIcon,nullptr,false,false,true,"Restore the suggested width");
    Rect size={x+46,y,w-136,41};
    if (app.field==OpeningWidth) itemLengthField(size,OpeningWidth,door.width);
    else {
        char amount[30];
        button(size,EditField,OpeningWidth,NoIcon,nullptr,false,false,true,"Set the opening width");
        shortDistance(amount,sizeof(amount),door.width,plan.metric);
        snprintf(title,sizeof(title),"Width   %s",amount);
        label(title,midX(size),y+11,13,ink,true,.5,size.w-6);
        shortDistance(amount,sizeof(amount),clearDoorWidth(door),plan.metric);
        snprintf(title,sizeof(title),"Clear   %s",amount);
        label(title,midX(size),y+30,12,muted,false,.5,size.w-6);
    }
    y+=47;
    bool merge=app.touch && !app.room.id && canJoin(a,b);
    double offset=merge ? w*.34 : 0,half=(w-offset-6)*.5;
    button({x+offset,y,removable ? half : w-offset,40},ToggleDoor,0,NoIcon,merge ? "Close" : "Close doorway",false,false,true,"Fill this opening with a wall");
    if (removable) button({x+offset+half+6,y,half,40},DoorForm,NoPartition,NoIcon,"Remove wall",false,true,false,"Keep both rooms and their furniture");
    if (!app.room.id && app.touch && canJoin(a,b))
        button({x,y,w*.34-2,40},JoinRooms,0,NoIcon,"Merge",false,false,true);
    if (!app.room.id && !app.touch && canJoin(a,b))
        button({x,y+46,w,34},JoinRooms,0,NoIcon,"Merge into one room",false,false,true,"Replace the second room with the first");
}

static bool doorPanel(Rect panel,const Plan &plan) {
    if (!app.wall.first || (app.drag!=NoDrag && app.drag!=MoveDoor)) return false;
    int link=linkIndex(plan,app.wall.first,app.wall.second);
    int first=findSpace(plan,app.wall.first),second=findSpace(plan,app.wall.second);
    if (first<0 || second<0) return false;
    const Space &a=plan.spaces[first],&b=plan.spaces[second];
    if (link<0) {
        if (!removableWall(plan,a,b)) return false;
        fill(panel,paper);
        Rect r=inset(panel,15);
        char title[128];
        snprintf(title,sizeof(title),"%s  /  %s",spaceName(a),spaceName(b));
        label(title,r.x,r.y+16,16,ink,true,0,r.w-42);
        button({right(r)-36,r.y,36,34},Dismiss,0,CloseIcon,nullptr);
        button({r.x,r.y+52,r.w,40},ToggleDoor,0,LinkIcon,"Add doorway",false,false,true);
        button({r.x,r.y+100,r.w,40},DoorForm,NoPartition,NoIcon,"Remove wall",false,true);
        if (canJoin(a,b)) button({r.x,r.y+148,r.w,40},JoinRooms,0,NoIcon,"Merge into one room",false,false,true);
        button({r.x,bottom(r)-38,r.w,38},Dismiss,0,CheckIcon,"Done",false,true);
        return true;
    }
    Opening door=opening(plan,a,b,plan.links[link].door);
    if (!door.width) return false;
    fill(panel,paper);
    line(right(panel)-.5,panel.y,right(panel)-.5,bottom(panel),edge);
    Rect r=inset(panel,15);
    doorControls(r,plan,a,b,link);
    double y=r.y+(canJoin(a,b) && door.type!=NoPartition ? 293 : 250);
    if (door.type==NoPartition) y=r.y+160;
    else {
        double origin=door.vertical ? door.center.y-app.wall.start.y : door.center.x-app.wall.start.x;
        double length=door.vertical ? app.wall.end.y-app.wall.start.y : app.wall.end.x-app.wall.start.x;
        char left[26],rightSide[26],note[104];
        shortDistance(left,sizeof(left),origin-door.width*.5,plan.metric);
        shortDistance(rightSide,sizeof(rightSide),length-origin-door.width*.5,plan.metric);
        snprintf(note,sizeof(note),"%s  %s     %s  %s",door.vertical ? "Back" : "Left",left,door.vertical ? "Front" : "Right",rightSide);
        label(note,r.x,y+6,13,ink,false,0,r.w);
        y+=28;
    }
    double height=fmin(r.w*.84,bottom(r)-y-100);
    WalkView view={};
    if (height>100 && doorView(plan,view)) {
        Rect frame={r.x,y,r.w,height};
        if (interiorScene(plan,frame,view)) {
            border(frame,edge);
            target(frame,EnterWalk,0,"Walk through this doorway");
            y+=height+6;
            button({r.x,y,r.w,35},EnterWalk,0,EyeIcon,"Walk through",false,false,true);
        }
    }
    button({r.x,bottom(r)-38,r.w,38},Dismiss,0,CheckIcon,"Done",false,true);
    return true;
}

static void wallControls() {
    Wall wall=app.wall.first ? app.wall : wallAt(app.mouse);
    if (!wall.first) return;
    Point a=screen(wall.start),b=screen(wall.end);
    const Plan &plan=app.menu==HouseIdeas ? proposedHome : app.plan;
    int first=findSpace(plan,wall.first),second=findSpace(plan,wall.second);
    if (first<0 || (wall.second && second<0)) return;
    const Space &s=plan.spaces[first],&other=plan.spaces[second<0 ? first : second];
    if (app.wall.first && linked(plan,s.id,other.id) && hypot(wall.end.x-wall.start.x,wall.end.y-wall.start.y)>=2-epsilon) return;
    line(a.x,a.y,b.x,b.y,pine,6,.86);
    if (app.wall.first && removableWall(plan,s,other)) return;
    Point center={(a.x+b.x)/2,(a.y+b.y)/2};
    circle(center.x,center.y,10,paper);
    ring(center.x,center.y,10,pine,1.7);
    if (wall.edge<4) {
        line(center.x-3,center.y-4,center.x-3,center.y+4,pine,1.6);
        line(center.x+3,center.y-4,center.x+3,center.y+4,pine,1.6);
    } else {
        line(center.x-4,center.y-3,center.x+4,center.y-3,pine,1.6);
        line(center.x-4,center.y+3,center.x+4,center.y+3,pine,1.6);
    }
    if (!app.wall.first) return;
    bool joined=canJoin(s,other);
    bool connected=linked(plan,s.id,other.id);
    Rect popup=nearPoint(center,216,joined ? 153 : 104);
    card(popup,14);
    target(popup,Dismiss);
    char title[150];
    snprintf(title,sizeof(title),"%s  /  %s",spaceName(s),spaceName(other));
    label(title,popup.x+14,popup.y+23,14,ink,true,0,popup.w-56);
    button({right(popup)-36,popup.y+6,30,30},Dismiss,0,CloseIcon,nullptr);
    button({popup.x+11,popup.y+46,popup.w-22,42},ToggleDoor,0,LinkIcon,connected ? "Close doorway" : "Add doorway",false,true);
    if (joined) button({popup.x+11,popup.y+97,popup.w-22,42},JoinRooms,0,PlotIcon,"Join into one room",false,false,true);
}

static void divisionPreview() {
    bool preview=app.menu==HouseIdeas;
    const Plan &plan=preview ? proposedHome : app.plan;
    int index=findSpace(plan,preview ? app.ideaSelected : app.selected);
    if (index<0) return;
    Rect first=plan.spaces[index].bounds;
    Rect second=screenRect(division(first,app.across));
    Target t=hit(app.mouse);
    bool over=t.action==QuickAdd;
    if (over) {
        Kind kind=(Kind)t.value;
        fill(second,types[kind].fill);
        if (app.furniture) drawContents(kind,second,app.view.scale,0);
    }
    fill(second,pine,0,.24);
    dash(6,4);border(second,pine,2.5);dash();
    double w=fmin(second.w-8,135);
    if (w>32) {
        fill({midX(second)-w/2,midY(second)-16,w,32},pine,8);
        label(over ? types[t.value].name : "New space",midX(second),midY(second),13,paper,true,.5,w-8);
    }
}

static void editOverlay() {
    if (app.confirmation || app.menu || app.hand || app.northOpen || app.drag!=NoDrag) return;
    Target hover=hit(app.mouse);
    if (hover.action==EditPartition) {
        Rect a=app.plan.spaces[findSpace(app.plan,app.selected)].bounds;
        Rect b=app.plan.spaces[findSpace(app.plan,hover.value)].bounds;
        Point first=screen({fmax(a.x,b.x),fmax(a.y,b.y)});
        Point last=screen({fmin(right(a),right(b)),fmin(bottom(a),bottom(b))});
        line(first.x,first.y,last.x,last.y,pine,6,.88);
        return;
    }
    if (app.anchored) {markedSpot();return;}
    if (app.activeEdge) {edgeControls();return;}
    if (app.step!=Rooms) return;
    if (app.dividing) divisionPreview();
    else if (!hit(app.mouse).action || app.wall.first) wallControls();
}

static void drawWorkspace(int width, int height) {
    app.targetCount=0;
    double panel=width>=1230 ? 294 : 278;
    double left=panel;
    app.view.canvas={left,46,width-left,height-46.};
    cairo_set_line_join(pen,CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(pen,CAIRO_LINE_CAP_ROUND);
    fill({0,0,(double)width,(double)height},canvas);
    if (app.menu==PlanDetails) {drawPlanDetails(width,height);return;}
    if (app.menu==ViewDrawings) {drawSheets(width,height);return;}
    if (app.ruler.active) {drawRuler(width,height);return;}
    if (app.walk.active) {drawWalk(width,height);return;}
    if (app.room.id) {drawRoomEditor(width,height);return;}
    if (app.menu==ComparePlan) {comparePlans(width,height);return;}
    bool preview=app.menu==HouseIdeas;
    if (app.model && (!preview || app.ideaValid)) {
        if (!drawModel(preview ? displayedHome() : app.plan,preview ? displayedFloor() : app.level,app.modelView)) {
            app.model=false;
            notify("Could not draw the 3D view. Your plan is unchanged.",true);
            drawPlan();
        } else drawGrip();
    } else drawPlan();
    if (app.menu==HouseIdeas) {
        houseIdeas(width,height,panel,left);
        if (app.activeEdge && app.ideaValid && !app.model) edgeControls();
        if (app.floorOptions) floorCountMenu(width,height,panel);
        if (app.homeSample.action) homePreviewNote(height);
        return;
    }
    if (app.menu==CheckPlan) {drawReview(width,height,panel,left);return;}
    if (app.sitePanel) {
        drawSitePanel({0,88,panel,height-88.},app.plan);
        if (app.model) cameraControls(width,height,left,true);
    } else if (app.model) modelPanel(width,height,panel,left);
    else if (!doorPanel({0,88,panel,height-88.},app.plan)) drawPanel(0,88,panel,height-88);
    toolbar(width,height,left);
    if (!app.model && !app.sitePanel) editOverlay();
    if (app.menu==BrowsePlans) {plansMenu(width,height);return;}
    if (app.menu==BrowsePlaces) {placeMenu(width,height);return;}
    if (app.menu==Export) {exportMenu(width);return;}
    if (!app.northOpen && app.drag==NoDrag && !app.confirmation && app.hoverSince && now()-app.hoverSince>=450) {
        Target t=hit(app.mouse);
        if (t.tip) {
            double w=textWidth(t.tip,12,true)+18;
            Rect tip={limit(midX(t.r)-w/2,7,width-w-7),bottom(t.r)+8,w,27};
            if (bottom(tip)>height-6) tip.y=t.r.y-36;
            fill(tip,ink,7);
            label(t.tip,midX(tip),midY(tip),12,paper,true,.5);
        }
    }
    const char *message=app.messageUntil>now() ? app.message : nullptr;
    char instruction[128];
    if (app.floorSample.action) {
        Action action=app.floorSample.action;
        if (action==ChangeSize) message=sizePreview(instruction,sizeof(instruction));
        else if (action==PositionStairs) message=app.sampleFits ? "Click to move stairs on linked floors." : "No clear route here. Try another position.";
        else if (!app.sampleFits) message="No space for this layout. Try another floor.";
        else if (action==FurnishFloor) message="Click to use this floor. You can undo it.";
        else if (action==OtherLayout) message="Click to use this layout. You can undo it.";
        else if (action==QuickAdd && app.sampleMovesRooms) message="Adding this will resize existing rooms.";
        else if (app.sampleAddsStairs) message="Preview   ·   Stairs will connect to the floor below.";
        else {
            int index=findSpace(proposedHome,app.sampleSpace);
            if (index>=0) {
                const Space &space=proposedHome.spaces[index];
                char a[30],b[30];
                shortDistance(a,sizeof(a),space.bounds.w,app.plan.metric);
                shortDistance(b,sizeof(b),space.bounds.h,app.plan.metric);
                snprintf(instruction,sizeof(instruction),"%s   %s × %s",spaceName(space),a,b);
            } else instruction[0]=0;
            message=instruction;
        }
    }
    if (!message && app.linkSource) message="Select another space on this floor or a different floor. Esc cancels.";
    if (!message && app.swapSource) message="Click the space to swap with. Esc cancels.";
    if (!message && app.placing!=kindCount) {
        snprintf(instruction,sizeof(instruction),"%s  ·  Click to place or drag to set the size. Esc cancels.",types[app.placing].name);
        message=instruction;
    }
    if (message && message==app.message) drawMessage(message,{midX(app.view.canvas),height-105.},width-left-46,app.error);
    else if (message) {
        double w=fmin(width-left-46,textWidth(message,13,true)+38);
        Rect toast={midX(app.view.canvas)-w/2,height-124.,w,38};
        Color background=app.floorSample.action ? (app.sampleFits ? pine : warning) : ink;
        fill(toast,background,10);
        label(message,midX(toast),midY(toast),13,paper,true,.5,w-20);
    }
    if (app.confirmation) {
        app.targetCount=0;
        fill({0,0,(double)width,(double)height},ink,0,.25);
        Rect r={width*.5-199,height*.5-90,398,180};
        card(r,16);
        bool all=app.confirmation==StartOver;
        bool replace=app.confirmation==FurnishFloor;
        bool drop=app.confirmation==DeleteFloor;
        bool home=flat(app.plan.plot);
        label(replace ? home ? "Replace all rooms?" : "Replace this floor layout?" : all ? "Start with an empty plot?" : drop ? "Remove this floor?" : home ? "Clear all rooms?" : "Clear this floor?",r.x+23,r.y+32,19,ink,true);
        label(home ? "The shape and sides of your flat stay." : replace ? "Keep the stairs and other floors." : all ? "Remove all floors and spaces. Keep the plot." : drop ? "The floors above it will move down one level." : "Remove the spaces on this floor and their links.",r.x+23,r.y+69,14);
        label("You can undo this.",r.x+23,r.y+92,13,muted);
        button({r.x+178,r.y+122,92,38},Cancel,0,NoIcon,"Cancel",false,false,true);
        button({r.x+280,r.y+122,95,38},Confirm,0,NoIcon,replace ? "Replace" : drop ? "Remove" : "Clear",false,true);
    }
}

static void distanceReadout(int height) {
    char problem[180];
    bool wrong=fieldProblem(problem,sizeof(problem));
    if (!wrong && !lengthField(app.field)) return;
    for (int i=app.targetCount-1;i>=0;--i) {
        const Target &target=app.targets[i];
        if (target.action!=EditField || target.value!=app.field) continue;
        if (wrong) {
            border(inset(target.r,-1),warning,2.2,8);
            drawMessage(problem,{right(target.r)+240,midY(target.r)},440,true);
            return;
        }
        double y=midY(target.r)<height*.5 ? height-139 : 101;
        Rect readout={midX(app.view.canvas)-144,y,288,61};
        fill(readout,graphite,4,.97);
        double feet;
        const char *name=app.field==SpaceWidth ? (app.insideSizes ? "Inside width" : "Width") :
                         app.field==SpaceDepth ? (app.insideSizes ? "Inside depth" : "Depth") :
                         app.field==ItemWidth ? "Item width" : app.field==ItemDepth ? "Item depth" :
                         app.field==OpeningWidth ? "Opening width" : app.field==WindowHeight ? "Window height" :
                         app.field==WindowSill ? "Sill height" :
                         app.field==Width ? flat(app.plan.plot) ? "Flat width" : "Land width" : app.field==Depth ? flat(app.plan.plot) ? "Flat depth" : "Land depth" :
                         app.field>=SiteSetback ? siteFieldName(app.field) : "Setback";
        char sizes[112];
        if (parseLength(app.input,walkPlan().metric,feet)) {
            char metric[32],imperial[32];
            shortDistance(metric,sizeof(metric),feet,true);
            shortDistance(imperial,sizeof(imperial),feet,false);
            snprintf(sizes,sizeof(sizes),"%s    %s    /    %s",name,imperial,metric);
        } else snprintf(sizes,sizeof(sizes),"Enter a length");
        label(sizes,readout.x+12,readout.y+18,14,paper,true,0,readout.w-24);
        label("Try 5′ 8″, 68 in, 1.727 m or 1727 mm",readout.x+12,readout.y+42,12.5,highlight,false,0,readout.w-24);
        return;
    }
}

void render(int width,int height) {
    drawWorkspace(width,height);
    drawRefusal();
    distanceReadout(height);
    if (app.floorPicker) drawFloorPicker(width,height);
    retireTrace();
}
