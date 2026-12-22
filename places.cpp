#include "drawing.h"
#include "fittings.h"

enum Authority {Handbook, LargeCorporation, SmallCorporation, Council, NoRules};
enum GapBasis {FixedGap, FromRoadCentre, ShareOfDepth, ShareOfWidth, ShareOfHeight, ShareOfRoad};

struct Bounds {
    double from=0,to=0;
    bool contains(double value) const {return value>=from && (!to || value<to);}
};

struct GapRule {
    double least=0,amount=0;
    GapBasis basis=FixedGap;
};

struct GapRow {
    Bounds area,road,height,width,depth;
    int forms;
    GapRule front,rear,sides[2];
};

struct LimitRow {
    Bounds area,road,height,width,depth;
    int forms;
    double basic,ratio,cover,coverTo,tallest,perRoad,plusFront,shortest;
};

struct ParkingRow {
    Bounds area,road,width,built,carpet;
    double cars,perFloor,perHundred;
};

struct Minimums {
    double stair,tread,riser,bathArea,bathWidth,toiletArea,toiletWidth;
};

enum BalconySides {FrontBalcony=1,RearBalcony=2,SideBalcony=4};

struct BalconyRow {
    Bounds gap,land;
    int sides,floors;
    double most,share,clear;
};

struct Rulebook {
    const char *title;
    int gaps,gapCount,limits,limitCount,parking,parkingCount,balconies,balconyCount;
    Minimums minimums;
    double balconyLength,balconyShare;
    bool parkingArea,parkingHeight,slabs;
};

struct PlaceEntry {
    Locality place;
    Authority authority;
    double heightCap=0,parkingFactor=0;
    int book=-1,oldTown=-1;
};

#include "rulebooks.inc"

static_assert(sizeof(entries)/sizeof(entries[0])<=placeLimit);

static const PlaceEntry *entry(int code) {
    for (const PlaceEntry &item:entries) if (item.place.code==code) return &item;
    return nullptr;
}

const Locality *findPlace(int code) {
    const PlaceEntry *item=entry(code);
    return item ? &item->place : nullptr;
}

bool rulebook(int code) {
    const PlaceEntry *item=entry(code);
    return item && item->authority!=NoRules;
}

static char lower(char c) {return c>='A' && c<='Z' ? c+'a'-'A' : c;}

static bool begins(const char *text,const char *word,size_t size) {
    size_t i=0;
    while (i<size && lower(text[i])==lower(word[i])) ++i;
    return i==size;
}

static bool startsWord(const char *text,const char *word,size_t size) {
    for (const char *p=text;*p;++p)
        if ((p==text || p[-1]==' ' || p[-1]=='-') && begins(p,word,size)) return true;
    return false;
}

int searchPlaces(const char *query,const Locality **found,int capacity) {
    int count=0;
    query+=strspn(query," -,");
    size_t first=strcspn(query," -,");
    for (int pass=0;pass<3;++pass) for (const PlaceEntry &item:entries) {
        bool named=true,matches=true;
        for (const char *p=query;*p;) {
            size_t size=strcspn(p," -,");
            bool inName=startsWord(item.place.name,p,size);
            named=named && inName;
            matches=matches && (inName || startsWord(item.place.state,p,size) || startsWord(item.place.other,p,size));
            p+=size;
            p+=strspn(p," -,");
        }
        int rank=!named ? 2 : begins(item.place.name,query,first) ? 0 : 1;
        if (matches && rank==pass && count<capacity) found[count++]=&item.place;
    }
    return count;
}

void matchedName(char *text,int capacity,const char *query,const Locality &place) {
    query+=strspn(query," -,");
    size_t size=strcspn(query," -,");
    snprintf(text,capacity,"%s",place.name);
    if (!size || startsWord(place.name,query,size) || startsWord(place.state,query,size)) return;
    for (const char *name=place.other;*name;) {
        size_t length=strcspn(name,",");
        char part[64];
        snprintf(part,sizeof(part),"%.*s",length<63 ? (int)length : 63,name);
        if (startsWord(part,query,size)) {
            snprintf(text,capacity,"%s, %s",part,place.name);
            return;
        }
        name+=length;
        name+=strspn(name,", ");
    }
}

static double roadMetres(const Plot &p,int side) {
    return p.sides[side]==Road ? p.surroundings[side].roadWidth*metresPerFoot+.005 : 0;
}

