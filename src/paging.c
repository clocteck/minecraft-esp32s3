#include "minecraft.h"

/* 12x12 direct-mapped pages cover a 192x192 footprint. Only simulation
   and close terrain may fault pages in. Looking past the ring never evicts it. */
uint8_t *cells;
static int16_t page_id[PAGE_COUNT];
static int building=-1,writing_slot,live;
static unsigned loads;
static uint16_t cached_top[PAGE_COUNT][256];
static uint32_t distant[4][64*64];

static inline int key(int x,int z){return (z>>4)*(SIDE/16)+(x>>4);}
static inline int slot(int x,int z){return (z>>4)%PAGE_GRID*PAGE_GRID+(x>>4)%PAGE_GRID;}
static inline uint8_t *column(int index,int x,int z){
    return cells+index*PAGE_BYTES+((z&15)*16+(x&15))*(HEIGHT/2);
}
void pages_reset(void){
    for(int i=0;i<PAGE_COUNT;i++)page_id[i]=-1;
    for(int j=0;j<4;j++)for(int i=0;i<4096;i++)distant[j][i]=0;
    live=0;loads=0;building=-1;
}
int world_resident(void){return live;}
unsigned world_loads(void){return loads;}

static void populate(int x,int z,int i,int k){
    if(page_id[i]<0)live++;
    loads++;
    building=k;writing_slot=i;
    for(int n=0;n<256;n++)cached_top[i][n]=0;
    uint8_t *p=cells+i*PAGE_BYTES;
    for(int j=0;j<PAGE_BYTES;j++)p[j]=0;
    if(x<256&&z<256)island_chunk(x&~15,z&~15);
    else frontier_chunk(x&~15,z&~15);
    reapply_edits(k);
    page_id[i]=(int16_t)k;building=-1;
}
const uint8_t *world_column(int x,int z){
    if((unsigned)x>=SIDE || (unsigned)z>=SIDE)return NULL;
    int i=slot(x,z),k=key(x,z);
    if(building>=0)return k==building?column(writing_slot,x,z):NULL;
    if(page_id[i]!=k)populate(x,z,i,k);
    return column(i,x,z);
}
int block(int x,int y,int z){
    if((unsigned)y>=HEIGHT)return AIR;
    const uint8_t *p=world_column(x,z);
    return p?(p[y>>1]>>((y&1)*4))&15:AIR;
}
void put_raw(int x,int y,int z,int id){
    if((unsigned)x>=SIDE||(unsigned)z>=SIDE||(unsigned)y>=HEIGHT)return;
    int i=writing_slot;
    if(building>=0){
        if(key(x,z)!=building)return;
    }else{
        i=slot(x,z);
        if(page_id[i]!=key(x,z))populate(x,z,i,key(x,z));
        cached_top[i][(z&15)*16+(x&15)]=0;
    }
    unsigned shift=(y&1)*4;
    uint8_t *p=column(i,x,z)+(y>>1);
    *p=(*p&~(15u<<shift))|((id&15u)<<shift);
}
static inline unsigned sample_column(const uint8_t *p){
    for(int j=HEIGHT/2-1;j>=0;j--){
        unsigned v=p[j];
        if(v)return v>15?((v>>4)<<8)|(2*j+2):(v<<8)|(2*j+1);
    }
    return 0;
}
unsigned world_sample(int x,int z,int spacing){
    if((unsigned)x>=SIDE||(unsigned)z>=SIDE)return 0;
    int i=slot(x,z),k=key(x,z);
    if(page_id[i]==k||spacing<=2){
        if(page_id[i]!=k)populate(x,z,i,k);
        uint16_t *t=cached_top[i]+(z&15)*16+(x&15);
        if(!*t)*t=(uint16_t)sample_column(column(i,x,z));
        return *t;
    }
    /* The upper 22 bits are the full column identity. Ten bits hold the
       material and surface height, with zero reserved for an unused slot. */
    int s=spacing==4?2:spacing==8?3:spacing==16?4:5;
    unsigned tag=(((unsigned)z<<11)|x)<<10;
    uint32_t *cached=distant[s-2]+(((z>>s)&63)*64+((x>>s)&63));
    if((*cached&~1023u)!=tag||!*cached){
        unsigned v=x<256&&z<256?island_sample(x,z):frontier_sample(x,z);
        *cached=tag|((v>>8)<<6)|(v&63);
    }
    return ((*cached&960u)<<2)|(*cached&63);
}
/* Amortize the next row/column of pages as the player walks. */
void world_hint(int x,int z){
    static unsigned finger;
    for(int n=0;n<12;n++){
        int k=(int)(finger++%100);
        int px=(x&~15)+(k%10-5)*16,pz=(z&~15)+(k/10-5)*16;
        if((unsigned)px>=SIDE||(unsigned)pz>=SIDE)continue;
        if(page_id[slot(px,pz)]!=key(px,pz)){(void)world_column(px,pz);return;}
    }
}
