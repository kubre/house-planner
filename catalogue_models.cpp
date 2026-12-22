#include "model.h"

static constexpr Color brass=0xb99559;
static constexpr Color walnut=0x70472d;
static constexpr Color iron=0x34424a;
static constexpr Color steel=0x9fb0b5;
static constexpr Color white=0xfffcf2;
static constexpr Color cloth=0xeae0ce;
static constexpr Color rubber=0x273239;

static void legs(double x,double y,double w,double d,double height,Color material,double inset=.24) {
    for (int i=0;i<4;++i) {
        double px=x+(i%2 ? w-inset : inset),py=y+(i/2 ? d-inset : inset);
        rod(px,py,.03,px+(i%2 ? -.09 : .09),py+(i/2 ? -.09 : .09),height,.074,material);
    }
}

static void lamp(double x,double y,double z,double height,double radius,Color metal) {
    cylinder(x,y,z,radius*.62,.081,metal);
    cylinder(x,y,z+.07,.047,height-.07,metal);
    cylinder(x,y,z+height,.12,.19,metal);
    pointLight(x,y,z+height+.5,1);
    surfaceFinish(LightSurface);
    cylinder(x,y,z+height+.07,radius,.83,0xffedc4);
    surfaceFinish(PlainSurface);
    cylinder(x,y,z+height+.081,radius+.008,.032,brass);
    cylinder(x,y,z+height+.876,radius+.008,.032,brass);
    cylinder(x,y,z+height+.912,radius*.89,.014,0xfff8df);
}

static void bed(double w,double d,const Materials &m) {
    double end=d-.06;
    shadow(.16,.34,0,w-.32,d-.49,.32);
    surfaceFinish(TimberSurface);
    block(.17,.35,.05,w-.34,d-.5,.74,walnut,.13);
    block(.036,.18,.74,w-.072,d-.25,.31,m.cabinet,.11);
    block(.02,.015,.12,w-.04,.305,3.58,m.cabinet,.12);
    surfaceFinish(FabricSurface);
    int pillows=w<4 ? 1 : 2;
    double panel=(w-.29)/(pillows*2);
    for (int i=0;i<pillows*2;++i) {
        cushion(.145+i*panel,.258,1.14,panel-.026,.273,2.41,{.13,.12,.19},-.028,m.textile);
        ellipsoid(.145+(i+.5)*panel,.532,2.96,.037,.016,.037,m.hardware,10);
    }
    cushion(.096,.48,1.02,w-.192,d-.596,.735,{.28,.27,.123},0,white);
    for (int i=0;i<pillows;++i) {
        double width=(w-.26)/pillows,x=.13+(i+.5)*width;
        cushion(x-width*.48,.54,1.74,width*.96,1.235,1.14,{width*.193,.435,.448},-.36,white);
        double frontWidth=fmin(1.78,width*.75);
        cushion(x-frontWidth*.5,1.366,1.738,frontWidth,.806,.864,{frontWidth*.202,.264,.258},-.21,m.accent);
    }
    cushion(.043,2.04,1.49,w-.086,end-2.04,.564,{.222,.236,.246},0,m.textile);
    cushion(.054,1.993,1.911,w-.108,.768,.297,{.23,.191,.144},0,cloth);
    double stripe=end-1.77;
    cushion(.013,stripe,1.37,w-.026,1.362,.74,{.217,.044,.261},0,m.accent);
    for (int i=0;i<2;++i) {
        double y=stripe+(i ? 1.183 : .147);
        for (int j=0;j<2;++j) block(.222,y+.052*j,2.111,w-.444,j ? .012 : .032,.004,cloth);
    }
    surfaceFinish(PlainSurface);
}

