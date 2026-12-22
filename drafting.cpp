#include "drafting.h"

struct LayerStyle {
    const char *name;
    double weight;
    Color ink;
    double dash,gap;
    int index;
};

static constexpr LayerStyle styles[layerCount]={
    {"A-WALL",.42,0x111111,0,0,7},{"A-WALL-PATT",0,0x5d6468,0,0,253},{"A-SITE-BLDG",0,0xdfe3e4,0,0,254},
    {"A-ELEV-OTLN",.42,0x111111,0,0,7},{"A-DETL",.13,0x4c5357,0,0,8},{"A-DOOR",.22,0x111111,0,0,1},
    {"A-GLAZ",.18,0x111111,0,0,4},{"A-FLOR-STRS",.18,0x24292c,0,0,2},{"A-FURN",.1,0x6d767b,0,0,9},
    {"A-HIDD",.15,0x4c5357,1.6,.9,8},{"A-ANNO-DIMS",.1,0x24292c,0,0,3},{"A-ANNO-TEXT",.1,0x111111,0,0,7},
    {"C-PROP",.5,0x111111,5,1.2,6},{"C-PROP-STBK",.15,0x4c5357,2.4,1.2,5},{"A-GRND",.6,0x111111,0,0,7},{"A-ANNO-SECT",.35,0x111111,0,0,1},{"S-GRID",.13,0x4c5357,6,1.4,1}
};

void stroke(Draft &d,Point a,Point b,Layer layer) {
    if (hypot(b.x-a.x,b.y-a.y)>epsilon) d.lines.append()={a,b,layer};
}

void box(Draft &d,Rect r,Layer layer) {
    Point p[]={{r.x,r.y},{right(r),r.y},{right(r),bottom(r)},{r.x,bottom(r)}};
    for (int i=0;i<4;++i) stroke(d,p[i],p[(i+1)%4],layer);
}

void solidArea(Draft &d,Point a,Point b,Point c,Point e,Layer layer) {
    d.areas.append()={{a,b,c,e},layer};
}

void capitals(char *text) {
    for (;*text;++text) if (*text>='a' && *text<='z') *text-=32;
}

void mirrorDraft(Draft &d,double length) {
    for (int i=0;i<d.lines.count;++i) {
        DraftLine &l=d.lines[i];
        l.a.x=length-l.a.x;l.b.x=length-l.b.x;
    }
    for (int i=0;i<d.areas.count;++i) for (Point &p:d.areas[i].corners) p.x=length-p.x;
    for (int i=0;i<d.notes.count;++i) d.notes[i].at.x=length-d.notes[i].at.x;
}

void roundMark(Draft &d,Point center,double radius,Layer layer) {
    d.arcs.append()={center,radius,0,2*pi,layer};
}

void arc(Draft &d,Point center,Point from,Point to,Layer layer) {
    double start=atan2(from.y-center.y,from.x-center.x),end=atan2(to.y-center.y,to.x-center.x);
    double turn=remainder(end-start,2*pi);
    d.arcs.append()={center,hypot(from.x-center.x,from.y-center.y),turn<0 ? start+turn : start,turn<0 ? start : start+turn,layer};
}

double noteWidth(const Draft &d,const char *text,double size,bool bold) {
    return onPaper(d,textWidth(text,size/pageUnit,bold)*pageUnit);
}

void note(Draft &d,Point at,const char *text,double size,double align,bool bold,bool vertical,bool masked) {
    DraftNote &n=d.notes.append();
    n={at,size,(float)align,vertical,bold,masked,TextLayer,""};
    snprintf(n.text,sizeof(n.text),"%s",text);
}

void sortPoints(Records<double> &points) {
    for (int i=1;i<points.count;++i) {
        double value=points[i];
        int j=i;
        for (;j>0 && points[j-1]>value;--j) points[j]=points[j-1];
        points[j]=value;
    }
    int kept=0;
    for (int i=0;i<points.count;++i)
        if (!kept || points[i]-points[kept-1]>mm(12)) points[kept++]=points[i];
    points.count=kept;
}

static int indexOf(const Records<double> &values,double value) {
    int low=0,high=values.count-1;
    while (low<high) {
        int middle=(low+high)/2;
        if (values[middle]<value-1e-4) low=middle+1;
        else high=middle;
    }
    return low;
}

