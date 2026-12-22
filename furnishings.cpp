#include "fittings.h"

static constexpr Product catalogue[]={
    {"Single bed",mm(980),mm(2070),Sleeping},
    {"Double bed",mm(1420),mm(2070),Sleeping},
    {"Queen bed",mm(1600),mm(2100),Sleeping},
    {"King bed",mm(1900),mm(2100),Sleeping},
    {"Bedside table",mm(450),mm(430),Sleeping},
    {"Wardrobe",mm(1800),mm(600),Sleeping},
    {"Dresser",mm(1150),mm(475),Accents},
    {"Two-seat sofa",mm(1610),mm(860),Seating},
    {"Three-seat sofa",mm(2170),mm(910),Seating},
    {"Armchair",mm(845),mm(845),Seating},
    {"Chaise",mm(850),mm(1710),Seating},
    {"Coffee table",mm(1040),mm(590),Seating},
    {"Side table",mm(495),mm(495),Seating},
    {"TV cabinet",mm(1660),mm(420),Accents},
    {"Wool rug",mm(2000),mm(1730),Accents},
    {"Table for two",mm(830),mm(1570),DiningRoom},
    {"Table for four",mm(1460),mm(1680),DiningRoom},
    {"Table for six",mm(1960),mm(1800),DiningRoom},
    {"Round table",mm(1860),mm(1860),DiningRoom},
    {"Desk",mm(1390),mm(1460),Work},
    {"Writing desk",mm(1100),mm(1310),Work},
    {"Bookcase",mm(970),mm(330),Work},
    {"Piano",mm(1460),mm(1250),Work},
    {"Floor lamp",mm(425),mm(425),Accents},
    {"Plant",mm(430),mm(430),Plants},
    {"Palm",mm(760),mm(760),Plants},
    {"Weight bench",mm(1420),mm(1620),Fitness},
    {"Dumbbell rack",mm(1380),mm(520),Fitness},
    {"Treadmill",mm(860),mm(1910),Fitness},
    {"Exercise bike",mm(615),mm(1210),Fitness},
    {"Yoga mat",mm(650),mm(1830),Fitness},
    {"Shade tree",mm(1790),mm(1790),Plants},
    {"Citrus tree",mm(1240),mm(1240),Plants},
    {"Flower bed",mm(1430),mm(490),Plants},
    {"Herb garden",mm(1660),mm(625),Plants},
    {"Bench",mm(1460),mm(560),Patio},
    {"Deck chair",mm(740),mm(780),Patio},
    {"Sun lounger",mm(750),mm(1950),Patio},
    {"Patio set",mm(1700),mm(1810),Patio},
    {"Fire bowl",mm(790),mm(790),Patio},
    {"Fountain",mm(1250),mm(1250),Patio},
    {"Washer",mm(610),mm(660),Appliances},
    {"Dryer",mm(610),mm(640),Appliances},
    {"Hatchback",mm(1830),mm(4020),Vehicles},
    {"Motorbike",mm(805),mm(2080),Vehicles},
    {"Water tank",mm(1130),mm(1130),Rooftop},
    {"Water tower",mm(1500),mm(1500),Rooftop},
    {"Solar panels",mm(3420),mm(2140),Rooftop},
    {"Solar water heater",mm(1900),mm(1750),Rooftop}
};
static_assert(sizeof(catalogue)/sizeof(*catalogue)==articleCount-SingleFrame);

const Product &product(Article article) {
    return catalogue[article-SingleFrame];
}

const char *articleName(Article article) {
    const char *names[]={"Counter","Counter","Island","Fridge","Toilet","Basin","Shower","Bath","Drain"};
    return article<SingleFrame ? names[article] : product(article).name;
}

SizeLimits sizeLimits(Article type) {
    switch (type) {
        case SingleFrame: case DoubleFrame: case QueenFrame: case KingFrame: return {{mm(760),mm(1680)},{mm(2600),mm(2600)}};
        case SmallSofa: case LargeSofa: return {{mm(1250),mm(680)},{mm(3600),mm(1200)}};
        case Armchair: case GardenChair: return {{mm(650),mm(660)},{mm(1200),mm(1200)}};
        case Chaise: return {{mm(680),mm(1350)},{mm(1250),mm(2400)}};
        case Nightstand: case EndTable: return {{mm(330),mm(330)},{mm(850),mm(850)}};
        case Wardrobe: return {{mm(750),mm(370)},{mm(4500),mm(900)}};
        case Chest: case MediaUnit: return {{mm(750),mm(330)},{mm(3200),mm(800)}};
        case Bookcase: return {{mm(580),mm(230)},{mm(2600),mm(650)}};
        case CoffeeTable: return {{mm(760),mm(510)},{mm(2000),mm(1200)}};
        case WovenRug: return {{mm(410),mm(410)},{mm(6000),mm(6000)}};
        case ExerciseMat: return {{mm(460),mm(1200)},{mm(1200),mm(2500)}};
        case Desk: case WritingTable: return {{mm(860),mm(1200)},{mm(2800),mm(2200)}};
        case DiningPair: return {{mm(680),mm(1450)},{mm(1300),mm(2100)}};
        case DiningFour: case OutdoorTable: return {{mm(1100),mm(1450)},{mm(2200),mm(2400)}};
        case SolarPanels: return {{mm(1140),mm(1700)},{mm(6840),mm(2400)}};
        case DiningSix: return {{mm(1620),mm(1450)},{mm(3000),mm(2400)}};
        default: return {};
    }
}