static void sofa(double w,double d,const Materials &m) {
    bool chaise=d>4;
    legs(0,0,w,d,.47,walnut);
    shadow(.08,.09,.04,w-.16,d-.18,.29);
    surfaceFinish(TimberSurface);
    block(.088,.104,.314,w-.176,d-.212,.16,m.cabinet,.117);
    surfaceFinish(FabricSurface);
    cushion(.047,.043,.432,w-.094,d-.101,.541,{.209,.17,.106},0,m.textile);
    cushion(.043,.018,.613,w-.086,.474,1.95,{.167,.133,.174},-.077,m.textile);
    int count=w>6 ? 3 : w>4 ? 2 : 1;
    double arm=fmin(.451,w*.151);
    double width=(w-2*arm)/count;
    for (int i=0;i<count;++i) {
        double x=arm+i*width;
        cushion(x+.012,.598,.94,width-.024,d-.623,.54,{.193,.22,.182},0,m.textile);
        cushion(x+.009,.251,1.354,width-.018,.853,1.543,{.229,.237,.338},-.251,m.textile);
    }
    for (int i=0;i<2;++i) {
        double x=i ? w-arm : 0;
        cushion(x+.009,.139,.683,arm-.018,chaise ? 1.46 : d-.22,1.418,{arm*.46,.238,.264},-.05,m.textile);
        if (i && count==1) break;
        double span=fmin(count==1 ? width*.79 : width*.62,1.28);
        double left=i ? w-arm-span-.069 : arm+.061;
        double h=i ? .946 : 1.197;
        cushion(left,.839,1.458,span,.826,h,{span*.22,.279,h*.258},-.243,i ? m.cabinet : m.accent);
    }
    surfaceFinish(PlainSurface);
}

static void cabinet(double w,double d,Article article,const Materials &m) {
    bool tv=article==MediaUnit;
    bool shelf=article==Bookcase;
    double h=tv ? 1.68 : article==Nightstand ? 1.84 : article==Chest ? 2.71 : 6.93;
    int bays=article==Nightstand ? 1 : shelf ? 2 : 3;
    int rows=article==Nightstand ? 2 : article==Chest ? 4 : shelf ? 5 : 1;
    shadow(.04,.05,0,w-.08,d-.1,.29);
    block(.07,.064,.01,w-.14,d-.16,.29,walnut,.041);
    surfaceFinish(TimberSurface);
    block(.016,.015,.26,w-.032,d-.156,h-.32,m.cabinet,.038);
    surfaceFinish(PlainSurface);
    block(.004,.01,h-.082,w-.008,d-.032,.09,m.cabinet,.021);
    double step=(h-.44)/rows;
    const Color covers[]={0xaf7259,0x688b86,0xd5b583,0x496376,0xefe8cd,0x995e57,0x4b6165};
    for (int i=0;i<bays;++i) {
        double width=(w-.105)/bays;
        double x=.052+i*width;
        for (int j=0;j<rows;++j) {
            double z=.328+j*step;
            if (shelf) {
                block(x,.104,z,width-.025,d-.191,step-.057,walnut);
                block(x,d-.238,z,width-.019,.202,.093,m.cabinet);
                int books=(int)fmin(3+(j+i)%4,floor((width-.112)/.18));
                for (int k=0;k<books;++k) {
                    double left=x+.09+k*.18,length=.64+.13*((i+2*j+3*k)%4);
                    block(left,d-.16,z+.088,.163,.14,length,covers[(i+j+k)%7],.012);
                    block(left+.018,d-.018,z+.23,.127,.011,.033,brass);
                }
            } else {
                block(x+.015,d-.176,z,width-.029,.123,step-.034,m.cabinet,.021);
                if (step>3) block(x+width-.16,d-.057,z+2.36,.053,.055,1.47,m.hardware,.017);
                else block(x+.31*width,d-.057,z+step-.19,.38*width,.057,.047,m.hardware,.019);
            }
        }
    }
    if (article==Nightstand) lamp(w*.5,d*.5,h+.01,.56,.455,m.hardware);
    if (article==Chest) modelPlant(w*.74,d*.5,h+.012,.54);
    if (tv) {
        block(w*.5-.74,d*.5-.37,h+.013,1.48,.74,.066,iron,.055);
        block(w*.5-.13,d*.5-.11,h+.06,.26,.21,.28,rubber);
        block(.28,d*.5-.085,h+.261,w-.56,.17,2.78,rubber,.059);
        surfaceFinish(GlazedSurface);
        block(.34,d*.5+.086,h+.34,w-.68,.012,2.625,0x142432);
        surfaceFinish(PlainSurface);
        block(w*.5-.068,d*.5+.1,h+.29,.136,.015,.012,0xb5e6f2);
    }
}

