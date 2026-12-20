#include "minecraft.h"

/* A fixed population is recycled as the player travels. Feet anchor all
   creatures except the dragon, whose origin is the centre of its chest. */
enum { HERD = 12, CRAB = 1, MOTH, MOSS, GOAT, FISH };
typedef struct {
    float x, y, z, yaw, turn, wait, flash;
    int kind, hp;
} Beast;
typedef struct { V p, v; float life; } Spark;
static Beast herd[HERD], crown;
static Spark shots[3];
static V storm;
static int storm_stage;
static float thunder;
#define STORM_RADIUS 3.65f
static const float mid[] = {0,.42f,.47f,.65f,.67f,.35f};
static unsigned dice;
static float cycle, charge, spawn_clock;
static int next_slot, fired, struck;

static float random01(void) {
    dice = dice * 1664525u + 1013904223u;
    return (dice >> 16) * (1.f / 65536.f);
}
static float ab(float x) { return x < 0 ? -x : x; }
static float sq(float x) { return x*x; }
static float length2(float x, float z) {
    x = ab(x); z = ab(z);
    return x > z ? x + .4f*z : z + .4f*x;
}
static float heading(float x, float z) {
    float a = ab(x), b = ab(z), ratio = (a < b ? a : b) / ((a < b ? b : a) + .0001f);
    float angle = ratio * (1.0584f - .273f*ratio);
    if (a > b) angle = 1.5707963f - angle;
    if (z < 0) angle = 3.1415927f - angle;
    return x < 0 ? -angle : angle;
}
static float approach(float x, float goal, float step) {
    return goal > x+step ? x+step : goal < x-step ? x-step : goal;
}
static int safe(int x, int z) {
    return x >= 1 && z >= 1 && x < SIDE-1 && z < SIDE-1;
}

/* Visit every voxel crossed, including skinny wall corners. */
static int clear_line(V a, V b) {
    int x=(int)a.x, y=(int)a.y, z=(int)a.z;
    float u=b.x-a.x, v=b.y-a.y, w=b.z-a.z;
    int sx=u>=0?1:-1, sy=v>=0?1:-1, sz=w>=0?1:-1;
    float dx=u==0?1e6f:1.f/ab(u), dy=v==0?1e6f:1.f/ab(v), dz=w==0?1e6f:1.f/ab(w);
    float tx=u==0?1e6f:ab(x+(sx>0)-a.x)*dx;
    float ty=v==0?1e6f:ab(y+(sy>0)-a.y)*dy;
    float tz=w==0?1e6f:ab(z+(sz>0)-a.z)*dz;
    for (;;) {
        if (y<0 || x<0 || z<0 || x>=SIDE || z>=SIDE) return 0;
        if (y<HEIGHT && solid(block(x,y,z))) return 0;
        if (x==(int)b.x && y==(int)b.y && z==(int)b.z) return 1;
        if (tx<=ty && tx<=tz) { if(tx>1.f) return 1; x+=sx; tx+=dx; }
        else if (ty<=tz) { if(ty>1.f) return 1; y+=sy; ty+=dy; }
        else { if(tz>1.f) return 1; z+=sz; tz+=dz; }
    }
}
static int clear_body(int x,int y,int z) {
    return y>0 && y<HEIGHT-1 && block(x,y,z)==AIR && block(x,y+1,z)==AIR;
}
static void spawn(int i, int first) {
    static const unsigned char kinds[HERD] = {GOAT,CRAB,MOTH,FISH,MOSS,GOAT,FISH,CRAB,MOTH,FISH,MOSS,GOAT};
    static const unsigned char hp[] = {0,15,10,23,12,5};
    Beast *m = &herd[i];
    int kind = kinds[i];
    for (int j=0; j<(first?14:5); ++j) {
        float a = first && j<6 ? g.yaw + (i&1 ? .44f : -.44f) + (random01()-.5f)*.32f : random01()*6.283185f;
        float d = first && i==0 ? 8.f : 11.f+random01()*15.f;
        int x=(int)(g.x+rsin(a)*d), z=(int)(g.z+rcos(a)*d), y;
        if (!safe(x,z) || sq(x-128.f)+sq(z-188.f)<80) continue;
        if(first && i==0){x=122;z=131;}
        if (kind==FISH) {
            y=SEA;
            if (block(x,y,z)!=WATER) --y;
            if (block(x,y,z)!=WATER) continue;
        } else {
            y=surface(x,z)+1;
            if (y>g.y+5 && kind<=MOSS) {
                /* Also populate chambers below the surface. */
                y=(int)g.y+3;
                if(y>HEIGHT-2)y=HEIGHT-2;
                while (y>1 && y>=g.y-4 && !(clear_body(x,y,z) && solid(block(x,y-1,z)))) --y;
                if (y<g.y-4 || y<2) continue;
            }
            if (!clear_body(x,y,z) || !solid(block(x,y-1,z))) continue;
            if (kind==MOTH && clear_body(x,y+2,z)) y+=2;
        }
        m->kind=kind; m->hp=hp[kind]; m->turn=0;
        m->x=x+.5f; m->z=z+.5f; m->y=y+(kind==FISH?.12f:0.f);
        m->yaw=a+3.14159f; m->wait=1.5f; m->flash=0;
        return;
    }
}

