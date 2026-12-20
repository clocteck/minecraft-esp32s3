#include "minecraft.h"

/* The coast of the original island ends at 255. All lattice coordinates
   and feature anchors below are absolute, independent of the cache. */
static unsigned key;
static int region;
static uint8_t ease[128];
static inline int mag(int x){return x<0?-x:x;}
static inline int hi(int x,int y){return x>y?x:y;}
static inline int lo(int x,int y){return x<y?x:y;}
static inline unsigned hash(int x,int z,unsigned salt){
    unsigned h=(unsigned)x*0x632be5abu ^ (unsigned)z*0x85157af5u ^ key ^ salt;
    h^=h>>16; h*=0x7feb352du;
    h^=h>>15; h*=0x846ca68bu;
    return h^(h>>16);
}
void frontier_init(int preset,unsigned seed){
    region=(unsigned)preset<3?preset:0;
    key=seed^((unsigned)region*0x9e3779b9u);
    for(int n=0;n<128;n++)ease[n]=(uint8_t)((n*n*(384-2*n))>>13);
}
static inline int field(int x,int z,int shift,unsigned s){
    int i=x>>shift,j=z>>shift;
    int u=ease[(x<<(7-shift))&127],v=ease[(z<<(7-shift))&127];
    int a=hash(i,j,s)>>24,b=hash(i+1,j,s)>>24;
    int c=hash(i,j+1,s)>>24,d=hash(i+1,j+1,s)>>24;
    int p=256*a+(b-a)*u,q=256*c+(d-c)*u;
    return ((256*p+(q-p)*v)>>16)-128;
}
typedef struct { int y,cap,water,climate; } Land;
static Land terrain(int x,int z){
    int coast=hi(x,z)-255;
    if(coast<=6)return (Land){6,SAND,WATER,0};
    int a=field(x,z,7,112),b=field(x,z,6,273);
    int c=field(x,z,5,391),d=field(x,z,4,73);
    int air=field(x,z,7,587);
    int h;
    if(region==1){
        /* Broken island arcs, sandy shoals and palm cays. */
        h=12+((6*a+10*b+7*c+2*d+64)>>7);
        h+=hi(0,c+mag(b)-137)>>3;
        air+=19;
    }else if(region==2){
        /* Alpine plateaus carved by winding fjords. */
        h=22+((9*a+7*c+3*d+64)>>7);
        h+=hi(0,mag(b)-48)>>3;
        h-=hi(0,32-mag(b))>>1;
        air-=26;
    }else{
        /* Wooded headlands with broad lowland basins. */
        h=18+((11*a+6*b+3*c+2*d+64)>>7);
        h+=hi(0,c+mag(b)-119)>>3;
    }
    if(air>48&&h>SEA+1)h+=hi(0,d)>>5;
    h=lo(38,hi(4,h));
    if(coast<38)h=6+(((h-6)*(coast-6)+16)>>5);
    int ice=air< -77&&h>=SEA-4&&coast>=38;
    int snow=h>=30||(h>=23&&air<0)||(h>=SEA&&air< -59);
    int cap=snow?SNOW:h<=SEA+1||air>48?SAND:GRASS;
    return (Land){h,cap,ice?ICE:WATER,air};
}

/* Each 64-square district owns its entire gallery or monument, including
   foundations. The gallery entrance can face any of four directions. */