static void table(double w,double d,Article article,const Materials &m) {
    bool round=article==PedestalTable;
    int n=article==DiningPair ? 1 : article==DiningSix ? 3 : 2;
    double x=w*.5,y=d*.5;
    if (round) {
        cylinder(x,y,.01,.83,.077,walnut);
        cylinder(x,y,.08,.175,2.33,m.hardware);
        cylinder(x,y,2.39,1.87,.14,m.cabinet);
    } else {
        legs(.08,1.27,w-.16,d-2.54,2.45,walnut);
        block(.075,1.26,2.38,w-.15,d-2.52,.15,m.cabinet,.24);
    }
    for (int i=0;i<2*n;++i) {
        double dx=round ? sin(i*pi*.5) : 0,dy=round ? -cos(i*pi*.5) : i%2 ? 1 : -1;
        double u=round ? x+(x-.72)*dx : w*(i/2+.5)/n,v=y+(y-.72)*dy;
        legs(u-.71,v-.71,1.42,1.42,1.43,walnut,.16);
        block(u-.71,v-.71,1.34,1.42,1.42,.22,m.textile,.17);
        double backX=u+dx*.63,backY=v+dy*.63;
        block(backX-(dx ? .081 : .68),backY-(dx ? .68 : .081),1.52,dx ? .162 : 1.36,dx ? 1.36 : .162,1.46,m.cabinet,.075);
        double px=round ? x+1.21*dx : u,py=round ? y+1.21*dy : y+(y-1.88)*dy;
        cylinder(px,py,2.542,.397,.041,white);
        cylinder(px,py,2.584,.296,.007,cloth);
        cylinder(px-.49*dy,py+.49*dx,2.551,.123,.33,m.accent);
    }
    modelPlant(x,y,2.54,.384);
}

static void workstation(double w,double d,Article article,const Materials &m) {
    double x=w*.5,y=d-.91;
    if (article==Piano) {
        block(.014,.018,.031,w-.028,1.19,3.89,rubber,.074);
        block(.053,1.17,2.32,w-.106,.76,.17,iron,.043);
        for (int i=0;i<40;++i) {
            double u=.12+i*(w-.24)/40;
            block(u,1.17,2.485,(w-.24)/40-.016,.66,.037,white);
            if (i && i%7 && i%7!=3) block(u-.036,1.17,2.522,.072,.42,.071,rubber);
        }
        for (int i=0;i<3;++i) block(x-.31+i*.24,1.17,.092,.149,.34,.105,brass);
        legs(x-.89,y-.54,1.78,1.08,1.45,iron);
        block(x-.9,y-.55,1.44,1.8,1.1,.28,walnut,.134);
    } else {
        legs(.01,.018,w-.02,1.94,2.4,iron,.13);
        block(.01,0,2.385,w-.02,1.95,.143,m.cabinet,.064);
        block(x-.45,.29,2.533,.9,.55,.052,iron,.02);
        block(x-.065,.51,2.57,.13,.1,.47,steel);
        block(x-1.18,.54,2.96,2.36,.119,1.36,rubber,.045);
        block(x-1.129,.659,3.022,2.258,.012,1.238,0x468992);
        block(x-.83,1.06,2.534,1.66,.574,.055,iron,.041);
        for (int j=0;j<4;++j) block(x-.773,1.113+j*.117,2.591,1.546,.078,.011,steel);
        ellipsoid(x+1.17,1.34,2.592,.135,.219,.069,m.textile);
        for (int i=0;i<5;++i) rod(x,y,.36,x+.8*cos(i*2.4),y+.8*sin(i*2.4),.118,.063,iron);
        cylinder(x,y,.18,.129,1.29,steel);
        block(x-.89,y-.86,1.42,1.78,1.72,.26,iron,.22);
        block(x-.86,y+.673,1.573,1.72,.199,1.95,m.accent,.088);
    }
}

