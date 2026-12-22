#include "planner.h"
#include "fittings.h"

static double clearWidth(const Fittings &set) {
    Records<double,44> xs,ys;
    xs.append()=set.clear.x;xs.append()=right(set.clear);
    ys.append()=set.clear.y;ys.append()=bottom(set.clear);
    for (int i=0;i<set.count;++i) {
        if (!solidArticle(set.pieces[i].article)) continue;
        Rect r=set.pieces[i].bounds;
        xs.append()=r.x;xs.append()=right(r);
        ys.append()=r.y;ys.append()=bottom(r);
    }
    double best=0;
    for (int a=0;a<xs.count;++a) for (int b=0;b<xs.count;++b) {
        if (xs[b]-xs[a]<=best) continue;
        for (int c=0;c<ys.count;++c) for (int d=0;d<ys.count;++d) {
            Rect open={xs[a],ys[c],xs[b]-xs[a],ys[d]-ys[c]};
            if (open.h<=best || open.x<set.clear.x-epsilon || open.y<set.clear.y-epsilon ||
                right(open)>right(set.clear)+epsilon || bottom(open)>bottom(set.clear)+epsilon) continue;
            bool blocked=false;
            for (int i=0;!blocked && i<set.count;++i)
                blocked=solidArticle(set.pieces[i].article) && overlaps(open,set.pieces[i].bounds);
            if (!blocked) best=fmin(open.w,open.h);
        }
    }
    return best;
}

RoomUse roomUse(const Plan &plan,const Space &room) {
    RoomUse use={"",true};
    if (const char *problem=furnitureWarning(plan,room)) {
        snprintf(use.text,sizeof(use.text),"%s",problem);
        use.good=false;
        return use;
    }
    char distance[32];
    if (room.kind==Stairs) {
        double tread=stairRun(plan,room).tread;
        shortDistance(distance,sizeof(distance),tread,plan.metric);
        use.good=tread>=mm(250)-epsilon;
        snprintf(use.text,sizeof(use.text),"%s: %s steps",use.good ? "Easy climb" : "Steep climb",distance);
        return use;
    }
    if (room.kind==Passage) {
        Rect inside=clearInside(plan,room);
        double width=fmin(inside.w,inside.h);
        shortDistance(distance,sizeof(distance),width,plan.metric);
        use.good=width>=mm(900)-epsilon;
        snprintf(use.text,sizeof(use.text),"%s: %s wide",use.good ? "Easy to pass" : "Tight",distance);
        return use;
    }
    Fittings set=roomFittings(plan,room);
    if (!set.count) return use;
    int seats=0,cars=0,bikes=0,desks=0,shower=0,bath=0;
    const char *bed=nullptr;
    bool wardrobe=false;
    for (int i=0;i<set.count;++i) switch (set.pieces[i].article) {
        case SmallSofa: case DiningPair: seats+=2; break;
        case LargeSofa: seats+=3; break;
        case Armchair: case Chaise: ++seats; break;
        case DiningFour: case PedestalTable: seats+=4; break;
        case DiningSix: seats+=6; break;
        case SingleFrame: bed=bed ? "Two single beds" : "Single bed"; break;
        case DoubleFrame: bed="Double bed"; break;
        case QueenFrame: bed="Queen bed"; break;
        case KingFrame: bed="King bed"; break;
        case Wardrobe: wardrobe=true; break;
        case Desk: case WritingTable: ++desks; break;
        case ShowerBase: ++shower; break;
        case BathBody: ++bath; break;
        case Car: ++cars; break;
        case Motorcycle: ++bikes; break;
        default: break;
    }
    if (room.kind==Parking && cars)
        snprintf(use.text,sizeof(use.text),"%d %s%s",cars,cars==1 ? "car" : "cars",bikes ? " and a bike" : "");
    else if (room.kind==Bath)
        snprintf(use.text,sizeof(use.text),bath ? "Tub, basin and toilet" : shower ? "Shower, basin and toilet" : "Basin and toilet");
    else if (room.kind==Office && desks)
        snprintf(use.text,sizeof(use.text),desks==1 ? "Desk for one" : "Desks for two");
    else if (room.kind==Hall || room.kind==Dining) {
        if (seats) snprintf(use.text,sizeof(use.text),"Seats %d",seats);
    } else if (room.kind==Kitchen || (room.kind==Bedroom && bed)) {
        double width=clearWidth(set);
        shortDistance(distance,sizeof(distance),width,plan.metric);
        if (room.kind==Kitchen) {
            use.good=width>=mm(900)-epsilon;
            snprintf(use.text,sizeof(use.text),"%s: %s clear",width>=mm(1200)-epsilon ? "Two can cook" :
                     use.good ? "One can cook" : "Too tight",distance);
        } else {
            use.good=width>=mm(600)-epsilon;
            snprintf(use.text,sizeof(use.text),use.good ? "%s%s" : "%s, hard to pass",bed,wardrobe ? ", wardrobe" : "");
        }
    }
    return use;
}
