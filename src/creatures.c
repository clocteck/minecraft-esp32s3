#include "minecraft.h"

/* All modelling is in the creature's local frame. +Z points to its nose. */
typedef struct { V origin; float c,s; int far; } Pose;
static inline V place(const Pose *p,V v){
    return pt(p->origin.x+p->c*v.x+p->s*v.z,p->origin.y+v.y,
              p->origin.z+p->c*v.z-p->s*v.x);
}
static inline V mixpt(V a,V b,float t){
    return pt(a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t);
}
static inline unsigned shade3(unsigned c){
    return ((c&0xfcfcfc)>>2)*3;
}
#define T(a,b,c,rgb) poly(place(p,a),place(p,b),place(p,c),rgb)
#define Q(a,b,c,d,rgb) panel(place(p,a),place(p,b),place(p,c),place(p,d),rgb)

/* Two rectangular sections, transverse to X, Y or Z. A pointed end has
   four triangles and starts inside the mesh to which it attaches. */
static void section4(const Pose *p,V *s,V c,int axis,float u,float v){
    int i;
    for(i=0;i<4;i++){
        V a=c;
        float h=(i==1||i==2)?u:-u, k=i<2?-v:v;
        if(axis==0){a.z+=h; a.y+=k;}
        else if(axis==1){a.x+=h; a.z+=k;}
        else {a.x+=h; a.y+=k;}
        s[i]=place(p,a);
    }
}
static void beam(const Pose *p,V a,V b,int axis,float u,float v,
                 float w,float h,unsigned col){
    V base[4],tip[4];
    int i;
    section4(p,base,a,axis,u,v);
    if(w==0.f){
        V end=place(p,b);
        for(i=0;i<4;i++)poly(base[i],base[(i+1)&3],end,i==0?shade3(col):col);
        return;
    }
    section4(p,tip,b,axis,w,h);
    for(i=0;i<4;i++){
        int j=(i+1)&3;
        panel(base[i],base[j],tip[j],tip[i],i==0?shade3(col):col);
    }
    panel(base[3],base[2],base[1],base[0],col);
    panel(tip[0],tip[1],tip[2],tip[3],col);
}
static void cuboid(const Pose *p,float x,float y,float z,float w,float h,float d,unsigned c){
    beam(p,pt(x,y,z-.5f*d),pt(x,y,z+.5f*d),2,.5f*w,.5f*h,.5f*w,.5f*h,c);
}

enum { IVORY=0xfff3c9, GOLD=0xffb328, INK=0x10354b, LAGOON=0x157e83, MINT=0x71efc7 };

/* Storm crown. All bands are modelled in relief, including the scales:
   no backface assumptions and no coplanar decoration. */
enum { ABYSS=0x101747, INDIGO=0x273786, BLUE=0x3374da, RIM=0x77ddff,
       COBALT=0x5056b6, ARC=0x67beff, GLINT=0xe6deff, BONE=0xf4f8ff,
       TWILIGHT=0x472584, VIOLET=0x8135e8, IRIS=0xb27aff };
#define PART static __attribute__((noinline)) void

/* A faceted spar. Use a constant cross section axis along articulated
   runs so the vertices at each joint are shared exactly. */
PART spar(const Pose *p,V a,V b,int axis,float r,float end,unsigned c){
    V q[4],u[4];
    for(int i=0;i<4;i++){
        int h=i==0?1:i==2?-1:0,v=i==1?1:i==3?-1:0;
        V n=pt(axis==0?0:h,axis==1?0:v,axis==0?h:axis==1?v:0);
        q[i]=place(p,pt(a.x+r*n.x,a.y+r*n.y,a.z+r*n.z));
        if(end)u[i]=place(p,pt(b.x+end*n.x,b.y+end*n.y,b.z+end*n.z));
    }
    V point=place(p,b);
    for(int i=0;i<4;i++){
        int j=(i+1)&3;
        unsigned color=i>=2?shade3(c):c;
        if(end)panel(q[i],q[j],u[j],u[i],color);
        else poly(q[i],q[j],point,color);
    }
}

/* Eight-sided section from the keel up the right flank, over the
   shoulder and down the left flank. The far mesh uses every other rib. */