static void fitnessEquipment(double w,double d,Article article,const Materials &m) {
    double x=w*.5;
    if (article==ExerciseMat) {
        block(.005,.005,.026,w-.01,d-.01,.037,m.accent,.12);
        for (int i=0;i<2;++i) block(.08,.17+i*(d-.37),.064,w-.16,.04,.006,m.textile);
        cylinder(x,.57,.069,.21,.008,m.textile);
        cylinder(x,.57,.078,.17,.007,m.accent);
    } else if (article==Treadmill) {
        block(.02,.02,.057,w-.04,d-.04,.522,iron,.148);
        block(.236,.48,.551,w-.472,d-.678,.049,rubber,.061);
        for (int i=0;i<2;++i) {
            double u=i ? w-.145 : .145;
            block(u-.092,.51,.573,.184,d-.602,.053,steel,.039);
            rod(u,.6,.53,u,1,3.94,.086,iron);
            rod(u,.95,3.26,u,2.73,3.187,.091,rubber);
            block(u-.053,d-.45,.634,.112,.236,.011,m.accent);
        }
        block(.063,.693,3.43,w-.126,.57,.32,iron,.096);
        block(x-.76,.75,3.62,1.52,.18,.88,rubber,.08);
        block(x-.65,.943,3.827,1.3,.012,.572,0x548790);
        for (int i=0;i<3;++i) block(x-.49+i*.34,.968,4.042,.271,.02,.053,white);
        cylinder(x,1.11,3.756,.096,.07,0xeb6351);
    } else if (article==ExerciseBike) {
        for (int i=0;i<2;++i) {
            double y=i ? d-.39 : .39;
            rod(.073,y,.135,w-.073,y,.135,.113,rubber);
            rod(x,y,.17,x,1.96,1.06,.11,iron);
        }
        rod(x,1.15,.97,x,.64,3.42,.087,iron);
        rod(.21,.64,3.42,w-.21,.64,3.42,.074,rubber);
        rod(x,1.93,.87,x,d-1.03,2.79,.095,steel);
        rod(x,.92,.95,x,d-1.38,2.27,.116,m.accent);
        ellipsoid(x,d-1.05,2.77,.47,.53,.158,rubber);
        rod(x-.159,1.09,.933,x+.159,1.09,.933,.718,iron);
        rod(x-.185,1.09,.933,x+.185,1.09,.933,.428,m.accent);
        for (int j=-1;j<=1;j+=2) {
            rod(x,2.12,.94,x+j*.59,2.12,.94+j*.413,.061,rubber);
            block(x+j*.59-.173,1.951,.91+j*.413,.346,.338,.072,iron);
        }
    } else if (article==DumbbellRack) {
        for (int i=0;i<2;++i) {
            double u=i ? w-.16 : .16;
            block(u-.076,.12,.04,.152,d-.24,.16,iron);
            rod(u,d-.25,.16,u,.53,2.51,.088,iron);
            rod(u,.22,.16,u,.53,2.51,.091,iron);
        }
        for (int j=0;j<2;++j) {
            double z=.79+1.37*j,y=d*.67-j*.52;
            block(.12,y-.32,z,w-.24,.64,.096,iron);
            for (int i=0;i<4;++i) {
                double u=w*(i+.5)/4;
                rod(u,y-.4,z+.387,u,y+.4,z+.387,.053,steel);
                for (int k=-1;k<=1;k+=2)
                    rod(u,y+k*.215,z+.387,u,y+k*.431,z+.387,.301+.021*i,rubber);
            }
        }
    } else {
        legs(x-.84,.27,1.68,d-.43,1.24,iron);
        block(x-.774,.32,1.19,1.548,d-1.71,.36,rubber,.118);
        block(x-.764,d-1.29,1.19,1.528,1.241,.36,m.accent,.092);
        rod(.09,1.21,3.54,w-.09,1.21,3.54,.057,steel);
        for (int i=0;i<2;++i) {
            double u=i ? w-1.05 : 1.05;
            block(u-.08,.51,.06,.16,1.41,.155,rubber);
            block(u-.075,1.132,.13,.15,.156,3.47,steel);
            for (int j=0;j<2;++j) {
                double left=i ? w-.69+j*.192 : .51-j*.192;
                rod(left,1.21,3.54,left+.16,1.21,3.54,.684-j*.119,j ? m.accent : iron);
            }
        }
    }
}

