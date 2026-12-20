#include "strata.h"
#include "hud_font.h"

/* The LCD owns only a few rows at a time. The coordinates used by all
   drawing primitives are absolute, including the glyph baseline. */
typedef struct { uint16_t *dst; int top, end; } Strip;
enum {
    INK=0x08e6, SLATE=0x11e9, LINE=0x332e, PAPER=0xffde, MINT=0x77b7,
    GOLD=0xff31, HOT=0xfb4c, LITE=0xb6fa, MUTE=0x7411, SKY=0x5e7f,
    DEEP=0x0884, TIDE=0x124b, REEF=0x13af, COPPER=0xbccc, GLINT=0x55d4
};
typedef struct { const char *cn,*en; } Text;
#define TR(cn,en) (s->english?(en):(cn))
static const char *localize(const Game *s,Text str){return TR(str.cn,str.en);}
static const Text maps[]={
    {"潮汐海湾","Tidal Bay"},{"沉星群岛","Star Isles"},{"高台峡海","High Fjord"}
};
static const Text names[]={
    {"空气","Air"},{"草地","Grass"},{"泥土","Dirt"},{"石块","Stone"},
    {"沙子","Sand"},{"海水","Water"},{"原木","Log"},{"树叶","Leaves"},
    {"积雪","Snow"},{"矿石","Ore"},{"石砖","Brick"},{"水晶","Crystal"},
    {"木板","Plank"},{"余烬","Ember"},{"寒冰","Ice"},{"玄武岩","Basalt"}
};
static const uint16_t palette[]={
    0,0x85ca,0x91e5,0x9473,0xfe31,0x2dfd,0xbae6,0x4d0a,
    0xffdf,0xeccb,0xc4ce,0x5fbe,0xe50a,0xfaaa,0x9fdf,0x5a8e
};
static int limit(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static inline uint16_t half(unsigned a,unsigned b){
    return ((a&0xf7deu)+(b&0xf7deu))>>1;
}
static void fill(Strip t,int x,int y,int w,int h,int c,int tint){
    int x1=x+w,y1=y+h;
    if(x<0)x=0;
    if(x1>320)x1=320;
    if(y<t.top)y=t.top;
    if(y1>t.end)y1=t.end;
    if(x1<=x||y1<=y)return;
    for(int i=y;i<y1;i++){
        uint16_t *d=t.dst+320*(i-t.top)+x;
        if(tint==2)for(int k=x;k<x1;k++,d++)*d=c+((*d&0xc718u)>>3);
        else if(tint)for(int k=x;k<x1;k++,d++)*d=half(c,half(c,*d));
        else for(int k=x;k<x1;k++)*d++=(uint16_t)c;
    }
}
static inline void box2(Strip t,int x,int y,int w,int h,int c){fill(t,x,y,w,h,c,0);}
/* Two-pixel stepped corners and a one-pixel rim. Keep the bevel independent
   of strip boundaries so the same artwork works in stills and on the LCD. */
static void frame(Strip t,int x,int y,int w,int h,int face,int rim,int tint){
    if(y>=t.end||y+h<=t.top)return;
    fill(t,x+1,y+1,w-2,h-2,face,tint);
    box2(t,x+2,y,w-4,1,rim);
    box2(t,x+2,y+h-1,w-4,1,rim);
    for(int i=0;i<2;i++){
        int a=i?x+w-1:x,b=i?a-1:a+1;
        box2(t,a,y+2,1,h-4,rim);
        box2(t,b,y+1,1,1,rim);box2(t,b,y+h-2,1,1,rim);
    }
}
static void card(Strip t,int x,int y,int w,int h){
    if(y>=t.end||y+h<=t.top)return;
    frame(t,x,y,w,h,h>=38?INK:DEEP,LINE,h>=38?2:1);
    if(h>=38){
        box2(t,x+4,y,w-8,1,GLINT);
        box2(t,x+4,y+h-1,w-8,1,REEF);
        for(int i=0;i<2;i++){
            int a=i?x+w-13:x+3;
            box2(t,a,y,10,1,GOLD);
            box2(t,a,y+h-1,10,1,COPPER);
        }
    }
}
static void focus(Strip t,int x,int y,int w,int h){
    if(y>=t.end||y+h<=t.top)return;
    frame(t,x,y,w,h,DEEP,GOLD,0);
    frame(t,x+2,y+2,w-4,h-4,TIDE,REEF,0);
    box2(t,x+4,y+2,w-8,1,GLINT);
    box2(t,x+3,y,8,1,PAPER);
    box2(t,x+w-11,y+h-1,8,1,PAPER);
}
static void arrow(Strip t,int x,int y,int dir,int c){
    for(int i=0;i<4;i++)box2(t,x+i*dir,y+i,1,7-i*2,c);
}
static int width(const char *s){
    int n=0;
    for(;*s;++s){
        unsigned char c=(unsigned char)*s;
        if(c<128||c>=192)n+=c>=224?14:7;
    }
    return n;
}
static int glyph(unsigned code){
    int l=0,r=(int)(sizeof han_codes/sizeof *han_codes);
    while(l<r){
        int i=(l+r)>>1;
        if(han_codes[i]==code)return 95+i;
        if(han_codes[i]<code)l=i+1;else r=i;
    }
    return '?' - 32;
}
static void text_scaled(Strip t,int x,int y,const char *s,int color,int twice){
    int height=14<<twice;
    if(y>=t.end||y+height<=t.top)return;
    const unsigned char *p=(const unsigned char *)s;
    int top=y<t.top?t.top-y:0,end=y+height>t.end?t.end-y:height;
    while(*p && x<320){
        int w=7,id;
        unsigned code=*p++;
        if(code>=224 && code<240 && p[0] && p[1]){
            id=glyph(((code&15)<<12)|((p[0]&63)<<6)|(p[1]&63));
            p+=2;w=14;
        }else if(code>=192 && code<224 && *p){
            id=glyph(((code&31)<<6)|(*p++&63));
        }else id=(code>=32 && code<=126)?(int)code-32:'?'-32;
        for(int row=top;row<end;row++){
            unsigned a=masks[id][row>>twice];
            if(!a)continue;
            uint16_t *d=t.dst+(y+row-t.top)*320;
            for(int i=x;a;i+=1+twice,a>>=2){
                if(!(a&3))continue;
                for(int j=i;j<=i+twice;j++){
                    if((unsigned)j>=320)continue;
                    unsigned v=d[j];
                    d[j]=(a&3)==3?color:(a&3)==2?half(color,half(color,v)):half(v,half(color,v));
                }
            }
        }
        x+=w<<twice;
    }
}
static void label(Strip t,int x,int y,const char *s,int color){
    text_scaled(t,x,y,s,color,0);
}
static void center(Strip t,int x,int y,const char *s,int c){
    if(y<t.end && y+14>t.top)label(t,x-width(s)/2,y,s,c);
}
static int num(Strip t,int x,int y,int value,int color){
    char buf[12];int i=11;
    buf[i]=0;
    unsigned v=value<0?0:(unsigned)value;
    do{buf[--i]=(char)('0'+v%10);v/=10;}while(v);
    label(t,x,y,buf+i,color);
    return x+7*(11-i);
}
static void cube(Strip t,int x,int y,int n){
    int c=palette[n];
    box2(t,x,y+3,12,9,c);
    box2(t,x+8,y+3,4,9,half(c,INK));
    box2(t,x,y,12,3,half(c,PAPER));
    if(n==GRASS)box2(t,x,y+7,8,5,palette[DIRT]);
    if(n==ORE||n==CRYSTAL)box2(t,x+2,y+4,3,3,PAPER);
    if(n==WOOD){box2(t,x+3,y+1,5,1,c);box2(t,x+4,y+5,2,7,half(c,INK));}
    if(n==PLANK||n==BRICK)for(int i=5;i<=9;i+=4)box2(t,x,y+i,8,1,half(c,INK));
    if(n==WATER||n==ICE){box2(t,x+1,y+6,3,1,SKY);box2(t,x+4,y+5,2,1,PAPER);}
    if(n==LEAF){box2(t,x+2,y+3,3,2,half(c,PAPER));box2(t,x+4,y+8,3,2,half(c,INK));}
}
/* Native 5 by 7 readouts stay legible without a full-width information bar. */
static int tiny(Strip t,int x,int y,char c,int color){
    static const uint8_t digits[10][7]={
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14}
    };
    static const uint8_t extra[][7]={
        {17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
        {31,16,16,30,16,16,16},{30,17,17,30,16,16,16},{15,16,16,14,1,1,30},
        {16,16,16,16,16,16,31},{30,17,17,30,17,17,30},{30,17,17,30,20,18,17},
        {0,0,0,14,0,0,0},{0,0,0,0,0,12,12},{14,17,17,17,17,17,14}
    };
    const uint8_t *rows;
    if(c>='0' && c<='9')rows=digits[c-'0'];
    else{
        static const char keys[]="XYZFPSLBR-.O";
        unsigned j=0;
        while(keys[j] && keys[j]!=c)j++;
        if(!keys[j])return x+4;
        rows=extra[j];
    }
    for(int j=0;j<7;j++){
        if(y+j<t.top||y+j>=t.end)continue;
        uint16_t *d=t.dst+(y+j-t.top)*320;
        for(int i=0;i<5;i++)if((rows[j]&(16>>i))&&(unsigned)(x+i)<320)d[x+i]=color;
    }
    return x+(c=='.'?4:6);
}
static int small_value(Strip t,int x,int y,int n,int c){
    n=limit(n,0,9999);
    int d=n>=1000?1000:n>=100?100:n>=10?10:1;
    for(;d;d/=10)x=tiny(t,x,y,(char)('0'+(n/d)%10),c);
    return x;
}
static void icon(Strip t,int x,int y,int n,int c){
    static const uint8_t art[][9]={
        {0,54,127,127,127,62,28,8,0}, /* health */
        {2,12,54,127,127,127,62,54,0}, /* rations */
        {31,6,13,25,49,96,64,0,0}, /* pick */
        {16,24,20,18,127,18,20,24,16}, /* bow */
        {54,127,62,62,62,62,62,0,0}, /* armour */
        {8,42,28,127,28,42,8,0,0}, /* sun */
        {12,24,48,48,49,63,30,0,0}, /* moon */
        {8,28,54,99,54,28,8,0,0}, /* altar */
        {3,7,14,28,88,48,40,68,0}, /* sword */
        {6,15,15,6,12,24,48,96,64}, /* staff */
        {8,42,43,43,63,95,63,30,0} /* hand */
    };
    if(y+9<=t.top||y>=t.end)return;
    for(int j=0;j<9;j++){
        if(y+j<t.top||y+j>=t.end)continue;
        uint16_t *d=t.dst+(y+j-t.top)*320;
        for(int i=0;i<7;i++)if((art[n][j]&(64>>i)) && (unsigned)(x+i)<320)d[x+i]=c;
    }
}
static const char *message(const Game *s){
    static const struct { const char *key; Text text; } lines[]={
        {"EDIT LIMIT 4096",{"已达方块改动上限","World edit limit reached"}},
        {"WORLD FLOOR",{"无法挖穿地底","Cannot dig through bedrock"}},
        {"CRAFT A PICK",{"需要先合成石镐","Craft a pick first"}},
        {"EMPTY SLOT",{"这种方块已用完","No blocks left in this slot"}},
        {"CHECK MATERIALS",{"请检查材料与装备","Check materials and gear"}},
        {"CRAFTED",{"合成成功","Crafted"}},
        {"A AGAIN TO REPLACE SAVE",{"再按 A 覆盖存档","Press A again to replace save"}},
        {"STORM CROWN AWAKENS",{"风冠巨龙苏醒了","Storm Crown awakens"}},
        {"FOOD GATHERED",{"获得食物","Food collected"}},
        {"ORE +2",{"矿石 +2","Ore +2"}},
        {"WOOD +2",{"原木 +2","Logs +2"}},
        {"CRYSTAL +2",{"水晶 +2","Crystals +2"}},
        {"CROWN DOWN  CRYSTAL+12",{"击败巨龙   水晶 +12","Dragon defeated   Crystals +12"}},
        {"ARC SHOT",{"晶弓射击","Crystal shot"}},
        {"BAG FULL",{"背包已满","Bag full"}},
        {"DROPS FULL",{"地上物品已满","Too many items on the ground"}},
        {"PICKED UP",{"已拾取","Picked up"}},
        {"IRON SWORD",{"已切换到铁剑","Iron sword equipped"}},
        {"EMBER STAFF",{"已切换到火杖","Ember staff equipped"}},
        {"CRYSTAL BOW",{"已切换到晶弓","Crystal bow equipped"}},
        {"MINING",{"已切换到采矿","Mining mode"}},
        {"NO WEAPON",{"按 Y 合成武器","Press Y to craft a weapon"}},
        {"BOSS DEFEATED",{"已击败风冠巨龙","Storm Crown defeated"}}
    };
    for(unsigned i=0;i<sizeof lines/sizeof *lines;i++){
        const char *a=s->msg,*b=lines[i].key;
        while(*a && *a==*b){a++;b++;}
        if(!*a&&!*b)return localize(s,lines[i].text);
    }
    return s->msg;
}
static void toast(Strip t,const Game *s,int y){
    if(s->toast<=0||y>=t.end||y+20<=t.top)return;
    const char *msg=message(s);
    int w=width(msg)+20;
    card(t,160-w/2,y,w,20);
    center(t,160,y+3,msg,GOLD);
}
static void fps(Strip t,const Game *s){
    int y=s->screen==TOUR?5:19;
    if(t.top>=y+12||t.end<=y)return;
    fill(t,259,y,56,12,INK,1);
    int night=s->day>.52f && s->day<.98f;
    y+=2;
    icon(t,262,y,night?6:5,night?SKY:GOLD);
    int rate=limit(s->rate,0,999);
    if(rate)small_value(t,rate<100?278:272,y,rate/10,PAPER);
    else {tiny(t,272,y,'-',MUTE);tiny(t,278,y,'-',MUTE);}
    tiny(t,284,y,'.',PAPER);
    tiny(t,288,y,rate?(char)('0'+rate%10):'-',rate?PAPER:MUTE);
    tiny(t,295,y,'F',MINT);tiny(t,301,y,'P',MINT);tiny(t,307,y,'S',MINT);
}
static void brand(Strip t,const Game *s){
    if(t.top>=66)return;
    const char *name=TR("我的世界","Minecraft");
    /* The far ridge sits behind the wordmark. A second, stepped silhouette
       of the islands separates the title and its subtitle. */
    static const uint8_t ridge[36]={
        6,8,12,15,18,14,10,8,10,6,4,7,9,12,9,5,4,2,
        3,5,8,5,4,7,9,12,8,10,14,18,21,16,12,14,9,6
    };
    if(t.top<41){
        box2(t,13,8,144,32,SLATE);
        box2(t,13,19,144,21,TIDE);
        for(int i=0;i<36;i++){
            int x=13+i*4,h=ridge[i];
            box2(t,x,40-h,4,h,LINE);
            box2(t,x,40-(h>>1),4,h>>1,INK);
        }
        box2(t,18,13,1,3,GOLD);box2(t,17,14,3,1,GOLD);
        box2(t,150,11,1,3,MINT);box2(t,149,12,3,1,MINT);
        text_scaled(t,86-width(name),12,name,DEEP,1);
        text_scaled(t,85-width(name),10,name,PAPER,1);
    }
    center(t,85,42,TR("风脊群岛 · 非官方","Strata · Unofficial"),MINT);
    box2(t,21,61,55,1,REEF);box2(t,94,61,55,1,REEF);
    box2(t,66,61,12,1,COPPER);box2(t,92,61,12,1,COPPER);
    icon(t,82,58,7,GOLD);box2(t,85,61,1,1,PAPER);
}
static void option(Strip t,int x,int y,int w,const char *name,int selected,int enabled){
    if(y>=t.end||y+19<=t.top)return;
    if(selected){focus(t,x,y,w,19);arrow(t,x+8,y+6,1,GOLD);}
    label(t,x+20,y+2,name,selected?GOLD:(enabled?PAPER:MUTE));
}
static void menu_icon(Strip t,int x,int y,int n,int color){
    static const uint16_t art[][9]={
        {256,316,450,479,257,257,130,68,56},     /* return */
        {3,7,14,28,312,240,96,176,264},          /* blade */
        {16,108,387,325,313,273,145,82,28},      /* facets */
        {0,16,56,108,198,387,511,0,238},         /* peaks */
        {0,238,273,273,273,273,273,238,16},      /* book */
        {0,128,224,248,254,248,224,128,0},       /* tour */
        {124,146,273,511,273,511,273,146,124},   /* globe */
        {16,56,124,16,0,16,124,56,16},           /* up / down */
        {0,0,68,198,455,198,68,0,0}              /* left / right */
    };
    if(y+9<=t.top||y>=t.end)return;
    for(int j=0;j<9;j++){
        if(y+j<t.top||y+j>=t.end)continue;
        uint16_t *d=t.dst+(y+j-t.top)*320+x;
        for(int i=0;i<9;i++)if(art[n][j]&(256>>i))d[i]=color;
    }
}
static void menu_card(Strip t,const Game *s){
    static const Text list[]={
        {"继续旅程","Continue"},{"生存模式","New Survival"},{"创造模式","New Creative"},
        {"",""},{"冒险指南","Field Guide"},{"自动演示","Auto tour"},{"语言  English","Language  中文"}
    };
    card(t,10,5,150,230);
    brand(t,s);
    for(int i=0;i<7;i++){
        int y=67+20*i,sel=s->cursor==i;
        if(y>=t.end||y+19<=t.top)continue;
        int enabled=i||s->restore;
        if(sel)focus(t,15,y,140,19);
        int color=sel?GOLD:enabled?MINT:MUTE;
        menu_icon(t,23,y+5,i,color);
        if(i==3){
            arrow(t,47,y+6,-1,color);
            center(t,94,y+2,localize(s,maps[s->slot]),color);
            arrow(t,140,y+6,1,color);
        }else{
            label(t,40,y+2,localize(s,list[i]),sel?GOLD:enabled?PAPER:MUTE);
            if(sel)arrow(t,143,y+6,1,GOLD);
        }
    }
    if(s->toast>0)toast(t,s,212);
    else if(t.end>209){
        box2(t,17,210,136,1,LINE);
        menu_icon(t,18,218,7,MINT);menu_icon(t,68,218,8,MINT);
        label(t,30,215,TR("选择","Pick"),LITE);
        label(t,80,215,TR("地图","Map"),LITE);
        label(t,114,215,"A",GOLD);
        label(t,125,215,TR("确认","OK"),PAPER);
    }
}
static void guide(Strip t,const Game *s){
    static const Text rows[]={
        {"左摇杆移动   右摇杆观察   A 跳跃或上浮","LS move   RS look   A jump or swim up"},
        {"X 采掘或近战   B 放置   LB RB 换方块","X mine/hit   B place   LB/RB swap block"},
        {"按下右摇杆 RS 切换武器   RT 使用武器","Click RS to cycle weapons   RT to use"},
        {"Y 背包合成   LT 进食   START 暂停","Y bag/craft   LT eat   START pause"},
        {"创造模式 L3 飞行   A 上升   LT 下降","Creative   L3 fly   A up   LT down"},
        {"原木制木板   两板三石合成石镐","Pick recipe   2 planks and 3 stones"},
        {"出生点左前方矿洞   入口 X114 Z134","Mine left of spawn at X114 Z134"},
        {"下阶采水晶做弓   击败野兽获得物资","Mine crystals for a bow. Hunt for loot."},
        {"沿长桥前往祭坛   击败风冠巨龙","Cross the bridge. Defeat Storm Crown."},
        {"金色菱形指向祭坛   位置 X128 Z188","Gold marker   Altar at X128 Z188"}
    };
    card(t,10,8,300,224);
    label(t,22,15,TR("冒险指南","Field Guide"),MINT);
    label(t,238,15,TR("B 返回","B Back"),GOLD);
    box2(t,22,35,276,1,LINE);
    for(int i=0;i<10;i++){
        int y=41+i*18+(i>4?8:0);
        label(t,22,y,localize(s,rows[i]),i<5?LITE:i==9?GOLD:PAPER);
    }
    box2(t,22,133,276,1,LINE);
}
static void inventory(Strip t,const Game *s){
    static const Text result[]={
        {"木板 x4","Planks x4"},{"石镐","Pickaxe"},{"晶弓","Crystal bow"},
        {"矿甲","Armor"},{"石砖 x4","Bricks x4"},{"食物","Food"},
        {"铁剑","Iron sword"},{"火杖","Ember staff"}
    };
    static const int ing[8][4]={{WOOD,1,0,0},{PLANK,2,STONE,3},{PLANK,3,CRYSTAL,2},
                                 {ORE,5,LEAF,2},{STONE,2,0,0},{LEAF,3,0,0},
                                 {ORE,2,PLANK,1},{CRYSTAL,3,ORE,2}};
    card(t,11,8,298,224);
    box2(t,14,11,292,21,SLATE);
    menu_icon(t,21,17,2,GOLD);
    label(t,37,15,TR("背包","Bag"),PAPER);label(t,82,15,TR("左右 切换方块","L/R Switch block"),LITE);
    label(t,247,15,TR("B 返回","B Back"),GOLD);
    if(t.top<57 && t.end>34)for(int n=1;n<=15;n++){
        int x=18+(n-1)*19;
        int sel=s->selected==n;
        frame(t,x,35,18,19,sel?TIDE:DEEP,sel?GOLD:LINE,0);
        if(sel)box2(t,x+4,53,10,2,GOLD);
        cube(t,x+3,38,n);
        if(!s->bag[n]&&!s->creative)fill(t,x+3,38,12,12,INK,1);
    }
    label(t,21,58,localize(s,names[s->selected]),GOLD);
    label(t,78,58,"x",LITE);num(t,88,58,s->bag[s->selected],PAPER);
    label(t,201,58,TR("食物","Food"),LITE);num(t,236,58,s->food,PAPER);
    box2(t,14,78,292,21,SLATE);
    box2(t,20,78,280,1,LINE);
    label(t,21,83,TR("合成","Craft"),MINT);label(t,112,83,TR("材料   持有/所需","Materials   Have/Need"),LITE);
    int cursor=limit(s->cursor,0,7),first=limit(cursor-3,0,2);
    num(t,66,83,cursor+1,LITE);label(t,74,83,"/8",LITE);
    box2(t,303,101,2,108,LINE);
    box2(t,303,101+first*14,2,80,MINT);
    for(int i=first;i<first+6;i++){
        int y=101+(i-first)*18;
        if(y>=t.end||y+18<=t.top)continue;
        int sel=cursor==i;
        int done=(i==1 && s->pick)||(i==2 && s->bow)||(i==3 && s->armor)||
                 (i==6 && s->sword)||(i==7 && s->staff);
        if(sel){
            focus(t,16,y,284,18);
            arrow(t,21,y+5,1,GOLD);
        }else if(i&1)box2(t,17,y,282,18,0x0947);
        label(t,29,y+2,localize(s,result[i]),sel?GOLD:PAPER);
        if(done){
            int active=i==3||(i==1&&s->weapon==0)||(i==2&&s->weapon==2)||
                       (i==6&&s->weapon==1)||(i==7&&s->weapon==3);
            label(t,112,y+2,active?TR("已装备","Equipped"):TR("已拥有","Owned"),MINT);
            if(!active)label(t,202,y+2,TR("RS 切换","RS Switch"),LITE);
            continue;
        }
        for(int j=0;j<2;j++){
            int n=ing[i][2*j],need=ing[i][2*j+1],x=112+95*j;
            if(!n)continue;
            int color=s->bag[n]>=need?MINT:HOT;
            const char *name=localize(s,names[n]);
            label(t,x,y+2,name,PAPER);
            x=num(t,x+width(name)+4,y+2,s->bag[n],color);
            label(t,x,y+2,"/",LITE);num(t,x+8,y+2,need,LITE);
        }
    }
    if(s->toast>0)toast(t,s,210);
    else center(t,160,213,TR("上下 选择配方    A 合成","Up/Down Select recipe    A Craft"),GOLD);
}
static void overlay(Strip t,const Game *s){
    if(s->screen==PAUSE){
        card(t,78,39,164,162);
        center(t,160,49,TR("已暂停","Paused"),MINT);
        option(t,84,73,152,TR("继续游戏","Resume"),s->cursor==0,1);
        option(t,84,97,152,TR("冒险指南","Field Guide"),s->cursor==1,1);
        option(t,84,121,152,s->auto_walk?TR("关闭自动走","Stop auto-walk"):
               TR("开启自动走","Start auto-walk"),s->cursor==2,1);
        option(t,84,145,152,TR("保存并返回","Save and return"),s->cursor==3,1);
        option(t,84,169,152,TR("语言  English","Language  中文"),s->cursor==4,1);
    }else if(s->screen==LOADING){
        card(t,0,0,320,240);
        center(t,160,94,TR("风脊群岛","Strata"),GOLD);
        center(t,160,119,localize(s,maps[s->map]),PAPER);
        center(t,160,143,TR("正在生成地形","Generating terrain"),MINT);
    }else{
        int won=s->screen==VICTORY;
        card(t,66,76,188,88);
        center(t,160,91,won?TR("风冠巨龙已被击败","Storm Crown defeated"):
               TR("旅程中断","Journey interrupted"),won?GOLD:HOT);
        box2(t,89,117,142,1,LINE);
        center(t,160,133,won?TR("A 继续探索","A Keep exploring"):TR("A 回到出生点","A Respawn"),PAPER);
        if(won)toast(t,s,176);
    }
}
static void boss_bar(Strip t,const Game *s){
    if(t.top>=28)return;
    fill(t,107,5,106,23,INK,1);
    center(t,160,6,TR("风冠巨龙","Storm Crown"),GOLD);
    box2(t,110,21,100,4,LINE);
    box2(t,110,21,limit(s->boss*100/180,0,100),4,HOT);
}
static void stats(Strip t,const Game *s){
    if(t.top>=47)return;
    if(t.top<18){
        fill(t,5,5,83,12,INK,1);
        icon(t,8,7,0,HOT);
        for(int j=0;j<10;j++){
            int x=18+j*5;
            box2(t,x,8,4,5,LINE);
            int hp=limit(s->hp-10*j,0,10);
            if(hp)box2(t,x,8,(hp*4+9)/10,5,s->hp<30?HOT:MINT);
        }
        small_value(t,69,7,s->hp,PAPER);
        if(s->armor){
            fill(t,90,5,13,12,INK,1);
            icon(t,93,7,4,SKY);
        }
        /* Right-align the readout to avoid reserving four digits per axis
           while players are still near the harbour. */
        int p[3]={(int)s->x,(int)s->y,(int)s->z},w=6;
        for(int i=0;i<3;i++)w+=12+6*((p[i]>=10)+(p[i]>=100)+(p[i]>=1000));
        int x=312-w;
        fill(t,x-3,5,w+6,12,INK,1);
        for(int i=0;i<3;i++){
            x=tiny(t,x,7,"XYZ"[i],MINT);
            x=small_value(t,x,7,p[i],PAPER)+3;
        }
    }
    if(t.top<32){
        fill(t,5,19,27,12,INK,1);
        icon(t,8,21,1,GOLD);small_value(t,18,21,s->food,PAPER);
        int x=34;
        if(s->sword||s->bow||s->staff){
            fill(t,x,19,16,12,INK,1);
            tiny(t,x+2,21,'R',GOLD);tiny(t,x+8,21,'S',GOLD);x+=17;
        }
        const unsigned char gear[]={s->pick?2:10,8,3,9};
        static const uint16_t ink[]={GOLD,PAPER,MINT,HOT};
        const int owned[]={1,s->sword,s->bow,s->staff};
        for(int i=0;i<4;i++){
            if(!owned[i])continue;
            fill(t,x,19,13,12,INK,1);
            int equipped=s->weapon==i;
            icon(t,x+3,20,gear[i],equipped?ink[i]:MUTE);
            if(equipped)box2(t,x+1,29,11,2,GOLD);
            x+=14;
        }
    }
    if((s->under || s->air<11.95f) && t.end>33){
        fill(t,5,33,68,12,INK,1);
        tiny(t,8,35,'O',SKY);tiny(t,14,35,'2',SKY);
        box2(t,22,37,48,4,LINE);
        box2(t,22,37,limit((int)(s->air*4),0,48),4,s->air<4?HOT:SKY);
    }
    fps(t,s);
    if(s->battle && s->boss>0)boss_bar(t,s);
    else if(s->boss>0 && t.top<18){
        float dx=128.5f-s->x,dz=188.5f-s->z;
        float r=rcos(s->yaw),q=rsin(s->yaw);
        float side=dx*r-dz*q,front=dx*q+dz*r;
        float d=front+(side<0?-side:side)+.01f;
        int pos=front<0?(side<0?-29:29):(int)(29.f*side/d);
        fill(t,125,5,71,12,INK,1);
        box2(t,130,11,61,1,MUTE);
        for(int i=-2;i<=2;i++)box2(t,160+10*i,10,1,3,LITE);
        box2(t,160,6,1,4,PAPER);icon(t,157+pos,8,7,GOLD);
    }
}
static void quickbar(Strip t,const Game *s){
    if(t.end<=186)return;
    int n=s->selected;
    if(t.top<203){
        const char *name=localize(s,names[n]);
        int w=width(name)+16;
        frame(t,160-w/2,186,w,17,INK,LINE,1);
        center(t,160,187,name,s->creative||s->bag[n]?PAPER:HOT);
    }
    if(t.end<=204)return;
    for(int side=-1;side<=1;side++){
        int id=n+side;
        if(id<1)id=15;
        if(id>15)id=1;
        int x=160+side*30;
        int stocked=s->creative||s->bag[id];
        if(side){
            frame(t,x-12,209,25,26,INK,LINE,1);
            int key=x+(side<0?-29:16);
            frame(t,key,216,15,13,SLATE,LINE,0);
            tiny(t,key+2,219,side<0?'L':'R',MINT);tiny(t,key+8,219,'B',MINT);
        }else{
            if(stocked)focus(t,x-15,204,31,31);
            else frame(t,x-15,204,31,31,SLATE,HOT,0);
        }
        cube(t,x-6,side?211:208,id);
        if(!stocked)fill(t,x-6,side?211:208,12,12,INK,1);
        if(s->creative){
            box2(t,x-4,side?228:226,9,2,MINT);
        }else{
            int amount=s->bag[id],halfwidth=amount<10?2:amount<100?5:8;
            small_value(t,x-halfwidth,side?226:224,amount,stocked?PAPER:HOT);
        }
    }
    /* Show one relevant action at a time, away from the crosshair. */
    const char *hint=NULL;
    if(s->under)hint=TR("A 上浮","A Swim up");
    else if(s->hp<69 && s->food && !s->fly)hint=TR("LT 进食","LT Eat");
    else if(s->weapon==1)hint=TR("RT 铁剑","RT Sword");
    else if(s->weapon==2)hint=TR("RT 晶弓","RT Bow");
    else if(s->weapon==3)hint=TR("RT 火杖","RT Staff");
    else if(s->battle && (s->sword||s->bow||s->staff))hint=TR("RS 换武器","RS Switch");
    else if(s->fly)hint=TR("LT 下降","LT Descend");
    else if(s->auto_walk)hint=TR("自动行走","Auto-walk");
    else if(!s->bag[n]&&!s->creative)hint=TR("Y 背包","Y Bag");
    if(hint){
        fill(t,5,218,width(hint)+10,17,INK,1);
        label(t,10,219,hint,GOLD);
    }
    if(s->highlight){
        const char *material=localize(s,names[s->highlight]);
        int w=width(material)+24;
        fill(t,315-w,218,w,17,INK,1);
        tiny(t,321-w,223,'X',GOLD);label(t,334-w,219,material,PAPER);
    }
}
static void play(Strip t,const Game *s){
    if(s->hit>0){
        int w=limit((int)(s->hit*21),1,7);
        fill(t,0,0,320,w,HOT,1);fill(t,0,240-w,320,w,HOT,1);
        fill(t,0,w,w,240-w*2,HOT,1);fill(t,320-w,w,w,240-w*2,HOT,1);
    }
    stats(t,s);
    if(t.top<=126 && t.end>=114){
        int col=s->highlight?GOLD:PAPER;
        for(int i=-1;i<=1;i+=2){
            box2(t,159+4*i,119,4,3,INK);box2(t,159,119+4*i,3,4,INK);
            box2(t,159+4*i,120,3,1,col);box2(t,160,119+4*i,1,3,col);
        }
    }
    toast(t,s,161);
    quickbar(t,s);
}
void hud(uint16_t *dst,int y0,int lines,const Game *s){
    if(!dst||!s||y0<0||y0>=240||lines<=0)return;
    Strip t={dst,y0,lines<240-y0?y0+lines:240};
    if(s->warning>0 && (s->screen==PLAY||s->screen==TOUR) && y0<64 && y0+lines>41){
        const char *alert=TR("雷击  快离开光圈","LIGHTNING  Dodge out");
        int w=width(alert)+16;
        fill(t,160-w/2,42,w,18,0x294c,0);
        center(t,160,44,alert,PAPER);
        box2(t,160-w/2,60,(int)(w*s->warning),2,0xb51f);
    }
    if(s->screen==PLAY)play(t,s);
    else if(s->screen==TITLE)menu_card(t,s);
    else if(s->screen==INVENTORY)inventory(t,s);
    else if(s->screen==GUIDE)guide(t,s);
    else if(s->screen==TOUR){
        static const Text chapters[]={
            {"潮汐海湾","Tidal Bay"},{"古老帆船","Old Galleon"},{"冰山峡湾","Ice Fjord"},
            {"地下洞穴","Deep Caves"},{"远方探险","Wild Frontier"},{"巨龙决战","Dragon Battle"}
        };
        int chapter=limit(s->chapter,0,5);
        fps(t,s);
        if(t.top<23){
            const char *name=localize(s,chapters[chapter]);
            fill(t,5,5,width(name)+10,17,INK,1);
            label(t,10,6,name,MINT);
        }
        if(chapter==5)boss_bar(t,s);
        if(t.end>216){
            const char *hint=TR("自动演示   按任意键退出","Auto tour   Press any key to exit");
            fill(t,5,217,width(hint)+10,17,INK,1);
            label(t,10,218,hint,PAPER);
        }
    }
    else overlay(t,s);
}