static const Rulebook *handbook(const Plot &p) {
    const PlaceEntry *item=entry(p.place);
    if (!item || item->authority!=Handbook) return nullptr;
    return &rulebooks[p.form==OldTown && item->oldTown>=0 ? item->oldTown : item->book];
}

int houseFormChoices(const Plot &p) {
    const PlaceEntry *item=entry(p.place);
    if (!item || item->authority==NoRules) return 0;
    if (item->authority!=Handbook) return (1<<Flat)-1;
    const Rulebook &book=rulebooks[item->book];
    int choices=0,all=(1<<Detached)|(1<<SemiDetached)|(1<<RowHouse);
    for (int i=0;i<book.gapCount;++i) if (gapRows[book.gaps+i].forms!=all) choices|=gapRows[book.gaps+i].forms;
    for (int i=0;i<book.limitCount;++i) if (limitRows[book.limits+i].forms!=all) choices|=limitRows[book.limits+i].forms;
    if (item->oldTown>=0) choices|=1<<OldTown;
    return choices ? choices|1<<Detached : 0;
}

const char *rulebookTitle(const Plot &p) {
    const Rulebook *book=handbook(p);
    return book ? book->title : rulebook(p.place) ? "UDCPR, January 2025" : "";
}

AreaCount areaCount(const Plot &p) {
    const Rulebook *book=handbook(p);
    if (book) return {book->balconyShare,book->parkingArea,book->parkingHeight,mm(3000)};
    bool ruled=rulebook(p.place);
    return {1,!ruled,!ruled,ruled ? mm(3000) : storeyHeight};
}

int sharedSide(const Plot &p) {
    int right=(p.mainRoad+1)%4,left=(p.mainRoad+3)%4;
    double difference=p.surroundings[right].plotMinimum-p.surroundings[left].plotMinimum;
    if (!rulebook(p.place) || p.sides[left]==Road || p.sides[right]==Road || fabs(difference)<epsilon) return -1;
    return difference<0 ? right : left;
}

void shareSide(Plot &p,int side) {
    int shared=sharedSide(p),other=(side+2)%4;
    if (shared!=other) return;
    double *gaps[]={&p.back,&p.right,&p.front,&p.left};
    double gap=*gaps[side],minimum=p.surroundings[side].plotMinimum;
    *gaps[side]=*gaps[other];
    *gaps[other]=gap;
    p.surroundings[side].plotMinimum=p.surroundings[other].plotMinimum;
    p.surroundings[other].plotMinimum=minimum;
}

static bool built(const Plot &p,int side) {
    return p.sides[side]==Neighbour || (p.sides[side]==OpenLand && p.surroundings[side].plotNumber);
}

void shareWithNeighbour(Plan &plan) {
    Plot &p=plan.plot;
    int shared=sharedSide(p);
    if (shared<0) return;
    int other=(shared+2)%4;
    if (built(p,shared)!=built(p,other)) {
        if (built(p,other)) shareSide(p,other);
        return;
    }
    double nearest[4]={1e9,1e9,1e9,1e9};
    for (int i=0;i<plan.spaces.count;++i) {
        const Rect &r=plan.spaces[i].bounds;
        double edges[]={r.y,p.width-right(r),depth(p)-bottom(r),r.x};
        for (int side=0;side<4;++side) nearest[side]=fmin(nearest[side],edges[side]);
    }
    if (nearest[other]<nearest[shared]-epsilon) shareSide(p,other);
}

static int narrowSide(const Plot &p) {
    int right=(p.mainRoad+1)%4,left=(p.mainRoad+3)%4,shared=sharedSide(p);
    if (shared>=0) return shared;
    return p.sides[left]==Road || (p.sides[right]!=Road && setback(p,right)<setback(p,left)-epsilon) ? right : left;
}

bool houseFormAllowed(const Plot &p,HouseForm form) {
    if (handbook(p)) return true;
    double road=roadMetres(p,p.mainRoad);
    return form==RowHouse ? road<12.01 : form!=SemiDetached || road<15;
}

static double roadGap(const Plot &p,int side,bool large) {
    double road=roadMetres(p,side);
    if (p.form==OldTown) return road<4.5 ? fmax(0,2.25-p.surroundings[side].roadWidth*metresPerFoot*.5) : road<6 ? 0 : road<12 ? 1 : 2;
    if (p.form==RowHouse && houseFormAllowed(p,RowHouse)) return side==p.mainRoad ? 2.25 : 1.5;
    return road>=30 && large ? 6 : road>=18 ? 4.5 : 3;
}