static void landscaping(double w,double d,Article article,const Materials &m) {
    double x=w*.5,y=d*.5;
    if (article==Houseplant || article==LargePlant) {
        modelPlant(x,y,.03,w*.571);
    } else if (article==ShadeTree || article==FruitTree) {
        modelTree(x,y,x*.87,article==ShadeTree ? 0 : 1);
        if (article==FruitTree) for (int i=0;i<16;++i) {
            double a=i*2.4;
            ellipsoid(x+x*.743*cos(a),y+y*.743*sin(a),x*(1.32+.54*sin(i)),.121,.118,.132,0xf7a841,8);
        }
    } else {
        block(.097,.094,.06,w-.194,d-.188,1,m.cabinet,.073);
        block(.02,.017,1.055,w-.04,d-.034,.112,m.cabinet,.048);
        block(.109,.109,1.168,w-.218,d-.218,.015,0x695142,.056);
        plantingBed(.109,.109,1.183,w-.218,d-.218,article==Flowers);
    }
}

static void outdoorSeat(double w,double d,Article article,const Materials &m) {
    bool lounger=article==SunLounger;
    double height=lounger ? .97 : 1.35;
    legs(0,0,w,d,height,iron);
    for (double y=.035;y<d-.2;y+=.305) block(.03,y,height,w-.06,.263,.125,m.cabinet,.034);
    if (lounger) {
        block(.136,.09,height+.13,w-.272,d-.18,.225,m.textile,.13);
        block(.146,.16,height+.354,w-.292,1.59,.266,m.accent,.127);
        block(.33,.42,height+.617,w-.66,.81,.25,white,.124);
    } else {
        for (int i=0;i<2;++i) {
            double x=i ? w-.36 : .36;
            block(x,.076,height,.09,.118,1.64,iron);
        }
        for (int j=0;j<3;++j) block(.03,.158,1.79+j*.425,w-.06,.14,.36,m.cabinet,.038);
    }
}

static void motorbike(double w,double d,const Materials &m) {
    double x=w*.5;
    for (int i=0;i<2;++i) {
        double y=i ? d-.96 : .96;
        rod(x-.18,y,.94,x+.18,y,.94,.93,rubber);
        rod(x-.19,y,.94,x+.19,y,.94,.648,steel);
        rod(x-.204,y,.94,x+.204,y,.94,.43,iron);
        for (int j=-1;j<=1;j+=2) rod(x+j*.25,y,.95,x+j*.25,i ? d*.59 : 1.71,i ? 1.46 : 3.47,.062,steel);
    }
    rod(x-1.17,1.58,3.51,x+1.17,1.58,3.51,.064,rubber);
    block(x-.63,2,.86,1.26,d-4,1.05,iron,.31);
    block(x-.47,2.46,1.799,.94,d-3.14,.57,m.accent,.31);
    ellipsoid(x,2.41,2.376,.683,.87,.619,m.accent,12);
    block(x-.56,3.31,2.32,1.12,d-4.29,.23,rubber,.37);
    ellipsoid(x,1.31,2.939,.47,.234,.452,white);
    rod(x+.611,d*.58,.93,x+.69,d-.67,1.542,.153,steel);
}

static void tank(double x,double y,double z,double radius) {
    constexpr Color shell=0x28343b,ridge=0x34424a;
    cylinder(x,y,z,radius,3.35,shell);
    for (int i=0;i<4;++i) cylinder(x,y,z+.38+i*.8,radius+.045,.16,ridge);
    ellipsoid(x,y,z+3.32,radius*.985,radius*.985,.62,shell,24);
    cylinder(x,y,z+3.72,radius*.36,.36,ridge);
    cylinder(x,y,z+4.06,radius*.4,.07,shell);
}

static void tankTower(double w,double d) {
    constexpr double top=7.2;
    for (int i=0;i<4;++i) {
        double x=i%2 ? w-.18 : .18,y=i/2 ? d-.18 : .18;
        block(x-.28,y-.28,.01,.56,.56,.14,0xc9ccc6);
        block(x-.1,y-.1,.14,.2,.2,top-.14,steel);
    }
    for (int i=0;i<2;++i) {
        double x=i ? w-.18 : .18,y=i ? d-.18 : .18;
        for (int j=0;j<2;++j) {
            double low=.5+j*3.35,high=low+3.1;
            rod(x,.18,low,x,d-.18,high,.042,steel);
            rod(x,d-.18,low,x,.18,high,.042,steel);
            rod(.18,y,low,w-.18,y,high,.042,steel);
            rod(w-.18,y,low,.18,y,high,.042,steel);
            rod(x,.18,low+3.2,x,d-.18,low+3.2,.055,steel);
            rod(.18,y,low+3.2,w-.18,y,low+3.2,.055,steel);
        }
    }
    block(0,0,top,w,d,.2,steel);
    tank(w*.5,d*.5,top+.2,mm(545));
    rod(w*.5,.12,top+.3,w*.5,.12,.1,.055,white);
}

