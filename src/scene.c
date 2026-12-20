#include "minecraft.h"
#include "softgpu.h"
static inline int clampi(int v,int hi){return v<0?0:v>hi?hi:v;}
/* Each chunk stores exposed rectangles only. Keep integer positions until
   after view rejection; a turn never invalidates the geometry. */
typedef struct {uint8_t x,y,z,du,dv,tag;} Rect;
typedef struct {int key;uint16_t count;uint8_t lo,hi,overflow;} Chunk;
static Chunk chunks[MESH_RING*MESH_RING];
uint8_t *cache_memory;
static uint8_t mask[6][8*8*HEIGHT];
static uint8_t local[10][10][HEIGHT+2];
static uint8_t near_set[SIDE/8][SIDE/8];
static int cave;
/* The interaction radius remains full detail. Only the transition from
   full voxels to the 2/4-block distant surface moves under sustained load. */
static int radius=NEAR_RADIUS,coarsen;
static unsigned ema,frames;
int scene_radius(void){return radius;}
void tune_scenery(unsigned busy_us){
    if(busy_us>120000)return;
    ema=ema?(7*ema+busy_us+4)/8:busy_us;
    if(++frames<12)return;
    frames=0;
    if(ema>54500){
        if(radius>36)radius-=2;
        else if(coarsen<2)coarsen++;
    }else if(ema<46500){
        if(coarsen)coarsen--;
        else if(radius<48)radius+=2;
    }
}
static unsigned base_colors[16];
static int sky_mode, nv,nt,bv,bt,printed;
static Bounds bounds;
static uint16_t rgb565(unsigned c){return ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31);}
static unsigned shade(unsigned c,int gain){
    return (((c&0xff00ffu)*gain>>8)&0xff00ffu)|(((c&0x00ff00u)*gain>>8)&0x00ff00u);
}
static unsigned blend(unsigned a,unsigned b,int t){
    return ((((a&0xff00ff)*(256-t)+(b&0xff00ff)*t)>>8)&0xff00ff) |
           ((((a&0x00ff00)*(256-t)+(b&0x00ff00)*t)>>8)&0x00ff00);
}
static int mini(int a,int b){return a<b?a:b;}
static int maxi(int a,int b){return a>b?a:b;}
static inline float magf(float f){return f<0?-f:f;}
static inline int mesh_slot(int cx,int cz){
    return (cz%MESH_RING)*MESH_RING+cx%MESH_RING;
}
void invalidate(int x,int z){
    for(int j=maxi(0,z-1)/8;j<=mini(SIDE-1,z+1)/8;j++)
    for(int i=maxi(0,x-1)/8;i<=mini(SIDE-1,x+1)/8;i++)chunks[mesh_slot(i,j)].key=-1;
}
static Chunk *bake(int cx,int cz,int slot);
void scene_reset(void){
    for(int i=0;i<MESH_RING*MESH_RING;i++)chunks[i].key=-1;
    sky_mode=-1;printed=0;ema=frames=0;radius=NEAR_RADIUS;coarsen=0;
    int x=(int)g.x/8,z=(int)g.z/8;
    for(int j=maxi(0,z-6);j<=mini(SIDE/8-1,z+6)&&!cancelled;j++){
        for(int i=maxi(0,x-6);i<=mini(SIDE/8-1,x+6);i++)
            bake(i,j,mesh_slot(i,j));
        pause_gen();
    }
}
void scene_init(void){
    make_tiles(textures);
    for(int i=1;i<=15;i++)base_colors[i]=tile_rgb(i);
    s3r_environment(rgb565(0xafdce6));
    s3r_set_perspective(8);s3r_set_mipmaps(0x7fff);
#ifndef OPAQUE_LEAVES
    /* Build stable opaque MIPs before enabling near alpha testing. */
    for(int i=0;i<1024;i++)if(textures[LEAF-1][i]==0x1a43)textures[LEAF-1][i]=0;
#endif
    s3r_set_contrast(1);view.seam=W/2;
}
static inline int visible(int id,int next){
#ifndef OPAQUE_LEAVES
    if(next==LEAF && id!=LEAF)return id!=AIR;
#endif
    return id && (!next || (next==WATER&&id!=WATER));
}
static Chunk *bake(int cx,int cz,int slot){
    int ox=cx*8,oz=cz*8;
    Chunk *c=chunks+slot;
    c->lo=HEIGHT;c->hi=c->overflow=c->count=0;c->key=cz*(SIDE/8)+cx;
    for(int j=0;j<10;j++)for(int i=0;i<10;i++){
        int x=ox+i-1,z=oz+j-1;
        uint8_t *p=local[j][i]+1;
        if((unsigned)x>=SIDE || (unsigned)z>=SIDE){
            for(int h=0;h<HEIGHT;h++)p[h]=BASALT;
        }else{
            const uint8_t *b=world_column(x,z);
            for(int k=0;k<HEIGHT/2;k++){int v=b[k];p[k*2]=v&15;p[k*2+1]=v>>4;}
        }
    }
    /* Mask layouts for Y/X/Z planes are respectively (y,z,x),
       (x,y,z), (z,y,x). Each run has a stride of eight. */
    for(int z=0;z<8;z++)for(int x=0;x<8;x++){
        uint8_t *p=local[z+1][x+1]+1;
        int h=HEIGHT;while(h && !p[h-1])h--;
        if(c->hi<h)c->hi=h;
        for(int y=0;y<h;y++){
            int m=p[y];if(!m)continue;
            if(visible(m,p[y+1]))mask[0][y*64+z*8+x]=m;
            if(y && visible(m,p[y-1]))mask[1][y*64+z*8+x]=m;
            if(visible(m,local[z+1][x+2][y+1]))mask[2][x*8*HEIGHT+y*8+z]=m;
            if(visible(m,local[z+1][x][y+1]))mask[3][x*8*HEIGHT+y*8+z]=m;
            if(visible(m,local[z+2][x+1][y+1]))mask[4][z*8*HEIGHT+y*8+x]=m;
            if(visible(m,local[z][x+1][y+1]))mask[5][z*8*HEIGHT+y*8+x]=m;
        }
    }
    Rect *list=(Rect*)cache_memory+slot*512;
    for(int face=0;face<6;face++){
        int layers=face<2?c->hi:8;
        int rows=face<2?8:c->hi;
        for(int layer=0;layer<layers;layer++){
            uint8_t *grid=mask[face]+layer*8*(face<2?8:HEIGHT);
            for(int v=0;v<rows;v++)for(int u=0;u<8;u++){
                uint8_t *ptr=grid+v*8+u;
                int id=*ptr;if(!id)continue;
                int w=1,h=1;
                while(u+w<8 && ptr[w]==id)w++;
                while(v+h<rows){
                    int k=0;while(k<w && ptr[h*8+k]==id)k++;
                    if(k<w)break;
                    h++;
                }
                for(int j=0;j<h;j++)for(int k=0;k<w;k++)ptr[j*8+k]=0;
                int x=face==2||face==3?layer:u;
                int z=face<2?v:face<4?u:layer;
                int y=face<2?layer:v;
                if(y<c->lo)c->lo=y;
                if(c->count<512)list[c->count++]=(Rect){x,y,z,w,h,(face<<4)|id};
                else c->overflow=1;
                u+=w-1;
            }
        }
    }
    return c;
}
static int box_visible(float x,float y,float z,float hx,float hy,float hz){
    x-=view.x;z-=view.z;y=view.y-y;
    float sn=view.s,cs=view.c,f=view.forward,u=view.up;
    float a=x*cs-z*sn,d=x*sn+z*cs,b=y*u-d*f,c=d*u+y*f;
    float xw=magf(cs)*hx+magf(sn)*hz,dw=magf(sn)*hx+magf(cs)*hz;
    float yw=hy*u+dw*magf(f),zw=dw*u+hy*magf(f);
    if(c+zw<.125f||magf(a)>xw+.77f*(c+zw)||magf(b)>yw+.58f*(c+zw))return 0;
    bounds=s3r_chunk_bounds(a-xw,a+xw,b-yw,b+yw,c-zw,c+zw);
    return bounds.x0<bounds.x1&&bounds.y0<bounds.y1;
}
static void flush(void){
    if(nt<=bt)return;
    if(view.n<1200){
        int i=view.n++;
        view.boxes[i]=bounds;
        view.batches[i]=(Range){bv,nv,bt,nt,0,0};
    }else g.overflow++;
    bv=nv;bt=nt;
}
static inline int room(void){
    if(nv+4>MAX_VERTS||nt+2>MAX_TRIS){g.overflow++;return 0;}
    if(nv-bv>204)flush();
    return 1;
}
static inline void vert(V v,float u,float t){
    verts[nv++]=(Vertex){v.x,v.y,v.z,u,t};
}
static inline void flat(V a,V b,V c,V d,unsigned rgb,int square,int normal){
    if(!room())return;
    int i=nv;vert(a,0,0);vert(b,0,0);vert(c,0,0);
    uint16_t col=rgb565(rgb);face_colors[nt]=col;
    faces[nt++]=(Face){i,i+1,i+2,15|(normal<<4)};
    if(square){
        vert(d,0,0);face_colors[nt]=col;
        faces[nt++]=(Face){i,i+2,i+3,15|(normal<<4)};
    }
}
static unsigned lit(V a,V b,V c,unsigned rgb){
    float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z,dx=c.x-a.x,dy=c.y-a.y,dz=c.z-a.z;
    float nx=y*dz-z*dy,ny=z*dx-x*dz,nz=x*dy-y*dx;
    return shade(rgb,magf(ny)>magf(nx)+magf(nz)?253:magf(nx)>magf(nz)?190:222);
}
void poly(V a,V b,V c,unsigned rgb){flat(a,b,c,a,lit(a,b,c,rgb),0,0);}
void panel(V a,V b,V c,V d,unsigned rgb){flat(a,b,c,d,lit(a,b,c,rgb),1,0);}
static const int normals[]={65,1,1,9,5,13};
/* Slot 17 is unused by the axial voxel normals. Give ceilings their own
   light so a landing, the next riser and its soffit stay distinct. */