static void oval(const Pose *p,V *r,float x,float y,float z,float w,float h){
    static const float dx[8]={0,.72f,1,.72f,0,-.72f,-1,-.72f};
    static const float dy[8]={-1,-.73f,0,.73f,1,.73f,0,-.73f};
    for(int j=0;j<8;j+=p->far?2:1)
        r[j]=place(p,pt(x+dx[j]*w,y+dy[j]*h,z));
}
static void skin(const Pose *p,V *a,V *b,unsigned keel,unsigned side,unsigned ridge){
    int step=p->far?2:1;
    for(int j=0;j<8;j+=step){
        int k=(j+step)&7;
        unsigned c=(j==0||k==0)?keel:(j==3||j==4?ridge:side);
        panel(a[j],a[k],b[k],b[j],c);
    }
}
PART dragon_body(const Pose *p,float t,float f){
    static const float shape[][4]={
        {-7.6f,.40f,.01f,.01f},{-6.87f,.38f,.25f,.39f},
        {-6.28f,.25f,.14f,.16f},{-5.52f,.03f,.22f,.23f},
        {-4.64f,-.20f,.33f,.34f},{-3.63f,-.23f,.46f,.49f},
        {-2.71f,-.18f,.65f,.62f},{-1.83f,-.12f,.96f,.88f},
        {-.92f,-.04f,.88f,.83f},{-.06f,0,1.12f,1.07f},
        {.81f,.10f,1.36f,1.21f},{1.43f,.23f,1.15f,1.19f},
        {1.97f,.45f,.86f,.87f},{2.43f,.75f,.64f,.67f},
        {2.92f,1.12f,.53f,.59f},{3.33f,1.41f,.56f,.57f},
        {3.80f,1.49f,.60f,.61f}
    };
    V rings[2][8];
    int k=0;
    for(int i=0;i<=16;i+=p->far?2:1){
        V *b=rings[k],*a=rings[1-k];
        float z=shape[i][0],y=shape[i][1],w=shape[i][2],h=shape[i][3],x=0;
        if(z<0){
            x=z*z*.044f*rsin(2.24f*t+z*.54f);
            y+=z*z*.017f*rcos(2.78f*t+.67f*z);
        }else y+=.075f*z*f;
        oval(p,b,x,y,z,w,h);
        if(i)skin(p,a,b,(i&1)?ARC:0x7384ec,
            i<=2?GLINT:(i&1)?INDIGO:BLUE,i<=2?VIOLET:ABYSS);
        if(i>=3&&i<=14){
            float d=.21f+h*.49f;
            V end=pt(x,y+h+d,z-d*1.18f);
            if(!p->far){
                spar(p,pt(x,y+h*.86f,z),end,1,.37f*d,0,i&1?ARC:IRIS);
                for(int s=-1;s<=1;s+=2){
                    V u=pt(x+.57f*w*s,y+h*.79f,z+.12f);
                    V v=pt(x+1.04f*w*s,y+.11f*h,z+.12f);
                    V point=pt(x+1.18f*w*s,y+.35f*h,z-.69f*h);
                    V peak=pt(x+1.12f*w*s,y+.62f*h,z-.09f);
                    T(u,v,peak,i%3?BLUE:COBALT);
                    T(v,point,peak,INDIGO);
                    T(peak,point,u,i%3?RIM:ARC);
                }
            }else T(pt(x,y+h-.21f,z-.37f),pt(x,y+h-.21f,z+.27f),end,GLINT);
        }
        if(i==2){
            V tip=pt(x,y,z-1.02f);
            for(int s=-1;s<=1;s+=2){
                V blade=pt(x+.72f*s,y+.06f,z-.87f);
                T(pt(x,y+.20f,z+.33f),blade,tip,ARC);
                T(pt(x,y-.20f,z+.33f),blade,tip,COBALT);
            }
        }
        k=1-k;
    }
}

/* Folded sail with a high leading edge, a second hinge at the wrist and
   five independently flexing fingers. Each scallop is a bent panel. */
