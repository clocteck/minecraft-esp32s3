/* ESP32-S3 display and task adapter based on our SoftGPU kart launcher. */
#include "minecraft.h"
#include "softgpu.h"
#include "module_abi.h"
#define FPS 20
#define FRAME_US ((1000000u+FPS/2)/FPS)
#define DMA_ROWS 10
static Game hudState;
#define EXPORT __attribute__((visibility("default"),used))
#define INTERNAL (MODULE_HEAP_INTERNAL | MODULE_HEAP_8BIT)
#define EXTERNAL (MODULE_HEAP_PSRAM | MODULE_HEAP_8BIT)
#define LCD_W 320
#define LCD_H 240
#define DMA_BYTES (LCD_W*DMA_ROWS*2)
#define DMA_RESERVE (LCD_W*30*2)
#define FRAME_BYTES (W*H*2)
#define BAND_BYTES (W*24*2)
#define HEAP_RESERVE 41200u
#define TASK_RESERVE 12288u

static module_host_api_v2 api;
static volatile int running;
/* Write-once performance log for the host. Lua only sees published bytes. */
static char telemetry[12288];
static uint32_t published;
volatile int cancelled;
static uint32_t held_word,edge_word;
static volatile int published_screen;

static uint32_t left_axes,right_axes;
static unsigned system_lang,applied_lang,cpu_pair;
static int open_tour;
static int load_target=101;
static void publish_screen(int screen){__atomic_store_n(&published_screen,screen,__ATOMIC_RELEASE);}
static __attribute__((unused)) Input take_input(void){
    unsigned p=__atomic_exchange_n(&edge_word,0,__ATOMIC_ACQ_REL);
    unsigned b=__atomic_load_n(&held_word,__ATOMIC_ACQUIRE);
    unsigned l=__atomic_load_n(&left_axes,__ATOMIC_ACQUIRE),r=__atomic_load_n(&right_axes,__ATOMIC_ACQUIRE);
    return (Input){b,p,(int16_t)l,(int16_t)(l>>16),(int16_t)r,(int16_t)(r>>16)};
}
static void *lcd_surface;
static uint16_t *dma[2];
static uint16_t *hot[2];
static int hotCount;
uint16_t *frames[2];
Target target;
static const uint16_t *queued;
static const S3R_Resolution *queuedMode;
static uint32_t lcdStamp;
static int lcdPending;
static volatile int lcdStop,rasterStop;
static module_sync_handle_t work,done,present,presented;
static const module_manifest_t manifest={
    MODULE_MANIFEST_MAGIC,MODULE_ABI_VERSION,sizeof(module_manifest_t),
    "minecraft","1.1.1","Minecraft",
    0,MODULE_BOOTSTRAP_ABI_VERSION
};

uint32_t usec(void){return (uint32_t)api.time.micros();}
void log_line(const char *s){
    api.serial.println(s);
    uint32_t n=__atomic_load_n(&published,__ATOMIC_RELAXED);
    for(const char *p=s;*p && n<sizeof telemetry-1;p++)telemetry[n++]=*p;
    if(n<sizeof telemetry)telemetry[n++]='\n';
    __atomic_store_n(&published,n,__ATOMIC_RELEASE);
}
void yield_ms(unsigned ms){api.task.delay(ms);}
static void wait_for(module_sync_handle_t s){api.sync.take(s,MODULE_WAIT_FOREVER);}
static void signal_to(module_sync_handle_t s){api.sync.give(s);}