static int step_to(Beast *m,float x,float z,float dt) {
    int ix=(int)x, iz=(int)z, y=(int)(m->y+.01f);
    if (!safe(ix,iz) || y<1 || y>=HEIGHT-1) return 0;
    if (m->kind==FISH) {
        if (block(ix,y,iz)!=WATER) return 0;
    } else if (m->kind==MOTH) {
        float goal=g.y+1.1f+.6f*rsin(g.time*2.6f+m->x);
        float h=approach(m->y,goal,dt*1.6f);
        if (!clear_body(ix,(int)h,iz)) {
            h=m->y+dt*2;
            if (!clear_body(ix,(int)h,iz)) return 0;
        }
        m->y=h;
    } else {
        if (!clear_body(ix,y,iz)) {
            if (!solid(block(ix,y,iz)) || !clear_body(ix,y+1,iz)) return 0;
            ++y;
        } else if (!solid(block(ix,y-1,iz))) {
            if (y<2 || block(ix,y-1,iz)!=AIR || !solid(block(ix,y-2,iz))) return 0;
            --y;
        }
        m->y=(float)y;
    }
    m->x=x; m->z=z;
    return 1;
}
static void wander(Beast *m, float dt) {
    float dx=g.x-m->x, dz=g.z-m->z, d2=dx*dx+dz*dz;
    int kind=m->kind;
    if (d2>37.f*37.f || ab(m->y-g.y)>22 ||
        (kind==FISH && block((int)m->x,(int)m->y,(int)m->z)!=WATER)) {
        m->hp=0; m->wait=0; return;
    }
    int night=g.day>.52f && g.day<.98f;
    int chase=kind<=MOSS && !g.creative && !g.battle && ab(g.y-m->y)<5 &&
              (d2<(night?120.f:42.f) || m->flash>0);
    float speed=kind==FISH?.85f:.56f;
    m->turn-=dt;
    if (chase) {
        if (d2<2.35f && ab(m->y+mid[kind]-g.y-.8f)<1.25f) {
            if (m->wait<=0 && clear_line(pt(m->x,m->y+mid[kind],m->z),pt(g.x,g.y+.85f,g.z))) {
                hurt(kind==MOSS?8:kind==CRAB?5:3);
                m->wait=1.85f;
            }
            return;
        }
        speed=kind==MOTH?2.8f:kind==MOSS?2.25f:1.75f;
        if (m->turn<=0) { m->yaw=heading(dx,dz); m->turn=.25f; }
    } else if (kind>=GOAT && (m->flash>0 || d2<4)) {
        speed=2.7f; m->yaw=heading(-dx,-dz);
    } else if (m->turn<=0) {
        m->turn=1.1f+2*random01();
        m->yaw=random01()*6.283185f;
    }
    if (!step_to(m,m->x+speed*dt*rsin(m->yaw),m->z+speed*dt*rcos(m->yaw),dt)) {
        m->yaw+=(random01()>.5f?1.45f:-1.45f);
        m->turn=chase?.45f:1.2f;
    }
}