PART dragon_wing(const Pose *p,float s,float t,float f){
    static const float rim[][3]={
        {8.84f,1.97f,.45f},{7.49f,.04f,-.75f},{7.04f,-1.05f,-2.55f},
        {6.01f,-.82f,-1.97f},{5.46f,-2.12f,-3.69f},
        {4.35f,-1.60f,-2.79f},{3.68f,-2.83f,-4.08f},
        {2.78f,-1.85f,-2.57f},{2.06f,-2.43f,-3.11f},
        {1.59f,-1.88f,-1.93f},{.62f,-1.48f,-1.31f}
    };
    float beat=rsin(t*3.28f),lag=rsin(t*3.28f-.83f);
    float fold=1.f-.22f*lag*lag;
    float high=2.30f+1.21f*beat+.43f*f;
    V root=pt(.67f*s,.47f,.95f),arm=pt(2.11f*s,1.02f+.72f*beat,.64f);
    V wrist=pt(3.73f*s,high,1.98f),last=root;
    if(!p->far){
        spar(p,root,arm,0,.49f,.32f,BLUE);
        spar(p,arm,wrist,0,.32f,.25f,ARC);
        spar(p,wrist,pt(4.08f*s,high+.77f,2.32f),1,.27f,0,GLINT);
        spar(p,arm,pt(2.41f*s,arm.y+.51f,.26f),1,.26f,0,ARC);
    }
    for(int i=0;i<=10;i++){
        float x=rim[i][0],dx=x-3.73f;
        float y=high+rim[i][1]+(dx>0?dx*lag*.57f:dx*(high-2.3f)*.32f);
        V b=pt(s*(3.73f+(dx>0?fold*dx:dx)),y,rim[i][2]);
        if(!i){
            V joint=mixpt(wrist,b,.61f);joint.y+=.28f;
            if(!p->far){
                spar(p,wrist,joint,0,.25f,.14f,GLINT);
                spar(p,joint,b,0,.14f,0,ARC);
                T(wrist,joint,b,COBALT);
            }else T(wrist,pt(wrist.x,high-.46f,wrist.z),b,GLINT);
        }else{
            unsigned c=(i&1)?0x9a48ff:0x6531d5;
            if(p->far)T(wrist,last,b,c);
            else{
                V l=mixpt(wrist,last,.54f),r=mixpt(wrist,b,.54f);
                l.y+=(i&1)?.15f:-.12f;r.y+=(i&1)?-.12f:.15f;
                V u=mixpt(wrist,last,.87f),v=mixpt(wrist,b,.87f);
                /* Split the existing sail facet in its own plane. Both sides
                   of each rib use the same breakpoints for the electric vein. */
                float a=(i&1)?.48f:.81f,bias=(i&1)?.81f:.48f;
                V e=mixpt(wrist,l,a),h=mixpt(wrist,r,bias);
                V m=mixpt(wrist,l,a+.115f),n=mixpt(wrist,r,bias+.115f);
                T(wrist,e,h,(i&1)?0x6466fa:VIOLET);
                Q(e,m,n,h,f>.55f?0xfcffff:0x8cecff);
                Q(m,l,r,n,(i&1)?0x5543cf:0x412492);
                Q(l,u,v,r,f>.65f?IRIS:c);
                Q(u,last,b,v,(i&1)?TWILIGHT:0x25155e);
                if(!(i&1)){
                    spar(p,wrist,r,2,.118f,.076f,ARC);
                    spar(p,r,b,2,.076f,0,GLINT);
                }
            }
        }
        last=b;
    }
    T(arm,wrist,last,VIOLET);T(root,arm,last,TWILIGHT);
    if(p->far)T(root,arm,wrist,ARC);
}
PART dragon_legs(const Pose *p,float s,int front,float t){
    float z=front?1.23f:-1.65f;
    float flex=rsin(t*3.28f+(front?0:1.8f)+s*.24f);
    V root=pt(.74f*s,.08f,z);
    V elbow=pt(1.39f*s,-.67f+.16f*flex,z+(front?-.46f:.43f));
    V ankle=pt(1.24f*s,-1.39f+.25f*flex,z+(front?.08f:-.38f));
    V palm=pt(1.27f*s,ankle.y-.27f,ankle.z+.31f);
    if(p->far){
        Q(root,pt(1.62f*s,elbow.y,elbow.z),palm,pt(.8f*s,elbow.y,z),BLUE);
        T(ankle,palm,pt(palm.x,palm.y-.2f,palm.z+.43f),ARC);
        return;
    }
    spar(p,root,elbow,1,.68f,.50f,BLUE);
    spar(p,elbow,ankle,1,.50f,.31f,INDIGO);
    spar(p,ankle,palm,1,.31f,.44f,COBALT);
    spar(p,elbow,pt(1.83f*s,elbow.y+.16f,elbow.z-.61f),2,.29f,0,GLINT);
    spar(p,palm,pt(palm.x-.16f*s,palm.y-.4f,palm.z-.32f),1,.18f,0,ARC);
    for(int i=-1;i<=1;i++){
        V knuckle=pt(palm.x+.19f*i,palm.y,palm.z);
        V toe=pt(palm.x+.32f*i,palm.y-.07f,palm.z+.39f-.09f*i*i);
        spar(p,knuckle,toe,2,.18f,.128f,ARC);
        spar(p,toe,pt(toe.x+.03f*i,toe.y-.24f,toe.z+.15f),2,.128f,0,BONE);
    }
}

