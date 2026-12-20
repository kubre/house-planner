#include "planner.h"

SiteEdge siteEdge(const Plot &plot,int side) {
    double w=plot.width,d=depth(plot);
    double cut=plot.shape==Taper ? w*plot.cutWidth*.5 : 0;
    if (side==BackSide) return {{cut,0},{1,0},w-2*cut};
    if (side==FrontSide) return {{w,d},{-1,0},w};
    double length=cut ? hypot(cut,d) : d;
    if (side==RightSide) return {{w-cut,0},{cut/length,d/length},length};
    return {{0,d},{cut/length,-d/length},length};
}

RoadApproach roadApproach(const Plot &plot,int road) {
    int side=approachSide(plot,road);
    if (side<0) return {};
    const Boundary &b=plot.surroundings[road];
    double width=b.approachWidth ? b.approachWidth : b.roadWidth;
    double transition=b.roadWidth-width;
    double length=fmax(adjacentDepth(plot,side),fmax(b.roadWidth*.65,transition*1.75));
    double offset=transition>0 ? fmin(b.bendOffset,siteEdge(plot,road).length) : 0;
    return {side,width,length,transition,offset};
}

Rect houseFootprint(const Plot &plot,int side,double length) {
    double gap=neighbourDistance(plot,side);
    double end=gap>epsilon ? fmin(3,length*.1) : 0;
    return {end,-gap-18,length-end*2,18};
}

SunPosition sunPosition(const SunStudy &study,bool evening) {
    double season=(study.day-1)*2*pi/365;
    double declination=.006918-.399912*cos(season)+.070257*sin(season)-.006758*cos(2*season)
                      +.000907*sin(2*season)-.002697*cos(3*season)+.00148*sin(3*season);
    double latitude=study.latitude*pi/180;
    double hour=(study.minutes-720)*pi/720;
    double base=sin(latitude)*sin(declination),swing=cos(latitude)*cos(declination);
    if (evening) hour=acos(limit((sin(8*pi/180)-base)/fmax(swing,1e-9),-1,1));
    double east=-cos(declination)*sin(hour);
    double north=cos(latitude)*sin(declination)-sin(latitude)*cos(declination)*cos(hour);
    double azimuth=atan2(east,north);
    if (azimuth<0) azimuth+=2*pi;
    double angle=azimuth+study.north*pi/180;
    return {azimuth,asin(limit(base+swing*cos(hour),-1,1)),{sin(angle),-cos(angle)}};
}

static constexpr int ends[]={0,31,59,90,120,151,181,212,243,273,304,334,365};

static int monthIndex(int day) {
    int month=0;
    while (month<11 && day>ends[month+1]) ++month;
    return month;
}

void studyDate(char *text,int size,int day) {
    const char *months[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
    int index=monthIndex(day);
    snprintf(text,size,"%d %s",day-ends[index],months[index]);
}

int studyDayOfMonth(int day) {
    return day-ends[monthIndex(day)];
}

int monthLength(int day) {
    int index=monthIndex(day);
    return ends[index+1]-ends[index];
}

int studyMonth(int day,int step) {
    int index=monthIndex(day);
    int next=(index+step+12)%12;
    return (int)fmin(ends[next]+day-ends[index],ends[next+1]);
}
