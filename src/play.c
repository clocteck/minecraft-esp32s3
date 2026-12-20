#include "minecraft.h"
#ifdef MINECRAFT_HOST
/* The desktop test driver is single-threaded, including save transport. */
#define __atomic_load_n(p,m) (*(p))
#define __atomic_store_n(p,v,m) (*(p)=(v))
#endif
Game g;
/* Each page owns a chain of final sparse edits. Slot zero is the sentinel. */
static uint16_t heads[(SIDE/16)*(SIDE/16)],links[EDIT_MAX];
static unsigned edits[EDIT_MAX];
static int edit_count;
static float next_save, tour_time, next_ambient;
static unsigned consumed;
static int resume_mode,return_to,was_playing;
static float clamp(float x,float a,float b){return x<a?a:x>b?b:x;}
static void copy(void *dst,const void *src,unsigned bytes){
    for(unsigned i=0;i<bytes;i++)((uint8_t *)dst)[i]=((const uint8_t*)src)[i];
}
static void zero(void *p,unsigned bytes){
    for(unsigned i=0;i<bytes;i++)((uint8_t*)p)[i]=0;
}
static int page_index(unsigned x,unsigned z){return (z>>4)*(SIDE/16)+(x>>4);}
static void index_edit(int i){
    unsigned e=edits[i];
    int k=page_index(e&2047,(e>>11)&2047);
    links[i]=heads[k];heads[k]=(uint16_t)(i+1);
}
void reapply_edits(int page){
    for(int i=heads[page];i;i=links[i-1]){
        unsigned e=edits[i-1];
        put_raw(e&2047,(e>>22)&63,(e>>11)&2047,e>>28);
    }
}
int solid(int id){return id!=AIR && id!=WATER;}
void note(const char *s){
    int i=0;while(i<25 && s[i]){g.msg[i]=s[i];i++;}
    g.msg[i]=0;g.toast=1.7f;
}
static int edit(int x,int y,int z,int id){
    if((unsigned)x>=SIDE||(unsigned)z>=SIDE||y<1||y>=HEIGHT)return 0;
    unsigned location=(unsigned)x|((unsigned)z<<11)|((unsigned)y<<22);
    int at=heads[page_index(x,z)];
    while(at && (edits[at-1]&0x0fffffffu)!=location)at=links[at-1];
    unsigned e=location|((unsigned)id<<28);
    if(at)edits[at-1]=e;
    else{
        if(edit_count==EDIT_MAX){note("EDIT LIMIT 4096");return 0;}
        edits[edit_count]=e;index_edit(edit_count++);
    }
    put_raw(x,y,z,id); invalidate(x,z);g.dirty=1;
    return 1;
}
static int overlaps(float x,float y,float z,int bx,int by,int bz){
    return x+.30f>bx && x-.30f<bx+1 && y+1.80f>by && y<by+1 && z+.30f>bz && z-.30f<bz+1;
}
static int collides(float x,float y,float z){
    if(x<.31f||x>SIDE-.31f||z<.31f||z>SIDE-.31f||y<1||y>HEIGHT+10)return 1;
    for(int bx=(int)(x-.299f);bx<=(int)(x+.299f);bx++)
    for(int bz=(int)(z-.299f);bz<=(int)(z+.299f);bz++)
    for(int by=(int)(y+.001f);by<=(int)(y+1.799f);by++)
        if(solid(block(bx,by,bz)))return 1;
    return 0;
}
static void respawn(void){
    g.x=128.5f;g.z=128.5f;g.y=20;
    while(g.y<HEIGHT && collides(g.x,g.y,g.z))g.y++;
    g.yaw=0;g.pitch=.085f;g.hp=100;g.air=12;g.immune=3;g.vy=0;g.hit=0;
    g.battle=g.grounded=g.wet=g.under=g.auto_walk=0;g.screen=PLAY;
}
void hurt(int damage){
    if(g.creative||g.immune>0||g.screen!=PLAY)return;
    g.hp-=g.armor?(damage*3+4)/5:damage;
    g.hit=.32f;g.immune=.65f;g.dirty=1;fx(FX_HURT);
    if(g.hp<=0){g.hp=0;g.screen=LOST;g.battle=0;}
}
/* Intersect each successive voxel boundary, including downward and axial rays. */
static float trace_voxels(float reach,int select){
    float c=rcos(g.pitch);
    float d[3]={rsin(g.yaw)*c,-rsin(g.pitch),rcos(g.yaw)*c};
    float p[3]={g.x,g.y+1.62f,g.z},delta[3],t[3];int v[3],step[3];
    if(select)g.highlight=0;
    for(int k=0;k<3;k++){
        v[k]=(int)p[k];step[k]=d[k]>0?1:-1;
        float a=d[k]>0?d[k]:-d[k];delta[k]=a<.00001f?1e6f:1.f/a;
        t[k]=(step[k]>0?v[k]+1-p[k]:p[k]-v[k])*delta[k];
    }
    for(int j=0;j<84;j++){
        int k=t[0]<t[1]?0:1;if(t[2]<t[k])k=2;
        float depth=t[k];if(depth>reach)break;
        if(select){g.px=v[0];g.py=v[1];g.pz=v[2];}
        v[k]+=step[k];t[k]+=delta[k];
        int m=block(v[0],v[1],v[2]);if(!solid(m))continue;
        if(select){g.tx=v[0];g.ty=v[1];g.tz=v[2];g.highlight=m;}
        return depth;
    }
    return reach;
}
void aim(void){
    trace_voxels(g.creative?8.f:5.4f,1);
}
static void dig(void){
    if(fauna_attack(4.1f,g.weapon==1?24:g.pick?17:8)){g.cooldown=.32f;g.swing=1;fx(FX_HIT);return;}
    int m=g.highlight;if(!m)return;
    if(g.ty==0){note("WORLD FLOOR");return;}
    if((m==ORE||m==BASALT||m==CRYSTAL)&&!g.pick&&!g.creative){note("CRAFT A PICK");return;}
    if(drops_count()>=DROP_MAX && g.bag[m]>=999 && !g.creative){note("BAG FULL");return;}
    if(!edit(g.tx,g.ty,g.tz,AIR))return;
    g.swing=1;
    if(!drops_spawn(g.tx,g.ty,g.tz,m) && g.bag[m]<999)g.bag[m]++;
    fx(m==WOOD||m==PLANK||m==LEAF?FX_WOOD:FX_STONE);
    if(m==LEAF && (g.tx+g.ty+g.tz)%3==0 && g.food<99)g.food++;
    g.cooldown=g.creative?.12f:g.pick?.23f:.41f;
}
static void place(void){
    int m=g.selected;
    if(!g.highlight)return;
    if(!g.creative&&!g.bag[m]){note("EMPTY SLOT");return;}
    if(overlaps(g.x,g.y,g.z,g.px,g.py,g.pz))return;
    if(edit(g.px,g.py,g.pz,m)){
        fx(FX_PLACE);
        if(!g.creative)g.bag[m]--;
        g.cooldown=.18f;
    }
}
static void craft(int n){
    int *b=g.bag;
    if(n==0 && b[WOOD] && b[PLANK]<=995){b[WOOD]--;b[PLANK]+=4;g.selected=PLANK;}
    else if(n==1 && b[PLANK]>=2 && b[STONE]>=3 && !g.pick){b[PLANK]-=2;b[STONE]-=3;g.pick=1;}
    else if(n==2 && b[PLANK]>=3 && b[CRYSTAL]>=2 && !g.bow){b[PLANK]-=3;b[CRYSTAL]-=2;g.bow=1;g.weapon=2;}
    else if(n==3 && b[ORE]>=5 && b[LEAF]>=2 && !g.armor){b[ORE]-=5;b[LEAF]-=2;g.armor=1;}
    else if(n==4 && b[STONE]>=2 && b[BRICK]<=995){b[STONE]-=2;b[BRICK]+=4;g.selected=BRICK;}
    else if(n==5 && b[LEAF]>=3 && g.food<99){b[LEAF]-=3;g.food++;}
    else if(n==6 && b[ORE]>=2 && b[PLANK] && !g.sword){b[ORE]-=2;b[PLANK]--;g.sword=1;g.weapon=1;}
    else if(n==7 && b[CRYSTAL]>=3 && b[ORE]>=2 && !g.staff){b[CRYSTAL]-=3;b[ORE]-=2;g.staff=1;g.weapon=3;}
    else {note("CHECK MATERIALS");return;}
    note("CRAFTED");g.dirty=1;fx(FX_CRAFT);
}
static void move(float dx,float dz,float dt,unsigned buttons){
    g.wet=block((int)g.x,(int)(g.y+.5f),(int)g.z)==WATER;
    g.under=block((int)g.x,(int)(g.y+1.62f),(int)g.z)==WATER;
    g.air=g.under?clamp(g.air-dt,0,12):clamp(g.air+dt*5,0,12);
    if(g.air==0)hurt(6);
    if(block((int)g.x,(int)(g.y-.1f),(int)g.z)==EMBER)hurt(10);
    if(g.fly)g.vy=(buttons&A?5.f:0)-(buttons&LT?5.f:0);
    else if(g.wet)g.vy=buttons&A?clamp(g.vy,5.4f,6.45f):-1.45f;
    else if(g.grounded && (buttons&A))g.vy=6.6f;
    else g.vy=clamp(g.vy-16.f*dt,-21,8);
    float speed=dt*(g.fly?7.f:g.wet?2.6f:4.3f);
    float s=rsin(g.yaw),c=rcos(g.yaw);
    float dd=dx*dx+dz*dz;if(dd>1.01f)speed*=.71f;
    float mx=(s*dz+c*dx)*speed,mz=(c*dz-s*dx)*speed;
    int bump=0;
    if(!collides(g.x+mx,g.y,g.z))g.x+=mx;else if(mx!=0)bump=1;
    if(!collides(g.x,g.y,g.z+mz))g.z+=mz;else if(mz!=0)bump=1;
    if(bump && (g.grounded||(g.wet&&(buttons&A)))&&!g.fly && !collides(g.x,g.y+1.05f,g.z))g.vy=6.45f;
    float ny=g.y+g.vy*dt;g.grounded=0;
    if(collides(g.x,ny,g.z)){
        if(g.vy<0){g.y=(int)(g.y+.001f);g.grounded=1;
            if(g.vy< -13.f&&!g.wet)hurt((int)((-g.vy-12)*4));}
        g.vy=0;
    }else g.y=ny;
    if(dd>.1f)g.walk+=dt*10;
}
/* Store only the deterministic seed, player state and last edit at each location. */
typedef struct {
    unsigned magic,checksum,count,seed;
    int map,creative,bag[16],food,hp,boss,kills,pick,bow,armor,selected;
    float x,y,z,yaw,pitch,day;
    unsigned sword,staff,weapon,dropped;
    unsigned changes[EDIT_MAX+DROP_MAX];
} Save;
static Save image;
static unsigned saved_bytes,ready;
static unsigned check(const void *src,unsigned bytes){
    const uint8_t *p=src;unsigned hash=2166136261u;
    for(unsigned i=8;i<bytes;i++)hash=(hash^p[i])*16777619u;
    return hash;
}
#define BASE (sizeof(Save)-sizeof(image.changes))
int recover(const void *src,unsigned bytes){
    if(bytes<BASE||bytes>sizeof(Save))return 0;
    copy(&image,src,bytes);
    if(image.magic!=0x53545232u||image.count>EDIT_MAX||image.dropped>DROP_MAX||image.weapon>3||bytes!=BASE+4*(image.count+image.dropped)||
        image.checksum!=check(&image,bytes)|| (unsigned)image.map>=3 || image.selected<1 ||
        image.selected>15 || image.x<.31f||image.x>SIDE-.31f||image.z<.31f||image.z>SIDE-.31f||
        image.y<1||image.y>HEIGHT+10){saved_bytes=0;return 0;}
    for(unsigned i=0;i<image.count+image.dropped;i++){
        unsigned v=image.changes[i];
        if(((v>>22)&63)>=HEIGHT || (i<image.count && !((v>>22)&63))){saved_bytes=0;return 0;}
    }
    saved_bytes=bytes;return 1;
}
int dirty_save(void){return __atomic_load_n(&ready,__ATOMIC_ACQUIRE);}
void acknowledge_save(void){__atomic_store_n(&ready,0,__ATOMIC_RELEASE);}
const void *save_bytes(unsigned *bytes){*bytes=dirty_save()?saved_bytes:0;return &image;}
void snapshot(void){
    if(!was_playing||dirty_save()||g.hp<=0)return;
    image.magic=0x53545232u;image.count=edit_count;image.seed=g.seed;image.map=g.map;image.creative=g.creative;
    copy(image.bag,g.bag,sizeof g.bag);
    image.food=g.food;image.hp=g.hp;image.boss=g.boss;image.kills=g.kills;image.pick=g.pick;
    image.bow=g.bow;image.armor=g.armor;image.selected=g.selected;
    image.x=g.x;image.y=g.y;image.z=g.z;image.yaw=g.yaw;image.pitch=g.pitch;image.day=g.day;
    copy(image.changes,edits,4*edit_count);
    image.sword=g.sword;image.staff=g.staff;image.weapon=g.weapon;
    image.dropped=drops_pack(image.changes+edit_count);
    saved_bytes=BASE+(edit_count+image.dropped)*4;image.checksum=check(&image,saved_bytes);
    g.restore=1;g.dirty=0;next_save=g.time+12;
    __atomic_store_n(&ready,1,__ATOMIC_RELEASE);
}
static void begin_world(int map,int creative,unsigned seed){
    int restore=saved_bytes!=0,rate=g.rate,lang=g.english;
    zero(&g,sizeof g);g.map=map;g.seed=seed;g.creative=creative;g.restore=restore;
    g.rate=rate;g.english=lang;g.day=.19f;g.selected=PLANK;g.boss=180;g.food=3;g.far=FAR_RADIUS;
    g.bag[PLANK]=8;g.bag[DIRT]=12;
    if(creative){g.sword=g.staff=g.bow=g.pick=g.armor=1;g.weapon=2;for(int k=1;k<=15;k++)g.bag[k]=999;}
    g.screen=LOADING;loading();
    zero(heads,sizeof heads);edit_count=0;
    drops_reset();combat_reset();generate(map,seed);
    next_save=6;next_ambient=1;was_playing=1;
}
void suppress_saves(void){was_playing=0;}
void tour_dig(void){aim();dig();}
void start_map(int map,int creative,unsigned seed){
    begin_world(map,creative,seed);
    respawn();scene_reset();fauna_reset();
}
void tour_world(int map,unsigned seed){
    begin_world(map,1,seed);
    respawn();suppress_saves();
}
static void resume(void){
    if(!saved_bytes)return;
    begin_world(image.map,image.creative,image.seed);
    edit_count=(int)image.count;copy(edits,image.changes,edit_count*4);
    for(int i=0;i<edit_count;i++)index_edit(i);
    drops_unpack(image.changes+edit_count,image.dropped);
    g.weapon=image.weapon;g.sword=image.sword;g.staff=image.staff;
    g.air=12;g.screen=PLAY;
    copy(g.bag,image.bag,sizeof g.bag);
    g.food=image.food;g.hp=image.hp;g.boss=image.boss;g.kills=image.kills;g.pick=image.pick;
    g.bow=image.bow;g.armor=image.armor;g.selected=image.selected;g.fly=g.creative;
    g.x=image.x;g.y=image.y;g.z=image.z;g.yaw=image.yaw;g.pitch=image.pitch;g.day=image.day;
    if(collides(g.x,g.y,g.z))respawn();
    scene_reset();fauna_reset();
}
static void title(void){
    was_playing=0;resume_mode=0;g.screen=TITLE;g.cursor=g.restore?0:1;g.battle=0;tour_time=0;
}
void startup(void){
    start_map(0,0,74191u);title();
}
static void camera_tour(float t){
    float a=t*.175f;
    g.x=128+11*rsin(a);g.z=119+19*(1-rcos(a));g.y=26+3*rsin(a*.7f);
    g.yaw=-.44f*rsin(a);g.pitch=.135f+.08f*rsin(a*.7f);
    g.under=g.wet=g.highlight=0;
}
static void menu(Input in,float dt){
    unsigned p=in.pressed;int c=g.cursor;
    int step=(p&(DOWN|RB)?1:0)-(p&(UP|LB)?1:0);
    if(g.screen==TITLE||g.screen==TOUR){
        if(g.screen==TOUR){
            if(p&(UP|DOWN|LEFT|RIGHT|A|B|X|Y|START|KEY)){title();camera_tour(0);combat_reset();drops_reset();g.screen=TITLE;}
            else tour_step(dt);
            return;
        }
        tour_time+=dt;camera_tour(tour_time);
        if(g.toast<=0)resume_mode=0;
        int first=g.restore?0:1;
        if(step)c=c+step<first?6:c+step>6?first:c+step;
        if(p&(LEFT|RIGHT))g.slot=(g.slot+(p&RIGHT?1:2))%3;
        g.cursor=c;
        if(p&(A|START)){
            if(c==0)resume();
            else if(c==1||c==2){
                if(g.restore && !resume_mode){resume_mode=1;note("A AGAIN TO REPLACE SAVE");return;}
                resume_mode=0;start_map(g.slot,c==2,74191u+7919u*g.slot);
            }else if(c==3)g.slot=(g.slot+1)%3;
            else if(c==4){g.screen=GUIDE;return_to=TITLE;}
            else if(c==5)tour_begin(0);
            else g.english^=1;
        }else if(p)resume_mode=0;
    }else if(g.screen==INVENTORY){
        g.cursor=(c+step+8)%8;
        if(p&(LEFT|RIGHT))g.selected=1+(g.selected-1+(p&LEFT?14:1))%15;
        if(p&A)craft(g.cursor);
        if(p&(Y|B|START))g.screen=PLAY;
    }else if(g.screen==PAUSE){
        g.cursor=(c+step+5)%5;
        if(p&(START|B))g.screen=PLAY;
        else if(p&A){
            if(g.cursor==0)g.screen=PLAY;
            else if(g.cursor==1){g.screen=GUIDE;return_to=PAUSE;}
            else if(g.cursor==2){g.auto_walk^=1;g.screen=PLAY;}
            else if(g.cursor==3){snapshot();title();}
            else g.english^=1;
        }
    }else if(g.screen==GUIDE){if(p&(A|B|START))g.screen=return_to;}
    else if(g.screen==LOST && (p&(START|A))){respawn();fauna_reset();}
    else if(g.screen==VICTORY && (p&(START|A)))g.screen=PLAY;
}
void update(Input in,float dt){
    dt=clamp(dt,0,.15f);g.toast-=dt;
    if(g.screen==TITLE)g.time+=dt;
    if(g.screen==VICTORY)combat_tick(dt);
    consumed&=in.held;
    if(g.screen!=PLAY){
        if(in.pressed)fx(FX_MENU);
        menu(in,dt);
        if(g.screen==PLAY)consumed=in.held&(A|B|X|RT|LT);
        return;
    }
    in.held&=~consumed;
    unsigned b=in.held|in.pressed,p=in.pressed;
    if(p&START){g.cursor=0;g.screen=PAUSE;snapshot();return;}
    if(p&Y){g.cursor=0;g.screen=INVENTORY;return;}
    if(p&SWITCH_WEAPON){
        int current=g.weapon;
        do{g.weapon=(g.weapon+1)&3;}
        while((g.weapon==1&&!g.sword)||(g.weapon==2&&!g.bow)||(g.weapon==3&&!g.staff));
        note(current==g.weapon?"NO WEAPON":g.weapon==1?"IRON SWORD":g.weapon==2?"CRYSTAL BOW":g.weapon==3?"EMBER STAFF":"MINING");
        g.swing=0;g.dirty=1;
    }
    if(p&KEY)g.auto_walk^=1;
    if((p&FLY)&&g.creative)g.fly^=1;
    if(p&(RB|LB))g.selected=1+(g.selected-1+(p&RB?1:14))%15;
    if(p&LT && !g.fly && g.food && g.hp<100){g.food--;g.hp+=32;if(g.hp>100)g.hp=100;g.dirty=1;}
    g.time+=dt;g.day+=dt/360.f;if(g.day>=1)g.day-=1;
    g.cooldown-=dt;g.hit-=dt;g.immune-=dt;g.shot-=dt;
    g.yaw+=dt*(in.rx*.00225f+((b&RIGHT?1:0)-(b&LEFT?1:0))*1.75f);
    if(g.yaw>3.14159f)g.yaw-=6.283185f;
    if(g.yaw< -3.14159f)g.yaw+=6.283185f;
    g.pitch=clamp(g.pitch-in.ry*.0017f*dt,-1.4f,1.45f);
    float dz=clamp(in.ly*.001f+(b&UP?1:0)-(b&DOWN?1:0)+g.auto_walk,-1,1);
    int steps=1+(int)(dt/.023f),wet=g.wet,foot=(int)(g.walk*.32f);
    if((p&A)&&g.grounded)fx(FX_JUMP);
    for(int i=0;i<steps;i++)move(in.lx*.001f,dz,dt/steps,b);
    if(wet!=g.wet)fx(FX_SPLASH);
    else if((int)(g.walk*.32f)!=foot && g.grounded&&!g.wet&&!g.fly)fx(FX_STEP);
    if(g.time>=next_ambient){
        next_ambient=g.time+3.3f;
        if(g.wet || (g.y<=18&&g.y>14))fx(FX_SURF);
        else if(g.y>18)fx(FX_WIND);
    }
    if(g.screen!=PLAY)return;
    aim();
    g.swing=clamp(g.swing-dt*2.86f,0,1);
    combat_tick(dt);drops_tick(dt);
    int prev=g.boss;
    if(g.cooldown<=0){
        if((b&RT) && (g.weapon==2||g.weapon==3)){
            int fire=g.weapon==3;
            fx(fire?FX_BREATH:FX_BOW);g.swing=1;
            float reach=fire?32.f:44.f;
            if(!fauna_attack(reach,fire?30:15)){
                float depth=trace_voxels(reach,0);
                V end=eye_space(0,0,depth-.025f);
                combat_fx(fire?7:6,end);
                if(depth<reach)combat_fx(fire?3:2,end);
            }
            g.cooldown=fire?.82f:.42f;
        }else if((b&RT)&&g.weapon==1){
            int hit=fauna_attack(4.5f,24);
            g.swing=1;fx(hit?FX_HIT:FX_BOW);g.cooldown=.33f;
        }
        else if(b&(X|RT))dig();
        else if(b&B)place();
    }
    fauna_tick(dt);
    if(prev>0&&g.boss<=0){g.screen=VICTORY;g.battle=0;fx(FX_WIN);if(was_playing)snapshot();}
    if(was_playing && g.time>=next_save)snapshot();
}
