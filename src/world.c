#include "minecraft.h"

/* All generation is coordinate based. Changing the order of the passes or
   removing a prop does not advance a random stream in the next region. */
#define ISLAND 256
static int ox,oz;
static int intersects(int x,int z,int x2,int z2){
    return x<=ox+15 && z<=oz+15 && x2>=ox && z2>=oz;
}
static unsigned world_seed;
static int region;
static unsigned char ground[ISLAND][ISLAND];

static unsigned mix_at(int x, int z, unsigned salt)
{
    unsigned a = ((unsigned)x * 0x8da6b343u) ^ ((unsigned)z * 0xd8163841u);
    a ^= world_seed + salt;
    a ^= a >> 16;
    a *= 0x7feb352du;
    a ^= a >> 15;
    a *= 0x846ca68bu;
    return a ^ (a >> 16);
}

static int mag(int x) { return x < 0 ? -x : x; }
static int low(int a, int b) { return a < b ? a : b; }
static int high(int a, int b) { return a > b ? a : b; }
static int sq(int a) { return a*a; }
static float sat(float a) { return a < 0 ? 0 : (a > 1 ? 1 : a); }
static float blend(float a, float b, float t) { return a + (b-a)*sat(t); }
static float fade(float x) { return x*x*(3.f-2.f*x); }
static float knot(int i, int j, unsigned salt)
{
    return (int)(mix_at(i,j,salt) >> 16)*(1.f/32768.f)-1.f;
}

/* Smooth octave, lattice spacing 2^n. */
static float field(int x, int z, int n)
{
    int i = x >> n, j = z >> n, mask = (1 << n)-1;
    float inv = 1.f/(1 << n);
    float u = fade((x & mask)*inv), v = fade((z & mask)*inv);
    return blend(blend(knot(i,j,n),knot(i+1,j,n),u),
                 blend(knot(i,j+1,n),knot(i+1,j+1,n),u),v);
}

static float hill(int x, int z, int r)
{
    return sat(1.f-(sq(x)+sq(z))*(1.f/(r*r)));
}

int surface(int x, int z)
{
    if ((unsigned)x >= SIDE || (unsigned)z >= SIDE) return 0;
    for (int y=HEIGHT-1; y>0; --y) {
        int b=block(x,y,z);
        if (b!=AIR && b!=WATER && b!=LEAF && b!=WOOD) return y;
    }
    return 0;
}

/* The same footprints are used for the raised land and the three
   walk-down galleries. Positive Z faces the player's starting view. */
static const int mines[][2] = {{114,134},{55,160},{197,110}};

