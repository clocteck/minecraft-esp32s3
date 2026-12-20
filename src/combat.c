#include "minecraft.h"

/* All effects are visual. The hit test and inventory stay in the game
   loop, independently of visibility and the lifetime of these particles. */
enum { STRIKE, CUT, SHARDS, FIRE, BREATH, FESTIVAL, ARROW, BOLT };
enum { GOLD=0xffbe42, SUN=0xffed99, BRONZE=0xb26227, BARK=0x834824,
       GRIP=0x522f26, SLATE=0x203344, IRON=0x5d8696, SILVER=0xb8e1eb,
       FROST=0xeaffff, BLUE=0x2869b4, JADE=0x1cbca6, MINT=0x76ffef,
       RUBY=0xe43c22, AMBER=0xff8921, ICEBLUE=0x5abfff,
       VIOLET=0x9959ff, VOLT=0xb4edff };
typedef struct {
    V from,to;
    float age,life;
    int kind;
} Flash;
static Flash impacts[4], shots[2];
static int cursor, budget;
static float hx,hy,cs,sn;
static V right_axis,up_axis,front,eye;

static float abs1(float f){return f<0?-f:f;}
static float unit(float f){return f<0?0:f>1?1:f;}
static float length2(float x,float y){
    x=abs1(x);y=abs1(y);
    return x>y?x+.4f*y:y+.4f*x;
}
static V between(V a,V b,float t){
    return pt(a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t);
}
static void triangle(V a,V b,V c,unsigned color){
    if(budget>0){poly(a,b,c,color);--budget;}
}
static void quad4(V a,V b,V c,V d,unsigned color){
    if(budget>=2){panel(a,b,c,d,color);budget-=2;}
}

/* Local weapon units correspond to one pixel at 192x144 at the wrist.
   The bevels and ridges have real depth, entirely beyond the .125 near plane.
   Positive relief is toward the eye. The grip pivots with the wrist. */
static V local(float x,float y,float relief){
    /* Hold the bow well clear of the reticle. Its scale is independent
       of the rest of the first-person tools. */
    if(g.weapon==2){x*=.64f;y*=.64f;relief*=.64f;}
    float z=.164f-.00088f*relief;
    return eye_space((hx*z+.164f*(cs*x-sn*y))*.008f,
                     (hy*z+.164f*(sn*x+cs*y))*.008f,z);
}
/* A ridged, tapered strip. Using shared points for the two slopes keeps
   the highlight aligned even on the very thin limbs and string. */
