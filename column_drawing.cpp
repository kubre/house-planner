#include "drafting.h"

static double middle(Rect r,bool vertical) {return vertical ? midY(r) : midX(r);}

static void gridName(char (&text)[12],int index,bool letters) {
    if (!letters) {snprintf(text,sizeof(text),"%d",index+1);return;}
    constexpr char names[]="ABCDEFGHJKLMNPQRSTUVWXYZ";
    constexpr int count=sizeof(names)-1;
    if (index<count) snprintf(text,sizeof(text),"%c",names[index]);
    else snprintf(text,sizeof(text),"%c%c",names[index/count-1],names[index%count]);
}

static int columnType(Records<ColumnType> &types,const SupportColumn &column) {
    int width=(int)round(fmin(column.bounds.w,column.bounds.h)*304.8),length=(int)round(fmax(column.bounds.w,column.bounds.h)*304.8);
    for (int i=0;i<types.count;++i)
        if (types[i].width==width && types[i].length==length && types[i].top==column.top) return i;
    types.append()={width,length,column.top,0};
    return types.count-1;
}

void columnTypes(const ColumnLayout &layout,Records<ColumnType> &types) {
    for (int i=0;i<layout.columns.count;++i) ++types[columnType(types,layout.columns[i])].count;
}

static void spreadMarks(const Records<double> &lines,double least,Records<double> &marks) {
    marks=lines;
    for (int pass=0;pass<100;++pass) {
        bool moved=false;
        for (int i=1;i<marks.count;++i) {
            double missing=least-(marks[i]-marks[i-1]);
            if (missing<mm(2)) continue;
            marks[i-1]-=missing*.5;
            marks[i]+=missing*.5;
            moved=true;
        }
        if (!moved) return;
    }
}

static void gridLines(const Records<double> &centers,Records<double> &lines) {
    Records<double> places=centers;
    sortPoints(places);
    auto uses=[&](double place) {
        int count=0;
        for (int i=0;i<centers.count;++i) count+=fabs(centers[i]-place)<=mm(12);
        return count;
    };
    for (int i=0;i<places.count;) {
        double first=places[i],line=first;
        for (;i<places.count && places[i]-first<mm(230);++i) if (uses(places[i])>uses(line)) line=places[i];
        lines.append()=line;
    }
}

static double gridOffset(const Records<double> &lines,double center) {
    double offset=center-lines[0];
    for (int i=1;i<lines.count;++i) if (fabs(center-lines[i])<fabs(offset)) offset=center-lines[i];
    return fabs(offset)<=mm(12) ? 0 : offset;
}

void columnDraft(Draft &d,const Plan &plan,const ColumnLayout &layout) {
    Records<Rect> slab,solid;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor==1 && (enclosed(s) || deck(s.kind))) slab.append()=s.bounds;
    }
    outlineAreas(d,slab,HiddenLayer,SiteFill);
    for (int i=0;i<layout.beams.count;++i) box(d,layout.beams[i],HiddenLayer);
    Records<double> centers[2],lines[2];
    for (int i=0;i<layout.columns.count;++i) {
        Rect r=layout.columns[i].bounds;
        solid.append()=r;
        for (int k=0;k<2;++k) centers[k].append()=middle(r,k);
    }
    outlineAreas(d,solid,WallLayer,WallFill);
    Rect extent=draftExtent(d);
    double chain=onPaper(d,8),bend=onPaper(d,14),end=onPaper(d,21),radius=onPaper(d,4);
    for (int k=0;k<2;++k) {
        gridLines(centers[k],lines[k]);
        double edge=k ? extent.x : extent.y,far=k ? right(extent) : bottom(extent);
        auto at=[&](double along,double across) {return k ? Point{across,along} : Point{along,across};};
        dimensions(d,lines[k],k,edge-chain,edge-onPaper(d,1),plan.metric);
        Records<double> marks;
        spreadMarks(lines[k],radius*2.2,marks);
        for (int i=0;i<lines[k].count;++i) {
            double line=lines[k][i],mark=marks[i];
            stroke(d,at(line,edge-bend),at(line,far+onPaper(d,5)),GridLayer);
            stroke(d,at(mark,edge-end),at(line,edge-bend),DimensionLayer);
            roundMark(d,at(mark,edge-end-radius),radius,DimensionLayer);
            char name[12];
            gridName(name,i,k);
            note(d,at(mark,edge-end-radius),name,2.6,.5,true);
        }
    }
    Records<ColumnType> types;
    for (int i=0;i<layout.columns.count;++i) {
        Rect r=layout.columns[i].bounds;
        char text[14];
        snprintf(text,sizeof(text),"C%d",columnType(types,layout.columns[i])+1);
        double x=right(r)+onPaper(d,.8),y=r.y-onPaper(d,1.4);
        note(d,{x,y},text,2.2,0,true,false,true);
        for (int k=1;k>=0;--k) {
            double offset=gridOffset(lines[k],middle(r,k));
            if (!offset) continue;
            char length[24],shift[40];
            if (plan.metric) snprintf(length,sizeof(length),"%.0f",fabs(offset)*304.8);
            else shortDistance(length,sizeof(length),fabs(offset),false);
            snprintf(shift,sizeof(shift),"%s %s",length,k ? (offset>0 ? "down" : "up") : offset>0 ? "right" : "left");
            y-=onPaper(d,2.6);
            note(d,{x,y},shift,1.9,0,false,false,true);
        }
    }
}