static int elevation(int x, int z, float broad, float detail)
{
    int dx=x-128, dz=z-128;
    int edge=low(low(x,ISLAND-1-x),low(z,ISLAND-1-z));
    float h;
    switch (region) {
    case 1: /* Drowned ridges, cays and stepping islands. */
        h=12.9f+10.f*broad+4.f*detail+3.f*rcos(.105f*x+.048f*z);
        break;
    case 2: /* High mesa divided by two sea channels. */
        h=21.f+6.f*broad+2.8f*detail;
        h-=12.f*sat(1.f-mag(x-82-(int)(10.f*detail))*.052f);
        h-=11.f*sat(1.f-mag(x-178+(int)(10.f*broad))*.043f);
        break;
    default: /* Long coastal inlets, high on the west bank. */
        h=16.5f+8.f*broad+3.f*detail+2.7f*rsin(z*.075f+x*.053f);
        break;
    }
    /* Keep the large biomes present even for particularly low seeds. */
    h=blend(h,20.f+3.f*detail+2.f*broad,2.f*hill(x-56,z-140,48));
    h=blend(h,18.f+4.f*detail+3.f*broad,1.8f*hill(x-169,z-92,48));
    h=blend(h,22.f+3.f*broad+3.f*detail,2.f*hill(x-131,z-215,55));
    h+=14.f*hill(x-116,z-220,21)+11.f*hill(x-147,z-224,18);
    h=blend(h,32.f+3.f*broad+4.f*detail,1.1f*hill(x-206,z-55,32));
    /* A large open sound on the eastern shore, with two offshore islets. */
    h=blend(h,9.f+detail,2.f*hill(x-220,z-164,43));
    h+=12.f*hill(x-226,z-174,12)+10.f*hill(x-207,z-156,9);
    h=blend(6.f+detail,h,(edge-6)*.04167f);
    if (edge>32 && h<10.f) h=10.f; /* stone roof over deep tunnels */

    /* A sheltered basin below the overlook and the level Crown circle. */
    if (mag(dx)<50 && dz>-28 && dz<82) {
        float bay = 13.f+detail+sat((mag(dx)-13)*.06f)*(4.f+2.f*broad);
        bay+=6.f*sat((16-dz)*.09f)+6.f*sat((dz-36)*.07693f);
        h=blend(h,bay,2.f*hill(dx,dz-25,41));
        h=blend(h,19.f,2.f*hill(dx,dz,14));
        h=blend(h,19.f,2.f*hill(dx,dz-60,18));
        if (region==1) {
            /* A wide blue channel with a sheltered roadstead to the west.
               Keep the roof over the underground passage at y=10. */
            float lagoon=10.2f+.6f*detail;
            lagoon+=6.f*hill(x-144,z-156,10)+6.f*hill(x-117,z-167,8);
            lagoon+=5.f*hill(x-148,z-145,6);
            h=blend(h,lagoon,sat((dz-8)*.14f)*sat((48-dz)*.125f)*sat((36-mag(dx))*.1f));
        } else if (region==2) {
            /* Steep, stepped basalt shelves framing the open channel. */
            float wall=hill(x-106,z-155,17)+hill(x-151,z-158,17);
            float fjord=12.5f+detail+24.f*sat(1.35f*wall);
            h=blend(h,fjord,sat((dz-7)*.10f)*sat((48-dz)*.11f)*sat((43-mag(dx))*.1f));
        } else {
            h=blend(h,17.f,2.f*hill(x-116,z-151,8));
            h=blend(h,18.f,2.f*hill(x-146,z-159,9));
        }
    }
    for (int i=0; i<3; ++i) {
        int a=mag(x-mines[i][0]), b=mines[i][1]-z;
        if (a>16 || b< -9 || b>39) continue;
        float roof=19.f+6.f*sat((b-3)*.3f);
        float v=sat((16-a)*.125f)*sat((9+b)*.16667f)*sat((39-b)*.1f);
        h=blend(h,roof,v);
    }
    /* Flatten the final approach after the western mine has raised its roof. */
    if (mag(dx)<10 && mag(dz)<10)
        h=blend(h,19.f,2.f*hill(dx,dz,9));
    if (x>=114 && x<=128 && z>=131 && z<=134) h=19.f;
    return high(3,low(38,(int)(h+.5f)));
}

static int height_at(int x,int z){
    int h=ground[z][x];
    if(!h)ground[z][x]=h=elevation(x,z,field(x,z,5),field(x,z,4));
    return h;
}
static void column(int x, int z)
{
    float detail=field(x,z,4);
    int h=height_at(x,z);
    int arid=(sq(x-52)+sq(z-140)<2350+650*detail);
    int frost=h>=29 || (x>179 && x<236 && z>29 && z<79 && h>18);
    int cap=frost ? SNOW : (arid || h<=SEA+1 ? SAND : GRASS);
    int sub=cap==SAND ? SAND : (frost ? STONE : DIRT);
    int rock=region==2 && h>=22 && h<28 ? BASALT : STONE;
    int coast=(sq(x-128)+sq(z-148)<sq(46));
    if (coast && region==1 && h<=20) cap=sub=SAND;
    if (coast && region==2) {
        rock=BASALT;
        sub=STONE;
        cap=h<SEA ? BASALT : SNOW;
    }
    int y;
    put_raw(x,0,z,BASALT);
    for (y=1; y<=h-3; ++y) put_raw(x,y,z,rock);
    for (; y<h; ++y) put_raw(x,y,z,sub);
    put_raw(x,h,z,cap);
    int ice=(z<46 && x>158 && x<225) ||
            (coast && region==2 && (h==SEA-1 || x<120 || x>138));
    for (y=h+1; y<=SEA; ++y) put_raw(x,y,z,(y==SEA && ice) ? ICE : WATER);

    /* Veins occupy short, staggered 2x2 pockets; deep pockets are richer.
       Never replace a surface tile or the floor of the world. */
    unsigned v=mix_at(x>>1,z>>1,165);
    if ((v&7u)<3u) {
        unsigned u=mix_at(x,z,7);
        int d=2+((v>>8)&15)+(int)(u&1u);
        int ore=d<9 && (v&32u) ? CRYSTAL : ORE;
        if (d<h-2 && (u&14u)) {
            put_raw(x,d,z,ore);
            if ((u&16u) && d<h-3) put_raw(x,d+1,z,ore);
        }
    }
}