/* Swept violet mane. The front edge catches the light
   while each loose point drifts a little behind the turn of the skull. */
PART dragon_mane(const Pose *p,float s,float t){
    for(int i=0;i<6;i+=p->far?2:1){
        float bend=.18f*rsin(t*4.2f+.86f*i+s);
        float spread=1.81f-.09f*(i-2)*(i-2);
        V a=pt((.54f+.12f*rsin(.72f*i))*s,2.04f-i*.22f,3.95f);
        V b=pt((spread*.76f+bend*.3f)*s,2.33f-.37f*i+bend*.36f,3.54f);
        V c=pt((spread+bend)*s,2.78f-.57f*i+bend,2.73f+.17f*(i&1));
        if(p->far)T(a,pt(a.x,a.y-.55f,a.z),c,IRIS);
        else{
            spar(p,a,b,2,.29f,.29f,(i&1)?VIOLET:IRIS);
            spar(p,b,c,2,.29f,0,(i&1)?IRIS:ARC);
            T(pt(a.x,a.y+.17f,a.z+.14f),pt(b.x,b.y+.29f,b.z),c,GLINT);
        }
    }
}
PART dragon_face(const Pose *p,float s,float t,float f,float jaw){
    V horn=pt(.55f*s,2.02f,3.80f),base=pt(.72f*s,2.67f,3.52f);
    V curl=pt(1.24f*s,3.04f,2.88f),end=pt(1.21f*s,3.88f,2.44f);
    V cheek=pt(.93f*s,1.41f,4.23f);
    V eye=pt(.27f*s,1.66f,4.74f),brow=pt(.88f*s,1.99f,4.44f);
    V pupil=pt(.56f*s,1.76f,4.69f);
    dragon_mane(p,s,t);
    if(p->far){
        Q(horn,pt(.26f*s,2.10f,3.59f),end,curl,GLINT);
        T(eye,brow,cheek,0x55ffff);
        T(cheek,pt(1.68f*s,1.62f,3.47f),pt(.48f*s,1.f,4.22f),GLINT);
        return;
    }
    spar(p,horn,base,1,.32f,.236f,COBALT);
    spar(p,base,curl,1,.236f,.149f,ARC);
    spar(p,curl,end,1,.149f,0,GLINT);
    spar(p,base,pt(1.04f*s,3.36f,3.54f),1,.14f,0,GLINT);
    spar(p,curl,pt(1.72f*s,3.37f,2.59f),1,.105f,0,ARC);
    /* Three nested facets form the dark socket, electric blue eye and iris. */
    Q(pt(.19f*s,1.64f,4.74f),pt(.94f*s,2.11f,4.35f),
      pt(.98f*s,1.61f,4.41f),pt(.39f*s,1.44f,4.73f),0x070a29);
    Q(eye,brow,pt(.81f*s,1.69f,4.57f),pt(.47f*s,1.56f,4.72f),0x089bff);
    Q(pt(.37f*s,1.67f,4.77f),pt(.72f*s,1.86f,4.62f),
      pt(.65f*s,1.66f,4.68f),pt(.52f*s,1.61f,4.76f),0x54ffff);
    T(pt(.52f*s,1.80f,4.76f),pt(.61f*s,1.79f,4.75f),pt(.56f*s,1.58f,4.76f),0xffffff);
    T(pupil,brow,pt(1.19f*s,2.24f,3.72f),0x379fff);
    V crest=pt(.74f*s,2.07f,4.51f);
    T(eye,brow,crest,GLINT);
    T(eye,crest,pt(.18f*s,1.95f,4.58f),BLUE);
    T(brow,crest,pt(1.34f*s,2.48f,3.50f),GLINT);
    T(crest,pt(.18f*s,1.95f,4.58f),pt(.51f*s,2.26f,3.90f),BLUE);
    /* Cheek blade and the receding silver line along the whisker. */
    Q(cheek,pt(.47f*s,1.46f,4.75f),pt(.54f*s,1.25f,4.73f),
      pt(1.34f*s,1.20f,3.82f),ARC);
    spar(p,cheek,pt(1.64f*s,1.65f,3.48f),0,.26f,0,GLINT);
    V lip=pt(.43f*s,1.36f,5.21f);
    V w=pt(1.19f*s,1.05f+.10f*rcos(3*t),5.38f);
    V tail=pt(1.97f*s,.63f+.22f*rsin(3*t+s),4.72f);
    spar(p,lip,w,0,.077f,.053f,GLINT);
    spar(p,w,tail,0,.053f,0,ARC);
    T(tail,pt(tail.x-.07f*s,tail.y,tail.z+.08f),pt(2.32f*s,tail.y+.44f,4.32f),IRIS);
    Q(pt(.13f*s,1.51f,5.40f),pt(.36f*s,1.58f,5.37f),
      pt(.34f*s,1.42f,5.41f),pt(.19f*s,1.40f,5.41f),ABYSS);
    for(int j=0;j<3;j++){
        float z=4.69f+.215f*j;
        float x=s*(.47f-.036f*j);
        spar(p,pt(x,1.39f,z),pt(x+.04f*s,1.10f-.28f*(j==1),z+.10f),1,.108f,0,BONE);
    }
    spar(p,pt(.33f*s,jaw,5.07f),pt(.40f*s,jaw+.29f,5.18f),1,.097f,0,BONE);
    spar(p,pt(.24f*s,jaw-.07f,4.91f),pt(.43f*s,jaw-.60f-.15f*f,4.46f),1,.14f,0,IRIS);
}
PART dragon_skull(const Pose *p,float t,float f){
    /* Muzzle tapers from the flared temple, then widens at the nostrils. */
    static const float face[][4]={
        {3.20f,1.43f,.50f,.56f},{3.86f,1.54f,1.02f,.84f},
        {4.24f,1.56f,.94f,.73f},{4.54f,1.51f,.65f,.39f},
        {4.94f,1.45f,.47f,.234f},{5.24f,1.46f,.53f,.26f},
        {5.38f,1.45f,.37f,.186f}
    };
    V ring[2][8];
    int k=0;
    for(int i=0;i<7;i+=p->far?2:1){
        oval(p,ring[k],0,face[i][1],face[i][0],face[i][2],face[i][3]);
        if(i)skin(p,ring[1-k],ring[k],ARC,i==5?COBALT:INDIGO,i==4?RIM:BLUE);
        k=1-k;
    }
    V *nose=ring[1-k];
    panel(nose[0],nose[2],nose[4],nose[6],ABYSS);
    if(!p->far)for(int i=0;i<8;i+=2)
        poly(nose[i],nose[i+1],nose[(i+2)&7],COBALT);
    float jaw=.965f-.57f*f+.034f*rsin(4.8f*t);
    oval(p,ring[0],0,1.12f,4.00f,.64f,.34f);
    oval(p,ring[1],0,jaw,5.16f,.45f,.175f);
    skin(p,ring[0],ring[1],COBALT,ARC,TWILIGHT);
    oval(p,ring[0],0,jaw+.03f,5.31f,.19f,.10f);
    skin(p,ring[1],ring[0],GLINT,COBALT,ARC);
    panel(ring[0][0],ring[0][2],ring[0][4],ring[0][6],GLINT);
    unsigned throat=f>.56f?0x8fffff:f>.18f?IRIS:0x281a69;
    Q(pt(-.43f,1.35f,4.83f),pt(.43f,1.35f,4.83f),
      pt(.40f,jaw,4.93f),pt(-.40f,jaw,4.93f),throat);
    if(!p->far){
        spar(p,pt(0,1.86f,4.53f),pt(0,2.42f,4.03f),1,.27f,.18f,ARC);
        spar(p,pt(0,2.42f,4.03f),pt(0,2.99f,3.36f),1,.18f,0,GLINT);
        T(pt(-.13f,2.09f,4.60f),pt(.13f,2.09f,4.60f),pt(0,2.38f,4.25f),IRIS);
    }
    dragon_face(p,-1,t,f,jaw);
    dragon_face(p,1,t,f,jaw);
}
static void wyrm(const Pose *p,float t,float f){
    dragon_body(p,t,f);
    for(int side=-1;side<=1;side+=2){
        dragon_wing(p,side,t,f);
        dragon_legs(p,side,0,t);
        dragon_legs(p,side,1,t);
    }
    /* Pivot the head inside the existing melee target volume. */
    float turn=.125f*rsin(t*1.86f)*(1.f-f);
    float c=rcos(turn),s=rsin(turn);
    Pose head={place(p,pt(-3.9f*s,.22f*f+.043f*rsin(t*3.28f),3.9f*(1-c))),
               p->c*c-p->s*s,p->s*c+p->c*s,p->far};
    dragon_skull(&head,t,f);
}
#undef PART

