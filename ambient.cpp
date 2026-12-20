#include "rendering.h"

static constexpr int margin=5;

void prepareAmbient(AmbientField &field,double width,double depth) {
    field.scale=fmin(5.5,224/fmax(width,depth));
    if (field.scale<1.5f) {
        field.scale=0;
        return;
    }
    field.width=(int)ceil(width*field.scale)+2*margin;
    field.height=(int)ceil(depth*field.scale)+2*margin;
    field.layers=(int)ceil(storeyHeight*field.scale)+2*margin;
    int count=field.width*field.height*field.layers;
    field.density.resize(2*count);
    memset(field.density.data+count,0,count);
}

struct Range {
    int start,end;
    float a,b;
};

static Range cells(double x,double width,float scale,int count) {
    float a=margin+x*scale,b=a+width*scale;
    if (a>b) {float t=a;a=b;b=t;}
    return {(int)fmax(0,floorf(a)),(int)fmin(count,ceilf(b)),a,b};
}

static float overlap(Range interval,int cell) {
    float a=interval.a>cell ? interval.a : cell;
    float b=interval.b<cell+1 ? interval.b : cell+1;
    return b-a;
}

void fillBlock(AmbientField &field,double x,double y,double z,double w,double d,double h) {
    Range columns=cells(x,w,field.scale,field.width);
    Range rows=cells(y,d,field.scale,field.height);
    Range layers=cells(z,h,field.scale,field.layers);
    for (int k=layers.start;k<layers.end;++k) {
        float density=255*overlap(layers,k);
        for (int j=rows.start;j<rows.end;++j) {
            float strength=density*overlap(rows,j);
            unsigned char *row=field.density.data+field.density.count/2+(k*field.height+j)*field.width;
            for (int i=columns.start;i<columns.end;++i) {
                unsigned value=(unsigned)(strength*overlap(columns,i)+.5f);
                if (value>row[i]) row[i]=value;
            }
        }
    }
}

static void spread(unsigned char *__restrict out,const unsigned char *__restrict in,int count,int step) {
    memset(out,0,2*step);
    memset(out+count-2*step,0,2*step);
    for (int i=2*step;i<count-2*step;++i) {
        int sum=in[i-2*step]+in[i+2*step]+4*(in[i-step]+in[i+step])+6*in[i];
        out[i]=(sum+8)>>4;
    }
}

static void overhead(unsigned char *__restrict local,unsigned char *__restrict cover,
                     const unsigned char *__restrict upper,int width,int count,int falloff) {
    for (int i=width;i<count-width;++i) {
        unsigned sum=4*upper[i]+upper[i-1]+upper[i+1]+upper[i-width]+upper[i+width];
        unsigned shade=(sum*falloff+1024)>>11;
        cover[i]=shade>cover[i] ? shade : cover[i];
        unsigned combined=(local[i]*7+shade*5+4)>>3;
        unsigned char value=combined>255 ? 255 : combined;
        local[i]=value>local[i] ? value : local[i];
    }
}

void diffuseAmbient(AmbientField &field) {
    int count=field.density.count/2;
    unsigned char *density=field.density.data;
    unsigned char *work=density+count;
    spread(density,work,count,1);
    spread(work,density,count,field.width);
    int plane=field.width*field.height;
    spread(density,work,count,plane);
    int falloff=(int)roundf(256*expf(-.36f/field.scale));
    for (int i=count-2*plane;i>=0;i-=plane)
        overhead(density+i,work+i,work+i+plane,field.width,plane,falloff);
}

float ambientShade(const AmbientField &field,Position p,Position n) {
    float u=p.x*field.scale+margin-.5f+n.x*1.86f;
    float v=p.y*field.scale+margin-.5f+n.y*1.86f;
    float h=p.z*field.scale+margin-.5f+n.z*1.86f;
    if (u<0 || v<0 || h<0 || u>=field.width-1 || v>=field.height-1 || h>=field.layers-1) return 0;
    int x=(int)u,y=(int)v,z=(int)h;
    u-=x;v-=y;h-=z;
    const unsigned char *a=field.density.data+(z*field.height+y)*field.width+x;
    auto sample=[&](const unsigned char *row) {
        const unsigned char *next=row+field.width;
        float low=row[0]+u*(row[1]-row[0]);
        float high=next[0]+u*(next[1]-next[0]);
        return low+v*(high-low);
    };
    float low=sample(a);
    float value=low+h*(sample(a+field.width*field.height)-low);
    return value>13 ? (value-13)*.00195f : 0;
}