#ifndef S3_SINGLE_CORE
static uint32_t workerEnd;
static int planning;
static void bottom_worker(void *arg){
    (void)arg;
    for(;;){
        wait_for(work);
        if(rasterStop)break;
        if(planning){prepare_scenery();signal_to(done);continue;}
        stream_draw(1);
        workerEnd=usec();
        signal_to(done);
    }
    signal_to(done);
}
void start_scenery(void){
    planning=1;
    signal_to(work);
}
void join_scenery(void){
    wait_for(done);
    planning=0;
}
#endif
void draw_view_pair(void){
    prepare_stream(&target);
    target.nt=MAX_TRIS;
#ifdef S3_SINGLE_CORE
    stream_draw(0);stream_draw(1);
#else
    uint32_t start=usec();
    signal_to(work);
    stream_draw(0);
    uint32_t t1=usec()-start;
    wait_for(done);
    /* The LCD worker preempts core 0. Leave time there for system work.
       Shift a single 4-column depth block only when outside the deadband. */
    uint32_t t0=workerEnd-start;
#endif
    finish_counts();
#ifndef S3_SINGLE_CORE
    if(t0>t1*(load_target+4)/100 && view.seam<3*W/4)view.seam+=4;
    else if(t0<t1*(load_target-4)/100 && view.seam>W/4)view.seam-=4;
#endif
}
/* On this host the blocking pushPixelsDMA path waits for the previous
   transfer on queueing its successor (TFT_eSPI queue depth 2). The two
   buffers can alternate within a single full-screen window. The optional
   nonblocking tryPushPixelsDMA has different lifetime rules. */
static int send_frame(const uint16_t *src,const S3R_Resolution *mode){
    if(api.display.startWrite(lcd_surface)!=MODULE_OK)return 0;
    int ok=api.display.setAddrWindow(lcd_surface,0,0,LCD_W,LCD_H)==MODULE_OK;
    for(int y=0;ok && y<LCD_H;y+=DMA_ROWS){
        uint16_t *buf=dma[(y/DMA_ROWS)&1];
        if(s3r_scale_rows(buf,src,mode,y,DMA_ROWS)){ok=0;break;}
        hud(buf,y,DMA_ROWS,&hudState);
        ok=api.display.pushPixelsDMA(lcd_surface,buf,LCD_W*DMA_ROWS)==MODULE_OK;
    }
    return api.display.endWrite(lcd_surface)==MODULE_OK && ok;
}
static void lcd_worker(void *arg){
    (void)arg;
    for(;;){
        wait_for(present);
        if(lcdStop)break;
        if(!send_frame(queued,queuedMode)){cancelled=1;log_line("MINECRAFT ERROR LCD submission");}
        lcdStamp=usec();
        signal_to(presented);
    }
    signal_to(presented);
}
uint32_t wait_lcd(void){
    if(lcdPending){wait_for(presented);lcdPending=0;}
    return lcdStamp;
}
void submit_lcd(const uint16_t *image){
    if(cancelled)return;
    for(unsigned k=0;k<sizeof(Game);k++)((volatile unsigned char *)&hudState)[k]=((const unsigned char *)&g)[k];
    queued=image;queuedMode=s3r_get_resolution();lcdPending=1;
    signal_to(present);
}

