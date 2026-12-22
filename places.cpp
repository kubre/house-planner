#include "fittings.h"

enum Authority {OwnRules, LargeCorporation, SmallCorporation, Council};

struct PlaceEntry {
    Locality place;
    Authority authority;
    double heightCap=0,parkingFactor=0;
};

static const PlaceEntry entries[]={
    {{2701,"Ahilyanagar","Ahmednagar Maharashtra"},SmallCorporation,70,.6},
    {{2702,"Akola","Maharashtra"},SmallCorporation,70,.6},
    {{2703,"Amravati","Maharashtra"},SmallCorporation,70,.6},
    {{2704,"Bhiwandi-Nizampur","Maharashtra"},SmallCorporation,0,.8},
    {{2705,"Chandrapur","Maharashtra"},SmallCorporation,70,.6},
    {{2706,"Chhatrapati Sambhajinagar","Aurangabad CSN Maharashtra"},LargeCorporation,70,.7},
    {{2707,"Dhule","Maharashtra"},SmallCorporation,70,.6},
    {{2708,"Ichalkaranji","Maharashtra"},SmallCorporation,70,.6},
    {{2709,"Jalgaon","Maharashtra"},SmallCorporation,70,.6},
    {{2710,"Jalna","Maharashtra"},SmallCorporation,70,.6},
    {{2711,"Kalyan-Dombivli","Dombivali Maharashtra"},LargeCorporation,0,.8},
    {{2712,"Kolhapur","Maharashtra","Rajarampuri, Shahupuri and some older areas have their own gaps."},SmallCorporation,70,.6},
    {{2713,"Latur","Maharashtra"},SmallCorporation,70,.6},
    {{2714,"Malegaon","Maharashtra"},SmallCorporation,70,.6},
    {{2715,"Mira-Bhayandar","Bhayander Maharashtra"},SmallCorporation,0,.8},
    {{2716,"Nagpur","Maharashtra"},LargeCorporation,0,.9},
    {{2717,"Nanded-Waghala","Maharashtra"},SmallCorporation,70,.6},
    {{2718,"Nashik","Nasik Maharashtra","The 36 m road through Gangapur and Ambad has its own gaps."},LargeCorporation,0,.9},
    {{2719,"Navi Mumbai","CIDCO Maharashtra","Plots given by CIDCO to project-affected families have their own gaps."},LargeCorporation,0,.8},
    {{2720,"Panvel","CIDCO Maharashtra","Plots given by CIDCO to project-affected families have their own gaps."},SmallCorporation,0,.8},
    {{2721,"Parbhani","Maharashtra"},SmallCorporation,70,.6},
    {{2722,"Pimpri-Chinchwad","PCMC Maharashtra"},LargeCorporation,0,1},
    {{2723,"Pune","Poona Maharashtra","Koregaon Park has its own rules."},LargeCorporation,0,1},
    {{2724,"Sangli-Miraj-Kupwad","Maharashtra"},SmallCorporation,70,.6},
    {{2725,"Solapur","Sholapur Maharashtra"},SmallCorporation,70,.6},
    {{2726,"Thane","Thana Maharashtra","Gokhale Road, Ram Maruti Road and the Eastern Express Highway have their own gaps."},LargeCorporation,0,1},
    {{2727,"Ulhasnagar","Maharashtra"},SmallCorporation,0,.8},
    {{2728,"Vasai-Virar","Maharashtra"},LargeCorporation,0,.8},
    {{2700,"Maharashtra, other town or village","Alibag Baramati Beed Bhandara Buldhana Dharashiv Osmanabad Gadchiroli Gondia Hingoli Karad "
        "Nandurbar Palghar Pandharpur Ratnagiri Satara Shirdi Sindhudurg Wardha Washim Yavatmal"},Council,50,.6},
    {{2729,"Mumbai","Bombay Greater Mumbai Maharashtra"},OwnRules},
    {{2730,"Lonavala and hill stations","Khandala Mahabaleshwar Matheran Panchgani Chikhaldara Maharashtra"},OwnRules},
    {{2800,"Andhra Pradesh","Amaravati Vijayawada Visakhapatnam"},OwnRules},
    {{1200,"Arunachal Pradesh","Itanagar"},OwnRules},
    {{1800,"Assam","Guwahati Dispur"},OwnRules},
    {{1000,"Bihar","Patna Gaya"},OwnRules},
    {{2200,"Chhattisgarh","Raipur Bhilai"},OwnRules},
    {{3000,"Goa","Panaji Margao"},OwnRules},
    {{2400,"Gujarat","Ahmedabad Gandhinagar Surat Vadodara Rajkot"},OwnRules},
    {{600,"Haryana","Gurugram Gurgaon Faridabad Panchkula"},OwnRules},
    {{200,"Himachal Pradesh","Shimla Dharamshala"},OwnRules},
    {{2000,"Jharkhand","Ranchi Jamshedpur Dhanbad"},OwnRules},
    {{2900,"Karnataka","Bengaluru Bangalore Mysuru Hubballi Mangaluru"},OwnRules},
    {{3200,"Kerala","Thiruvananthapuram Kochi Kozhikode"},OwnRules},
    {{2300,"Madhya Pradesh","Bhopal Indore Gwalior Jabalpur"},OwnRules},
    {{1400,"Manipur","Imphal"},OwnRules},
    {{1700,"Meghalaya","Shillong"},OwnRules},
    {{1500,"Mizoram","Aizawl"},OwnRules},
    {{1300,"Nagaland","Kohima Dimapur"},OwnRules},
    {{2100,"Odisha","Bhubaneswar Cuttack"},OwnRules},
    {{300,"Punjab","Ludhiana Amritsar Mohali"},OwnRules},
    {{800,"Rajasthan","Jaipur Jodhpur Udaipur Kota"},OwnRules},
    {{1100,"Sikkim","Gangtok"},OwnRules},
    {{3300,"Tamil Nadu","Chennai Coimbatore Madurai"},OwnRules},
    {{3600,"Telangana","Hyderabad Warangal"},OwnRules},
    {{1600,"Tripura","Agartala"},OwnRules},
    {{900,"Uttar Pradesh","Lucknow Noida Kanpur Varanasi Agra"},OwnRules},
    {{500,"Uttarakhand","Dehradun Haridwar"},OwnRules},
    {{1900,"West Bengal","Kolkata Howrah Siliguri"},OwnRules},
    {{3500,"Andaman and Nicobar Islands","Port Blair Sri Vijaya Puram"},OwnRules},
    {{400,"Chandigarh",""},OwnRules},
    {{3800,"Dadra and Nagar Haveli and Daman and Diu","Silvassa"},OwnRules},
    {{700,"Delhi","New Delhi"},OwnRules},
    {{100,"Jammu and Kashmir","Srinagar"},OwnRules},
    {{3700,"Ladakh","Leh Kargil"},OwnRules},
    {{3100,"Lakshadweep","Kavaratti"},OwnRules},
    {{3400,"Puducherry","Pondicherry"},OwnRules}
};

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
    return item && item->authority!=OwnRules;
}