static void pier(int x, int z, int y, int top, int id)
{
    if((unsigned)(x-ox)>=16 || (unsigned)(z-oz)>=16)return;
    for (; y<=top; ++y) put_raw(x,y,z,id);
}

/* The last field points toward a junction with an uphill route. Zero
   splits a link between two exits. The short horizontal approaches keep
   the boardwalk clear of the underside of the last three steps. */
static const struct Passage {int x0,z0,x1,z1,exit;} passages[]={
    {114,104,111,104,-1},{111,104,55,130,0},{114,104,147,70,-1},
    {147,70,197,80,1},{197,80,194,80,-1},{194,80,171,137,-1},
    {171,137,124,163,-1},{124,163,58,130,1},{58,130,55,130,1},
    {114,104,117,104,-1},{117,104,171,137,-1}
};
static int offset_at(int delta,int i,int length){
    return (delta*i+(delta<0?-length/2:length/2))/length;
}
static void boardwalk(int x,int z){
    if((unsigned)(x-ox)>=16 || (unsigned)(z-oz)>=16)return;
    int old=block(x,4,z);
    if((old==ORE||old==CRYSTAL)&&block(x,3,z)==STONE)put_raw(x,3,z,old);
    put_raw(x,4,z,PLANK);
}
static void tunnel(int x0, int z0, int x1, int z1)
{
    if(!intersects(low(x0,x1)-2,low(z0,z1)-2,high(x0,x1)+2,high(z0,z1)+2))return;
    int dx=x1-x0, dz=z1-z0, n=high(mag(dx),mag(dz));
    int horizontal=mag(dx)>mag(dz);
    int prev_x=x0,prev_z=z0;
    for (int i=0; i<=n; ++i) {
        int x=x0+offset_at(dx,i,n), z=z0+offset_at(dz,i,n);
        for (int a=-2; a<=2; ++a) {
            int u=x+(horizontal?0:a), v=z+(horizontal?a:0);
            pier(u,v,5,mag(a)==2 ? 7 : 8,AIR);
        }
        boardwalk(x,z);
        /* A diagonal must share an edge, not just a corner. */
        if(x!=prev_x && z!=prev_z)boardwalk(horizontal?x:prev_x,horizontal?prev_z:z);
        prev_x=x;prev_z=z;
        if ((i&15)==8) put_raw(x,8,z,CRYSTAL);
    }
}

static void vault(int cx, int cz, int r)
{
    if(!intersects(cx-r,cz-r,cx+r,cz+r))return;
    for (int dz=-r; dz<=r; ++dz) for (int dx=-r; dx<=r; ++dx) {
        int x=cx+dx, z=cz+dz, d=sq(dx)+sq(dz);
        if (d>r*r) continue;
        int ceiling=low(height_at(x,z)-2, 7+(r*r-d)*8/(r*r));
        pier(x,z,5,ceiling,AIR);
        if (d>(r-2)*(r-2) && mag(dx)>2 && mag(dz)>2 && block(x,4,z)!=PLANK) {
            unsigned a=mix_at(x,z,151);
            if ((a&15u)==1) pier(x,z,5,low(ceiling,6+(int)((a>>8)&3)),CRYSTAL);
            if ((a&7u)==2) put_raw(x,4,z,ORE);
        }
    }
    for (int i=-1; i<=1; i+=2) for (int j=-1; j<=1; j+=2) {
        int x=cx+i*(r/2), z=cz+j*(r/2);
        if(block(x,4,z)==PLANK)continue;
        pier(x,z,5,low(height_at(x,z)-2,13),BASALT);
        put_raw(x,7,z,CRYSTAL);
    }
}