static void ridge(float x,float y,float u,float v,float r,float w,float z,
                  unsigned light,unsigned dark){
    float k=1.f/(length2(u-x,v-y)+.0001f);
    float dx=(y-v)*k,dy=(u-x)*k;
    V a=local(x+dx*r,y+dy*r,z), b=local(x-dx*r,y-dy*r,z);
    V m=local(x,y,z+.38f*r);
    if(w==0){
        V tip=local(u,v,z);
        triangle(a,m,tip,light);triangle(m,b,tip,dark);
    }else{
        V c=local(u+dx*w,v+dy*w,z), d=local(u-dx*w,v-dy*w,z);
        V n=local(u,v,z+.38f*w);
        quad4(a,m,n,c,light);quad4(m,b,d,n,dark);
    }
}
static void plate(float x,float y,float w,float h,float z,unsigned face,unsigned trim){
    V a=local(x-w,y-h,z),b=local(x+w,y-h,z),c=local(x+w,y+h,z),d=local(x-w,y+h,z);
    quad4(a,b,c,d,face);
    quad4(d,c,local(x+w-1,y+h+1,z-2),local(x-w-1,y+h+1,z-2),trim);
    quad4(a,d,local(x-w-1,y+h+1,z-2),local(x-w-1,y-h+1,z-2),SLATE);
}
static void gem(float x,float y,float r,float h,float z,unsigned light,unsigned body,unsigned low){
    V a=local(x-r,y,z), b=local(x,y+h,z), c=local(x+r,y,z);
    V d=local(x,y-h,z), m=local(x-.22f*r,y+.12f*h,z+3);
    triangle(a,b,m,light);triangle(b,c,m,body);
    triangle(c,d,m,low);triangle(d,a,m,body);
}
static void glint(float x,float y,float r,float z,unsigned color){
    V a=local(x-r,y,z),b=local(x+r,y,z);
    V c=local(x-.19f*r,y,z),d=local(x+.19f*r,y,z);
    triangle(a,b,local(x,y+.22f*r,z),color);
    triangle(a,b,local(x,y-.22f*r,z),color);
    triangle(c,d,local(x,y+1.35f*r,z),FROST);
    triangle(c,d,local(x,y-1.35f*r,z),FROST);
}
static void gauntlet(void){
    unsigned cuff=g.armor?IRON:0x146268;
    ridge(3,-30,0,-6,11,8,0,JADE,cuff);
    plate(1,-12,9,4,3,cuff,GOLD);
    plate(1,-8,9,1,6,BRONZE,SUN);
    plate(0,-2,8,5,5,GRIP,0xb57547);
    for(int i=0;i<3;i++)
        plate(-5.f+5*i,1,2.2f,3.2f,8,g.armor?IRON:0xa0643f,g.armor?SILVER:0xebae71);
    ridge(-8,-3,-5,4,3,2.5f,10,0xf0ad70,BARK);
    gem(0,-12,3.8f,3.6f,7,SUN,GOLD,BRONZE);
}
static void pickaxe(void){
    ridge(0,-8,0,43,3,2.5f,0,0xc88a47,BARK);
    for(int i=0;i<3;i++) ridge(-3,6.f+4*i,3,8.f+4*i,1.4f,1.4f,2,SUN,BRONZE);
    ridge(-12,39,11,39,5,5,0,SILVER,IRON);
    ridge(-11,39,-19,36,5,3.7f,0,SILVER,IRON);
    ridge(-19,36,-25,26,3.7f,0,0,FROST,IRON);
    ridge(10,39,17,36,5,3.6f,0,SILVER,IRON);
    ridge(17,36,21,29,3.6f,0,0,SILVER,SLATE);
    plate(0,39,4.5f,6,4,BRONZE,SUN);
    gem(0,39,3.2f,4.5f,6,FROST,MINT,BLUE);
}
static void sword(float swing){
    ridge(0,-15,0,14,3,3,0,BRONZE,GRIP);
    ridge(0,12,0,57,6.5f,4.3f,1,FROST,IRON);
    ridge(0,57,0,68,4.3f,0,1,FROST,SILVER);
    ridge(0,16,0,56,3.5f,0,4,BLUE,SILVER);
    ridge(0,18,0,45,1.25f,0,6,MINT,FROST);
    for(int i=-1;i<=1;i+=2){
        ridge(0,12,12*i,13,4,2.5f,5,SUN,BRONZE);
        ridge(12*i,13,16*i,19,2.5f,0,5,GOLD,BRONZE);
    }
    gem(0,13,6,7,7,SUN,GOLD,BRONZE);
    gem(0,13,3.7f,4.5f,11,FROST,JADE,BLUE);
    float shine=.5f+.5f*rsin(g.time*2.8f);
    glint(-4,26+29*shine,2.2f+2*shine+3*swing,8,MINT);
}
static void slash(float t){
    /* Two converging edges leave a taper at both ends of the sweep. */
    if(t<=0 || t>=1)return;
    V outer={0},inner={0};
    for(int j=0;j<=10;j++){
        float u=j*.1f, a=-.31f+1.18f*t+u*1.16f;
        float w=5.1f*rsin(3.14159f*u)*rsin(3.14159f*t);
        float c=rcos(a),s=rsin(a);
        V v=eye_space((13+61*c)*.00155f,(-50+66*s)*.00155f,.194f);
        V b=eye_space((13+(61-w)*c)*.00155f,(-50+(66-w)*s)*.00155f,.194f);
        if(j)quad4(outer,inner,b,v,j<4?BLUE:j<7?MINT:FROST);
        /* Splinters break away from the outside of the ice edge. */
        if(j>1 && j<10){
            float r=3.f+12.f*t+2.f*(j%3);
            float x=13+(61+r)*c,y=-50+(66+r)*s-7*t*t;
            float k=rsin(3.14159f*t)*(1.2f+.45f*(j&1));
            V tip=eye_space((x+5*k*s)*.00155f,(y-5*k*c)*.00155f,.194f);
            V l=eye_space((x-k*c)*.00155f,(y-k*s)*.00155f,.194f);
            V h=eye_space((x+k*c)*.00155f,(y+k*s)*.00155f,.194f);
            triangle(l,h,tip,j&1?ICEBLUE:MINT);
            triangle(h,l,eye_space((x-2*k*s)*.00155f,(y+2*k*c)*.00155f,.194f),FROST);
        }
        outer=v;inner=b;
    }
}
static void bow(float pull){
    float notch=18+13*pull;
    for(int i=-1;i<=1;i+=2){
        float f=(float)i,tip=13.f+4*pull;
        ridge(0,0,-5,15*f,3.4f,3.8f,0,BRONZE,GOLD);
        ridge(-5,15*f,0,30*f,3.8f,3,0,JADE,BLUE);
        ridge(0,30*f,tip,43*f,3,1.8f,0,SUN,BRONZE);
        ridge(tip,43*f,tip-2,47*f,2,0,0,MINT,JADE);
        gem(-4,16*f,3.6f,5,2,FROST,MINT,BLUE);
        /* Single bright wire, a little wider than one sample. */
        quad4(local(tip-.65f,43*f,2),local(tip+.65f,43*f,2),
              local(notch+.65f,0,2),local(notch-.65f,0,2),SUN);
    }
    if(pull>.48f || pull<.1f){
        /* The nock is nearest the eye. The arrow head sits deeper on
           the same projected axis toward the selected crosshair. */
        ridge(notch,0,-26,0,1.1f,1.1f,4,SUN,BARK);
        ridge(-25,0,-37,0,4,0,4,FROST,MINT);
        ridge(notch-5,0,notch+2,0,1,3,4,JADE,BLUE);
        float flame=rsin(g.time*18.f);
        ridge(-27,0,-16,2+flame,2.6f,0,6,AMBER,RUBY);
        ridge(-28,0,-20,-2+flame,1.8f,0,7,SUN,AMBER);
        glint(-29,0,2+4*pull,8,SUN);
    }
}
static void wand(float power){
    ridge(0,-9,0,37,3,3,0,0xc67840,GRIP);
    for(int i=0;i<3;i++)plate(0,20.f+5*i,4,1,2,BRONZE,SUN);
    for(int i=-1;i<=1;i+=2){
        ridge(0,32,11*i,41,4.2f,2.5f,1,BRONZE,GOLD);
        ridge(11*i,41,9*i,54,2.5f,0,1,SUN,GOLD);
    }
    float h=46+1.6f*rsin(g.time*4.4f), r=6+2*power;
    gem(0,h,r,1.52f*r,2,SUN,AMBER,RUBY);
    gem(0,h-.8f,.5f*r,.96f*r,6,FROST,SUN,AMBER);
    glint(-2,h+2,2.5f+4.2f*power,11,SUN);
    for(int i=-1;i<=1;i++){
        float flicker=rsin(13*g.time+2*i);
        float height=(i==0?15.f:11.f)+power*8+2*flicker;
        ridge(i*3,h+5,i*6+3*flicker,h+height,2.6f,0,3,AMBER,RUBY);
        ridge(i*3,h+5,i*5+2*flicker,h+height*.74f,1.4f,0,6,SUN,GOLD);
    }
    for(int i=0;i<4;i++){
        float a=g.time*3.4f+i*1.5707963f;
        float x=rcos(a)*(12+4*power);
        gem(x,h+rsin(a)*5,1.6f,2.4f,rsin(a)*10,SUN,GOLD,RUBY);
    }
}