static Configuration automaticLayout(Kind kind,double w,double d) {
    switch (kind) {
        case Bedroom:
            if (w>=14 && d>=13) return KingBed;
            if (w>=11.5 && d>=11) return QueenBed;
            return w*d<74 ? SingleBed : DoubleBed;
        case Hall: return w>=14.5 && d>=12.5 ? Sectional : w>=11 && d>=11 ? ThreeSeat : Loveseat;
        case Dining: return w>=9 && d>=8 ? LargeTable : w>=7 && d>=7 ? FamilyTable : Breakfast;
        case Office: return StudyDesk;
        case Gym: return w>=12 && d>=13 ? MixedGym : w>=8 && d>=11 ? CardioRoom : YogaRoom;
        case Balcony: case Terrace: return Planters;
        case Garden: return Orchard;
        case Parking: return w>=18 ? TwoCars : OneCar;
        case Utility: return w>=5 ? WashAndDry : Laundry;
        default: return Unfurnished;
    }
}

struct Arrangement {
    Fittings &set;
    double w,d;

    bool place(Article item,double x,double y,int turn=0) {
        const Product &p=product(item);
        double width=turn%2 ? p.depth : p.width,depth=turn%2 ? p.width : p.depth;
        Rect r={x-width*.5,y-depth*.5,width,depth};
        if (r.x<insideWall-epsilon || r.y<insideWall-epsilon || right(r)>w-insideWall+epsilon ||
            bottom(r)>d-insideWall+epsilon || set.count>=(int)(sizeof(set.pieces)/sizeof(*set.pieces))) return false;
        for (int i=0;i<set.count;++i) {
            const Fitting &other=set.pieces[i];
            if (item!=WovenRug && other.article!=WovenRug && overlaps(r,other.bounds)) return false;
        }
        set.pieces[set.count++]={item,r,turn};
        return true;
    }

    void bedroom(Configuration layout) {
        bool twin=layout==TwinBeds;
        Article bed=layout==KingBed ? KingFrame : layout==QueenBed ? QueenFrame :
                    layout==DoubleBed ? DoubleFrame : SingleFrame;
        double length=product(bed).depth,span=product(bed).width;
        double y=insideWall+length*.5;
        if (twin) {
            place(bed,.52+span*.5,y);
            place(bed,w-.52-span*.5,y);
            place(Nightstand,w*.5,1.05);
        } else {
            double x=layout==SingleBed ? insideWall+span*.5 : fmin(w*.5,w-span*.5-1.9);
            x=limit(x,insideWall+span*.5,w-insideWall-span*.5);
            if (!place(bed,x,y)) return;
            place(Nightstand,x+span*.5+.92,1.04);
            place(Nightstand,x-span*.5-.92,1.04);
        }
        if (d>=12.2 && w>=9.3) place(Wardrobe,fmax(w*.5,6.06),d-1.16,2);
        else if (w>12.8) place(Wardrobe,w-1.16,fmax(3.4,d*.38),1);
        if (w>=12.5 && d>=11) place(LargePlant,1.52,d-1.52);
        if (w>=13.5 && d>=13) place(Armchair,w-1.63,d-1.63,2);
    }