bool parkingFloor(const Plan &plan,int floor) {
    bool parking=false;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (room.floor!=floor) continue;
        if (room.kind==Parking) parking=true;
        else if (room.kind!=Stairs && room.kind!=Passage && room.kind!=Garden && !(room.kind==Custom && room.wallFree)) return false;
    }
    return parking;
}

static double gapMetres(const GapRule &rule,double road,double width,double deep,double height) {
    double amount=rule.basis==FromRoadCentre ? rule.amount-road*.5 : rule.basis==ShareOfDepth ? deep*rule.amount :
                  rule.basis==ShareOfWidth ? width*rule.amount : rule.basis==ShareOfHeight ? height*rule.amount :
                  rule.basis==ShareOfRoad ? road*rule.amount : 0;
    return fmax(rule.least,amount);
}

static PlaceRules handbookRules(const Plan &plan,const Rulebook &book) {
    const Plot &p=plan.plot;
    PlaceRules rules={};
    double road=p.sides[p.mainRoad]==Road ? p.surroundings[p.mainRoad].roadWidth*metresPerFoot+.005 : 0;
    double land=p.area*metresPerFoot*metresPerFoot+.005;
    double width=(p.mainRoad%2 ? depth(p) : p.width)*metresPerFoot+.005;
    double deep=(p.mainRoad%2 ? p.width : depth(p))*metresPerFoot+.005;
    double height=buildingUse(plan).height*metresPerFoot;
    int form=1<<(p.form==OldTown ? Detached : p.form);
    const GapRow *gaps=nullptr;
    for (int pass=0;pass<2 && !gaps;++pass) for (int i=0;i<book.gapCount;++i) {
        const GapRow &row=gapRows[book.gaps+i];
        if (!(row.forms&form) || !row.area.contains(land) || !row.road.contains(road) ||
            !row.width.contains(width) || !row.depth.contains(deep)) continue;
        if (!pass && !row.height.contains(height)) continue;
        gaps=&row;
        if (!pass) break;
        rules.outside=true;
    }
    rules.outside=rules.outside || !gaps;
    if (gaps) {
        int rear=(p.mainRoad+2)%4,left=(p.mainRoad+3)%4,right=(p.mainRoad+1)%4;
        double first=gapMetres(gaps->sides[0],road,width,deep,height),second=gapMetres(gaps->sides[1],road,width,deep,height);
        int narrow=narrowSide(p);
        rules.gap[p.mainRoad]=mm(1000*gapMetres(gaps->front,p.surroundings[p.mainRoad].roadWidth*metresPerFoot,width,deep,height));
        rules.gap[rear]=mm(1000*gapMetres(gaps->rear,road,width,deep,height));
        rules.gap[narrow]=mm(1000*fmin(first,second));
        rules.gap[left+right-narrow]=mm(1000*fmax(first,second));
    }
    for (int i=0;i<book.limitCount;++i) {
        const LimitRow &row=limitRows[book.limits+i];
        if (!(row.forms&form) || !row.area.contains(land) || !row.road.contains(road) ||
            !row.height.contains(height) || !row.width.contains(width) || !row.depth.contains(deep)) continue;
        rules.basicRatio=row.basic;
        rules.ratio=row.ratio;
        rules.cover=row.cover;
        if (row.coverTo) rules.cover=round((row.cover+(row.coverTo-row.cover)*(land-row.area.from)/(row.area.to-row.area.from))*100)/100;
        if (book.slabs) {
            double built=0,covered=0,from=0;
            for (int j=0;j<=i;++j) {
                const LimitRow &slab=limitRows[book.limits+j];
                double to=j==i ? land : slab.area.to;
                built+=(to-from)*slab.basic;
                covered+=(to-from)*slab.cover;
                from=to;
            }
            rules.basicRatio=round(built/land*1000)/1000;
            rules.cover=round(covered/land*100)/100;
            rules.ratio=row.ratio>row.basic ? fmax(row.ratio,rules.basicRatio) : rules.basicRatio;
        }
        double tallest=row.tallest;
        if (row.perRoad) {
            double byRoad=fmax(row.shortest,p.surroundings[p.mainRoad].roadWidth*metresPerFoot*row.perRoad+rules.gap[p.mainRoad]*metresPerFoot*row.plusFront);
            tallest=tallest ? fmin(tallest,byRoad) : byRoad;
        }
        rules.height=mm(1000*tallest);
        break;
    }
    return rules;
}