static void rock_crab(const Pose *p,float t,float f){
    int i,s;
    float h=.38f+.03f*rsin(t*6.f);
    cuboid(p,0,h,0,.88f,.41f,.75f,0x55586b);
    if(!p->far)beam(p,pt(0,h+.16f,0),pt(0,h+.4f,-.06f),1,.42f,.34f,.28f,.23f,0x9b8792);
    for(s=-1;s<=1;s+=2){
        float ay=h+.31f*f,az=.4f+.36f*f;
        V claw=pt(.63f*s,ay,az);
        Q(pt(.09f*s,h+.08f,.38f),pt(.28f*s,h+.15f,.38f),
          pt(.27f*s,h,.38f),pt(.12f*s,h-.03f,.38f),0xff7236);
        for(i=-1;i<=1;i++){
            float z=.23f*i;
            if(!p->far||i)
                T(pt(.32f*s,h,z-.13f),pt(.32f*s,h,z+.13f),
                  pt(.74f*s,.055f+.055f*rsin(8*t+i+s),z+.16f*i),0x413b51);
        }
        if(p->far)Q(pt(.37f*s,h+.08f,.25f),pt(.8f*s,ay+.22f,az),
                    pt(.68f*s,ay-.13f,az+.24f),pt(.37f*s,h-.08f,.25f),0xee622f);
        else {
            beam(p,pt(.31f*s,h,.22f),claw,0,.10f,.10f,.13f,.12f,0x823c34);
            cuboid(p,claw.x,ay,az,.38f,.32f,.31f,0xd34623);
            for(i=-1;i<=1;i++)
                T(pt(.46f*s,ay+.15f*i,az+.15f),pt(.79f*s,ay+.15f*i,az+.15f),
                  pt(.57f*s,ay+(.05f+.18f*f)*i,az+.46f),0xffb65a);
        }
    }
}