static char lower(char c) {return c>='A' && c<='Z' ? c+'a'-'A' : c;}

static bool startsWord(const char *text,const char *word,size_t size) {
    for (const char *p=text;*p;++p) {
        if (p!=text && p[-1]!=' ' && p[-1]!='-') continue;
        size_t i=0;
        while (i<size && lower(p[i])==lower(word[i])) ++i;
        if (i==size) return true;
    }
    return false;
}

int searchPlaces(const char *query,const Locality **found,int capacity) {
    int count=0;
    for (int pass=0;pass<2;++pass) for (const PlaceEntry &item:entries) {
        bool named=true,matches=true;
        for (const char *p=query+strspn(query," -,");*p;) {
            size_t size=strcspn(p," -,");
            bool inName=startsWord(item.place.name,p,size);
            named=named && inName;
            matches=matches && (inName || startsWord(item.place.other,p,size));
            p+=size;
            p+=strspn(p," -,");
        }
        if (matches && named==!pass && count<capacity) found[count++]=&item.place;
    }
    return count;
}

static double roadMetres(const Plot &p,int side) {
    return p.sides[side]==Road ? p.surroundings[side].roadWidth*metresPerFoot+.005 : 0;
}

bool houseFormAllowed(const Plot &p,HouseForm form) {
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

PlaceRules placeRules(const Plan &plan) {
    const Plot &p=plan.plot;
    PlaceRules rules={};
    const PlaceEntry *item=entry(p.place);
    if (!item || item->authority==OwnRules) return rules;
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
        int joined=p.sides[left]==Road || (p.sides[right]!=Road && setback(p,right)<setback(p,left)-epsilon) ? right : left;
        gaps[joined]=0;
    }
    double width=p.mainRoad%2 ? depth(p) : p.width;
    if (old && width*metresPerFoot<=7) gaps[left]=gaps[right]=0;
    BuildingUse use=buildingUse(plan);
    double height=use.height*metresPerFoot;
    bool tall=road>=30 ? height>15 : road>=18 ? height>10 : height>3*storeyHeight*metresPerFoot+.01;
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
        *gaps[side]=follows ? requiredSetback(p,side) : fmax(*gaps[side],rules.gap[side]);
    }
    p.coverLimit=0;
    p.ratioLimit=rules.ratio;
    p.heightLimit=rules.height;
    return p!=before;
}