double balconyEdge(const Plot &p,int side,int floor) {
    const Rulebook *book=handbook(p);
    double gap=p.surroundings[side].plotMinimum;
    if (!book) return fmin(mm(p.form==OldTown ? 1000 : 2000),gap);
    double metres=gap*metresPerFoot,land=p.area*metresPerFoot*metresPerFoot;
    int turn=(side-p.mainRoad+4)%4,facing=!turn ? FrontBalcony : turn==2 ? RearBalcony : SideBalcony;
    for (int i=0;i<book->balconyCount;++i) {
        const BalconyRow &row=balconyRows[book->balconies+i];
        if (!(row.sides&facing) || !(row.floors&(floor>1 ? 2 : 1)) || !row.gap.contains(metres+epsilon) || !row.land.contains(land)) continue;
        double projection=fmin(row.most ? row.most : metres,row.share ? row.share*metres : metres);
        return mm(1000*fmin(metres,fmax(row.clear,metres-projection)));
    }
    return gap;
}

double balconyLength(const Plot &p) {
    const Rulebook *book=handbook(p);
    return book && book->balconyLength ? book->balconyLength : 1;
}

PlaceRules placeRules(const Plan &plan) {
    const Plot &p=plan.plot;
    PlaceRules rules={};
    const PlaceEntry *item=entry(p.place);
    if (!item || item->authority==NoRules) return rules;
    if (const Rulebook *book=handbook(p)) return handbookRules(plan,*book);
    bool corporation=item->authority!=Council,old=p.form==OldTown;
    double road=roadMetres(p,p.mainRoad),land=p.area*metresPerFoot*metresPerFoot;
    double margin=road>=30 ? 3 : road>=18 ? 2 : 1.5;
    if (old && land<=4000) margin=land<=1000 ? 0 : 1;
    int rear=(p.mainRoad+2)%4,left=(p.mainRoad+3)%4,right=(p.mainRoad+1)%4;
    double gaps[4];
    gaps[p.mainRoad]=roadGap(p,p.mainRoad,item->authority==LargeCorporation);
    gaps[rear]=gaps[left]=gaps[right]=margin;
    if (p.form==RowHouse && houseFormAllowed(p,RowHouse)) gaps[left]=gaps[right]=0;
    if (p.form==SemiDetached && houseFormAllowed(p,SemiDetached)) {
        gaps[narrowSide(p)]=0;
    }
    double width=p.mainRoad%2 ? depth(p) : p.width;
    if (old && width*metresPerFoot<=7) gaps[left]=gaps[right]=0;
    BuildingUse use=buildingUse(plan);
    double height=use.height*metresPerFoot;
    bool tall=road>=30 ? height>15 : road>=18 ? height>10 : height>9.01;
    for (int side=0;side<4;++side) {
        if (side==p.mainRoad) continue;
        if (tall) gaps[side]=fmax(gaps[side],fmin(12,height/5));
        if (p.sides[side]==Road) gaps[side]=fmax(gaps[side],roadGap(p,side,item->authority==LargeCorporation));
    }
    for (int side=0;side<4;++side) rules.gap[side]=mm(gaps[side]*1000);
    if (old) {
        rules.basicRatio=road<9 ? 1.5 : 2;
        rules.ratio=road<9 ? 1.5 : corporation ? road<18 ? 2.6 : road<30 ? 2.8 : 3 : road<18 ? 2.4 : 2.5;
    } else {
        rules.basicRatio=1.1;
        double city[]={1.1,2,2.25,2.5,2.75,3},town[]={1.1,1.7,2,2.1,2.3,2.5};
        int band=road<9 ? 0 : road<12 ? 1 : road<15 ? 2 : road<24 ? 3 : road<30 ? 4 : 5;
        rules.ratio=corporation ? city[band] : town[band];
    }
    rules.ratio=round(rules.ratio*160)/100;
    double cap=road<12 ? 24 : item->heightCap;
    rules.height=mm(cap*1000);
    return rules;
}

bool followPlace(Plan &plan) {
    Plot &p=plan.plot;
    if (!rulebook(p.place)) return false;
    Plot before=p;
    PlaceRules rules=placeRules(plan);
    double *gaps[]={&p.back,&p.right,&p.front,&p.left};
    for (int side=0;side<4;++side) {
        Boundary &b=p.surroundings[side];
        bool follows=fabs(*gaps[side]-requiredSetback(p,side))<epsilon;
        b.plotMinimum=rules.gap[side];
        b.estimatedMinimum=false;
        if (follows) *gaps[side]=requiredSetback(p,side);
        else if (p.setbackMode!=IgnoreSetbacks) *gaps[side]=fmax(*gaps[side],rules.gap[side]);
    }
    p.coverLimit=rules.cover;
    p.ratioLimit=rules.ratio;
    p.heightLimit=rules.height;
    return p!=before;
}