static int create_task(const char *name, void (*entry)(void*),int stack,int pri,int core){
    void *handle=NULL;
    unsigned caps=INTERNAL;
#ifdef S3R_PIE
    caps|=MODULE_HEAP_DMA;
#endif
    return api.task.create_ex(name,entry,NULL,stack,pri,core,caps,&handle)==MODULE_OK;
}
static int semaphore(module_sync_handle_t *s){
    return api.sync.create_counting(1,0,s)==MODULE_OK;
}
static void *hostReserve;
static void free_buffers(void){
    if(cells){api.heap.free(cells);cells=NULL;}
    if(cache_memory){api.heap.free(cache_memory);cache_memory=NULL;}
    if(hostReserve){api.heap.free(hostReserve);hostReserve=NULL;}
    for(int i=0;i<2;i++){
        if(target.stream[i])api.heap.free(target.stream[i]);
        target.stream[i]=NULL;
        if(target.tile[i])api.heap.free(target.tile[i]);
        target.tile[i]=NULL;
        if(target.hit[i])api.heap.free(target.hit[i]);
        target.hit[i]=NULL;
    }
    for(int i=0;i<S3R_BANDS;i++){
        if(i!=2 && i!=4 && target.depth[i])api.heap.free(target.depth[i]);
        target.depth[i]=NULL;
    }
    if(target.projected)api.heap.free(target.projected);
    if(target.rows)api.heap.free(target.rows);
    if(target.hot_light)api.heap.free(target.hot_light);
    target.hot_light=target.light=NULL;target.light_capacity=0;
    target.rows=NULL;target.projected=NULL;target.point_capacity=0;
    hotCount=0;
    for(int i=0;i<2;i++){
        if(frames[i])api.heap.free(frames[i]);
        if(dma[i])api.heap.free(dma[i]);
        dma[i]=NULL;frames[i]=NULL;
    }
    if(textures)api.heap.free(textures);
    textures=NULL;
    module_sync_handle_t *locks[]={&work,&done,&present,&presented};
    for(int i=0;i<4;i++){
        if(*locks[i])api.sync.destroy(*locks[i]);
        *locks[i]=NULL;
    }
    /* The host re-allocates its large LVGL DMA blocks on release. */
    if(lcd_surface){
        if(api.display.release(lcd_surface)!=MODULE_OK)log_line("MINECRAFT ERROR display release");
        lcd_surface=NULL;
    }
}
static void mem_log(const char *phase){
    char line[220],*p=line;
    const char *tags[]={"MINECRAFT memory="," int_free="," int_largest="," ps_free="," hot_tex="," tile_rgb="," hit_bits="," y_index="," stream_workers="," light="};
    unsigned values[]={0,api.heap.free_size(INTERNAL),api.heap.largest_free_block(INTERNAL),
        api.heap.free_size(EXTERNAL),hotCount*2048u,
        ((target.tile[0]!=NULL)+(target.tile[1]!=NULL))*BAND_BYTES,
        ((target.hit[0]!=NULL)+(target.hit[1]!=NULL))*(MAX_TRIS/8),
        target.rows?4096:0,(target.stream[0]!=NULL)+(target.stream[1]!=NULL),target.light_capacity};
    for(int i=0;i<10;i++){
        const char *s=tags[i];while(*s)*p++=*s++;
        if(!i){while(*phase)*p++=*phase++;continue;}
        char t[12];int k=0;
        do{t[k++]='0'+values[i]%10;values[i]/=10;}while(values[i]);
        while(k)*p++=t[--k];
    }
    *p=0; log_line(line);
}
static unsigned internalDepth,internalScratch;
/* Keep stacks, Wi-Fi and Lua checkpoints in internal RAM. Allocations can
   still fail from fragmentation even if total free memory looks adequate. */