static const int underground[]={65,17,1,9,5,13};
void item_face(V a,V b,V c,V d,int id,int normal){
    if(!room())return;
    int i=nv;
    vert(a,0,0);vert(b,32,0);vert(c,32,32);vert(d,0,32);
    if(id==BASALT){id=STONE;normal+=243;}
    else if(id==GRASS&&normal!=65)id=BASALT;
    int mat=(normal<<4)|(id-1);
    faces[nt++]=(Face){i,i+1,i+2,mat};faces[nt++]=(Face){i,i+2,i+3,mat};
}
static void near_chunk(int cx,int cz){
    int slot=mesh_slot(cx,cz);
    Chunk *c=chunks+slot;
    if(c->key!=cz*(SIDE/8)+cx)c=bake(cx,cz,slot);
    if(!c->count||!box_visible(cx*8+4,(c->lo+c->hi)*.5f,cz*8+4,4,(c->hi-c->lo)*.5f,4))return;
    g.overflow+=c->overflow;
    /* Adjacent faces may have different triangulation at a greedy T join.
       Overlap the tangent edges of nearby surfaces by a fraction of a texel
       so clipping a wall against a floor cannot expose the background. */
    float pad=(magf(cx*8+4-view.x)<12 && magf(cz*8+4-view.z)<12)?.004f:0.f;
    const Rect *list=(Rect*)cache_memory+slot*512;
    for(int r=0;r<c->count;r++){
        Rect q=list[r];int face=q.tag>>4,id=q.tag&15;
        int x=cx*8+q.x,y=q.y,z=cz*8+q.z;
        if((face==0&&y+1>=view.y)||(face==1&&y<=view.y)||
           (face==2&&x+1>=view.x)||(face==3&&x<=view.x)||
           (face==4&&z+1>=view.z)||(face==5&&z<=view.z))continue;
        if(!room())break;
        float w=q.du,h=q.dv,u=w*32,v=h*32;
        int i=nv;
        float x0=x-pad,z0=z-pad,y0=y-pad;
        float y1=y+h+pad,x1=x+w+pad;
        if(face<2){
            y+=!face;
            vert(pt(x0,y,z0),0,0);vert(pt(x1,y,z0),u,0);
            vert(pt(x1,y,z+h+pad),u,v);vert(pt(x0,y,z+h+pad),0,v);
        }else if(face<4){
            x+=face==2;
            vert(pt(x,y1,z0),0,0);vert(pt(x,y1,z+w+pad),u,0);
            vert(pt(x,y0,z+w+pad),u,v);vert(pt(x,y0,z0),0,v);
        }else{
            z+=face==4;
            vert(pt(x0,y1,z),0,0);vert(pt(x1,y1,z),u,0);
            vert(pt(x1,y0,z),u,v);vert(pt(x0,y0,z),0,v);
        }
        int normal=normals[face];
        if(id==EMBER||id==CRYSTAL)normal=81;
        else if(cave && id!=WATER){
            float dx=x+(face<2||face>=4?w*.5f:0)-view.x;
            float dz=z+(face<2?h*.5f:face<4?w*.5f:0)-view.z;
            float dist=dx*dx+dz*dz;
            normal=underground[face]+(dist<36?81:dist>196?162:0);
            if(!face && id==PLANK)normal=81;
            else if(id==ORE && dist<64)normal=65;
        }else if(y<13 && id!=WATER)normal+=162;
        if(id==BASALT){id=STONE;normal=(cave?underground[face]:normals[face])+243;}
        else if(face && id==GRASS)id=face==1?DIRT:BASALT;
        int mat=(id-1)|(normal<<4);
        faces[nt++]=(Face){i,i+1,i+2,mat};faces[nt++]=(Face){i,i+2,i+3,mat};
    }
    flush();
}
static int step_at(int x,int z){
    if((unsigned)x>=SIDE||(unsigned)z>=SIDE)return 0;
    return near_set[z>>3][x>>3];
}
static int lod_height(int x,int z,int size){
    int d=size>>1;
    return world_sample((x&-size)+d,(z&-size)+d,size)&255;
}
/* Resolve both sides at the smaller grid step so 1:4 and 4:8 joins
   remain closed even when one side is a cliff. */
