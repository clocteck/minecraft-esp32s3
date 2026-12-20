#include "../src/noise.h"

/* Aperiodic foley. Each control point specifies milliseconds since the
   impact, then three independent gains for rumble, grit and hiss. */
typedef struct { uint16_t ms,body; uint8_t grit,hiss; } Point;
static const Point step[]={
    {0,0,0,0},{3,210,40,9},{18,85,21,3},{33,28,6,0},
    {41,63,24,7},{68,32,8,2},{117,0,0,0}
};
static const Point splash[]={
    {0,0,0,0},{5,190,51,12},{24,114,27,4},{59,86,53,16},
    {118,63,25,5},{149,43,30,8},{219,17,7,1},{263,32,14,3},{349,0,0,0}
};
static const Point stone[]={
    {0,52,66,23},{2,250,111,25},{11,187,34,3},{19,50,12,1},
    {22,92,76,25},{35,47,23,3},{42,18,5,0},{44,74,50,16},
    {66,25,7,1},{80,9,4,0},{83,24,32,12},{96,7,5,1},
    {116,0,1,0},{118,18,19,6},{142,0,0,0},{168,9,10,1},{190,0,0,0}
};
static const Point wood[]={
    {0,0,32,8},{2,246,96,11},{9,270,61,2},{25,91,22,0},
    {37,51,9,1},{39,108,55,11},{54,44,22,3},{57,41,35,8},
    {78,26,9,0},{108,14,5,0},{156,0,0,0}
};
static const Point place[]={
    {0,42,16,5},{3,240,57,8},{13,157,14,1},{32,60,5,0},
    {35,74,18,3},{58,31,6,0},{91,0,0,0}
};
static const Point jump[]={
    {0,0,0,0},{7,193,38,5},{28,71,13,3},{78,48,22,7},
    {127,27,11,3},{202,0,0,0}
};
static const Point hit[]={
    {0,0,0,0},{18,35,23,5},{26,114,47,12},{29,333,82,14},
    {47,142,27,2},{86,51,13,1},{138,0,0,0}
};
static const Point bow[]={
    {0,0,0,0},{7,49,14,5},{12,128,87,28},{19,67,22,7},
    {38,31,12,9},{68,20,32,12},{110,14,13,6},{185,0,0,0}
};
static const Point roar[]={
    {0,0,0,0},{44,106,14,0},{92,200,39,3},{128,117,29,1},
    {166,390,93,10},{227,343,74,4},{254,221,51,4},{283,359,96,9},
    {399,305,64,4},{476,240,48,3},{514,167,29,2},{577,238,50,5},
    {685,180,33,3},{817,114,15,1},{962,36,4,0},{1082,0,0,0}
};
static const Point breath[]={
    {0,0,0,0},{23,71,13,6},{48,143,32,14},{56,309,80,25},
    {97,199,67,20},{176,171,52,11},{208,195,59,15},{328,144,53,9},
    {423,78,42,7},{498,59,29,6},{621,38,13,2},{797,0,0,0}
};
static const Point menu[]={
    {0,9,15,2},{1,67,38,7},{7,24,9,2},{20,0,0,0}
};
static const Point craft[]={
    {0,8,8,1},{4,89,46,5},{19,36,20,4},{51,9,5,1},
    {72,28,26,7},{91,20,12,2},{96,192,77,17},{112,71,27,5},
    {144,37,10,3},{201,0,0,0}
};
static const Point hurt[]={
    {0,0,0,0},{4,245,75,15},{24,185,41,4},{49,49,13,1},
    {69,151,27,2},{115,87,19,0},{219,0,0,0}
};
/* A pressure wave, a scatter of fragments, then dispersing air. */
static const Point burst[]={
    {0,0,0,0},{72,64,9,1},{99,89,28,5},{102,387,90,22},
    {141,244,53,12},{222,130,31,3},{228,155,65,19},{247,102,21,4},
    {267,156,41,10},{299,87,25,5},{361,62,18,8},{428,91,33,12},
    {584,73,22,7},{823,38,9,2},{1091,0,0,0}
};
static const Point wind[]={
    {0,0,0,0},{198,14,3,0},{467,42,9,1},{701,32,7,1},
    {889,21,4,0},{1174,38,8,1},{1391,24,5,1},{1800,0,0,0}
};
static const Point surf[]={
    {0,0,0,0},{257,31,4,0},{451,57,12,1},{514,72,19,4},
    {667,68,16,3},{832,55,14,2},{1108,29,8,1},{1329,21,7,2},
    {1577,14,4,1},{1950,0,0,0}
};