static void solarPanels(double w,double d) {
    int panels=(int)fmax(1,round(w/mm(1140)));
    double step=w/panels,front=1,back=front+d*.36;
    auto height=[&](double y) {return back+(front-back)*y/d;};
    for (int i=0;i<=panels;++i) {
        double x=limit(i*step,.2,w-.2);
        rod(x,d*.88,.02,x,d*.88,height(d*.88)-.08,.055,steel);
        rod(x,d*.12,.02,x,d*.12,height(d*.12)-.08,.055,steel);
        rod(x,d*.12,.3,x,d*.88,.3,.035,steel);
        block(x-.25,d*.88-.25,.005,.5,.5,.16,0xc9ccc6);
        block(x-.25,d*.12-.25,.005,.5,.5,.16,0xc9ccc6);
    }
    for (int i=0;i<2;++i) {
        double y=i ? d*.88 : d*.12;
        rod(.05,y,height(y)-.08,w-.05,y,height(y)-.08,.055,steel);
    }
    auto strip=[&](double left,double right,double near,double far,double lift,Color material) {
        panel({left,near,height(near)+lift},{right,near,height(near)+lift},{right,far,height(far)+lift},{left,far,height(far)+lift},material);
    };
    for (int i=0;i<panels;++i) {
        double x=i*step+.035,width=step-.07;
        panel({x,0,back-.05},{x,d,front-.05},{x+width,d,front-.05},{x+width,0,back-.05},0xd8dddf);
        surfaceFinish(PolishedSurface);
        strip(x,x+width,0,d,.05,0x1b3a61);
        surfaceFinish(PlainSurface);
        for (int j=1;j<6;++j) strip(x+width*j/6-.012,x+width*j/6+.012,0,d,.058,0x7f9dbd);
        for (int j=1;j<12;++j) strip(x,x+width,d*j/12-.012,d*j/12+.012,.058,0x7f9dbd);
        for (int j=0;j<2;++j) {
            double edge=x+j*(width-.09);
            strip(edge,edge+.09,0,d,.07,0xdfe5e8);
            strip(x,x+width,j*(d-.09),j*(d-.09)+.09,.07,0xdfe5e8);
            double side=x+j*width;
            panel({side,0,back-.05},{side,0,back+.07},{side,d,front+.07},{side,d,front-.05},0xb9c3c8);
        }
        panel({x,d,front-.05},{x,d,front+.07},{x+width,d,front+.07},{x+width,d,front-.05},0xb9c3c8);
        panel({x,0,back-.05},{x+width,0,back-.05},{x+width,0,back+.07},{x,0,back+.07},0xb9c3c8);
    }
}

static void solarHeater(double w,double d) {
    double axis=.74,high=4.1;
    for (int i=0;i<2;++i) {
        double x=i ? w-.4 : .4;
        rod(x,axis,.02,x,axis,high-.6,.07,steel);
        rod(x,d-.3,.02,x,d-.3,.7,.07,steel);
        rod(x,axis,.4,x,d-.3,.4,.05,steel);
    }
    rod(.25,d-.24,.62,w-.25,d-.24,.62,.1,steel);
    surfaceFinish(PolishedSurface);
    for (int i=0;i<14;++i) {
        double x=.4+i*(w-.8)/13;
        rod(x,axis+.35,high-.42,x,d-.24,.68,.09,0x243b5c);
    }
    surfaceFinish(PlainSurface);
    rod(0,axis,high,w,axis,high,.7,white);
    for (int i=0;i<2;++i) rod(i*(w-.09),axis,high,i*(w-.09)+.09,axis,high,.73,steel);
}