static void wall(int x,int z,int axis,int n,int across,int h,unsigned col,int face){
    int ax=x+(axis==0?across:0),az=z+(axis==1?across:0);
    int step=step_at(ax,az);if(!step)return;
    int len=mini(n,step);
    for(int j=0;j<n;j+=len){
        int nh=lod_height(ax+(axis?j:0),az+(axis?0:j),step);
        if(step==1 && view.y<nh && view.y<h){
            /* Close the near voxel volume where a tunnel reaches the distant
               height field, which intentionally has no internal caves. */
            int end=mini(h,nh);
            if(!axis)flat(pt(x,0,z+j),pt(x,end,z+j),pt(x,end,z+j+1),pt(x,0,z+j+1),0x283141,1,1);
            else flat(pt(x+j,0,z),pt(x+j,end,z),pt(x+j+1,end,z),pt(x+j+1,0,z),0x283141,1,1);
        }
        if(nh==h|| (nh>h && step!=1))continue;
        int a=mini(h,nh),b=maxi(h,nh);
        unsigned color=nh>h?0x797a64:shade(col,212);
        if(!axis)flat(pt(x,a,z+j),pt(x,b,z+j),pt(x,b,z+j+len),pt(x,a,z+j+len),color,1,normals[face]);
        else flat(pt(x+j,a,z),pt(x+j,b,z),pt(x+j+len,b,z),pt(x+j+len,a,z),color,1,normals[face]);
    }
}
static void coarse(int ox,int oz,int size){
    int span=maxi(8,size);
    if(!box_visible(ox+span*.5f,24,oz+span*.5f,span*.5f,24,span*.5f))return;
    for(int z=oz;z<oz+span;z+=size){
      int left=ox;
      unsigned prev=0;
      for(int x=ox;x<ox+span;x+=size){
        unsigned sample=world_sample(x+size/2,z+size/2,size);
        int h=sample&255,id=sample>>8;
        unsigned col=base_colors[id&15];
        if(prev!=sample && x>ox){
            int y=prev&255;
            if(y<view.y)flat(pt(left,y,z),pt(x,y,z),pt(x,y,z+size),pt(left,y,z+size),base_colors[(prev>>8)&15],1,65);
            left=x;
        }
        prev=sample;
        if(x+size==ox+span && h<view.y)
            flat(pt(left,h,z),pt(x+size,h,z),pt(x+size,h,z+size),pt(left,h,z+size),col,1,65);
        if(x>view.x||step_at(x-1,z)==1)wall(x,z,0,size,-1,h,col,3);
        if(x+size<view.x||step_at(x+size,z)==1)wall(x+size,z,0,size,0,h,col,2);
        if(z>view.z||step_at(x,z-1)==1)wall(x,z,1,size,-1,h,col,5);
        if(z+size<view.z||step_at(x,z+size)==1)wall(x,z+size,1,size,0,h,col,4);
      }
    }
    flush();
}
enum { BUCKETS=72, LIST_LIMIT=3600 };
typedef struct {uint8_t cx,cz;short next;} Tile;
static short first[BUCKETS];
static Tile list[LIST_LIMIT];
static int total;
static void enqueue_region(int ox,int oz,int span){
    float half=span*.5f,dx=ox+half-view.x,dz=oz+half-view.z;
    float a=magf(dx)-half,b=magf(dz)-half;
    if(a<0)a=0;
    if(b<0)b=0;
    float d=a*a+b*b;
    int cx=ox>>3,cz=oz>>3;
    int cutoff=span==32?218:138;
    if(span>8 && d<cutoff*cutoff){
        int n=span/2;
        enqueue_region(ox,oz,n);enqueue_region(ox+n,oz,n);
        enqueue_region(ox,oz+n,n);enqueue_region(ox+n,oz+n,n);
        return;
    }
    int middle=radius+16-coarsen*6,outer=radius+52-coarsen*12;
    int step=span>8?span:d<=radius*radius?1:d<middle*middle?2:d<outer*outer?4:8;
    for(int j=0;j<span/8;j++)for(int i=0;i<span/8;i++)near_set[cz+j][cx+i]=step;
    if(d>g.far*g.far)return;
    float r=span*.70711f,f=dx*view.s+dz*view.c;
    float farZ=view.up*(f+r)+(view.forward>0?view.y:view.y-HEIGHT)*view.forward;
    if(farZ<.125f||magf(dx*view.c-dz*view.s)>r+.77f*farZ)return;
    if(total>=LIST_LIMIT){g.overflow++;return;}
    int level=d<1600?(int)(d/64):d<22500?25+(int)((d-1600)/640):58+(int)(d/26000);
    level=mini(BUCKETS-1,level);
    list[total]=(Tile){cx,cz,first[level]};first[level]=total++;
}
static void plan_land(void){
    int x=(int)view.x,z=(int)view.z;
    total=0;
    for(int i=0;i<BUCKETS;i++)first[i]=-1;
    int x0=maxi(0,x-g.far-32)&~31,z0=maxi(0,z-g.far-32)&~31;
    int x1=mini(SIDE-1,x+g.far+32),z1=mini(SIDE-1,z+g.far+32);
    for(int j=z0;j<=z1;j+=32)for(int i=x0;i<=x1;i+=32)enqueue_region(i,j,32);
}
static void land(void){
    for(int j=0;j<BUCKETS;j++)for(int i=first[j];i!=-1;i=list[i].next){
        int cx=list[i].cx,cz=list[i].cz,size=near_set[cz][cx];
        if(size==1){
            if(box_visible(cx*8+4,24,cz*8+4,4,24,4))near_chunk(cx,cz);
        }else coarse(cx*8,cz*8,size);
    }
}
static void sky(void){
    float daylight=rsin(g.day*6.28318f);
    int mix=clampi((int)(daylight*205+115),256);
    int mode=g.under?99:cave?98:mix/16;
    unsigned high=g.under?0x115474:blend(0x0e1639,0x338dce,mix);
    unsigned low=g.under?0x237f92:blend(0x4e4664,0xffc599,mini(mix*2,256));
    if(!g.under && mix>128)low=blend(low,0xcdeae9,(mix-128)*2);
    if(sky_mode!=mode){s3r_environment(rgb565(cave?0x494655:low));sky_mode=mode;}
    int horizon=H/2-(int)(view.forward*S3R_FOCAL/view.up);
    int shift=(int)(g.yaw*125+g.time*.95f)+8192;
    for(int y=0;y<H;y++){
        int k=clampi(256+(y-horizon)*3,256);
        uint16_t skycol=rgb565(blend(high,low,k));
        uint32_t both=skycol*65537u;
        uint32_t *row=(uint32_t*)s3r_background[y];
        for(int x=0;x<W/2;x++)row[x]=both;
        if(g.under||y>=horizon)continue;
        if(mix<86){
            unsigned star=(y+700-horizon)*2654435761u;
            int sx=((star>>16)-shift)&511;
            if(sx<W && (star&3)!=0)s3r_background[y][sx]=0xf7dc;
        }
        int band=horizon-y;
        if(band>20&&band<73){
            uint16_t cloud=rgb565(blend(low,0xfff9ea,mix*3/4));
            for(int x=0;x<W;x++){
                unsigned xx=(shift+x)&255;
                if((band>=39 && band<=45 && xx>23 && xx<79)||
                   (band>45&&band<=51&&xx>35&&xx<63)||
                   (band>26&&band<=30&&xx>126&&xx<190)||
                   (band>30&&band<=35&&xx>150&&xx<174)||
                   (band>65&&band<70&&xx>192&&xx<235))s3r_background[y][x]=cloud;
            }
        }
    }
    s3r_light(&target,2.55f+g.day*5.8f);
    if(cave){
        /* Mid, lantern, distance and basalt. Indexed directly so no entry
           reads a value overwritten earlier in this pass. */
        static const uint8_t gains[4][6]={
            {29,15,21,19,23,20},{32,18,25,22,26,23},
            {22,11,15,13,17,14},{23,12,17,15,19,16}
        };
        for(int zone=0;zone<4;zone++)for(int face=0;face<6;face++)
            target.light[zone*81+underground[face]-1]=gains[zone][face];
    }else for(int i=0;i<SHARED_LIGHTS;i++)if((i%81)!=80)
        target.light[i]=(target.light[i]*(118+mix*138/256))>>8;
}