static V muzzle(float reach, float rise) {
    return pt(crown.x+reach*rsin(crown.yaw),crown.y+rise,crown.z+reach*rcos(crown.yaw));
}
static void launch(void) {
    V origin=muzzle(5.15f,1.45f);
    float x=g.x-origin.x, y=g.y+.86f-origin.y, z=g.z-origin.z;
    float k=9.2f/(length2(length2(x,z),y)+.01f);
    if (!clear_line(pt(crown.x,crown.y,crown.z),origin)) {
        combat_fx(4,origin);
        return;
    }
    /* Fan out perpendicular to the locked aim. The middle bolt is aimed
       at the player's current chest. The launch direction never homes. */
    for (int i=0;i<3;++i) {
        float spread=(i-1)*.23f;
        shots[i].life=4;
        shots[i].p=origin;
        shots[i].v=pt((x+spread*z)*k,y*k,(z-spread*x)*k);
    }
}
static void bolt_step(Spark *s,float dt) {
    V a=s->p, b=pt(a.x+s->v.x*dt,a.y+s->v.y*dt,a.z+s->v.z*dt);
    if (!clear_line(a,b)) { combat_fx(4,a); s->life=0; return; }
    s->p=b;
    s->life-=dt;
    if (sq(b.x-g.x)+sq(b.z-g.z)<.67f && b.y>g.y-.24f && b.y<g.y+2.f) {
        s->life=0;
        combat_fx(4,a);
        if (!g.creative) hurt(12);
    }
}
static void idle_dragon(void) {
    float p=g.time*.30f;
    crown.x=128+12*rsin(p);
    crown.y=27.5f+1.9f*rsin(p*2);
    crown.z=159+15*rcos(p);
    crown.yaw=heading(12*rcos(p),-15*rsin(p));
}
static void tour_dragon(void) {
    /* The title camera moves in height and pitch. Frame the whole sail
       right of the menu even at full extension of the near wing. */
    float phase=g.time*.49f;
    V centre=eye_space(7.8f+.24f*rsin(phase),.74f+.4f*rsin(phase*1.4f),
                       26.4f+.6f*rcos(phase));
    crown.x=centre.x; crown.y=centre.y; crown.z=centre.z;
    crown.yaw=g.yaw-2.1f+.16f*rsin(phase*.73f);
}
static void cease(void) {
    g.battle=0;
    charge=cycle=0;
    storm_stage=0;thunder=0;g.warning=0;fired=struck=0;
    for(int i=0;i<3;++i) shots[i].life=0;
}
static void dragon_tick(float dt) {
    float range=sq(g.x-128.f)+sq(g.z-188.f);
    /* A tour cut or teleport can leave an old projectile in a different
       set of pages. Stop its collision checks before accessing terrain. */
    if (range>140.f*140.f || (g.screen==TOUR && g.chapter<5)) {
        if (g.battle || cycle>0) cease();
        if (range<=140.f*140.f) idle_dragon();
        return;
    }
    if (!g.battle && range<18.f*18.f && g.y>16) {
        if (sq(crown.x-128.f)+sq(crown.z-188.f)>64.f*64.f) idle_dragon();
        g.battle=1;
        fx(FX_ROAR);
        note("STORM CROWN AWAKENS");
    }
    if (g.battle && (range>28.f*28.f || g.y<13)) cease();
    if (!g.battle) { idle_dragon(); return; }
    cycle+=dt*(g.boss<60?1.18f:1.f);
    if (cycle>=9.5f) { cycle-=9.5f;fired=struck=storm_stage=0; }
    /* Telegraph a fixed patch of ground for 1.6 s, then hit once.
       An airborne player can dodge over the ring, or walk out of it. */
    thunder-=dt;
    if(!storm_stage && cycle>=.45f){
        float x=g.x+1.25f*rsin(g.yaw),z=g.z+1.25f*rcos(g.yaw);
        int y=(int)g.y;
        while(y>0&&!solid(block((int)x,y,(int)z)))y--;
        storm=pt(x,y+1.045f,z);storm_stage=1;
        fx(FX_CRAFT);
    }
    if(storm_stage==1){
        g.warning=(2.08f-cycle)/1.63f;
        if(cycle>=2.08f){
            storm_stage=2;thunder=.42f;g.warning=0;
            combat_fx(4,storm);fx(FX_BREATH);
            if(sq(storm.x-g.x)+sq(storm.z-g.z)<sq(STORM_RADIUS) &&
               ab(g.y-storm.y)<3.2f && clear_line(pt(storm.x,storm.y+.45f,storm.z),pt(g.x,g.y+.72f,g.z)))hurt(19);
        }
    }
    float p=g.time*.42f;
    float tx=128+13*rsin(p), tz=188+13*rcos(p), ty=28+1.7f*rsin(2*p);
    float dx=g.x-crown.x, dz=g.z-crown.z;
    float distance=length2(dx,dz);
    float speed=11.f;
    crown.yaw=heading(dx,dz);
    charge=0;
    if (cycle>=2 && cycle<3.6f) {
        charge=(cycle-2.f)/1.6f;
        speed=2;
    }
    if (cycle>=3.25f && !fired) { launch();fx(FX_BREATH); fired=1; }
    if(fired)charge=0;
    /* Leave a long ground-level opening after the dive. The head stays
       close enough to hit even when the player has no ranged weapon. */
    if (cycle>=4.35f && cycle<8.25f) {
        float k=8.4f/(distance+.001f);
        tx=g.x-dx*k; tz=g.z-dz*k; ty=g.y+1.05f;
        speed=cycle<6.5f?15.f:3.6f;
    }
    crown.x=approach(crown.x,tx,dt*speed);
    crown.y=approach(crown.y,ty,dt*speed);
    crown.z=approach(crown.z,tz,dt*speed);
    if (cycle>5 && cycle<6.5f && !struck) {
        V head=muzzle(4.15f,1.35f);
        if (sq(g.x-head.x)+sq(g.z-head.z)<22.f && ab(head.y-g.y-1)<1.9f &&
            clear_line(head,pt(g.x,g.y+1,g.z))) {
            if (!g.creative) hurt(7);
            struck=1;
        }
    }
    for (int i=0;i<3;++i) if (shots[i].life>0) bolt_step(&shots[i],dt);
}