static void descent(int x, int z)
{
    if(!intersects(x-3,z-30,x+3,z))return;
    for (int step=0; step<=30; ++step) {
        int f=19-step/2, k=z-step;
        for (int a=-2; a<=2; ++a) {
            if(f!=4 || block(x+a,f,k)!=PLANK)
                put_raw(x+a,f,k,!a?PLANK:mag(a)==1?BRICK:STONE);
            pier(x+a,k,f+1,step<4 ? height_at(x+a,k) : f+5,AIR);
        }
        if (step%6==3) for (int a=-3; a<=3; a+=6) {
            pier(x+a,k,f+1,f+4,WOOD);
            put_raw(x+a,f+3,k,CRYSTAL);
            pier(x+a,k-1,f+1,f+2,ORE);
        }
    }
    /* Exposed mineral seam just inside the entrance. */
    for (int i=5; i<=9; ++i) {
        put_raw(x+3,20-i/2,z-i,ORE);
        put_raw(x-3,21-i/2,z-i,(i==7 || i==8) ? CRYSTAL : STONE);
    }
}

static void underworld(void)
{
    for(unsigned i=0;i<sizeof passages/sizeof passages[0];i++){
        const struct Passage *p=passages+i;
        tunnel(p->x0,p->z0,p->x1,p->z1);
    }
    vault(124,163,12);
    vault(171,137,10);
    vault(147,70,13);
    for (int i=0; i<3; ++i) {
        int x=mines[i][0], z=mines[i][1];
        vault(x,z-30,9);
        descent(x,z);
    }
}

/* Only visit short runs near the camera. The renderer checks the live
   floor before drawing so a mined board never leaves a floating sign. */
void mine_marks(void){
    int x=(int)g.x,z=(int)g.z;
    if(x>=256 || z>=256){frontier_marks();return;}
    if(g.y>34)return;
    for(int i=0;i<3;i++){
        int a=mines[i][0],b=mines[i][1],t=b-z;
        if(mag(a-x)>17 || t< -17 || t>47)continue;
        for(int k=high(0,t-17);k<=low(30,t+17);k++){
            int flags=((k&1)?TRAIL_EDGE:0)|(k%6==2||k==30?TRAIL_ARROW:0);
            if(k%6==3)flags|=TRAIL_RISE;
            if(flags)trail_mark(a,19-k/2,b-k,0,1,flags);
        }
    }
    if(g.y>17)return;
    for(unsigned i=0;i<sizeof passages/sizeof passages[0];i++){
        const struct Passage *p=passages+i;
        int dx=p->x1-p->x0,dz=p->z1-p->z0,n=high(mag(dx),mag(dz));
        if(x<low(p->x0,p->x1)-17||x>high(p->x0,p->x1)+17||
           z<low(p->z0,p->z1)-17||z>high(p->z0,p->z1)+17)continue;
        for(int k=3;k<n-1;k+=6){
            int dir=p->exit?p->exit:(2*k<n?-1:1);
            int ax=mag(dx)*3>=n?(dx<0?-dir:dir):0;
            int az=mag(dz)*3>=n?(dz<0?-dir:dir):0;
            trail_mark(p->x0+offset_at(dx,k,n),4,p->z0+offset_at(dz,k,n),ax,az,TRAIL_ARROW);
        }
    }
}

static void conifer(int x, int z, int h, int pine)
{
    int top=h+(pine?7:5);
    if (top+1>=HEIGHT) return;
    for (int y=h+3; y<=top; ++y) {
        int r=pine ? (y==top?0:(y<h+5?2:1)) : (y==top?1:2);
        for (int i=-r; i<=r; ++i) for (int j=-r; j<=r; ++j) {
            if (r==2 && mag(i)+mag(j)==4) continue;
            if (y>height_at(x+i,z+j)) put_raw(x+i,y,z+j,LEAF);
        }
    }
    pier(x,z,h+1,top-1,WOOD);
}

static void palm(int x,int z,int lean)
{
    int h=height_at(x,z);
    pier(x,z,h+1,h+4,WOOD);
    x+=lean;
    pier(x,z,h+4,h+7,WOOD);
    put_raw(x,h+8,z,LEAF);
    for(int d=-1;d<=1;d+=2)for(int k=1;k<=4;k++){
        int row=h+(k<=2?8:k==3?7:6);
        put_raw(x+k*d,row,z,LEAF);
        put_raw(x,row,z+k*d,LEAF);
        if(k<=2){
            put_raw(x+k*d,h+7,z+1,LEAF);
            put_raw(x-1,h+7,z+k*d,LEAF);
        }
    }
}