/* A canopy can be the highest block over a tunnel. Check the material
   below the tree only when the cached column top is ambiguous. */
static int under_roof(int x,int z){
    if(g.under)return 0;
    unsigned top=world_sample(x,z,1);
    int y=(top&255)-1,id=top>>8;
    if(y<(int)view.y)return 0;
    if(id!=WOOD && id!=LEAF)return 1;
    const uint8_t *p=world_column(x,z);
    for(--y;y>=(int)view.y;y--){
        int b=(p[y>>1]>>((y&1)*4))&15;
        if(b && b!=LEAF && b!=WOOD && b!=WATER)return 1;
    }
    return 0;
}

static inline V mark_point(V o,float dx,float dz,float across,float along){
    return pt(o.x+dz*across+dx*along,o.y,o.z-dx*across+dz*along);
}
void trail_mark(int x,int y,int z,int dx,int dz,int flags){
    V o=pt(x+.5f,y+1.016f,z+.5f);
    float a=o.x-view.x,b=o.z-view.z,c=view.y-o.y;
    if(a*a+b*b+c*c>256 || a*view.s+b*view.c<-.8f)return;
    if(block(x,y,z)!=PLANK || block(x,y+1,z)!=AIR)return;
    /* Seen from below, the horizontal inlay is hidden by the riser. */
    if((flags&TRAIL_RISE) && a*dx+b*dz>.5f && block(x-dx,y,z-dz)==AIR){
        V m=pt(o.x-dx*.512f,y+.5f,o.z-dz*.512f);
        for(int side=-1;side<=1;side+=2){
            float sx=dz*side*.35f,sz=-dx*side*.35f;
            flat(pt(m.x,m.y+.28f,m.z),pt(m.x+sx,m.y-.02f,m.z+sz),
                 pt(m.x+sx,m.y-.23f,m.z+sz),pt(m.x,m.y+.07f,m.z),0xffda69,1,81);
        }
    }
    if(c<=0)return;
    /* A narrow brass tread at the drop, with the arrow pointing uphill.
       Depth-tested solids only. No texture page or per-pixel pass. */
    if(flags&TRAIL_EDGE){
        flat(mark_point(o,dx,dz,-.49f,-.48f),mark_point(o,dx,dz,.49f,-.48f),
             mark_point(o,dx,dz,.49f,-.38f),mark_point(o,dx,dz,-.49f,-.38f),
             0xffbd5b,1,81);
    }
    if(flags&TRAIL_ARROW){
        float scale=dx&&dz?.7071f:1.f;
        float ux=dx*scale,uz=dz*scale;
        for(int side=-1;side<=1;side+=2){
            float w=.37f*side;
            flat(mark_point(o,ux,uz,0,.35f),mark_point(o,ux,uz,w,.02f),
                 mark_point(o,ux,uz,w,-.22f),mark_point(o,ux,uz,0,.11f),
                 0xffe38a,1,81);
        }
    }
}