static void axes(void){
    float s=rsin(g.yaw), c=rcos(g.yaw), f=rsin(g.pitch), u=rcos(g.pitch);
    right_axis=pt(c,0,-s);up_axis=pt(s*f,u,c*f);front=pt(s*u,-f,c*u);
    eye=pt(g.x,g.y+1.62f,g.z);
}
static V offset(V p,float x,float y,float z){
    return pt(p.x+x*right_axis.x+y*up_axis.x+z*front.x,
              p.y+y*up_axis.y+z*front.y,
              p.z+x*right_axis.z+y*up_axis.z+z*front.z);
}
static float depth(V p){
    return (p.x-eye.x)*front.x+(p.y-eye.y)*front.y+(p.z-eye.z)*front.z;
}
void combat_reset(void){
    cursor=0;
    for(int i=0;i<4;i++)impacts[i].life=0;
    for(int i=0;i<2;i++)shots[i].life=0;
}
void combat_fx(int kind,V pos){
    if((unsigned)kind>BOLT)return;
    if(kind>=ARROW){
        /* Capture the muzzle now, independent of the last rendered camera. */
        axes();
        V from=kind==ARROW?offset(eye,.062f,-.036f,.20f):offset(eye,.15f,.01f,.48f);
        float flight=.17f+.005f*length2(pos.x-from.x,pos.z-from.z);
        if(flight>.35f)flight=.35f;
        shots[kind-ARROW]=(Flash){from,pos,0,flight,kind};
        for(int i=0;i<4;i++){
            Flash *a=impacts+i;
            if(a->life>0 && a->age==0 && a->kind==kind-4)a->age=-flight;
        }
    }else{
        float life=kind==FESTIVAL?1.4f:kind>=FIRE?.51f:.32f;
        float age=0;
        if((kind==SHARDS||kind==FIRE) && shots[kind-SHARDS].life>0 &&
           shots[kind-SHARDS].age==0)age=-shots[kind-SHARDS].life;
        impacts[cursor]=(Flash){pos,pos,age,life,kind};
        cursor=(cursor+1)&3;
    }
}
void combat_tick(float dt){
    for(int i=0;i<6;i++){
        Flash *a=i<4?impacts+i:shots+(i-4);
        if(a->life>0){
            a->age+=dt;
            if(a->age>=a->life)a->life=0;
        }
    }
}
/* World-space ribbons turn with the camera but retain their launch and
   impact positions. Distances raise the minimum size of a distant spark. */