typedef struct {
    const Point *points;
    uint8_t size,slow,fast,rough,priority;
} Effect;
#define FX(e,s,f,r,p) {e,sizeof(e)/sizeof(e[0]),s,f,r,p}
static const Effect effects[FX_COUNT]={
    FX(step,4,2,64,1),    FX(splash,4,2,95,2), FX(stone,4,1,100,2),
    FX(wood,3,2,61,2),    FX(place,4,2,25,2),  FX(jump,4,2,30,1),
    FX(hit,4,2,67,2),     FX(bow,4,1,32,2),    FX(roar,5,3,132,3),
    FX(breath,4,2,83,3),  FX(menu,3,1,16,1),   FX(craft,4,1,77,2),
    FX(hurt,4,2,57,3),    FX(burst,5,2,72,3),  FX(wind,5,3,16,0),
    FX(surf,5,2,41,0)
};

typedef struct {
    const Effect *fx;
    unsigned rng;
    int age,point,low,body,fast,dc;
    int a,b,c,remaining;
} Voice;
static Voice voice[4];
static unsigned seed;

static inline unsigned rand_step(unsigned x){
    x^=x<<13; x^=x>>17; return x^(x<<5);
}
void noise_reset(void){
    int i;
    for(i=0;i<4;i++)voice[i].fx=0;
    seed=0xe1c57091u;
}
void noise_play(int kind){
    if((unsigned)kind>=FX_COUNT)return;
    const Effect *fx=&effects[kind];
    int i,slot=3;
    if(kind>=FX_WIND){
        if(voice[slot].fx==fx)return;
    }else{
        /* Keep the fourth voice for ambience. Prefer stealing a nearly
           finished effect of equal or lower priority. */
        int best=100000;
        for(i=0;i<3;i++){
            const Effect *old=voice[i].fx;
            if(!old){slot=i;break;}
            if(old->priority>fx->priority)continue;
            int score=old->priority*2048+old->points[old->size-1].ms-voice[i].age;
            if(score<best){best=score;slot=i;}
        }
        if(slot==3)return;
    }
    Voice *v=&voice[slot];
    v->fx=fx;
    seed=rand_step(seed?seed:0xe1c57091u);
    v->rng=seed;
    v->age=v->point=v->low=v->body=v->fast=v->dc=v->remaining=0;
}

static int envelope(Voice *v){
    const Effect *fx=v->fx;
    const Point *a=fx->points+v->point;
    if(v->age>=a[1].ms){
        if(++v->point==fx->size-1){v->fx=0;return 0;}
        a++;
    }
    int t=((v->age-a[0].ms)<<8)/(a[1].ms-a[0].ms);
    int grain=256+(((int)(v->rng>>24)-128)*fx->rough>>7);
    v->a=((a[0].body*(256-t)+a[1].body*t)*grain)>>16;
    v->b=((a[0].grit*(256-t)+a[1].grit*t)*grain)>>16;
    v->c=((a[0].hiss*(256-t)+a[1].hiss*t)*grain)>>16;
    v->age++;
    v->remaining=16;
    return 1;
}

void noise_fill(int16_t *out,int count){
    while(count>0){
        int sum[16],i,j;
        int n=count<16?count:16;
        for(j=0;j<n;j++)sum[j]=0;
        for(i=0;i<4;i++){
            Voice *v=&voice[i];
            if(!v->fx)continue;
            int slow=v->fx->slow,fast=v->fx->fast;
            j=0;
            while(j<n){
                if(!v->remaining&&!envelope(v))break;
                int end=n-j<v->remaining?n:j+v->remaining;
                v->remaining-=end-j;
                for(;j<end;j++){
                    v->rng=rand_step(v->rng);
                    int white=(int)(v->rng>>16)-32768;
                    v->fast+=(white-v->fast)>>fast;
                    v->low+=(white-v->low)>>slow;
                    v->body+=(v->low-v->body)>>slow;
                    v->dc+=(v->body-v->dc)>>7;
                    sum[j]+=(v->body-v->dc)*v->a+
                            (v->fast-v->low)*v->b+(white-v->fast)*v->c;
                }
            }
        }
        for(j=0;j<n;j++){
            int s=sum[j]>>8;
            out[j]=(int16_t)(s>32767?32767:s< -32768?-32768:s);
        }
        out+=n; count-=n;
    }
}