static void *working_buffer(unsigned bytes,unsigned pending,unsigned *internal){
    if(api.heap.free_size(INTERNAL)>=HEAP_RESERVE+TASK_RESERVE+pending+bytes){
        void *ptr=api.heap.malloc(bytes,INTERNAL);
        if(ptr){*internal+=bytes;return ptr;}
    }
    return api.heap.malloc(bytes,EXTERNAL);
}
static int allocate_depth(void){
    /* Each reserved LCD block holds 10 display rows, a depth band and one texture. */
    if(W!=224 || H!=168 || DMA_BYTES+BAND_BYTES+2048>DMA_RESERVE)return 0;
    for(int i=0;i<2;i++){
        target.depth[2+i*2]=dma[i]+DMA_BYTES/2;
        hot[i]=dma[i]+(DMA_BYTES+BAND_BYTES)/2;
    }
    internalDepth=2*BAND_BYTES;hotCount=2;
    /* Our game resolution ends on a full 24-row band. */
    for(int i=0;i<S3R_BANDS;i++){
        if(i==2 || i==4)continue;
        target.depth[i]=api.heap.malloc(BAND_BYTES,EXTERNAL);
        if(!target.depth[i])return 0;
    }
    return 1;
}
static int allocate(void){
    internalDepth=internalScratch=0;
    mem_log("start");
    /* Preserve both contiguous LVGL regions while in direct mode. */
    for(int i=0;i<2;i++){
        dma[i]=api.heap.malloc(DMA_RESERVE,INTERNAL|MODULE_HEAP_DMA);
        if(!dma[i])return 0;
    }
    /* When the host has not started its radio yet, keep one contiguous
       region intact until all application tasks and caches are allocated. */
    if(api.heap.free_size(INTERNAL)>119000)
        hostReserve=api.heap.malloc(28672,INTERNAL);
    for(int i=0;i<2;i++){
        unsigned pending=0;
        target.stream[i]=working_buffer(s3r_get_resolution()->stream_bytes,pending,&internalScratch);
        if(!target.stream[i])return 0;
        frames[i]=api.heap.malloc(FRAME_BYTES,EXTERNAL);
        if(!dma[i] || !frames[i])return 0;
    }
    if(!allocate_depth())return 0;
    textures=api.heap.malloc(TEX_COUNT*2048,EXTERNAL);
    if(!textures)return 0;
    cells=api.heap.malloc(WORLD_BYTES,EXTERNAL);
    cache_memory=api.heap.malloc(CACHE_BYTES,EXTERNAL);
    if(!cells || !cache_memory)return 0;
    return semaphore(&work)&&semaphore(&done)&&semaphore(&present)&&semaphore(&presented);
}
static char *field_uint(char *p,const char *key,unsigned v){
    while(*key)*p++=*key++;
    char digits[10];int n=0;
    do{digits[n++]=(char)('0'+v%10);v/=10;}while(v);
    while(n)*p++=digits[--n];
    *p=0;
    return p;
}
#include "sound.inc"
static void promote_buffers(void){
    const unsigned reserve=HEAP_RESERVE;
    if(api.heap.free_size(INTERNAL)>=reserve+SHARED_LIGHTS){
        target.hot_light=api.heap.malloc(SHARED_LIGHTS,INTERNAL);
        if(target.hot_light)target.light_capacity=SHARED_LIGHTS;
    }
    if(hostReserve){api.heap.free(hostReserve);hostReserve=NULL;}
    /* Prefer hot middle bands after the host has reserved radio and task memory. */
    const int order[]={3,1,5,0,6};
    for(int k=0;k<5;k++){
        int b=order[k];
        if(api.heap.free_size(INTERNAL)<HEAP_RESERVE+BAND_BYTES)break;
        uint16_t *fast=api.heap.malloc(BAND_BYTES,INTERNAL);
        if(!fast)break;
        api.heap.free(target.depth[b]);target.depth[b]=fast;internalDepth+=BAND_BYTES;
    }
    mem_log("ready");
    char line[192];
    char *p=field_uint(line,"MINECRAFT depth_internal=",internalDepth);
    p=field_uint(p," scratch_internal=",internalScratch);
    p=field_uint(p," dma_internal=",DMA_BYTES*2);
    p=field_uint(p," ps_frames=",2*FRAME_BYTES);
    p=field_uint(p," ps_atlas=",TEX_COUNT*2048);
    p=field_uint(p," ps_depth=",FRAME_BYTES-internalDepth);
    field_uint(p," ps_scratch=",2*s3r_get_resolution()->stream_bytes-internalScratch);
    log_line(line);
}
void pause_gen(void){yield_ms(1);}
void loading(void){
    wait_lcd();
    for(int i=0;i<W*H;i++)frames[0][i]=0x1129;
    submit_lcd(frames[0]);wait_lcd();
}
static void game_loop(void);
static void run(void *arg){
    (void)arg;
    int hasRaster=0,hasDisplay=0;
    module_display_desc_t d={sizeof(d),LCD_W,LCD_H,MODULE_PIXEL_RGB565,0};
    int rc=MODULE_ERR_BUSY;
    for(int i=0;i<3 && !cancelled && rc==MODULE_ERR_BUSY;i++){
        if(i)yield_ms(120);
        rc=api.display.acquire("minecraft",&d,&lcd_surface);
    }
    if(rc!=MODULE_OK){
        log_line("MINECRAFT ERROR display busy or unsupported");goto exit;
    }
    if(!allocate()){log_line("MINECRAFT ERROR insufficient heap");goto exit;}
#ifndef S3_SINGLE_CORE
    hasRaster=create_task("minecraft_bottom",bottom_worker,6144,3,0);
    if(!hasRaster){log_line("MINECRAFT ERROR raster task");goto exit;}
    const int workers=2;
#else
    const int workers=1;
#endif
    char config[128];
    char *p=field_uint(config,"MINECRAFT workers=",workers);
    p=field_uint(p," width=",W);p=field_uint(p," height=",H);
    p=field_uint(p," strips=",S3R_BANDS);
    p=field_uint(p," rows=",24);
    p=field_uint(p," last_rows=",H-24*(S3R_BANDS-1));
    p=field_uint(p," cap=",FPS);
#ifdef S3R_RENDER_ONLY
    field_uint(p," stats=",0);
#else
    field_uint(p," stats=",1);
#endif
    log_line(config);
    hasDisplay=create_task("minecraft_lcd",lcd_worker,7168,4,0);
    if(!hasDisplay){log_line("MINECRAFT ERROR LCD task");goto exit;}
    sound_start();
    promote_buffers();
    game_loop();
exit:
    sound_end();
    if(bank){api.heap.free(bank);bank=NULL;}
    if(hasDisplay){
        wait_lcd();lcdStop=1;signal_to(present);wait_for(presented);
    }
    if(hasRaster){rasterStop=1;signal_to(work);wait_for(done);}
    yield_ms(2);
    free_buffers();
    mem_log("released");
    log_line("MINECRAFT STOP");
    running=0;
}