static void fir(int x,int z)
{
    int h=height_at(x,z);
    conifer(x,z,h,1);
    for(int i=-2;i<=2;i++)for(int j=-2;j<=2;j++){
        int r=high(mag(i),mag(j));
        if(mag(i)+mag(j)<4)put_raw(x+i,h+(r==2?5:r==1?7:8),z+j,SNOW);
    }
}

static void forest(void)
{
    for (int z=5; z<ISLAND-10; z+=7) for (int x=5; x<ISLAND-10; x+=7) {
        if(!intersects(x-2,z-2,x+5,z+5)) continue;
        unsigned r=mix_at(x,z,441);
        int i=x+(r&3), j=z+((r>>2)&3);
        int h=height_at(i,j);
        int b=island_sample(i,j)>>8;
        if (b!=GRASS && b!=SNOW) continue;
        if (i>=106 && i<=151 && j>=119 && j<=174) continue;
        if (sq(i-128)+sq(j-188)<sq(19)) continue;
        int close=0;
        for (int m=0; m<3; ++m) {
            if (mag(i-mines[m][0])<7 && mag(j-mines[m][1])<9) close=1;
        }
        if (close) continue;
        int density=field(i,j,5)>0 ? 4 : 2;
        if (sq(i-169)+sq(j-92)<sq(34)) density=7;
        if ((int)((r>>6)&7)>=density) continue;
        conifer(i,j,h,b==SNOW || (r&32u));
    }
    if(!intersects(110,127,152,176))return;
    if(region==1){
        palm(120,137,-1);palm(135,137,1);
        palm(144,156,1);palm(117,167,-1);
    }else if(region==2){
        fir(120,136);fir(135,136);fir(143,134);fir(122,168);
    }else{
        conifer(121,135,height_at(121,135),0);
        conifer(138,136,height_at(138,136),1);
        conifer(143,133,height_at(143,133),0);
    }
}

/* Route across the tidal basin. The grade changes at most one tile at
   a time, including at each landing. */
static void crossing(void)
{
    for (int z=134; z<=178; ++z) {
        int x=128+(int)(6*rsin(.0714f*(z-134)));
        int h=19-low(4,low(z-134,178-z)/3);
        for (int i=-2; i<=2; ++i) {
            int y=height_at(x+i,z);
            if (y>h) pier(x+i,z,h+1,y,AIR);
            int edge=mag(i)==2;
            int tile=region==2?(edge?SNOW:BASALT):(edge?(region==1?WOOD:BRICK):PLANK);
            put_raw(x+i,h,z,tile);
            if ((z-134)%7==0 && mag(i)==2) {
                pier(x+i,z,low(y,h)+1,h+1,WOOD);
                put_raw(x+i,h+2,z,CRYSTAL);
            }
        }
    }
}

static void anchorage(void)
{
    /* Raised prow, tapered oak hull and a square sail with a brick stripe. */
    for(int i=-7;i<=7;i++){
        int w=mag(i)<=4?2:mag(i)<=6?1:0;
        for(int j=-w;j<=w;j++){
            int x=120+i,z=152+j;
            pier(x,z,14,15,WOOD);
            put_raw(x,16,z,PLANK);
            if(mag(i)>=5||mag(j)==w)put_raw(x,17,z,WOOD);
            if(i>=6||i== -7)put_raw(x,18,z,WOOD);
        }
    }
    pier(120,152,17,29,WOOD);
    for(int i=-5;i<=5;i++)put_raw(120+i,27,151,WOOD);
    for(int i=-4;i<=4;i++){
        int z=151-(mag(i)<3);
        pier(120+i,z,20,26,SNOW);
        put_raw(120+i,22,z,BRICK);
    }
    for(int i=1;i<=3;i++)put_raw(120-i,29,152,BRICK);
    /* Walkable jetty linking the palm cay to the bridge. */
    for(int x=136;x<=142;x++)for(int z=154;z<=155;z++){
        if(x==138||x==142)pier(x,z,height_at(x,z)+1,15,WOOD);
        put_raw(x,16,z,PLANK);
    }
}

