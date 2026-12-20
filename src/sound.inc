/* The asset compiler has already applied the loudspeaker EQ.
   Three independent action slots and one ambience slot. */
#include "slices.h"
static int16_t *bank;
static unsigned sndPending,sndStop,sndSamples,sndErrors,sndGain;
static void *speaker;
static module_sync_handle_t soundDone;
typedef struct {const int16_t *pos; unsigned left;} Track;
static Track voices[4];
void fx(int kind){
    if((unsigned)kind<FX_COUNT && speaker)
        __atomic_fetch_or(&sndPending,1u<<kind,__ATOMIC_RELEASE);
}
static void mix_audio(int16_t *out,unsigned count){
    unsigned triggers=__atomic_exchange_n(&sndPending,0,__ATOMIC_ACQ_REL);
    for(int k=0;k<FX_COUNT && triggers;k++)if(triggers&(1u<<k)){
        int j=0;
        if(k>=FX_WIND)j=3;
        else for(int h=1;h<3;h++)if(voices[h].left<voices[j].left)j=h;
        voices[j].pos=bank+slices[k].offset;
        voices[j].left=slices[k].count;
    }
    for(unsigned j=0;j<count;j++)out[j]=0;
    for(int h=0;h<4;h++){
        Track *v=voices+h;
        unsigned n=v->left<count?v->left:count;
        for(unsigned j=0;j<n;j++)out[j]+=*v->pos++;
        v->left-=n;
    }
}
void sound_report(void){
    if(!speaker)return;
    char m[96],*p=field_uint(m,"MINECRAFT AUDIO samples=",__atomic_load_n(&sndSamples,__ATOMIC_RELAXED));
    p=field_uint(p," errors=",__atomic_load_n(&sndErrors,__ATOMIC_RELAXED));
    field_uint(p," gain=",__atomic_load_n(&sndGain,__ATOMIC_RELAXED));
    log_line(m);
}
static void sound_worker(void *arg){
    (void)arg;
    enum { BLOCK=160 };
    int16_t pcm[BLOCK*2];
    for(int j=0;j<4;j++)voices[j].left=0;
    while(!__atomic_load_n(&sndStop,__ATOMIC_ACQUIRE)){
        mix_audio(pcm,BLOCK);
        int gain=(int)__atomic_load_n(&sndGain,__ATOMIC_RELAXED);
        for(int i=BLOCK-1;i>=0;i--){
            int16_t v=(int16_t)((pcm[i]*gain)>>10);
            pcm[2*i]=pcm[2*i+1]=v;
        }
        size_t offset=0;
        while(offset<sizeof pcm){
            size_t written=0;
            int rc=api.i2s.write(speaker,(const uint8_t *)pcm+offset,sizeof pcm-offset,&written,30);
            if(rc!=MODULE_OK || !written){
                __atomic_fetch_add(&sndErrors,1,__ATOMIC_RELAXED);
                yield_ms(10);break;
            }
            offset+=written;
        }
        __atomic_fetch_add(&sndSamples,offset/4,__ATOMIC_RELAXED);
    }
    signal_to(soundDone);
}
static void sound_start(void){
    if(!bank){log_line("MINECRAFT AUDIO unavailable PCM");return;}
    module_i2s_config_t cfg={
        .size=sizeof(cfg),.port=0,.mode=MODULE_I2S_MODE_TX,.sample_rate=16000,
        .bits=16,.channels=2,.format=MODULE_I2S_FORMAT_I2S,.channel_mode=MODULE_I2S_CHANNEL_STEREO,
        .bclk_pin=-1,.ws_pin=-1,.dout_pin=48,.din_pin=-1,.mclk_pin=-1,
        .dma_buf_count=4,.dma_buf_len=160,.flags=MODULE_I2S_FLAG_AUTO_CLEAR_TX
    };
    sndPending=sndStop=sndSamples=sndErrors=0;
    int rc=api.i2s.begin(&cfg,&speaker);
    if(rc!=MODULE_OK || !speaker){
        speaker=NULL;
        char m[56];field_uint(m,"MINECRAFT AUDIO unavailable code=",rc<0?-rc:rc);log_line(m);return;
    }
    if(!semaphore(&soundDone) || !create_task("minecraft_sfx",sound_worker,5120,4,1)){
        if(soundDone)api.sync.destroy(soundDone);
        soundDone=NULL;
        api.i2s.end(speaker);speaker=NULL;
        log_line("MINECRAFT AUDIO unavailable task");return;
    }
    log_line("MINECRAFT AUDIO I2S 16000 Hz 16 bit TX");
}
static void sound_end(void){
    if(!speaker)return;
    __atomic_store_n(&sndStop,1,__ATOMIC_RELEASE);
    wait_for(soundDone);
    sound_report();
    api.i2s.mute(speaker);api.i2s.end(speaker);
    api.sync.destroy(soundDone);soundDone=NULL;speaker=NULL;
}
/* Keep the baked audio data outside the ELF mapping. Load it once on the
   Lua caller before the sound worker starts. No SD accesses during play. */
static int16_t *load_bank(const char *path){
    void *file=NULL;
    if(!path || api.sd.open(path,MODULE_FILE_READ,&file)!=MODULE_OK)return NULL;
    int16_t *bank=api.heap.malloc((BANK_SAMPLES*2u),EXTERNAL);
    size_t n=0;
    while(bank && n<(BANK_SAMPLES*2u)){
        size_t chunk=(BANK_SAMPLES*2u)-n,received=0;
        if(chunk>16384)chunk=16384;
        if(api.file.read(file,(uint8_t*)bank+n,chunk,&received)!=MODULE_OK || !received)break;
        n+=received;
    }
    api.file.close(file);
    if(bank && n!=(BANK_SAMPLES*2u)){api.heap.free(bank);bank=NULL;}
    return bank;
}