static void moon_moth(const Pose *p,float t,float f){
    float flap=.54f*rsin(t*12.f),span=.96f-flap*flap;
    int s;
    cuboid(p,0,.47f,0,.32f,.35f,.8f,0x47264e);
    for(s=-1;s<=1;s+=2){
        V a=pt(.13f*s,.56f,.31f),b=pt(span*s,.61f+flap,.54f);
        V c=pt(span*.88f*s,.52f+flap,-.18f),d=pt(.1f*s,.42f,-.33f);
        V tail=pt(span*.59f*s,.26f+.52f*flap,-.81f);
        Q(a,b,c,d,f>.5f?0xcc4c98:0x7447bf);
        T(c,d,tail,0xb47ed9);
        T(pt(.1f*s,.55f,.35f),pt(.32f*s,.9f,.69f),pt(.02f*s,.55f,.35f),GOLD);
        T(pt(.04f*s,.56f,.41f),pt(.16f*s,.59f,.41f),pt(.12f*s,.43f,.41f),MINT);
        if(!p->far){
            V edge=pt(span*1.12f*s,.62f+flap,.21f);
            T(b,edge,c,MINT);
            T(a,b,pt(span*.55f*s,.63f+flap*.55f,.67f),0xefb8ef);
            T(c,tail,pt(span*.91f*s,.32f+flap*.87f,-.51f),INK);
            cuboid(p,.56f*span*s,.53f+flap*.49f,.13f,.21f,.16f,.18f,GOLD);
        }
    }
}

