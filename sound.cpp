#include "planner.h"

int soundSamples(Sound sound,float *samples,int capacity) {
    struct Note {double start,length,pitch,fall,volume;};
    static const Note notes[][3]={
        {},
        {{0,.03,1500,0,.045}},
        {{0,.09,250,95,.16},{0,.02,1900,0,.03}},
        {{0,.28,523.25,0,.07},{.09,.3,659.25,0,.07},{.18,.45,783.99,0,.07}},
        {{0,.13,150,60,.2},{.07,.16,118,40,.16}}
    };
    double end=0;
    for (const Note &note:notes[sound]) end=fmax(end,note.start+note.length);
    int count=(int)fmin(capacity,end*soundRate);
    for (int i=0;i<count;++i) {
        double value=0;
        for (const Note &note:notes[sound]) {
            double t=(double)i/soundRate-note.start;
            if (t<0 || t>=note.length) continue;
            double share=t/note.length;
            double phase=2*pi*(note.pitch*t-note.fall*t*share*.5);
            value+=note.volume*sin(phase)*fmin(1,t/.002)*(1-share)*exp(-3*share);
        }
        samples[i]=(float)value;
    }
    return count;
}
