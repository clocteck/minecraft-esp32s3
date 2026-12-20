#include "minecraft.h"

/* The opaque renderer shares the basalt slot with grass sides.
   Basalt itself reuses darkened stone. */
enum {SIDE_GRASS=BASALT};
#include "terrain.h"
unsigned tile_rgb(int id){
    if(id==BASALT)return 0x494959;
    for(unsigned i=0;i<sizeof terrain/sizeof terrain[0];i++)
        if((int)terrain[i].slot==id)return terrain[i].rgb;
    switch(id){
    case WATER:return 0x397cc6;
    case ORE:return 0xae8763;
    case CRYSTAL:return 0x887add;
    case EMBER:return 0xe66929;
    case ICE:return 0x8dd6e8;
    default:return 0;
    }
}
static unsigned grain(unsigned x,unsigned y,unsigned salt){
    unsigned h=(x*0x2e5be93u)^(y*0x119de1f3u)^(salt*0x9e3779b9u);
    h^=h>>16;
    h*=0x85ebca6bu;
    return h^(h>>13);
}
static int clamp8(int a){return a<0?0:a>255?255:a;}
static uint16_t tint(unsigned color,int light){
    unsigned r=clamp8((int)(color>>16)+light);
    unsigned g0=clamp8((int)((color>>8)&255)+light);
    unsigned b=clamp8((int)(color&255)+light);
    return (uint16_t)(((r&248)<<8)|((g0&252)<<3)|(b>>3));
}
/* Edge-crossing strokes wrap in both dimensions. */
static void dot(uint16_t *d,int x,int y,unsigned c){
    d[((y&31)<<5)+(x&31)]=tint(c,0);
}
static int wave(int n){
    static const signed char line[32]={
        0,0,1,1,1,2,2,2,2,2,2,2,1,1,1,0,
        0,0,-1,-1,-1,-2,-2,-2,-2,-2,-2,-2,-1,-1,-1,0
    };
    return line[n&31];
}
static void copper(uint16_t *d){
    static const unsigned char chips[][3]={
        {1,2,3},{10,8,2},{13,4,3},{19,10,4},{28,13,2},
        {4,20,3},{10,25,4},{16,22,2},{22,29,3},{28,25,2}
    };
    int i,j,k;
    for(i=0;i<10;i++){
        int x=chips[i][0],y=chips[i][1],r=chips[i][2];
        for(j=-r;j<=r;j++){
            int w=r-(j<0?-j:j)*2/3;
            for(k=-w;k<=w;k++){
                unsigned c= j==r||k==w?0x614132:
                    j==-r||k==-w?0xffda85:k+j<0?0xffaf4a:0xda7633;
                dot(d,x+k+j/2,y+j,c);
            }
        }
        dot(d,x-1,y-1,0xffefa1);
    }
}
static void ripples(uint16_t *d,int water){
    int i,j;
    for(i=0;i<11;i++){
        unsigned h=grain(5,i,water);
        int x=h&31,y=i*3;
        int n=4+((h>>8)&7);
        for(j=0;j<n;j++){
            int v=y+wave(j*2+i*7)/2;
            dot(d,x+j,v,water?0x65c8d9:0xf4dca5);
            if(j>1&&j<5)dot(d,x+j,v-1,water?0xa1e7e9:0xffedbe);
        }
        dot(d,x+n+2,y,water?0x78dbe1:0xeedaa9);
    }
}

void make_tiles(uint16_t (*atlas)[1024]){
    int id,x,y;
    for(unsigned k=0;k<sizeof terrain/sizeof terrain[0];k++){
        uint16_t *tile=atlas[terrain[k].slot-1];
        for(y=0;y<32;y++)for(x=0;x<32;x++){
            uint16_t pixel=terrain[k].pixels[(y>>1)*16+(x>>1)];
            /* Dark leaves close the cutouts against the interior canopy. */
            tile[y*32+x]=pixel?pixel:0x1a43;
        }
    }
    const int extra[]={WATER,ORE,CRYSTAL,EMBER,ICE};
    for(unsigned k=0;k<sizeof extra/sizeof extra[0];k++){
        id=extra[k];
        uint16_t *dst=atlas[id-1];
        unsigned base=tile_rgb(id);
        for(y=0;y<32;y++)for(x=0;x<32;x++){
            unsigned fine=grain(x,y,id);
            unsigned patch=grain(x>>2,y>>2,id);
            int light=(int)(fine&15)-7+(int)(patch&15)-8;
            unsigned c=base;
            switch(id){
            case ORE:{
                /* Interlocking slate patches with intermittent split lines. */
                int u=(x+wave(y))&31,v=(y+wave(x+5))&31;
                unsigned g0=grain(u/8,v/4,5);
                if(id==ORE)c=0x827877;
                light+=(int)(g0&15)-7;
                if((v&3)==3&&(g0&16))light-=14;
                if((u&7)==0&&(g0&32))light+=9;
                if((fine&31)==1)light+=19;
                break;
            }
            case WATER:
                light=light/3+wave(y*2+wave(x+7))*4+wave(y+x);
                break;
            case CRYSTAL:{
                int u=(x-y/2+16)&15,v=(x+y/2)&15;
                c=u<v?0x927de9:0x685bbb;
                if(u+v<14)c=u<v?0x96affc:0x74cef4;
                if(u==0||v==0)c=0xd9fdff;
                if(u+v>26)c=0x56478d;
                break;
            }
            case EMBER:{
                int u=(x+wave(y*2)+wave(x-y))&15;
                int v=(y+wave(x*2+5)+wave(x+y+2))&15;
                c=u<2||v<2?0xffdb64:u<4||v<4?0xff9638:
                  u>12||v>12?0xff6722:0xa8362a;
                break;
            }
            case ICE:{
                int u=(x+y+wave(x))&31;
                light=light/2+(u<15?5:-6);
                if(u==3||u==21)c=0xd3f6fb;
                if(u==5||u==6||u==24)c=0xafe9f5;
                break;
            }
            default: break;
            }
            dst[(y<<5)+x]=tint(c,light);
        }
        if(id==WATER)ripples(dst,1);
        if(id==ORE)copper(dst);
    }
}