static void grazer(const Pose *p,float t,float f,int goat){
    int s,j;
    float y=goat?.65f:.73f,h=goat?1.f-.26f*f:.91f-.13f*f;
    unsigned hide=goat?0xe8d6b8:0x497143,leg=goat?0x684737:0x33483d;
    cuboid(p,0,y,0,goat?.59f:.96f,goat?.56f:.86f,1.f,hide);
    if(!p->far)cuboid(p,0,h,.53f,goat?.47f:.77f,.45f,.48f,goat?0xad7952:leg);
    for(s=-1;s<=1;s+=2){
        float x=(goat?.18f:.33f)*s;
        V a=pt(x,h+.15f,.46f),tip=pt(x*1.55f,h+.62f,.17f);
        if(p->far){
            Q(pt(0,y+.16f,.51f),pt(x,y+.17f,.51f),a,pt(0,h+.15f,.53f),leg);
            T(a,tip,pt(0,h,.53f),goat?IVORY:0x9bd557);
        }else{
            beam(p,a,tip,1,goat?.07f:.18f,goat?.09f:.17f,0,0,goat?IVORY:0x9bd557);
            if(!goat)T(pt(x,h-.13f,.71f),pt(x*.5f,h-.18f,.75f),pt(x,h+.08f,.96f),IVORY);
            else T(a,pt(.44f*s,h+.23f,.39f),pt(.16f*s,h,.47f),0xbe754f);
            Q(pt(.055f*s,h+.05f,.78f),pt(x,h+.1f,.78f),
              pt(x,h-.04f,.78f),pt(.07f*s,h-.05f,.78f),goat?INK:GOLD);
        }
        for(j=-1;j<=1;j+=2){
            float z=j*.32f,step=.17f*rsin(6.f*t)*j*s;
            V foot=pt(x,.03f,z+step+(j>0?.36f*f:0));
            if(p->far)T(pt(x-.11f,y,z),pt(x+.11f,y,z),foot,leg);
            else beam(p,pt(x,y,z),foot,1,goat?.08f:.16f,.12f,.085f,.10f,leg);
        }
    }
}

static void reef_fish(const Pose *p,float t){
    int s;
    V rump=pt(.12f*rsin(t*8.f),.34f,-.41f);
    float x=.24f*rsin(8.f*t-.82f);
    beam(p,rump,pt(0,.34f,.41f),2,.12f,.16f,.19f,.21f,0x1fbabc);
    T(rump,pt(x,.63f,-.71f),pt(x,.05f,-.71f),0xff7453);
    T(pt(0,.53f,.14f),pt(0,.74f,-.24f),pt(0,.46f,-.3f),GOLD);
    for(s=-1;s<=1;s+=2){
        T(pt(.14f*s,.28f,.2f),pt(.11f*s,.29f,-.17f),pt(.41f*s,.24f,-.17f),0xff7c54);
        if(!p->far){
            cuboid(p,.183f*s,.4f,.29f,.065f,.11f,.10f,INK);
            cuboid(p,.145f*s,.34f,.04f,.072f,.4f,.105f,IVORY);
        }
    }
}

void creature(int type,float x,float y,float z,float yaw,float time,float action,int lod){
    Pose pose={pt(x,y,z),rcos(yaw),rsin(yaw),lod};
    if(type==0)wyrm(&pose,time,action);
    else if(type==1)rock_crab(&pose,time,action);
    else if(type==2)moon_moth(&pose,time,action);
    else if(type==3||type==4)grazer(&pose,time,action,type==4);
    else if(type==5)reef_fish(&pose,time);
}