    void lounge(Configuration layout) {
        double cx=w*.5;
        if (layout==Sectional) cx+=1.15;
        if (layout==Loveseat && w<9.25) cx=w-2.03-product(SmallSofa).width*.5;
        double y=layout==Cinema ? d-4.15 : layout==Conversation ? 3.02 : fmax(3.54,(d-9.4)*.5);
        place(WovenRug,cx,layout==Cinema ? d*.46 : y+2.65);
        if (layout==Cinema) {
            place(LargeSofa,cx,y,2);
            place(Armchair,cx-2.11,d*.42,2);
            place(Armchair,cx+2.11,d*.42,2);
            place(MediaUnit,cx,.88);
            place(Bookcase,w-1.88,.77);
        } else {
            Article sofa=layout==Loveseat ? SmallSofa : LargeSofa;
            place(sofa,cx,y);
            if (layout==Sectional) place(Chaise,cx-product(sofa).width*.5-1.43,y+1.35);
            if (w>=9.1) place(CoffeeTable,cx,y+3.93);
            if (layout==Conversation) {
                place(Armchair,cx-1.89,y+8.04,2);
                place(Armchair,cx+1.89,y+8.04,2);
                place(EndTable,cx,y+8.08,2);
            } else place(MediaUnit,cx,fmin(y+12,d-.91),2);
            double table=cx+product(sofa).width*.5+1;
            if (table+2.78<w && w*d>=200) place(EndTable,table,y);
        }
        if (w>=11 && w*d>=200) place(FloorLamp,w-2.71,2.76);
        if (w>12 && d>14) place(LargePlant,w-1.52,d-1.52);
        if (d>15 && w>13) place(Armchair,w-3.36,d*.56,1);
    }

    void study(Configuration layout) {
        if (layout==ReadingRoom) {
            place(Bookcase,w*.5,.76);
            place(Bookcase,.76,d*.46,3);
            place(Armchair,w*.58,d*.65,2);
            place(FloorLamp,w-.92,d-.92);
            place(EndTable,1.36,d-1.2);
        } else if (layout==DoubleDesk) {
            place(Desk,w*.25,2.65);
            place(Desk,w*.75,2.65);
        } else if (layout==StudyDesk && (w<7.1 || d<7.6)) {
            const Product &desk=product(WritingTable);
            place(WritingTable,insideWall+desk.width*.5,insideWall+desk.depth*.5);
            if (w>7.6) place(Bookcase,w-.74,d*.35,1);
            return;
        } else {
            place(layout==MusicStudio ? Piano : Desk,w*.5,2.64);
            if (w>=8) place(Bookcase,w-.74,d*.35,1);
            if (d>=10.5) place(Armchair,w-1.74,d-1.73,2);
        }
        place(Houseplant,1,d-1.05);
    }

    void gym(Configuration layout) {
        if (layout==MixedGym) {
            place(Treadmill,1.87,3.7);
            place(ExerciseBike,5.3,2.61);
            place(DumbbellRack,w-2.66,1.2);
            place(WeightBench,w-3.18,d*.59);
            place(ExerciseMat,4.86,d-3.57);
            place(FloorLamp,w-.97,d-1);
        } else if (layout==WeightRoom) {
            place(DumbbellRack,w*.5,1.12);
            place(WeightBench,w*.5,d*.5+1.21);
        } else if (layout==CardioRoom) {
            place(Treadmill,w*.28,3.5);
            place(ExerciseBike,w*.73,2.6);
            place(DumbbellRack,w*.5,d-1.07,2);
        } else {
            place(ExerciseMat,w*.5,d*.5);
            if (w>9) {
                place(ExerciseMat,w*.5-3.1,d*.5);
                place(ExerciseMat,w*.5+3.1,d*.5);
            }
            place(Houseplant,1.04,1.18);
            place(Houseplant,w-1.04,1.18);
            if (d>11) place(GardenBench,w*.5,d-1.25,2);
        }
    }

    void garden(Configuration layout) {
        if (layout==Lawn) return;
        if (layout==VegetableGarden) {
            double border=w>10 ? 3.04 : 1.29;
            for (int i=0;i<3 && i*8.1+5.85<=d;++i) {
                place(Herbs,border,3.01+i*8.1,3);
                place(Herbs,w-border,3.01+i*8.1,1);
            }
            place(GardenBench,w*.5,d-1.21,2);
        } else if (layout==FlowerGarden) {
            place(Flowers,w*.5,1.05);
            place(Flowers,1.03,d*.5,3);
            place(Flowers,w-1.03,d*.5,1);
            place(GardenBench,w*.5,d-1.23,2);
            if (w>=9 && d>=9) place(WaterBowl,w*.5,d*.5);
        } else if (layout==GardenPatio) {
            place(OutdoorTable,w*.54,d*.57);
            place(Flowers,w*.5,1.04);
            place(FruitTree,2.24,2.46);
            place(GardenBench,w-1.23,d*.52,1);
            place(Houseplant,w-1.12,d-1.13);
        } else {
            if (w<10.6 || !place(ShadeTree,3.18,3.18)) place(FruitTree,2.25,2.25);
            place(FruitTree,w-2.38,2.41);
            if (!place(ShadeTree,3.16,d-3.16)) place(FruitTree,2.3,d-2.3);
            if (d>=11) place(GardenBench,w-1.21,d*.61,1);
            if (d>=17) place(Flowers,1.05,d*.5,3);
            if (w>=13) place(Flowers,w*.53,d-1.06,2);
            if (!set.count) place(Houseplant,w*.5,d*.5);
        }
    }