static void frost_gate(void)
{
    for(int x=115;x<=127;x++)for(int z=150;z<=152;z++){
        int span=mag(x-121);
        int start=span>=5?height_at(x,z)+1:span>=3?23:25;
        int top=span>=5?26:28;
        pier(x,z,start,top,ICE);
        put_raw(x,top+1,z,SNOW);
    }
    for(int i=0;i<3;i++){
        int x=141+i*3,z=145+i*2,base=height_at(x,z),top=base+8+i*2;
        pier(x,z,base+1,top,ICE);
        pier(x-1,z,base+1,top-3,ICE);
        put_raw(x,top+1,z,SNOW);
    }
}

static void ruin(int x, int z, int height)
{
    if(!intersects(x-3,z-3,x+3,z+3))return;
    int h=height_at(x,z);
    for (int a=-3; a<=3; ++a) for (int b=-3; b<=3; ++b) {
        int y=height_at(x+a,z+b);
        if (y>h) pier(x+a,z+b,h+1,y,AIR);
        pier(x+a,z+b,low(y+1,h),h,BRICK);
    }
    for (int i=-2; i<=2; i+=4) {
        pier(x+i,z-2,h+1,h+height,BRICK);
        pier(x+i,z+2,h+1,h+height/2+i/2,BASALT);
        put_raw(x+i,h+height-1,z-2,CRYSTAL);
    }
    for (int i=-3; i<=3; ++i) put_raw(x+i,h+height+1,z-2,BASALT);
    put_raw(x,h+height+2,z-2,EMBER);
    put_raw(x,h+1,z,CRYSTAL);
}

static void crown(void)
{
    /* The inner radius of ten remains open for combat. */
    for (int x=-12; x<=12; ++x) for (int z=-12; z<=12; ++z) {
        int d=sq(x)+sq(z);
        if (d>144) continue;
        int ring=d>=90 || (d>=25 && d<37);
        int id=ring ? BASALT : BRICK;
        if (d==0 || (ring && (!x || !z))) id=CRYSTAL;
        put_raw(128+x,19,188+z,id);
    }
    static const signed char pillars[][2]={{-11,0},{11,0},{-8,8},{8,8},{-8,-8},{8,-8}};
    for (int i=0; i<6; ++i) {
        int x=128+pillars[i][0], z=188+pillars[i][1];
        int top=i<2?27:(i<4?29:24);
        pier(x,z,20,top,BASALT);
        put_raw(x,top-1,z,CRYSTAL);
        put_raw(x,top+1,z,EMBER);
    }
}

unsigned island_sample(int x,int z){
    int h=height_at(x,z);
    int coast=sq(x-128)+sq(z-148)<sq(46);
    int ice=(z<46 && x>158 && x<225) ||
            (coast && region==2 && (h==SEA-1 || x<120 || x>138));
    if(h<SEA)return ((ice?ICE:WATER)<<8)|(SEA+1);
    int arid=sq(x-52)+sq(z-140)<2350+650*field(x,z,4);
    int frost=h>=29 || (x>179 && x<236 && z>29 && z<79 && h>18);
    int id=frost ? SNOW : (arid || h<=SEA+1 ? SAND : GRASS);
    if(coast && region==1 && h<=20)id=SAND;
    if(coast && region==2)id=SNOW;
    return (id<<8)|(h+1);
}
void generate(int preset, unsigned seed){
    region=(unsigned)preset<3?preset:0;
    world_seed=seed ^ ((unsigned)region*0x9e3779b9u);
    for(int z=0;z<ISLAND;z++)for(int x=0;x<ISLAND;x++)ground[z][x]=0;
    frontier_init(region,seed);
    pages_reset();
}
void island_chunk(int x0,int z0){
    ox=x0;oz=z0;
    for(int z=oz;z<oz+16;z++)for(int x=ox;x<ox+16;x++)column(x,z);
    underworld();
    forest();
    if(intersects(125,134,137,178))crossing();
    if(region==1){if(intersects(112,148,142,155))anchorage();}
    else if(region==2){if(intersects(115,145,148,152))frost_gate();}
    else {ruin(116,151,7);ruin(146,159,5);}
    ruin(226,174,6);ruin(61,128,8);
    if(intersects(116,176,140,200))crown();
}