void fauna_reset(void) {
    dice=73771u; next_slot=0; spawn_clock=0;
    cease(); idle_dragon(); crown.flash=0;
    for (int i=0;i<HERD;++i) {
        herd[i].hp=0; herd[i].wait=0;
        spawn(i,1);
    }
}
void fauna_tick(float dt) {
    spawn_clock-=dt;
    if (spawn_clock<=0) {
        Beast *m=&herd[next_slot];
        if (m->hp<=0 && m->wait<=0) spawn(next_slot,0);
        next_slot=(next_slot+1)%HERD;
        spawn_clock=.20f;
    }
    for (int i=0;i<HERD;++i) {
        Beast *m=&herd[i];
        if (m->wait>0) m->wait-=dt;
        if (m->flash>0) m->flash-=dt;
        if (m->hp>0) wander(m,dt);
    }
    if (crown.flash>0) crown.flash-=dt;
    if (g.boss>0 && g.hp>0) dragon_tick(dt);
}

static void reward(int kind) {
    ++g.kills;
    if (kind>=GOAT) {
        g.food+=kind==GOAT?3:2;
        if (g.food>99) g.food=99;
        note("FOOD GATHERED");
    } else {
        int id=kind==CRAB?ORE:kind==MOSS?WOOD:CRYSTAL;
        g.bag[id]+=kind?2:12;
        if (g.bag[id]>999) g.bag[id]=999;
        note(kind==CRAB?"ORE +2":kind==MOSS?"WOOD +2":kind==MOTH?"CRYSTAL +2":"CROWN DOWN  CRYSTAL+12");
    }
}
int fauna_attack(float reach,int damage) {
    V eye=pt(g.x,g.y+1.62f,g.z);
    V contact=eye;
    float cp=rcos(g.pitch);
    V ray=pt(rsin(g.yaw)*cp,-rsin(g.pitch),rcos(g.yaw)*cp);
    Beast *hit=0;
    float best=reach;
    for (int i=0;i<HERD+3;++i) {
        Beast *m;
        V aim;
        float radius;
        if (i>=HERD) {
            if (!g.battle || g.boss<=0 ||
                sq(g.x-crown.x)+sq(g.z-crown.z)>sq(reach+6.f)) break;
            m=&crown;
            aim=i==HERD?muzzle(4.15f,1.35f):i==HERD+1?muzzle(2.f,.55f):pt(m->x,m->y,m->z);
            radius=i==HERD?1.42f:1.68f;
        } else {
            m=&herd[i];
            if (m->hp<=0) continue;
            aim=pt(m->x,m->y+mid[m->kind],m->z);
            radius=m->kind==FISH?.52f:.78f;
        }
        float x=aim.x-eye.x,y=aim.y-eye.y,z=aim.z-eye.z;
        float depth=x*ray.x+y*ray.y+z*ray.z;
        if (depth<=0 || depth-radius>=best) continue;
        float offset=x*x+y*y+z*z-depth*depth;
        if (offset>sq(radius+.055f*depth) || !clear_line(eye,aim)) continue;
        hit=m; best=depth-radius;
        float stop=best>.25f?best:.25f;
        contact=pt(eye.x+ray.x*stop,eye.y+ray.y*stop,eye.z+ray.z*stop);
    }
    if (!hit || damage<=0) return 0;
    if (reach>10 && (g.weapon==2 || g.weapon==3)) {
        combat_fx(g.weapon==3?7:6,contact);
        combat_fx(g.weapon,contact);
    } else combat_fx(g.weapon==1?1:0,contact);
    hit->flash=.24f;
    if (hit==&crown) {
        g.dirty=1;
        g.boss-=damage;
        if (g.boss<=0) {
            g.boss=0; cease(); reward(0);
            combat_fx(5,contact);
        }
    } else {
        hit->hp-=damage;
        if (hit->hp<=0) { hit->wait=14; g.dirty=1; reward(hit->kind); }
    }
    return 1;
}

