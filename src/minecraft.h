#pragma once
#include "s3r.h"
#include "noise.h"
#define SIDE 2048
#define HEIGHT 48
#define SEA 14
#define NEAR_RADIUS 46
#define FAR_RADIUS 576
#define PAGE_SIDE 16
#define PAGE_GRID 12
#define PAGE_COUNT (PAGE_GRID*PAGE_GRID)
#define PAGE_BYTES (PAGE_SIDE*PAGE_SIDE*HEIGHT/2)
#define WORLD_BYTES (PAGE_COUNT*PAGE_BYTES)
#define EDIT_MAX 4096
#define DROP_MAX 32
enum {AIR,GRASS,DIRT,STONE,SAND,WATER,WOOD,LEAF,SNOW,ORE,BRICK,CRYSTAL,PLANK,EMBER,ICE,BASALT};
enum {UP=1,DOWN=2,LEFT=4,RIGHT=8,A=16,B=32,X=64,Y=128,LB=256,RB=512,LT=1024,RT=2048,BACK=4096,START=8192,FLY=16384,KEY=65536,SWITCH_WEAPON=131072};
enum {TITLE,PLAY,INVENTORY,PAUSE,LOST,VICTORY,GUIDE,TOUR,LOADING};
typedef struct { unsigned held,pressed; int lx,ly,rx,ry; } Input;
typedef struct {
    float x,y,z,yaw,pitch,time,day,vy,air,immune,cooldown,hit,toast,walk,shot;
    int hp,boss,battle,kills,food,bag[16],creative;
    int pick,bow,armor,selected,grounded,wet,highlight,tx,ty,tz,px,py,pz;
    int screen,cursor,map,slot,restore,auto_walk,fly,far,faces,overflow,rate,under,dirty,english;
    int weapon,sword,staff,chapter;
    float swing,warning;
    unsigned seed;
    char msg[26];
} Game;
extern Game g;
extern uint8_t *cells;
extern volatile int cancelled;
extern Target target;
void generate(int preset,unsigned seed);
void island_chunk(int x0,int z0);
unsigned island_sample(int x,int z);
void frontier_init(int preset,unsigned seed);
void frontier_chunk(int x0,int z0);
unsigned frontier_sample(int x,int z);
enum { TRAIL_EDGE=1, TRAIL_ARROW=2, TRAIL_RISE=4 };
void mine_marks(void);
void frontier_marks(void);
void trail_mark(int x,int y,int z,int dx,int dz,int flags);
void pages_reset(void);
const uint8_t *world_column(int x,int z);
unsigned world_sample(int x,int z,int spacing);
void world_hint(int x,int z);
int world_resident(void);
unsigned world_loads(void);
void reapply_edits(int page);
void drops_reset(void);
int drops_spawn(int x,int y,int z,int id);
void drops_tick(float dt);
void drops_draw(void);
int drops_count(void);
unsigned drops_pack(unsigned *dst);
void drops_unpack(const unsigned *src,unsigned count);
void item_face(V a,V b,V c,V d,int id,int normal);
V eye_space(float right,float up,float forward);
void combat_draw(void);
void combat_fx(int kind,V p);
void combat_tick(float dt);
void combat_reset(void);
void follow_crown(float dt);
void suppress_saves(void);
void tour_dig(void);
void tour_begin(int chapter);
void tour_world(int map,unsigned seed);
void tour_step(float dt);
int surface(int x,int z);
void pause_gen(void);
void put_raw(int x,int y,int z,int id);
int block(int x,int y,int z);
int solid(int id);
void hurt(int damage);
void note(const char *text);
void poly(V a,V b,V c,unsigned rgb);
void panel(V a,V b,V c,V d,unsigned rgb);
void creature(int type,float x,float y,float z,float yaw,float time,float action,int lod);
void fauna_reset(void);
void fauna_tick(float dt);
int fauna_attack(float reach,int damage);
void fauna_draw(void);
void start_map(int map,int creative,unsigned seed);
void update(Input input,float dt);
void startup(void);
void aim(void);
void draw_view_pair(void);
void scene_init(void);
void prepare_scenery(void);
int scene_radius(void);
void tune_scenery(unsigned busy_us);
void make_tiles(uint16_t (*atlas)[1024]);
unsigned tile_rgb(int id);
#define MESH_RING 14
#define CACHE_BYTES (MESH_RING*MESH_RING*512*6)
extern uint8_t *cache_memory;
void scene_reset(void);
void invalidate(int x,int z);
void render(uint16_t *rgb);
void hud(uint16_t *dst,int y0,int lines,const Game *s);
void loading(void);
void log_line(const char *line);
void snapshot(void);
int recover(const void *src,unsigned bytes);
const void *save_bytes(unsigned *bytes);
int dirty_save(void);
void acknowledge_save(void);
