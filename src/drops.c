#include "minecraft.h"

/* The item stays in its source column until the pull finishes. A save
   during the animation therefore restores a real, uncollected item. */
enum { ITEM_LIMIT=32, BURSTS=3 };
typedef struct {
    float y, vy, age, pull;
    uint16_t x, z;
    uint8_t id;
} Item;
typedef struct { V p; float age; unsigned rgb; } Burst;
static Item items[ITEM_LIMIT];
static Burst sparks[BURSTS];
static int used, next_burst;

void drops_reset(void) {
    used=next_burst=0;
    for (int i=0;i<BURSTS;i++) sparks[i].age=1;
}
int drops_count(void) { return used; }

static int valid(int x,int y,int z,int id) {
    return (unsigned)x<SIDE && (unsigned)z<SIDE && (unsigned)y<HEIGHT &&
           id>AIR && id<=BASALT;
}
int drops_spawn(int x,int y,int z,int id) {
    if (!valid(x,y,z,id)) return 0;
    Burst *b=sparks+next_burst;
    next_burst=(next_burst+1)%BURSTS;
    b->p=pt(x+.5f,y+.5f,z+.5f);
    b->rgb=tile_rgb(id);
    b->age=0;
    if (used==ITEM_LIMIT) return 0;
    items[used++]=(Item){y+.5f,2.35f,0,0,x,z,id};
    g.dirty=1;
    return 1;
}
unsigned drops_pack(unsigned *dst) {
    for (int i=0;i<used;i++) {
        const Item *p=items+i;
        unsigned y=(unsigned)p->y;
        if (y>=HEIGHT) y=HEIGHT-1;
        dst[i]=p->x | ((unsigned)p->z<<11) | (y<<22) | ((unsigned)p->id<<28);
    }
    return (unsigned)used;
}
void drops_unpack(const unsigned *src,unsigned count) {
    drops_reset();
    if (!src) return;
    if (count>ITEM_LIMIT) count=ITEM_LIMIT;
    for (unsigned i=0;i<count;i++) {
        unsigned w=src[i];
        int x=w&2047, z=(w>>11)&2047, y=(w>>22)&63, id=w>>28;
        if (valid(x,y,z,id)) items[used++]=(Item){y+.5f,0,0,0,x,z,id};
    }
}

static int occupied(int x,int y,int z) {
    return y<0 || (y<HEIGHT && solid(block(x,y,z)));
}
static void fall(Item *p,float dt) {
    int x=p->x, z=p->z, cell=(int)p->y;
    /* A block can be placed back over a dropped item. Eject it above the
       obstruction rather than leaving it permanently inside the wall. */
    if (occupied(x,cell,z)) {
        do { ++cell; } while (occupied(x,cell,z));
        p->y=cell+.25f;
        p->vy=p->pull=0;
        g.dirty=1;
    }
    if (p->vy==0 && p->y==cell+.25f && occupied(x,cell-1,z)) return;
    p->vy-=16.f*dt;
    if (p->vy< -12.f) p->vy=-12.f;
    float y=p->y+p->vy*dt;
    if (p->vy>0) {
        if (y+.20f>=cell+1 && occupied(x,cell+1,z)) {
            y=cell+.79f;
            p->vy=0;
        }
    } else {
        /* Sweep the lower face even if the device missed a frame. */
        for (int j=cell-1; j+1.f>=y-.25f; --j) {
            if (!occupied(x,j,z)) continue;
            y=j+1.25f;
            p->vy=p->vy< -3.f ? -.32f*p->vy : 0;
            break;
        }
    }
    if ((int)y!=cell) g.dirty=1;
    p->y=y;
}

/* Only queried within 2.5 blocks. The samples are at most .25 blocks
   apart and each distinct traversed cell is queried only once. */
static int clear_pull(V a,V d) {
    int x=(int)a.x, y=(int)a.y, z=(int)a.z;
    for (int i=1;i<=10;i++) {
        float t=.1f*i;
        int u=(int)(a.x+t*d.x), v=(int)(a.y+t*d.y), w=(int)(a.z+t*d.z);
        if (u==x && v==y && w==z) continue;
        if (occupied(u,v,w)) return 0;
        x=u; y=v; z=w;
    }
    return 1;
}
void drops_tick(float dt) {
    int picked=0;
    for (int i=0;i<BURSTS;i++) if (sparks[i].age<.5f) sparks[i].age+=dt;
    for (int i=used-1;i>=0;i--) {
        Item *p=items+i;
        if(g.creative && g.bag[p->id]>=999 && p->age>=2.5f){
            items[i]=items[--used];
            continue;
        }
        if(p->age<3.f)p->age+=dt;
        float dx=g.x-(p->x+.5f), dz=g.z-(p->z+.5f), dy=g.y+1.05f-p->y;
        float horizontal=dx*dx+dz*dz;
        if (horizontal+dy*dy>1600.f) { p->pull=0; continue; }
        fall(p,dt);
        if (p->age<.35f)continue;
        dy=g.y+1.05f-p->y;
        if ((!g.creative && g.bag[p->id]>=999) || horizontal+dy*dy>6.25f ||
            !clear_pull(pt(p->x+.5f,p->y,p->z+.5f),pt(dx,dy,dz))) {
            p->pull=0;
            continue;
        }
        p->pull+=dt*4.8f;
        if (p->pull<1) continue;
        if(g.bag[p->id]<999)++g.bag[p->id];
        --used;
        if (i!=used) items[i]=items[used];
        g.dirty=picked=1;
    }
    if (picked) fx(FX_MENU);
}