static void spark(V p,float size,unsigned color) {
    V top=pt(p.x,p.y+size,p.z),bot=pt(p.x,p.y-size,p.z);
    V a=pt(p.x+size,p.y,p.z),b=pt(p.x,p.y,p.z+size);
    V c=pt(p.x-size,p.y,p.z),d=pt(p.x,p.y,p.z-size);
    poly(top,a,b,color); poly(top,b,c,0xddfbff); poly(top,c,d,color); poly(top,d,a,0xddfbff);
    poly(bot,b,a,0x6544ff); poly(bot,c,b,color); poly(bot,d,c,0x812fff); poly(bot,a,d,color);
}
static void arc(V a,V b,float w,unsigned col){
    float dx=rcos(g.yaw)*w,dz=-rsin(g.yaw)*w;
    panel(pt(a.x-dx,a.y,a.z-dz),pt(a.x+dx,a.y,a.z+dz),
          pt(b.x+dx,b.y,b.z+dz),pt(b.x-dx,b.y,b.z-dz),col);
}
static void electric(V p,float size){
    float t=g.time*9;
    spark(p,size,0x5196ff);
    for(int j=0;j<2;j++){
        V a=p;
        for(int i=0;i<=10;i++){
            float angle=t*(j?-.8f:1)+.62831853f*i;
            float r=size*(1.23f+.18f*rsin(i*14.f+t));
            V b=pt(p.x+r*rcos(angle),p.y+r*rsin(angle)*(j?.52f:1.f),
                   p.z+r*rsin(angle)*(j?1.f:-.5f));
            if(i)arc(a,b,.052f,i%3?0x89efff:0xa15dff);
            a=b;
        }
    }
}
static void draw_storm(void){
    if(storm_stage!=1 && thunder<=0)return;
    float t=g.time*13;
    for(int j=0;j<2;j++){
        float r=j?STORM_RADIUS:STORM_RADIUS*(.15f+.83f*g.warning);
        float w=j?.14f:.09f;
        for(int i=0;i<28;i++){
            float a=.224399475f*i;
            float b=a+.224399475f*(j?1:.79f);
            float x=rcos(a),z=rsin(a),u=rcos(b),v=rsin(b);
            unsigned col=thunder>0?0xe7fdff:(i+(int)t)%4<2?0x8a48ff:0x4fe8ff;
            panel(pt(storm.x+x*r,storm.y,storm.z+z*r),pt(storm.x+x*(r+w),storm.y,storm.z+z*(r+w)),
                  pt(storm.x+u*(r+w),storm.y,storm.z+v*(r+w)),pt(storm.x+u*r,storm.y,storm.z+v*r),col);
        }
    }
    if(thunder<=0)return;
    for(int j=0;j<3;j++){
        float x=storm.x+(j-1)*2,z=storm.z+.6f*j;
        V a=pt(x,storm.y,z);
        for(int i=1;i<10;i++){
            V b=pt(x+rsin(i*42+t)*.64f,storm.y+i*1.7f,z+rcos(t+i*4)*.55f);
            arc(a,b,.17f,0x6541ff); a.z-=.012f;b.z-=.012f;
            arc(a,b,.064f,0xc7fcff);a=b;
        }
    }
}
/* Conservative sphere test ahead of model construction. SoftGPU uses
   focal length 125 at 192x144, with the same FOV at higher resolutions. */