void furnishingModel(Article article,const Materials &m,ItemSize p) {
    double w=p.width,d=p.depth,x=w*.5,y=d*.5;
    if (article!=WovenRug && article!=ExerciseMat && article!=ShadeTree && article!=FruitTree)
        shadow(.14,.14,0,w-.28,d-.28,.16);
    switch (article) {
        case SingleFrame: case DoubleFrame: case QueenFrame: case KingFrame:
            bed(w,d,m);break;
        case SmallSofa: case LargeSofa: case Armchair: case Chaise: case GardenChair:
            sofa(w,d,m);break;
        case Nightstand: case Wardrobe: case Chest: case Bookcase: case MediaUnit:
            cabinet(w,d,article,m);break;
        case WovenRug:
            surfaceFinish(FabricSurface);
            block(0,0,.023,w,d,.024,m.accent,.104);
            block(.086,.086,.048,w-.172,d-.172,.008,white,.072);
            block(.17,.17,.057,w-.34,d-.34,.007,m.textile,.051);
            for (double line=.58;line<d-.35;line+=.72) block(.27,line,.065,w-.54,.019,.005,white);
            surfaceFinish(PlainSurface);
            break;
        case EndTable: case CoffeeTable: {
            bool coffee=article==CoffeeTable;
            double height=coffee ? 1.28 : 1.75;
            legs(0,0,w,d,height,walnut,.334);
            surfaceFinish(OakSurface);
            block(.019,.013,height,w-.038,d-.026,.144,m.cabinet,coffee ? .54 : .245);
            surfaceFinish(PlainSurface);
            if (coffee) {
                block(.46,.45,height+.145,.96,1.17,.094,white);
                block(.51,.49,height+.24,.84,1.025,.061,m.accent);
                block(.62,.65,height+.303,.51,.068,.012,white);
            }
            modelPlant(w*(coffee ? .713 : .5),y,height+.146,.445);
            break;
        }
        case DiningPair: case DiningFour: case DiningSix: case PedestalTable: case OutdoorTable:
            table(w,d,article,m);break;
        case Desk: case WritingTable: case Piano: workstation(w,d,article,m);break;
        case FloorLamp: lamp(x,y,.02,4.44,.681,m.hardware);break;
        case WeightBench: case DumbbellRack: case Treadmill: case ExerciseBike: case ExerciseMat:
            fitnessEquipment(w,d,article,m);break;
        case Houseplant: case LargePlant: case ShadeTree: case FruitTree: case Flowers: case Herbs:
            landscaping(w,d,article,m);break;
        case GardenBench: case SunLounger: outdoorSeat(w,d,article,m);break;
        case Brazier: case WaterBowl:
            cylinder(x,y,.04,x-.062,.52,m.cabinet);
            ovalRim(x,y,.56,x,y,.157,.184,m.hardware);
            cylinder(x,y,.57,x-.154,.062,article==Brazier ? 0x493c36 : 0x70b9c9);
            if (article==Brazier) {
                for (int i=0;i<7;++i) ellipsoid(x+.472*cos(i),y+.481*sin(i),.861,.203,.19,.427+.152*cos(4*i),i%2 ? 0xf59748 : 0xf1c958,8);
            } else {
                cylinder(x,y,.6,.28,.97,m.cabinet);
                cylinder(x,y,1.57,.78,.095,m.hardware);
                cylinder(x,y,1.665,.72,.027,0xa3dfe4);
                for (int i=0;i<8;++i) cylinder(x+.764*cos(i*pi*.25),y+.764*sin(i*pi*.25),.64,.034,1.04,0xc3e0e5);
            }
            break;
        case Washer: case Dryer:
            block(.01,.016,.039,w-.02,d-.116,2.82,white,.073);
            block(.041,d-.126,2.31,w-.082,.063,.47,m.tiles,.028);
            block(w-1.15,d-.055,2.381,.73,.02,.24,iron);
            rod(.371,d-.091,2.56,.371,d-.032,2.56,.159,steel);
            rod(x,d-.175,1.31,x,d-.023,1.31,.769,iron);
            rod(x,d-.04,1.31,x,d-.008,1.31,.593,article==Washer ? 0x536c75 : 0x9da8a8);
            break;
        case Motorcycle: motorbike(w,d,m);break;
        case WaterTank:
            cylinder(x,y,.01,x,.32,0xc9ccc6);
            tank(x,y,.33,x-.1);
            break;
        case TankTower: tankTower(w,d);break;
        case SolarPanels: solarPanels(w,d);break;
        case SolarHeater: solarHeater(w,d);break;
        default: break;
    }
}