    void terrace(Configuration layout) {
        if (layout==Bistro) place(DiningPair,w*.5,d*.5);
        if (layout==SunDeck) {
            place(SunLounger,w*.24,d*.5);
            place(SunLounger,w*.76,d*.5);
            place(EndTable,w*.5,d*.34);
        }
        if (layout==OutdoorDining) place(OutdoorTable,w*.5,d*.5);
        if (layout==RoofGarden) {
            place(GardenBench,w*.5,d-1.22,2);
            place(Flowers,w*.5,1.07);
            place(Herbs,1.26,d*.5,3);
            place(Flowers,w-1.1,d*.5,1);
        }
        if (layout!=Planters && w>=9 && d>=10) place(GardenChair,w-1.67,d-1.68,2);
        if (fmin(w,d)<4.7 || !place(LargePlant,1.52,1.52)) place(Houseplant,1.02,1.02);
        if (w>=5) place(Houseplant,w-1.02,1.02);
    }
};

void arrangeFurniture(Fittings &set,Kind kind,double w,double d) {
    if (set.layout==Automatic) set.layout=automaticLayout(kind,w,d);
    Configuration choice=set.layout;
    Arrangement room={set,w,d};
    switch (kind) {
        case Bedroom: room.bedroom(choice);break;
        case Hall: room.lounge(choice);break;
        case Office: room.study(choice);break;
        case Dining: {
            Article table=choice==RoundTable ? PedestalTable : choice==LargeTable ? DiningSix :
                          choice==FamilyTable ? DiningFour : DiningPair;
            const Product &p=product(table);
            double x=limit(w*.5,insideWall+p.width*.5,w-p.width*.5-1.91);
            room.place(table,x,d*.5);
            break;
        }
        case Gym: room.gym(choice);break;
        case Garden: room.garden(choice);break;
        case Terrace: case Balcony: room.terrace(choice);break;
        case Parking: {
            if (w<8-epsilon || d<15-epsilon) break;
            double y=limit(d*.46,7.2,d-7.2);
            if (choice==TwoCars) {
                room.place(Car,w*.25,y);
                room.place(Car,w*.75,y);
            } else if (choice==CarAndBike) {
                room.place(Car,(w-3.8)*.5,y);
                room.place(Motorcycle,w-2.03,y-2.4);
            } else room.place(Car,w*.5,y);
            break;
        }
        case Utility:
            if (choice==Storage) {
                room.place(Wardrobe,w*.5,1.2);
                if (!set.count) room.place(Bookcase,w*.5,.77);
                room.place(Bookcase,w-.75,d*.5,1);
            } else {
                room.place(Washer,1.26,1.3);
                if (choice==WashAndDry) room.place(Dryer,3.41,1.3);
                if (w>9) room.place(Bookcase,w-1.92,.78);
            }
            break;
        default: break;
    }
}

static double fraction(double distance,double span) {
    return span>epsilon ? limit(distance/span,0,1) : .5;
}

Placement placement(const Fitting &piece,Rect clear) {
    Rect r=piece.bounds;
    double x=fraction(r.x-clear.x,clear.w-r.w);
    double y=fraction(r.y-clear.y,clear.h-r.h);
    Placement result={(unsigned short)round(x*65535),(unsigned short)round(y*65535),
                      piece.article,(unsigned char)piece.turn,piece.colour};
    if (piece.article>=SingleFrame) {
        ItemSize size=itemSize(piece);
        const Product &p=product(piece.article);
        if (size.width!=p.width || size.depth!=p.depth) {
            result.widthMicrons=(unsigned)round(size.width*304800);
            result.depthMicrons=(unsigned)round(size.depth*304800);
        }
    }
    return result;
}

Rect placedBounds(const Placement &p,double width,double depth,double w,double d) {
    double x=insideWall+(w-width-2*insideWall)*p.across/65535.;
    double y=insideWall+(d-depth-2*insideWall)*p.along/65535.;
    return {x,y,width,depth};
}

void storeFurniture(Decor &decor,const Fittings &set,double,double) {
    decor.layout=Individual;
    decor.count=(unsigned char)set.count;
    for (int i=0;i<set.count;++i) decor.pieces[i]=placement(set.pieces[i],set.clear);
}