/* Four thin depth-tested strips select just the face reached by the ray.
   They also show exactly which side a newly placed block will attach to. */
static V on_face(float u,float v){
    int dx=g.px-g.tx,dy=g.py-g.ty,dz=g.pz-g.tz;
    return pt(g.tx+.5f+(dx?dx*.506f:u),
              g.ty+.5f+(dy?dy*.506f:v),
              g.tz+.5f+(dz?dz*.506f:dx?u:v));
}
static void frame_strip(float x0,float y0,float x1,float y1){
    flat(on_face(x0,y0),on_face(x1,y0),on_face(x1,y1),on_face(x0,y1),0xffdea0,1,81);
}
V eye_space(float x,float y,float d){
    float up=rcos(g.pitch),f=rsin(g.pitch),c=rcos(g.yaw),s=rsin(g.yaw);
    float z=d*up+y*f;
    return pt(g.x+x*c+z*s,g.y+1.62f+y*up-d*f,g.z+z*c-x*s);
}
static void interaction(void){
    if(g.screen!=PLAY)return;
    if(g.highlight){
        frame_strip(-.5f,-.5f,.5f,-.472f);
        frame_strip(-.5f,.472f,.5f,.5f);
        frame_strip(-.5f,-.472f,-.472f,.472f);
        frame_strip(.472f,-.472f,.5f,.472f);
    }
}
/* The worker owns only the sky and light tables. All page faults stay on
   the main thread, which can prepare the visible tile list concurrently. */