void refreshPlace(Plan &plan) {
    if (followPlace(plan) && plan.plot.setbackMode==EnforceSetbacks && (!validProjections(plan) || exceededLimit(plan)))
        plan.plot.setbackMode=WarnSetbacks;
}

void choosePlace(Plan &plan,int code) {
    Plot &p=plan.plot;
    bool cleared=rulebook(p.place) && code && !rulebook(code);
    p.place=code;
    if (code && !(houseFormChoices(p)&(1<<p.form))) p.form=Detached;
    if (cleared) {
        double *gaps[]={&p.back,&p.right,&p.front,&p.left};
        for (int side=0;side<4;++side) {
            Boundary &b=p.surroundings[side];
            bool follows=fabs(*gaps[side]-b.plotMinimum)<epsilon;
            b.plotMinimum=0;
            if (follows) *gaps[side]=requiredSetback(p,side);
        }
        p.coverLimit=p.ratioLimit=p.heightLimit=0;
    }
    if (rulebook(code) && p.setbackMode==IgnoreSetbacks) p.setbackMode=WarnSetbacks;
    followPlace(plan);
    shareWithNeighbour(plan);
}

void ruleLength(char (&text)[24],double feet,bool metric) {
    if (metric) snprintf(text,sizeof(text),"%.3g m",feet*metresPerFoot);
    else lengthText(text,sizeof(text),feet,false);
}

static int carSpaces(const Plan &plan) {
    int count=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (room.kind!=Parking) continue;
        double w=room.bounds.w+epsilon,d=room.bounds.h+epsilon,across=mm(2500),along=mm(5000);
        count+=(int)fmax(floor(w/across)*floor(d/along),floor(w/along)*floor(d/across));
    }
    return count;
}

static double floorArea(const Plan &plan) {
    double total=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (enclosed(room)) total+=area(clearInside(plan,room))*metresPerFoot*metresPerFoot;
    }
    return total;
}

static double carsNeeded(const Plan &plan,const PlaceEntry &item,const Rulebook *book) {
    const Plot &p=plan.plot;
    double land=p.area*metresPerFoot*metresPerFoot,carpet=floorArea(plan);
    if (!book) {
        double exempt=p.form==RowHouse ? 100 : p.form==SemiDetached ? 0 : 300;
        return land<=exempt+.005 ? 0 : (carpet>=150 ? 2 : carpet>=80 ? 1 : carpet>30 ? .5 : 0)*item.parkingFactor;
    }
    int homes=0;
    for (int i=0;i<plan.spaces.count;++i) if (enclosed(plan.spaces[i])) homes|=1<<plan.spaces[i].floor;
    int floors=0;
    for (;homes;homes&=homes-1) ++floors;
    double width=(p.mainRoad%2 ? depth(p) : p.width)*metresPerFoot+.005,built=buildingUse(plan).ratio*land;
    for (int i=0;i<book->parkingCount;++i) {
        const ParkingRow &row=parkingRows[book->parking+i];
        if (row.area.contains(land+.005) && row.road.contains(roadMetres(p,p.mainRoad)) && row.width.contains(width) &&
            row.built.contains(built) && row.carpet.contains(carpet))
            return row.cars+row.perFloor*floors+row.perHundred*built/100;
    }
    return 0;
}

static RuleCheck parkingCheck(const Plan &plan,const PlaceEntry &item,const Rulebook *book) {
    RuleCheck check={"Parking","",book ? "" : "8.2",RuleMet};
    int needed=(int)ceil(carsNeeded(plan,item,book)-.5-epsilon),found=carSpaces(plan);
    if (found<needed) check.status=RuleBroken;
    if (needed<=0) snprintf(check.text,sizeof(check.text),"Not required for this house");
    else snprintf(check.text,sizeof(check.text),"%d car space%s needed, %d drawn",needed,needed==1 ? "" : "s",found);
    return check;
}