static int start(lua_State *L){
    if(!running){
        if(s3r_set_resolution(224,168)){
            api.lua.pushnil(L);api.lua.pushstring(L,"resolution unavailable");return 2;
        }
        applied_lang=system_lang=api.lua.tointeger(L,3)==1;g.english=applied_lang;
        open_tour=(int)api.lua.tointeger(L,4);
        published=0;held_word=0;edge_word=0;
        published_screen=TITLE;
        cancelled=lcdStop=rasterStop=lcdPending=0;
        size_t len=0;
        const char *buf=api.lua.tolstring(L,1,&len);
        if(buf && len && !recover(buf,len))log_line("MINECRAFT save ignored");
        bank=load_bank(api.lua.tolstring(L,2,&len));sndGain=0;
        running=1;
        if(create_task("minecraft_main",run,14336,3,1)){
            api.lua.pushboolean(L,1);return 1;
        }
        running=0;
        if(bank){api.heap.free(bank);bank=NULL;}
    }
    api.lua.pushnil(L);api.lua.pushstring(L,"already running or no task stack");return 2;
}
static int status(lua_State *L){api.lua.pushboolean(L,running);return 1;}
static int metrics(lua_State *L){
    unsigned start=(unsigned)api.lua.tointeger(L,1);
    unsigned n=__atomic_load_n(&published,__ATOMIC_ACQUIRE);
    if(start>n)start=n;
    api.lua.pushlstring(L,telemetry+start,n-start);
    return 1;
}