typedef struct { int x,z,y,swap,sign,kind; } Site;
enum { EMPTY,VAULT,GATE,STAIR };
static Site site_at(int x,int z,int radius){
    unsigned r=hash(x>>6,z>>6,901);
    Site s={0,0,0,0,1,EMPTY};
    if((r&7)==0)return s;
    int cave=(r&7)>2;
    int u=cave?10:23+((r>>5)&15),v=23+((r>>14)&15);
    s.swap=(r>>10)&1;
    if(r&8){u=63-u;s.sign=-1;}
    s.x=(x&~63)+(s.swap?v:u);
    s.z=(z&~63)+(s.swap?u:v);
    /* Reject a district's feature before evaluating its anchor. Include
       two extra blocks for crowns rooted inside its clearing. */
    int du=(s.swap?z-s.z:x-s.x)*s.sign;
    int dv=(s.swap?x-s.x:z-s.z);
    if(cave){
        if(du< -10-radius||du>49+radius||mag(dv)>10+radius)return s;
    }else if(mag(du)>9+radius||mag(dv)>9+radius)return s;
    Land a=terrain(s.x,s.z);
    s.y=a.y;
    if(a.y<SEA+3)return s;
    if(cave)s.kind=VAULT;
    else s.kind=(r&1)?GATE:STAIR;
    return s;
}
static inline void line(int x,int z,int start,int end,int id){
    for(int y=start;y<=end;y++)put_raw(x,y,z,id);
}
/* Return a packed top, or zero for a column outside the monument. */
static unsigned monument(int x,int z,const Site *s,int write){
    int a=mag(x-s->x),b=mag(z-s->z),r=hi(a,b);
    if(r>5)return 0;
    int y=s->y,top=y,mat=BRICK,rock=region==2?BASALT:BRICK;
    if(write){
        put_raw(x,0,z,BASALT);
        line(x,z,1,y-1,STONE);
        put_raw(x,y,z,BRICK);
    }
    if(s->kind==STAIR){
        top+=5-r;
        mat=r==5?BRICK:r<2?BASALT:rock;
        if(write)line(x,z,y+1,top,mat);
        if(!r){
            if(write)line(x,z,top+1,top+3,CRYSTAL);
            top+=3; mat=CRYSTAL;
        }
    }else if(a<=4&&b==3){
        if(a==3&&write){
            line(x,z,y+1,y+5,rock);
            put_raw(x,y+4,z,CRYSTAL);
        }
        top+=6;
        mat=region==2?ICE:BASALT;
        if(write)put_raw(x,top,z,mat);
        if(a==3){
            top++;mat=CRYSTAL;
            if(write)put_raw(x,top,z,mat);
        }
    }else if(a==0&&b==0){
        top++;mat=ORE;
        if(write)put_raw(x,top,z,mat);
    }
    return (unsigned)((mat<<8)|(top+1));
}

/* Tree cells are offset by half a cell from chunk boundaries. Crown
   columns are evaluated from the same root on both sides of a seam. */
static unsigned tree(int x,int z,int y,int write,const Site *s){
    int i=(x+4)>>3,j=(z+4)>>3;
    unsigned r=hash(i,j,2391);
    if((r&7)>=6)return 0;
    int cx=i*8-2+((r>>4)&3),cz=j*8-2+((r>>6)&3);
    int dx=mag(x-cx),dz=mag(z-cz),radius=hi(dx,dz);
    if(radius>2||dx+dz>3||cx<2||cz<2||cx>=SIDE-2||cz>=SIDE-2)return 0;
    if(s->kind>=GATE&&hi(mag(cx-s->x),mag(cz-s->z))<=7)return 0;
    if(s->kind==VAULT&&hi(mag(cx-s->x),mag(cz-s->z))<=8)return 0;
    Land a=terrain(cx,cz);
    if(a.y<=SEA||a.y>34)return 0;
    int fir=a.cap==SNOW||(a.climate< -18&&a.cap==GRASS);
    int palm=a.cap==SAND;
    if(palm&&(a.y>SEA+2||region==2||(r&7)>1))return 0;
    if(!palm&&(int)(r&7)>(a.climate>26||a.cap==SNOW?2:5))return 0;
    int trunk=a.y+3+((r>>8)&1),bottom=trunk,top=trunk+2;
    if(fir)top=trunk+4-radius*2;
    else if(palm){
        if(dx&&dz)return 0;
        bottom=top=trunk+3-(radius==2);
        if(radius==1)bottom--;
    }else if(radius==2)top--;
    if(top<=y)return 0;
    int mat=fir&&a.cap==SNOW?SNOW:LEAF;
    if(write){
        if(!radius)line(x,z,y+1,bottom,WOOD);
        line(x,z,hi(y+1,bottom+(!radius)),top,LEAF);
        if(mat==SNOW)put_raw(x,top,z,SNOW);
    }
    return (unsigned)((mat<<8)|(top+1));
}