int ruleChecks(const Plan &plan,RuleCheck *checks) {
    const Plot &p=plan.plot;
    const PlaceEntry *item=entry(p.place);
    if (!item || item->authority==NoRules || !plan.spaces.count) return 0;
    const Rulebook *book=handbook(p);
    const Minimums least=book ? book->minimums : Minimums{.75,.25,.19,1.5,1,0,.9};
    int count=0;
    RuleCheck balcony={"Balconies","Clear of the plot edge",book ? "" : "9.14",RuleMet};
    RuleCheck bath={"Bathrooms","Large enough",book ? "" : "9.4",RuleMet};
    RuleCheck stair={"Stairs","Wide and deep enough",book ? "" : "9.28, 9.29",RuleMet};
    bool balconies=false,baths=false,stairs=false;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        const Rect &r=room.bounds;
        if (room.kind==Balcony && room.floor>0) {
            balconies=true;
            double edges[]={r.y,p.width-right(r),depth(p)-bottom(r),r.x},size=fmin(r.w,r.h),clear=0;
            for (int side=0;side<4;++side)
                if (edges[side]+epsilon<balconyEdge(p,side,room.floor)) clear=fmax(clear,balconyEdge(p,side,room.floor));
            double longest=0;
            for (int side=0;side<4;++side) {
                double most=balconyLength(p)*buildingLength(plan,room.floor,side);
                if (edges[side]+epsilon<p.surroundings[side].plotMinimum && (side%2 ? r.h : r.w)>most+epsilon) longest=most;
            }
            if (balcony.status==RuleBroken || !(clear || longest || (!book && (size<mm(1000)-epsilon || size>mm(2000)+epsilon)))) continue;
            balcony.status=RuleBroken;
            char least[24],most[24];
            ruleLength(least,clear ? clear : mm(1000),plan.metric);
            ruleLength(most,mm(2000),plan.metric);
            if (clear) snprintf(balcony.text,sizeof(balcony.text),"Leave %s clear to the plot edge",least);
            else if (longest) {
                ruleLength(most,longest,plan.metric);
                snprintf(balcony.text,sizeof(balcony.text),"At most %s long",most);
            } else snprintf(balcony.text,sizeof(balcony.text),"Must be %s to %s deep",least,most);
        } else if (room.kind==Bath) {
            bool toilet=room.decor.layout==ToiletOnly;
            double wide=toilet ? least.toiletWidth : least.bathWidth,big=toilet ? least.toiletArea : least.bathArea;
            if (!wide && !big) continue;
            baths=true;
            Rect inside=clearInside(plan,room);
            double w=fmin(inside.w,inside.h)*metresPerFoot+.001,size=area(inside)*metresPerFoot*metresPerFoot+.001;
            if (w>=wide && size>=big) continue;
            bath.status=RuleBroken;
            char across[24],amount[24];
            ruleLength(across,mm(1000*wide),plan.metric);
            snprintf(amount,sizeof(amount),"%.3g %s",plan.metric ? big : big/(metresPerFoot*metresPerFoot),plan.metric ? "m²" : "ft²");
            snprintf(bath.text,sizeof(bath.text),"%s needs %s%s%s%s",toilet ? "A toilet" : "One",big ? amount : "",big && wide ? " and " : "",
                     wide ? across : "",wide ? " width" : "");
        } else if (room.kind==Stairs && least.stair) {
            stairs=true;
            StairRun run=stairRun(plan,room);
            char issue[64]="",size[24];
            ruleLength(size,mm(1000*least.stair),plan.metric);
            if (run.flight<mm(1000*least.stair)-epsilon) snprintf(issue,sizeof(issue),"Make them at least %s wide",size);
            else if (least.tread && run.tread<mm(1000*least.tread)-epsilon) snprintf(issue,sizeof(issue),"Steps need %.3g %s depth",least.tread*(plan.metric ? 100 : 1/.0254),plan.metric ? "cm" : "in");
            else if (least.riser && run.rise>mm(1000*least.riser)+epsilon) snprintf(issue,sizeof(issue),"Steps can be up to %.3g %s high",least.riser*(plan.metric ? 100 : 1/.0254),plan.metric ? "cm" : "in");
            if (!issue[0]) continue;
            stair.status=RuleBroken;
            snprintf(stair.text,sizeof(stair.text),"%s",issue);
        }
    }
    if (balconies) checks[count++]=balcony;
    if (baths) checks[count++]=bath;
    if (stairs) checks[count++]=stair;
    if (!book || book->parkingCount) checks[count++]=parkingCheck(plan,*item,book);
    return count;
}

bool ruleBroken(const Plan &plan) {
    RuleCheck checks[ruleCheckLimit];
    int count=ruleChecks(plan,checks);
    for (int i=0;i<count;++i) if (checks[i].status==RuleBroken) return true;
    return false;
}