static int on_screen(V axis,float cp,float x,float y,float z,float radius) {
    float d=x*axis.x+z*axis.z,h=g.y+1.62f-y;
    float fwd=d*cp+h*axis.y;
    return fwd+radius>.12f &&
           ab(x*axis.z-z*axis.x)<.77f*fwd+1.28f*radius &&
           ab(h*cp-d*axis.y)<.58f*fwd+1.18f*radius;
}
void fauna_draw(void) {
    V axis=pt(rsin(g.yaw),rsin(g.pitch),rcos(g.yaw));
    float cp=rcos(g.pitch);
    int title=g.screen==TITLE;
    if (title) { cease(); tour_dragon(); crown.flash=0; }
    float x=crown.x-g.x,z=crown.z-g.z;
    if ((title || g.boss>0) && x*x+z*z<115.f*115.f && on_screen(axis,cp,x,crown.y,z,9)) {
        creature(0,crown.x,crown.y,crown.z,crown.yaw,g.time,charge,x*x+z*z>36.f*36.f);
        if (charge>0) electric(muzzle(5.15f,1.1f+.35f*charge),.19f+.69f*charge);
        if (crown.flash>0) spark(muzzle(4.25f,2.55f),.44f,0xff3830);
    }
    if(g.battle)draw_storm();
    for(int i=0;i<3;++i) if(shots[i].life>0){
        V p=shots[i].p,d=shots[i].v;
        electric(p,.40f);
        arc(pt(p.x-.17f*d.x,p.y-.17f*d.y,p.z-.17f*d.z),p,.092f,0x9886ff);
    }
    for(int i=0;i<HERD;++i) {
        Beast *m=&herd[i];
        if (m->hp<=0) continue;
        x=m->x-g.x; z=m->z-g.z;
        if (x*x+z*z>36.f*36.f || !on_screen(axis,cp,x,m->y+mid[m->kind],z,1.65f)) continue;
        float swing=m->kind<=MOSS && m->wait>1.5f?(m->wait-1.5f)*2.8f:0;
        creature(m->kind,m->x,m->y,m->z,m->yaw,g.time+i*1.31f,swing,x*x+z*z>14.f*14.f);
        if (m->flash>0) spark(pt(m->x,m->y+2*mid[m->kind]+.27f,m->z),.18f,0xff3016);
    }
}

/* The automatic camera follows the same target the collision test uses.
   Unwrap the heading before clamping angular speed across the +/- pi seam. */
void follow_crown(float dt){
    float dx=crown.x-g.x,dz=crown.z-g.z;
    float yaw=heading(dx,dz);
    float pitch=heading(g.y+1.62f-crown.y-.55f,length2(dx,dz));
    while(yaw-g.yaw>3.1415926f)yaw-=6.2831853f;
    while(yaw-g.yaw< -3.1415926f)yaw+=6.2831853f;
    g.yaw=approach(g.yaw,yaw,dt*1.35f);
    g.pitch=approach(g.pitch,pitch,dt*.84f);
}