static unsigned column(int x,int z,const Site *s,int write){
    if(s->kind>=GATE){
        unsigned m=monument(x,z,s,write);
        if(m)return m;
    }
    Land a=terrain(x,z);
    int y=a.y,cap=a.cap,floor=0,ceiling=0,portal=0,lit=0,paving=0;
    if(s->kind==VAULT){
        int u=(s->swap?z-s->z:x-s->x)*s->sign;
        int v=(s->swap?x-s->x:z-s->z);
        int end=s->y+3;
        int q=(u-end)*(u-end)+v*v;
        if((u>=0&&u<=end&&mag(v)<=2)||q<=64){
            floor=hi(5,s->y-u);
            if(u<=end && mag(v)<=1)paving=v?BRICK:PLANK;
            if(u<7){
                /* Six descending steps open to daylight. */
                y=floor; cap=paving?paving:STONE; portal=1;
            }else{
                ceiling=floor+(q<=64?5+((64-q)>>4):4);
                y=hi(y,ceiling+2);
                lit=mag(v)==2&&((u&7)==7);
            }
        }
    }
    if(write){
        int sub=cap==SAND?SAND:cap==SNOW?STONE:DIRT;
        int rock=region==2&&y>=22?BASALT:STONE;
        put_raw(x,0,z,BASALT);
        line(x,z,1,y-3,rock);
        line(x,z,y-2,y-1,sub);
        put_raw(x,y,z,cap);
        if(y<SEA&&!portal){
            line(x,z,y+1,SEA-1,WATER);
            put_raw(x,SEA,z,a.water);
        }
        unsigned r=hash(x>>1,z>>1,334);
        int vein=2+((r>>10)&15);
        if((r&7)<3&&vein<y-2)
            line(x,z,vein,vein+((r>>4)&1),vein<9&&(r&8)?CRYSTAL:ORE);
        if(ceiling){
            line(x,z,floor+1,ceiling,AIR);
            if(lit){
                line(x,z,floor+1,ceiling,WOOD);
                put_raw(x,floor+3,z,CRYSTAL);
            }
            if(paving)put_raw(x,floor,z,paving);
            else if((r&7)==1)put_raw(x,floor,z,(r&8)?ORE:CRYSTAL);
        }
    }
    if(portal)return (cap<<8)|(y+1);
    if(y<SEA)return (unsigned)((a.water<<8)|(SEA+1));
    unsigned top=tree(x,z,y,write,s);
    return top?top:(unsigned)((cap<<8)|(y+1));
}
void frontier_marks(void){
    int x=(int)g.x,z=(int)g.z;
    Site s=site_at(x,z,17);
    if(s.kind!=VAULT)return;
    int dx=s.swap?0:s.sign,dz=s.swap?s.sign:0;
    int u=(x-s.x)*dx+(z-s.z)*dz;
    for(int k=hi(0,u-17);k<=s.y+3 && k<=u+17;k++){
        int flags=(k<s.y-5?TRAIL_EDGE:0)|((k%5==2)?TRAIL_ARROW:0);
        if(k<s.y-5 && k%3==1)flags|=TRAIL_RISE;
        if(flags)trail_mark(s.x+k*dx,hi(5,s.y-k),s.z+k*dz,-dx,-dz,flags);
    }
}
void frontier_chunk(int x0,int z0){
    Site s=site_at(x0+8,z0+8,8);
    for(int z=z0;z<z0+16;z++)for(int x=x0;x<x0+16;x++)
        column(x,z,&s,1);
}
unsigned frontier_sample(int x,int z){
    Site s=site_at(x,z,0);
    return column(x,z,&s,0);
}