void prepare_scenery(void){sky();}
#if defined(MINECRAFT_HOST) || defined(S3_SINGLE_CORE)
static void start_scenery(void){prepare_scenery();}
static void join_scenery(void){}
#else
void start_scenery(void);
void join_scenery(void);
#endif
void render(uint16_t *rgb){
    target.color=rgb;
    view.n=view.visible=view.nt=view.submitted=view.storage=0;
    nv=nt=bv=bt=0;g.overflow=0;
    s3r_camera(g.x,g.y+1.62f,g.z,g.yaw,g.pitch);
    s3r_texture_scroll(WATER-1,(uint32_t)(g.time*2*65536.f));
    cave=under_roof((int)g.x,(int)g.z);
    start_scenery();
    world_hint((int)g.x,(int)g.z);
    plan_land();
    bounds=(Bounds){0,W,0,H,65535,0};
    interaction();
    mine_marks();
    if(g.screen==PLAY||(g.screen==TOUR&&(g.chapter==3||g.chapter==5))||g.screen==VICTORY)combat_draw();
    drops_draw();fauna_draw();flush();
    join_scenery();
    land();
    view.submitted=g.faces=nt;view.visible=nv;
    if(g.overflow&&!printed){log_line("MINECRAFT geometry capacity reached");printed=1;}
    draw_view_pair();
}