void choosePlace(Plan &plan,int code) {
    Plot &p=plan.plot;
    bool cleared=rulebook(p.place) && code && !rulebook(code);
    p.place=code;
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

static RuleCheck parkingCheck(const Plan &plan,double factor) {
    RuleCheck check={"Parking","","8.2",RuleMet};
    const Plot &p=plan.plot;
    double land=p.area*metresPerFoot*metresPerFoot,home=0;
    double exempt=p.form==RowHouse ? 100 : p.form==SemiDetached ? 0 : 300;
    if (land<=exempt+.005) {
        snprintf(check.text,sizeof(check.text),"Not required on this plot");
        return check;
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (enclosed(room)) home+=area(clearInside(plan,room))*metresPerFoot*metresPerFoot;
    }
    double cars=(home>=150 ? 2 : home>=80 ? 1 : home>30 ? .5 : 0)*factor;
    int needed=(int)ceil(cars-.5-epsilon),found=carSpaces(plan);
    if (found<needed) check.status=RuleBroken;
    if (needed<=0) snprintf(check.text,sizeof(check.text),"No car space required");
    else snprintf(check.text,sizeof(check.text),"%d car space%s needed, %d drawn",needed,needed==1 ? "" : "s",found);
    return check;
}

int ruleChecks(const Plan &plan,RuleCheck *checks) {
    const Plot &p=plan.plot;
    const PlaceEntry *item=entry(p.place);
    if (!item || item->authority==OwnRules || !plan.spaces.count) return 0;
    int count=0;
    RuleCheck balcony={"Balconies","1 to 2 m deep, clear of the edge","9.14",RuleMet};
    RuleCheck bath={"Bathrooms","Large enough","9.4",RuleMet};
    RuleCheck stair={"Stairs","Wide and deep enough","9.28, 9.29",RuleMet};
    bool balconies=false,baths=false,stairs=false;
    double clear=mm(p.form==OldTown ? 1000 : 2000);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        const Rect &r=room.bounds;
        if (room.kind==Balcony && room.floor>0) {
            balconies=true;
            double edges[]={r.y,p.width-right(r),depth(p)-bottom(r),r.x};
            double size=fmin(r.w,r.h);
            bool close=false;
            for (int side=0;side<4;++side)
                close=close || edges[side]+epsilon<fmin(clear,p.surroundings[side].plotMinimum);
            if (balcony.status==RuleBroken || !(close || size<mm(1000)-epsilon || size>mm(2000)+epsilon)) continue;
            balcony.status=RuleBroken;
            if (close) snprintf(balcony.text,sizeof(balcony.text),"Leave %g m clear to the plot edge",clear*metresPerFoot);
            else snprintf(balcony.text,sizeof(balcony.text),"Must be 1 to 2 m deep");
        } else if (room.kind==Bath) {
            baths=true;
            Rect inside=clearInside(plan,room);
            double w=fmin(inside.w,inside.h)*metresPerFoot+.001,size=area(inside)*metresPerFoot*metresPerFoot+.001;
            bool toilet=room.decor.layout==ToiletOnly;
            if (toilet ? w>=.9 : w>=1 && size>=1.5) continue;
            bath.status=RuleBroken;
            snprintf(bath.text,sizeof(bath.text),"%s",toilet ? "A toilet needs 0.9 × 0.9 m" : "One needs 1.5 m² and 1 m width");
        } else if (room.kind==Stairs) {
            stairs=true;
            StairRun run=stairRun(plan,room);
            const char *issue=run.flight<mm(750)-epsilon ? "Make them at least 0.75 m wide" :
                              run.tread<mm(250)-epsilon ? "Steps need 25 cm depth" :
                              run.rise>mm(190)+epsilon ? "Steps can be up to 19 cm high" : nullptr;
            if (!issue) continue;
            stair.status=RuleBroken;
            snprintf(stair.text,sizeof(stair.text),"%s",issue);
        }
    }
    if (balconies) checks[count++]=balcony;
    if (baths) checks[count++]=bath;
    if (stairs) checks[count++]=stair;
    checks[count++]=parkingCheck(plan,item->parkingFactor);
    return count;
}

bool ruleBroken(const Plan &plan) {
    RuleCheck checks[ruleCheckLimit];
    int count=ruleChecks(plan,checks);
    for (int i=0;i<count;++i) if (checks[i].status==RuleBroken) return true;
    return false;
}