typedef struct { float s,c,sp,cp; } Look;
static float mag(float a) { return a<0?-a:a; }
static int visible(const Look *l,V p,float r,float limit) {
    float x=p.x-g.x, z=p.z-g.z, y=g.y+1.62f-p.y;
    if (x*x+y*y+z*z>limit*limit) return 0;
    float d=x*l->s+z*l->c, f=d*l->cp+y*l->sp;
    return f+r>.12f && mag(x*l->c-z*l->s)<.77f*f+1.28f*r &&
           mag(y*l->cp-d*l->sp)<.58f*f+1.18f*r;
}
static void cube(V p,float r,float angle,int id) {
    float s=rsin(angle), c=rcos(angle);
    float u=c*r, v=s*r, h=p.y+r;
    V a=pt(p.x-u-v,h,p.z+v-u), b=pt(p.x+u-v,h,p.z-v-u);
    V d=pt(p.x-u+v,h,p.z+v+u), e=pt(p.x+u+v,h,p.z-v+u);
    V A0=a,B0=b,D0=d,E0=e;
    A0.y=B0.y=D0.y=E0.y=p.y-r;
    /* Transform the eye into the spinning cube's frame. Only one face
       on each axis can contribute: at most 96 quads for the entire pool. */
    float dx=g.x-p.x, dz=g.z-p.z;
    float x=dx*c-dz*s, z=dx*s+dz*c, y=g.y+1.62f-p.y;
    if (y>r) item_face(a,b,e,d,id,65);
    else if (y< -r) item_face(A0,B0,E0,D0,id,1);
    if (x>r) item_face(b,e,E0,B0,id,1);
    else if (x< -r) item_face(a,d,D0,A0,id,9);
    if (z>r) item_face(d,e,E0,D0,id,5);
    else if (z< -r) item_face(a,b,B0,A0,id,13);
}
static void fragments(const Burst *b,const Look *l) {
    static const signed char velocity[][3]={
        {-24,20,-8},{8,34,-17},{19,13,4},{-6,28,21},
        {14,37,11},{-12,16,-22},{-16,31,12},{21,23,-13}
    };
    float t=b->age;
    if (t>=.5f || !visible(l,b->p,2.f,12.f)) return;
    for (int i=0;i<8;i++) {
        float life=.35f+.045f*(i&3);
        if (t>=life) continue;
        float x=b->p.x+velocity[i][0]*t*.1f;
        float z=b->p.z+velocity[i][2]*t*.1f;
        float y=b->p.y+t*(velocity[i][1]*.1f-t*8.5f);
        float r=.18f*(life-t), s=rsin(t*11.f+i)*r, c=rcos(t*11.f+i)*r;
        V p=pt(x-l->c*c,y+s,z+l->s*c), q=pt(x+l->c*c,y-s,z-l->s*c);
        V u=pt(x+l->c*s,y+c,z-l->s*s), v=pt(x-l->c*s,y-c,z+l->s*s);
        panel(p,u,q,v,b->rgb);
    }
}
void drops_draw(void) {
    Look l={rsin(g.yaw),rcos(g.yaw),rsin(g.pitch),rcos(g.pitch)};
    for (int i=0;i<BURSTS;i++) fragments(sparks+i,&l);
    for (int i=0;i<used;i++) {
        const Item *a=items+i;
        float t=a->pull*a->pull;
        V p=pt(a->x+.5f,a->y,a->z+.5f);
        p.x+=(g.x-p.x)*t;
        p.y+=(g.y+1.05f-p.y)*t;
        p.z+=(g.z-p.z)*t;
        if (!visible(&l,p,.4f,36.f)) continue;
        float phase=(a->x*3+a->z*7+i)&15;
        p.y+=.056f*rsin(g.time*3.6f+phase);
        cube(p,.178f-.08f*t,g.time*1.93f+phase,a->id);
    }
}