static unsigned axes(lua_State *L,int index){
    unsigned x=api.lua.tointeger(L,index),y=api.lua.tointeger(L,index+1);
    return (x&65535u)|(y<<16);
}
static int pad_input(lua_State *L){
    unsigned b=api.lua.tointeger(L,1),p=api.lua.tointeger(L,2);
    unsigned volume=api.lua.tointeger(L,7);
    __atomic_store_n(&system_lang,api.lua.tointeger(L,8)==1,__ATOMIC_RELEASE);
    __atomic_store_n(&cpu_pair,(unsigned)api.lua.tointeger(L,9),__ATOMIC_RELEASE);
    if(volume<=100)__atomic_store_n(&sndGain,volume*1024u/100u,__ATOMIC_RELAXED);
    __atomic_store_n(&left_axes,axes(L,3),__ATOMIC_RELEASE);
    __atomic_store_n(&right_axes,axes(L,5),__ATOMIC_RELEASE);
    __atomic_store_n(&held_word,b,__ATOMIC_RELEASE);
    if(p)__atomic_fetch_or(&edge_word,p,__ATOMIC_RELEASE);
    api.lua.pushinteger(L,__atomic_load_n(&published_screen,__ATOMIC_ACQUIRE));
    return 1;
}
static unsigned request_save;
static int save_data(lua_State *L){
    int request=api.lua.tointeger(L,1);
    if(request==1)acknowledge_save();
    if(request==2)__atomic_store_n(&request_save,1,__ATOMIC_RELEASE);
    unsigned len=0;
    const void *data=save_bytes(&len);
    if(len)api.lua.pushlstring(L,data,len);else api.lua.pushnil(L);
    return 1;
}
EXPORT const module_manifest_t *module_query_v1(void){return &manifest;}
EXPORT int32_t module_create_v2(module_host_resolve_v2_fn resolve,void *ctx,
                                const module_open_info_t *info,void **instance){
    (void)info;
    if(!instance || !resolve)return MODULE_ERR_INVALID_ARG;
    *instance=NULL;
    module_sdk_zero_host_v2(&api);
#define NEED(id,field) do { \
    void *proc=NULL; \
    int rc=module_sdk_resolve_required_v2(resolve,ctx,MODULE_PROC_##id##_V1,&proc); \
    if(rc!=MODULE_OK)return rc; \
    api.field=(__typeof__(api.field))proc; \
} while(0)
    NEED(DISPLAY_ACQUIRE,display.acquire);NEED(DISPLAY_RELEASE,display.release);
    NEED(DISPLAY_START_WRITE,display.startWrite);NEED(DISPLAY_END_WRITE,display.endWrite);
    NEED(DISPLAY_SET_ADDR_WINDOW,display.setAddrWindow);
    NEED(DISPLAY_PUSH_PIXELS_DMA,display.pushPixelsDMA);
    NEED(SERIAL_PRINTLN,serial.println);NEED(TIME_MICROS,time.micros);
    NEED(SD_OPEN,sd.open);NEED(FILE_READ,file.read);NEED(FILE_CLOSE,file.close);
    NEED(I2S_BEGIN,i2s.begin);NEED(I2S_WRITE,i2s.write);NEED(I2S_MUTE,i2s.mute);NEED(I2S_END,i2s.end);
    NEED(LUA_TOLSTRING,lua.tolstring);
    NEED(HEAP_MALLOC,heap.malloc);NEED(HEAP_FREE,heap.free);NEED(HEAP_FREE_SIZE,heap.free_size);
    NEED(HEAP_LARGEST_FREE_BLOCK,heap.largest_free_block);
    NEED(TASK_CREATE_EX,task.create_ex);NEED(TASK_DELAY,task.delay);
    NEED(SYNC_CREATE_COUNTING,sync.create_counting);NEED(SYNC_TAKE,sync.take);
    NEED(SYNC_GIVE,sync.give);NEED(SYNC_DESTROY,sync.destroy);
    NEED(LUA_CREATETABLE,lua.createtable);NEED(LUA_PUSHCFUNCTION,lua.pushcfunction);
    NEED(LUA_PUSHBOOLEAN,lua.pushboolean);NEED(LUA_PUSHNIL,lua.pushnil);
    NEED(LUA_PUSHSTRING,lua.pushstring);NEED(LUA_SETFIELD,lua.setfield);
    NEED(LUA_PUSHLSTRING,lua.pushlstring);
    NEED(LUA_TOINTEGER,lua.tointeger);
    NEED(LUA_PUSHINTEGER,lua.pushinteger);
#undef NEED
    *instance=&api;
    return MODULE_OK;
}
EXPORT int32_t module_luaopen_v1(void *instance,lua_State *L){
    if(instance!=&api || !L)return MODULE_ERR_INVALID_ARG;
    api.lua.createtable(L,0,5);
    api.lua.pushcfunction(L,metrics);api.lua.setfield(L,-2,"metrics");
    api.lua.pushcfunction(L,pad_input);api.lua.setfield(L,-2,"input");
    api.lua.pushcfunction(L,save_data);api.lua.setfield(L,-2,"save");
    api.lua.pushcfunction(L,start);api.lua.setfield(L,-2,"start");
    api.lua.pushcfunction(L,status);api.lua.setfield(L,-2,"running");
    return MODULE_OK;
}
EXPORT void module_destroy_v1(void *instance){
    if(instance!=&api)return;
    cancelled=1;
    while(running)yield_ms(5);
}
#include "loop.inc"
