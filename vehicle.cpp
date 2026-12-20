#include "model.h"

static constexpr Color paint=0xf4f1e8;
static constexpr Color trim=0x253037;
static constexpr Color rubber=0x191f22;
static constexpr Color alloy=0xbbc4c6;

struct BodySection {
    double z,radius,front,back,corner;
};

static Vertex corner(const BodySection &section,double x,double y,int side,int end,int i) {
    double angle=i*pi/12;
    double a=section.radius-section.corner*(1-sin(angle));
    double b=(end<0 ? section.front : section.back)-section.corner*(1-cos(angle));
    return {x+side*a,y+end*b,section.z};
}

static void bodyBand(double x,double y,BodySection lower,BodySection upper,Color material) {
    for (int end=-1;end<=1;end+=2) {
        auto at=[&](BodySection section,int side){return corner(section,x,y,side,end,0);};
        panel(at(lower,end),at(lower,-end),at(upper,-end),at(upper,end),material);
        for (int side=-1;side<=1;side+=2) {
            Vertex a=at(lower,side),b=at(upper,side);
            for (int i=1;i<=6;++i) {
                Vertex c=corner(lower,x,y,side,end,i),d=corner(upper,x,y,side,end,i);
                if (side==end) panel(c,a,b,d,material);
                else panel(a,c,d,b,material);
                a=c;b=d;
            }
        }
    }
    for (int side=-1;side<=1;side+=2) {
        auto edge=[&](BodySection section,int end){return corner(section,x,y,side,end,6);};
        panel(edge(lower,-side),edge(lower,side),edge(upper,side),edge(upper,-side),material);
    }
}

static void wheel(double x,double y,int side) {
    double z=1.017;
    auto hub=[&](double from,double to,double radius,Color color) {
        rod(x+side*from,y,z,x+side*to,y,z,radius,color);
    };
    hub(-.62,.013,1.03,rubber);
    hub(.011,.052,.958,0x21272b);
    hub(.051,.068,.707,alloy);
    hub(.067,.08,.609,trim);
    surfaceFinish(SteelSurface);
    for (int i=0;i<7;++i) {
        double a=i*2*pi/7;
        rod(x+side*.097,y+cos(a)*.16,z+sin(a)*.16,
            x+side*.091,y+cos(a+.26)*.65,z+sin(a+.26)*.65,.064,alloy);
    }
    hub(.085,.123,.188,alloy);
    hub(.122,.14,.098,trim);
    surfaceFinish(PlainSurface);
}

void parkedCar(double width,double length) {
    double x=width*.5,y=length*.5;
    shadow(x-2.63,y-6.28,.012,5.26,12.51,.46);
    shadow(x-2.33,y-5.89,.015,4.66,11.78,.42);
    block(x-2.41,y-5.84,.43,4.82,11.68,.83,trim,.71);
    const BodySection frame[]={
        {.57,2.46,6.17,6.28,.74},{.79,2.64,6.41,6.43,.85},
        {1.07,2.68,6.49,6.52,.78},{1.17,2.67,6.52,6.53,.77},
        {1.71,2.73,6.48,6.47,.73},{2.04,2.75,6.34,6.37,.69},
        {2.48,2.71,6.13,6.28,.68},{2.64,2.65,5.88,6.21,.72},
        {2.79,2.58,3.94,6.14,.61},{2.86,2.55,3.73,6.12,.55},
        {3.02,2.49,3.48,6.02,.53},{4.38,2.15,1.64,5.16,.51},
        {4.53,2.09,1.37,4.95,.51},{4.67,1.99,1.13,4.62,.55},
        {4.76,1.67,.69,4.08,.44}
    };
    for (int i=1;i<(int)(sizeof(frame)/sizeof(frame[0]));++i) {
        bool window=i==11;
        bool black=i==1 || i==3 || i==10 || i==12;
        surfaceFinish(window ? GlazedSurface : black ? PlainSurface : EnamelSurface);
        bodyBand(x,y,frame[i-1],frame[i],window ? 0x2d404a : black ? trim : paint);
    }
    block(x-1.67,y-.69,4.73,3.34,4.77,.031,paint,.44);
    block(x-2.08,y+4.64,4.465,4.16,.86,.119,paint,.22);
    surfaceFinish(PlainSurface);
    block(x-1.12,y+5.452,4.41,2.24,.022,.075,0x993629,.011);
    block(x-1.73,y-6.51,1.41,3.46,.18,.66,trim,.07);
    for (int i=0;i<4;++i) block(x-1.68,y-6.54,1.45+i*.15,3.36,.07,.034,0x495559);
    block(x-.87,y-6.57,1.2,1.74,.083,.4,0xf3efe0,.031);
    block(x-1.94,y+6.353,2.25,3.88,.059,.256,trim,.024);
    block(x-.911,y+6.46,1.36,1.822,.077,.535,0x57616a,.03);
    block(x-.82,y+6.534,1.43,1.64,.043,.392,0xece8d7,.021);
    for (int i=-1;i<=1;i+=2) {
        double side=x+i*2.75;
        wheel(side,y-4.05,i);
        wheel(side,y+4.2,i);
        for (int k=0;k<2;++k) {
            double wheelY=y+(k ? 4.2 : -4.05);
            for (int j=0;j<12;++j) {
                double a=j*pi/12,b=(j+1)*pi/12;
                rod(side+i*.071,wheelY+1.094*cos(a),1.017+1.094*sin(a),
                    side+i*.071,wheelY+1.094*cos(b),1.017+1.094*sin(b),.078,trim);
            }
            double door=y-.105+3.45*k;
            rod(side,door,2.56,side,door+.52,2.56,.042,0xa5aaa8);
            double post=y+.61+k*4;
            panel({x+i*2.505,post,3},{x+i*2.505,post+i*.227,3},
                  {x+i*2.16,post+i*.227-.18,4.39},{x+i*2.16,post-.18,4.39},trim);
        }
        rod(side,y-2.95,.83,side,y+3.1,.83,.066,trim);
        rod(x+i*2.45,y-2.54,2.98,x+i*2.74,y-2.52,3.22,.081,trim);
        ellipsoid(x+i*2.71,y-2.55,3.278,.29,.19,.122,trim,12);
        ellipsoid(x+i*2.71,y-2.57,3.341,.29,.19,.099,paint,12);
        double lamp=x+(i<0 ? -2.485 : 1.11);
        block(lamp,y-6.426,2.06,1.375,.55,.337,trim,.16);
        block(lamp+.093,y-6.445,2.18,1.18,.209,.13,0xebf5f5,.083);
        block(lamp,y+5.88,2.169,1.375,.548,.465,0x6e2121,.154);
        block(lamp+.052,y+6.178,2.38,1.271,.263,.151,0xdc3e31,.101);
        block(lamp+.078,y+6.29,2.236,1.203,.152,.072,0xe8946c,.046);
        block(x+i*1.91-.246,y+6.517,1.03,.492,.039,.091,0xba4632);
    }
    block(x-.18,y+6.4,2.23,.36,.066,.216,alloy,.025);
    rod(x-.68,y+6.058,3.091,x+.64,y+5.95,3.209,.026,trim);
}