static void streak(V a,V b,float r,unsigned color){
    float dx=(b.x-a.x)*right_axis.x+(b.z-a.z)*right_axis.z;
    float dy=(b.x-a.x)*up_axis.x+(b.y-a.y)*up_axis.y+(b.z-a.z)*up_axis.z;
    float k=r/(length2(dx,dy)+.0001f);
    triangle(a,offset(b,-dy*k,dx*k,0),offset(b,dy*k,-dx*k,0),color);
}
static void star(V p,float r,unsigned color){
    V a=offset(p,-r,0,0),b=offset(p,r,0,0);
    V c=offset(p,0,r,0),d=offset(p,0,-r,0);
    V m=offset(p,0,0,-r*.55f);
    triangle(a,c,m,SUN);triangle(c,b,m,FROST);
    triangle(b,d,m,color);triangle(d,a,m,color);
}
/* Orient a projected arrowhead using the two world-space endpoints.
   The tip remains on the trajectory and the fletching follows behind
   even when the player turns. No model-sized flash at the near plane. */
static void flaming_arrow(const Flash *a,V p,float d,float t){
    float x=a->to.x-eye.x, y=a->to.y-eye.y, z=a->to.z-eye.z;
    float u=a->from.x-eye.x, v=a->from.y-eye.y, w=a->from.z-eye.z;
    float f=depth(a->from), b=depth(a->to);
    float dx=(x*right_axis.x+z*right_axis.z)*f-(u*right_axis.x+w*right_axis.z)*b;
    float dy=(x*up_axis.x+y*up_axis.y+z*up_axis.z)*f-
             (u*up_axis.x+v*up_axis.y+w*up_axis.z)*b;
    float k=1.f/(length2(dx,dy)+.00001f);
    float r=d*(.015f-.005f*t);
    dx*=k*r;dy*=k*r;
    V base=offset(p,-2*dx,-2*dy,0);
    V shaft=offset(p,-6*dx,-6*dy,0);
    V l=offset(base,-dy,dx,0),h=offset(base,dy,-dx,0);
    triangle(p,l,base,FROST);triangle(p,base,h,AMBER);
    streak(shaft,base,.42f*r,SUN);
    float flicker=rsin(25*t);
    V flare=offset(shaft,-2*dx-flicker*dy,-2*dy+flicker*dx,0);
    V smoke=offset(shaft,-5*dx+dy,-5*dy-dx,0);
    streak(offset(shaft,-8*dx,-8*dy,0),smoke,.38f*r,0x9e4132);
    streak(smoke,flare,.74f*r,RUBY);
    streak(flare,base,.68f*r,AMBER);
    for(int i=-1;i<=1;i+=2){
        V ember=offset(shaft,-i*dy*(1.4f+i*flicker),i*dx*(1.4f+i*flicker),0);
        streak(ember,between(base,shaft,.55f),.51f*r,i<0?GOLD:AMBER);
    }
}
static void projectile(const Flash *a){
    float t=a->age/a->life;
    t=t*(.42f+.58f*t);
    V p=between(a->from,a->to,t);
    float d=depth(p);
    if(d<.15f)return;
    if(a->kind==ARROW){
        flaming_arrow(a,p,d,t);
    }else{
        float r=d*(.025f-.012f*t);
        V tail=between(a->from,a->to,t*.38f);
        V middle=between(tail,p,.56f);
        streak(tail,middle,r*.56f,RUBY);
        streak(middle,p,r*1.9f,AMBER);
        star(p,r*1.7f,AMBER);
        star(offset(p,0,0,-r),r,SUN);
        for(int i=0;i<6;i++){
            float angle=i*1.0472f+9*t;
            V q=offset(p,rcos(angle)*r*1.5f,rsin(angle)*r*1.5f,0);
            V m=offset(middle,rcos(angle-.86f)*r,rsin(angle-.86f)*r,0);
            streak(tail,m,.34f*r,i&1?RUBY:AMBER);
            streak(m,q,.58f*r,i&1?GOLD:AMBER);
        }
    }
}
static void discharge(V p,float d,float t){
    /* Two forks on each alternate spoke. The circumference breaks apart
       as the white core shrinks, leaving only violet tips. */
    float size=1.45f+.038f*d;
    if(size>.185f*d)size=.185f*d;
    float spread=size*(.19f+t*(1.96f-1.18f*t));
    float w=size*.056f*(1-t);
    for(int i=0;i<9;i++){
        float a=i*.69813f+.45f;
        float x=rcos(a),y=rsin(a),j=rsin(31*t+i*4.42f);
        float r=spread*(.78f+.15f*(i%3));
        float k=r*(i&1?-.19f:.19f)*(1+.32f*j);
        V root=offset(p,x*r*t*.43f,y*r*t*.43f,0);
        V b=offset(p,x*r*.47f-y*k,y*r*.47f+x*k,0);
        V c=offset(p,x*r*.59f+y*k*.46f,y*r*.59f-x*k*.46f,0);
        V end=offset(p,x*r,y*r,0);
        streak(root,b,w*1.4f,VOLT);
        streak(c,b,w,ICEBLUE);
        streak(end,c,w*1.25f,i&1?VIOLET:VOLT);
        if(!(i&1))streak(offset(b,x*r*.27f-y*k,y*r*.27f+x*k,0),b,w*.9f,VIOLET);
        if(t<.46f){
            float bright=size*(.46f-t)*(i&1?.79f:.49f);
            streak(offset(p,x*bright,y*bright,0),p,w*1.5f,i&1?FROST:ICEBLUE);
        }
    }
}
static void impact(const Flash *a){
    static const unsigned confetti[]={SUN,JADE,MINT,GOLD,FROST,0xfd678c};
    int fire=a->kind==FIRE, win=a->kind==FESTIVAL;
    int n=win?28:fire?16:a->kind==STRIKE?7:10;
    float t=a->age/a->life,d=depth(a->to);
    if(d<.16f)return;
    /* Pull a hit flare out of the block or monster that occludes its centre. */
    float lift=d>2.f?.86f:.36f*d;
    V p=offset(a->to,0,0,-lift);
    if(a->kind==BREATH){discharge(p,d-lift,t);return;}
    float size=(win?3.f:fire?1.36f:.52f)+.022f*d;
    if(!win && size>.22f*(d-lift))size=.22f*(d-lift);
    float radius=size*(.11f+t*(1.74f-.85f*t));
    float width=(.045f+.013f*t)*(1.f-t)*size;
    unsigned color=fire?AMBER:a->kind==CUT?ICEBLUE:a->kind==SHARDS?AMBER:GOLD;
    if(t<.58f)star(p,size*(.58f-t)*(fire?.74f:.43f),color);
    V prev={0},first={0};
    for(int i=0;i<n;i++){
        float angle=i*(6.2831853f/n)+.33f*a->kind;
        float x=rcos(angle),y=rsin(angle);
        float r=radius*(.7f+.1f*((i*7)&7));
        float fall=size*t*t*(win?1.12f:.41f);
        float z=size*.06f*((i%5)-2);
        V head=offset(p,x*r,y*r-fall,z);
        V tail=offset(p,x*r*(.51f+.44f*t),y*r*(.51f+.44f*t)-fall,z);
        unsigned rgb=win?confetti[i%6]:i%3?color:fire?RUBY:FROST;
        if(win){
            V u=offset(head,x*width*1.5f,y*width*1.5f,0);
            V v=offset(head,-y*width,x*width,0);
            triangle(head,u,v,rgb);
        }else streak(tail,head,width*1.35f,rgb);
        if(fire && t<.65f){
            V ring=offset(p,x*radius*.78f,y*radius*.78f,0);
            if(i)streak(prev,ring,width,SUN);
            else first=ring;
            prev=ring;
        }
    }
    if(fire && t<.65f)streak(prev,first,width,SUN);
}
void combat_draw(void){
    budget=580;
    axes();
    float pull=unit(g.swing), swing=rsin(pull*3.14159265f);
    float drift=rsin(g.walk*.5f)*1.2f;
    hx=63+drift;hy=-49+rsin(g.walk)*1.2f+.65f*rsin(g.time*2.7f);
    float angle=.29f;
    if(g.weapon==1){
        angle=.34f+1.02f*swing;
        hx-=28*swing;hy+=14*swing;
    }else if(g.weapon==2){
        hx-=3+6*pull;hy+=13+5*pull;
        /* Rotate the local -X axis through the camera centre. */
        float k=-hy/hx;angle=-k*(1.0584f-.273f*k);
    }else if(g.weapon==3){
        angle=.31f+.47f*swing;
        hx-=15*swing;hy+=8*swing;
    }else{
        angle=.29f+.74f*swing;
        hx-=g.pick?19*swing:39*swing;
        hy+=g.pick?15*swing:33*swing;
    }
    cs=rcos(angle);sn=rsin(angle);
    if(g.weapon==2){
        float r2=hx*hx+hy*hy;
        float k=.0143f;k*=1.5f-.5f*r2*k*k;k*=1.5f-.5f*r2*k*k;k*=1.5f-.5f*r2*k*k;
        cs=hx*k;sn=hy*k;
    }
    if(g.weapon==1){sword(swing);slash(1.f-pull);}
    else if(g.weapon==2)bow(pull);
    else if(g.weapon==3)wand(swing);
    else if(g.pick)pickaxe();
    gauntlet();
    for(int i=0;i<2;i++)if(shots[i].life>0)projectile(shots+i);
    for(int i=0;i<4;i++)if(impacts[i].life>0 && impacts[i].age>=0)impact(impacts+i);
}