static void uniqueValues(Records<double> &values) {
    for (int i=1;i<values.count;++i) {
        double value=values[i];
        int j=i;
        for (;j>0 && values[j-1]>value;--j) values[j]=values[j-1];
        values[j]=value;
    }
    int kept=0;
    for (int i=0;i<values.count;++i) if (!kept || values[i]-values[kept-1]>1e-4) values[kept++]=values[i];
    values.count=kept;
}

void outlineAreas(Draft &d,const Records<Rect> &areas,Layer edge,Layer inside) {
    if (!areas.count) return;
    Records<double> across,along;
    for (int i=0;i<areas.count;++i) {
        Rect r=areas[i];
        across.append()=r.x;across.append()=right(r);
        along.append()=r.y;along.append()=bottom(r);
    }
    uniqueValues(across);
    uniqueValues(along);
    int columns=across.count-1,rows=along.count-1;
    if (columns<1 || rows<1) return;
    Records<bool> filled;
    filled.clear(columns*rows);
    for (int i=0;i<areas.count;++i) {
        Rect r=areas[i];
        int left=indexOf(across,r.x),last=indexOf(across,right(r)),top=indexOf(along,r.y),base=indexOf(along,bottom(r));
        for (int y=top;y<base;++y) for (int x=left;x<last;++x) filled[y*columns+x]=true;
    }
    auto at=[&](int x,int y) {return x>=0 && y>=0 && x<columns && y<rows && filled[y*columns+x];};
    for (int y=0;y<rows;++y) for (int x=0;x<columns;) {
        if (!at(x,y)) {++x;continue;}
        int first=x;
        while (at(x,y)) ++x;
        solidArea(d,{across[first],along[y]},{across[x],along[y]},{across[x],along[y+1]},{across[first],along[y+1]},inside);
    }
    if (edge==layerCount) return;
    for (int y=0;y<=rows;++y) for (int x=0;x<columns;) {
        if (at(x,y)==at(x,y-1)) {++x;continue;}
        int first=x;
        bool below=at(x,y);
        while (x<columns && at(x,y)!=at(x,y-1) && at(x,y)==below) ++x;
        stroke(d,{across[first],along[y]},{across[x],along[y]},edge);
    }
    for (int x=0;x<=columns;++x) for (int y=0;y<rows;) {
        if (at(x,y)==at(x-1,y)) {++y;continue;}
        int first=y;
        bool after=at(x,y);
        while (y<rows && at(x,y)!=at(x-1,y) && at(x,y)==after) ++y;
        stroke(d,{across[x],along[first]},{across[x],along[y]},edge);
    }
}

void dimensions(Draft &d,Records<double> points,bool vertical,double at,double from,bool metric) {
    sortPoints(points);
    if (points.count<2) return;
    double tick=onPaper(d,.9),size=2.4,space=onPaper(d,.5);
    double toward=from>at ? 1 : -1;
    auto place=[&](double along,double across) {return vertical ? Point{across,along} : Point{along,across};};
    stroke(d,place(points[0],at),place(points[points.count-1],at),DimensionLayer);
    int crowded=0;
    for (int i=0;i<points.count;++i) {
        double p=points[i];
        stroke(d,place(p,from-toward*onPaper(d,1)),place(p,at-toward*onPaper(d,1.2)),DimensionLayer);
        stroke(d,vertical ? Point{at-tick,p+tick} : Point{p-tick,at+tick},vertical ? Point{at+tick,p-tick} : Point{p+tick,at-tick},DimensionLayer);
        if (i+1==points.count) break;
        double length=points[i+1]-p;
        char text[32];
        if (metric) snprintf(text,sizeof(text),"%.0f",length*304.8);
        else shortDistance(text,sizeof(text),length,false);
        double height=onPaper(d,size),lift=-(space+height*.5);
        double width=noteWidth(d,text,size,false),middle=p+length*.5;
        if (width+space*2<=length) crowded=0;
        else if (points.count>2 && !i) middle=p-tick*1.5-width*.5;
        else if (points.count>2 && i+2==points.count) middle=points[i+1]+tick*1.5+width*.5;
        else if (crowded++%2==0) lift=space+height*.55;
        note(d,place(middle,at+lift),text,size,.5,false,vertical);
    }
}

