#include "model.h"

static constexpr Color complexion=0xb77d5a;
static constexpr Color hair=0x382925;
static constexpr Color jacket=0x226c75;
static constexpr Color seam=0x124c54;
static constexpr Color trousers=0x344254;
static constexpr Color shoe=0xf6f2e5;

static void leg(double side,double hip,double swing,double lift) {
    double x=side*.268;
    double ankle=.276+lift;
    double drop=hip-ankle;
    double reach=hypot(drop,swing);
    double bend=sqrt(fmax(.006,1.317*1.317-reach*reach*.25));
    double y=swing*.5-bend*drop/reach;
    double knee=(hip+ankle)*.5-bend*swing/reach;
    double foot=side*.276;
    shadow(foot-.173,swing-.543,0,.346,.79,.34-lift*.51);
    rod(side*.241,0,hip,x,y,knee,.213,trousers);
    ellipsoid(x,y,knee,.213,.208,.219,trousers);
    rod(x,y,knee,foot,swing,ankle,.165,0x303e4e);
    ellipsoid(x,y*.73+swing*.27,knee*.71+ankle*.29,.189,.193,.336,trousers);
    cylinder(foot,swing,ankle-.101,.172,.16,0x243340);
    block(foot-.163,swing-.599,lift+.011,.326,.824,.089,0xc6c8c2,.154);
    block(foot-.163,swing-.598,lift+.098,.326,.811,.095,shoe,.142);
    ellipsoid(foot,swing-.121,lift+.2,.16,.358,.149,shoe);
    for (int i=0;i<3;++i) block(foot-.095,swing-.36+i*.076,lift+.3+i*.016,.19,.027,.028,0xc5cdcc);
}

static void arm(double side,double shoulder,double swing) {
    double x=.594*side;
    double elbow=shoulder-.884+fabs(swing)*.127;
    double back=.084+swing*.61;
    double wrist=elbow-.799+fmax(0,-swing)*.303;
    double front=back-.275+swing*.335;
    ellipsoid(x,0,shoulder,.185,.217,.205,jacket,12);
    rod(x,0,shoulder,.681*side,back,elbow,.168,jacket);
    ellipsoid(side*.681,back,elbow,.156,.167,.161,jacket,12);
    rod(side*.681,back,elbow,side*.71,front,wrist,.125,complexion);
    rod(side*.681,back,elbow,side*.694,back*.64+front*.36,elbow*.64+wrist*.36,.155,jacket);
    rod(side*.694,back*.69+front*.31,elbow*.69+wrist*.31,side*.694,back*.58+front*.42,elbow*.58+wrist*.42,.158,seam);
    if (side<0) {
        cylinder(side*.71,front,wrist,.133,.095,0x243139);
        block(-.852,front-.078,wrist-.016,.065,.159,.156,0x9fb0b5,.042);
    }
    ellipsoid(side*.71,front-.045,wrist-.137,.101,.141,.21,complexion,12);
    ellipsoid(side*.649,front-.183,wrist-.078,.067,.054,.101,complexion);
}

static void head(double top) {
    double center=top-.383;
    profile(0,-.121,top-.747,.119,.122,0,-.09,top-.627,.218,.239,complexion);
    profile(0,-.09,top-.627,.218,.239,0,-.07,top-.408,.268,.296,complexion);
    ellipsoid(0,-.061,center,.268,.308,.327,complexion,16);
    ellipsoid(0,-.008,top-.298,.284,.309,.297,hair,16);
    ellipsoid(0,-.164,top-.173,.264,.223,.171,hair,12);
    ellipsoid(-.111,-.242,top-.184,.179,.132,.128,hair,12);
    ellipsoid(0,.108,top-.396,.252,.194,.241,hair,14);
    for (int i=-1;i<=1;i+=2) {
        ellipsoid(.269*i,-.057,center-.075,.045,.06,.084,complexion);
        ellipsoid(.249*i,-.063,center+.031,.037,.138,.17,hair);
        ellipsoid(.102*i,-.358,top-.375,.046,.014,.019,0xffede0);
        ellipsoid(.102*i,-.368,top-.376,.019,.009,.02,hair);
        rod(.063*i,-.351,top-.319,.154*i,-.322,top-.327,.013,hair);
    }
    ellipsoid(0,-.367,center-.066,.046,.045,.071,complexion,12);
    ellipsoid(0,-.348,center-.181,.074,.014,.013,0x804741,12);
}

void drawPerson(double stride,double motion) {
    double swing=sin(stride)*motion;
    double walk=cos(stride)*motion;
    double bounce=-.173*swing*swing;
    double hip=2.89+bounce,shoulder=4.563+bounce;
    shadow(-.431,-.401,.012,.89,.763,.18);
    double planted=2.16*asin(sin(stride))/pi*motion;
    leg(-1,hip,walk>0 ? -1.08*swing : -planted,.304*fmax(0,walk));
    leg(1,hip,walk<0 ? 1.08*swing : planted,.304*fmax(0,-walk));
    ellipsoid(0,.023,hip+.029,.498,.334,.315,trousers,14);
    profile(0,.013,hip-.081,.481,.328,0,.012,hip+.288,.454,.318,trousers);
    profile(0,0,hip+.179,.505,.351,0,0,hip+.299,.502,.35,seam);
    profile(0,.001,hip+.298,.502,.35,0,-.018,3.871+bounce,.533,.341,jacket);
    profile(0,-.018,3.871+bounce,.533,.341,0,-.033,shoulder-.117,.61,.365,jacket);
    profile(0,-.033,shoulder-.117,.61,.365,0,-.01,shoulder+.094,.611,.303,jacket);
    profile(0,-.01,shoulder+.094,.611,.303,0,-.031,shoulder+.208,.24,.213,jacket);
    cylinder(0,-.063,shoulder+.184,.171,.374,complexion);
    profile(0,-.038,shoulder+.199,.258,.233,0,-.046,shoulder+.272,.234,.217,seam);
    for (int i=0;i<3;++i) ellipsoid(0,-.395,shoulder-.138-i*.112,.019,.013,.019,shoe,8);
    arm(-1,shoulder,.646*swing);
    arm(1,shoulder,-.646*swing);
    head(personHeight+bounce);
}