void individualFittings(Fittings &set,const Decor &decor,double w,double d) {
    set.count=decor.count;
    for (int i=0;i<decor.count;++i) {
        const Placement &p=decor.pieces[i];
        ItemSize size=p.widthMicrons ? ItemSize{p.widthMicrons/304800.,p.depthMicrons/304800.} : standardSize(p.article);
        double width=p.turn%2 ? size.depth : size.width,depth=p.turn%2 ? size.width : size.depth;
        set.pieces[i]={p.article,placedBounds(p,width,depth,w,d),p.turn,p.colour};
    }
}

static bool roomContains(Rect r,Rect clear) {
    return r.x>=clear.x-epsilon && r.y>=clear.y-epsilon &&
           right(r)<=right(clear)+epsilon && bottom(r)<=bottom(clear)+epsilon;
}

static bool incompatible(Article a,Article b) {
    return (a==WovenRug)==(b==WovenRug);
}

int overlappedPiece(const Fittings &set,int index,Rect bounds) {
    Article article=set.pieces[index].article;
    for (int j=0;j<set.count;++j) {
        if (index==j) continue;
        const Fitting &other=set.pieces[j];
        if (incompatible(article,other.article) && overlaps(bounds,other.bounds)) return j;
    }
    return -1;
}

bool fitsFurniture(const Fittings &set,int index,Rect bounds,double,double) {
    return roomContains(bounds,set.clear) && overlappedPiece(set,index,bounds)<0;
}

bool furnitureFits(const Plan &plan,const Space &room) {
    if (room.decor.layout!=Individual) return !room.decor.count || !roomFittings(plan,room).restored;
    Fittings set=roomFittings(plan,room);
    for (int i=0;i<set.count;++i) {
        const Fitting &item=set.pieces[i];
        if (!roomContains(item.bounds,set.clear)) return false;
        for (int j=0;j<i;++j)
            if (incompatible(item.article,set.pieces[j].article) && overlaps(item.bounds,set.pieces[j].bounds)) return false;
    }
    return true;
}

static Rect productBounds(ItemSize p,int turn,Point center,Rect clear) {
    double width=turn%2 ? p.depth : p.width,depth=turn%2 ? p.width : p.depth;
    return {limit(center.x-width*.5,clear.x,right(clear)-width),
            limit(center.y-depth*.5,clear.y,bottom(clear)-depth),width,depth};
}

bool placeFurniture(Fittings &set,int index,Article article,int turn,Point center,double w,double d,bool findSpace,const Rect *avoid,ItemSize size) {
    if (index<0 || index>set.count || index>=pieceLimit) return false;
    bool added=index==set.count;
    Fitting old=added ? Fitting{} : set.pieces[index];
    if (!size.width) size=(!added && old.article==article) ? itemSize(old) : standardSize(article);
    Rect preferred=productBounds(size,turn,center,set.clear);
    if (!roomContains(preferred,set.clear)) return false;
    Fitting &item=set.pieces[index];
    item={article,preferred,turn,old.colour};
    Rect position={};
    double travelX=preferred.x-old.bounds.x,travelY=preferred.y-old.bounds.y;
    double closest=findSpace ? 1e30 : travelX*travelX+travelY*travelY;
    double gap=fmax(.018,fmax(w,d)/32768.);
    auto consider=[&](double x,double y) {
        Rect bounds={x,y,preferred.w,preferred.h};
        double dx=x-preferred.x,dy=y-preferred.y;
        double distance=dx*dx+dy*dy;
        if (distance>=closest || (avoid && overlaps(*avoid,bounds)) || !fitsFurniture(set,index,bounds,w,d)) return;
        position=bounds;
        closest=distance;
    };
    consider(preferred.x,preferred.y);
    if (!position.w) {
        double xs[5+2*pieceLimit]={preferred.x,set.clear.x,right(set.clear)-preferred.w};
        double ys[5+2*pieceLimit]={preferred.y,set.clear.y,bottom(set.clear)-preferred.h};
        int count=3;
        auto sides=[&](Rect r) {
            xs[count]=r.x-preferred.w-gap;ys[count]=r.y-preferred.h-gap;++count;
            xs[count]=right(r)+gap;ys[count]=bottom(r)+gap;++count;
        };
        if (avoid) sides(*avoid);
        for (int j=0;j<set.count;++j) {
            if (index==j || !incompatible(article,set.pieces[j].article)) continue;
            sides(set.pieces[j].bounds);
        }
        for (int i=0;i<count;++i) for (int j=0;j<count;++j) consider(xs[i],ys[j]);
    }
    if (!position.w) {item=old;return false;}
    item.bounds=position;
    if (added) ++set.count;
    return true;
}