Rect draftExtent(const Draft &d) {
    double left=1e9,top=1e9,last=-1e9,base=-1e9;
    auto include=[&](Point p) {left=fmin(left,p.x);top=fmin(top,p.y);last=fmax(last,p.x);base=fmax(base,p.y);};
    for (int i=0;i<d.lines.count;++i) {include(d.lines[i].a);include(d.lines[i].b);}
    for (int i=0;i<d.areas.count;++i) for (Point p:d.areas[i].corners) include(p);
    for (int i=0;i<d.notes.count;++i) {
        const DraftNote &n=d.notes[i];
        double w=noteWidth(d,n.text,n.size,n.bold),h=onPaper(d,n.size)*.6;
        if (n.vertical) {include({n.at.x-h,n.at.y-w*(1-n.align)});include({n.at.x+h,n.at.y+w*n.align});}
        else {include({n.at.x-w*n.align,n.at.y-h});include({n.at.x+w*(1-n.align),n.at.y+h});}
    }
    return last<left ? Rect{} : Rect{left,top,last-left,base-top};
}

void drawDraft(const Draft &d,Point origin) {
    double scale=drawingUnitsPerFoot/d.ratio;
    auto page=[&](Point p) {return Point{origin.x+p.x*scale,origin.y+p.y*scale};};
    for (int i=0;i<d.areas.count;++i) {
        const DraftArea &a=d.areas[i];
        for (int j=0;j<4;++j) {
            Point p=page(a.corners[j]);
            if (j) cairo_line_to(pen,p.x,p.y);
            else cairo_move_to(pen,p.x,p.y);
        }
        cairo_close_path(pen);
        color(styles[a.layer].ink);
        cairo_fill_preserve(pen);
        cairo_set_line_width(pen,.8);
        cairo_stroke(pen);
    }
    cairo_save(pen);
    cairo_set_line_cap(pen,CAIRO_LINE_CAP_BUTT);
    cairo_set_line_join(pen,CAIRO_LINE_JOIN_MITER);
    for (int layer=0;layer<layerCount;++layer) {
        const LayerStyle &style=styles[layer];
        if (!style.weight) continue;
        if (style.dash) dash(style.dash/pageUnit,style.gap/pageUnit);
        else cairo_set_line_cap(pen,CAIRO_LINE_CAP_SQUARE);
        for (int i=0;i<d.lines.count;++i) {
            const DraftLine &l=d.lines[i];
            if (l.layer!=layer) continue;
            Point a=page(l.a),b=page(l.b);
            cairo_move_to(pen,a.x,a.y);
            cairo_line_to(pen,b.x,b.y);
        }
        for (int i=0;i<d.arcs.count;++i) {
            const DraftArc &c=d.arcs[i];
            if (c.layer!=layer) continue;
            Point p=page(c.center);
            cairo_new_sub_path(pen);
            cairo_arc(pen,p.x,p.y,c.radius*scale,c.start,c.end);
        }
        color(style.ink);
        cairo_set_line_width(pen,style.weight/pageUnit);
        cairo_stroke(pen);
        dash();
        cairo_set_line_cap(pen,CAIRO_LINE_CAP_BUTT);
    }
    cairo_restore(pen);
    for (int i=0;i<d.notes.count;++i) {
        const DraftNote &n=d.notes[i];
        Point p=page(n.at);
        double size=n.size/pageUnit;
        if (n.masked) {
            double w=textWidth(n.text,size,n.bold)+4;
            fill({p.x-w*n.align,p.y-size*.62,w,size*1.24},0xffffff);
        }
        cairo_save(pen);
        cairo_translate(pen,p.x,p.y);
        if (n.vertical) cairo_rotate(pen,-pi*.5);
        label(n.text,0,0,size,styles[n.layer].ink,n.bold,n.align);
        cairo_restore(pen);
    }
}

static void plainText(char *out,int size,const char *text) {
    struct Replacement {const char *symbol,*plain;};
    constexpr Replacement list[]={{"′","'"},{"″","\""},{"⅛"," 1/8"},{"¼"," 1/4"},{"⅜"," 3/8"},{"½"," 1/2"},{"⅝"," 5/8"},{"¾"," 3/4"},{"⅞"," 7/8"},
        {"×","x"},{"²","2"},{"±","%%p"},{"°","%%d"},{"·","-"},{"–","-"},{"’","'"}};
    int used=0;
    while (*text && used<size-1) {
        if ((unsigned char)*text<128) {out[used++]=*text++;continue;}
        const Replacement *found=nullptr;
        for (const Replacement &r:list) if (!strncmp(text,r.symbol,strlen(r.symbol))) {found=&r;break;}
        const char *plain=found ? found->plain : "?";
        while (*plain && used<size-1) out[used++]=*plain++;
        if (found) text+=strlen(found->symbol);
        else {
            ++text;
            while (((unsigned char)*text&0xc0)==0x80) ++text;
        }
    }
    out[used]=0;
}

void beginExchange(FILE *file) {
    fprintf(file,"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1009\n9\n$INSUNITS\n70\n4\n9\n$LTSCALE\n40\n50\n0\nENDSEC\n");
    fprintf(file,"0\nSECTION\n2\nTABLES\n0\nTABLE\n2\nLTYPE\n70\n2\n");
    fprintf(file,"0\nLTYPE\n2\nCONTINUOUS\n70\n0\n3\nSolid line\n72\n65\n73\n0\n40\n0\n");
    fprintf(file,"0\nLTYPE\n2\nDASHED\n70\n0\n3\nDashed line\n72\n65\n73\n2\n40\n3\n49\n2\n49\n-1\n0\nENDTAB\n");
    fprintf(file,"0\nTABLE\n2\nLAYER\n70\n%d\n",(int)layerCount);
    for (const LayerStyle &style:styles)
        fprintf(file,"0\nLAYER\n2\n%s\n70\n0\n62\n%d\n6\n%s\n",style.name,style.index,style.dash ? "DASHED" : "CONTINUOUS");
    fprintf(file,"0\nENDTAB\n0\nTABLE\n2\nSTYLE\n70\n1\n0\nSTYLE\n2\nSTANDARD\n70\n0\n40\n0\n41\n1\n50\n0\n71\n0\n42\n2.5\n3\narial.ttf\n4\n\n0\nENDTAB\n0\nENDSEC\n");
    fprintf(file,"0\nSECTION\n2\nENTITIES\n");
}

double addExchange(FILE *file,const Draft &d,double left) {
    Rect extent=draftExtent(d);
    double x=left-extent.x,y=bottom(extent);
    auto put=[&](int code,Point p) {
        fprintf(file,"%d\n%.3f\n%d\n%.3f\n%d\n0\n",code,(p.x+x)*304.8,code+10,(y-p.y)*304.8,code+20);
    };
    for (int i=0;i<d.areas.count;++i) {
        const Point *p=d.areas[i].corners;
        fprintf(file,"0\nSOLID\n8\n%s\n",styles[d.areas[i].layer].name);
        put(10,p[0]);put(11,p[1]);put(12,p[3]);put(13,p[2]);
    }
    for (int i=0;i<d.lines.count;++i) {
        const DraftLine &l=d.lines[i];
        fprintf(file,"0\nLINE\n8\n%s\n",styles[l.layer].name);
        put(10,l.a);put(11,l.b);
    }
    for (int i=0;i<d.arcs.count;++i) {
        const DraftArc &a=d.arcs[i];
        bool whole=a.end-a.start>2*pi-epsilon;
        fprintf(file,"0\n%s\n8\n%s\n",whole ? "CIRCLE" : "ARC",styles[a.layer].name);
        put(10,a.center);
        fprintf(file,"40\n%.3f\n",a.radius*304.8);
        if (!whole) fprintf(file,"50\n%.4f\n51\n%.4f\n",fmod(720-a.end*180/pi,360),fmod(720-a.start*180/pi,360));
    }
    for (int i=0;i<d.notes.count;++i) {
        const DraftNote &n=d.notes[i];
        char text[160];
        plainText(text,sizeof(text),n.text);
        fprintf(file,"0\nTEXT\n8\n%s\n",styles[n.layer].name);
        put(10,n.at);
        fprintf(file,"40\n%.2f\n1\n%s\n50\n%d\n7\nSTANDARD\n72\n%d\n73\n2\n",n.size*.72*d.ratio,text,n.vertical ? 90 : 0,n.align<.25 ? 0 : n.align>.75 ? 2 : 1);
        put(11,n.at);
    }
    return left+extent.w+fmax(10,extent.w*.15);
}

void endExchange(FILE *file) {
    fprintf(file,"0\nENDSEC\n0\nEOF\n");
}
