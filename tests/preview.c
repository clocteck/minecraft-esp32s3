#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "minecraft.h"
#include "softgpu.h"
#include <assert.h>
Target target;
volatile int cancelled;
static uint16_t fb[224*168],depth[224*168],atlas[16][1024];
static unsigned workers[2][4096];
static uint16_t out[320*240];
static unsigned char world[WORLD_BYTES],cache[CACHE_BYTES];
void loading(void){}
void pause_gen(void){}
static int tick;
static FILE *events;
void fx(int kind){if(events)fprintf(events,"%d %d\n",tick,kind);}
void log_line(const char *s){puts(s);}
void draw_view_pair(void){
    prepare_stream(&target);target.nt=MAX_TRIS;
    stream_draw(0);stream_draw(1);finish_counts();
}
static void display_frame(void){
    render(fb);
    /* Capture the game viewport before the language-specific HUD is drawn. */
    if(events){
        static const int picks[]={135,315,496,801,937,1104};
        for(int i=0;i<6;i++)if(tick==picks[i]){
            char name[32];sprintf(name,"scene-%d.raw",i);
            FILE *f=fopen(name,"wb");assert(f);
            assert(fwrite(fb,sizeof fb,1,f)==1);fclose(f);
        }
    }
    for(int y=0;y<240;y+=10){
        uint16_t *dest=out+y*320;
        assert(!s3r_scale_rows(dest,fb,s3r_get_resolution(),y,10));
#ifndef NO_HUD
        hud(dest,y,10,&g);
#endif
    }
}
static void snap(const char *name){
    display_frame();
    FILE *f=fopen(name,"wb");assert(f);assert(fwrite(out,sizeof out,1,f)==1);fclose(f);
    printf("%s %d tris, overflow=%d, screen=%d, xyz %.1f %.1f %.1f\n",name,g.faces,g.overflow,g.screen,g.x,g.y,g.z);fflush(stdout);
}
static void step(int pressed){update((Input){0,pressed,0,0,0,0},.0667f);}
#include "journey.inc"
#include "stream_tests.inc"
#include "trail_tests.inc"
static void capture(void){
    FILE *video=fopen("tour.raw","wb"),*markers=fopen("chapters.txt","w");
    events=fopen("events.txt","w");
    assert(video&&events&&markers);
    startup();
    const float dt=1.f/18.f;
    int last=-1,won=0;
    for(tick=0;tick<83*18;tick++){
        /* Navigate through both languages, then enter the built-in tour.
           Camera movement, mining, attacks and chapter changes belong to the game. */
        unsigned press=0;
        if(tick==24 || tick==51)press=UP;
        if(tick==25 || tick==50 || tick==52)press=A;
        update((Input){0,press,0,0,0,0},dt);
        if(tick==25)assert(g.english);
        if(tick==52)assert(!g.english && g.screen==TOUR);
        if(g.screen==TOUR){
            if(last==5 && g.chapter==0)break;
            if(last!=g.chapter){
                assert(g.chapter==last+1);
                last=g.chapter;
                fprintf(markers,"%d %d\n",last,tick);
            }
            if(last==5 && !g.boss)won=1;
        }
        display_frame();
        if(fwrite(out,sizeof out,1,video)!=1)exit(4);
    }
    fclose(events);events=NULL;fclose(markers);fclose(video);
    assert(last==5 && won && tick<83*18 && !dirty_save());
    printf("%d frames at 18 fps, six tour chapters, dragon defeated\n",tick);
}
int main(int argc,char **argv){
    (void)argv;
    assert(!s3r_set_resolution(224,168));
    assert(!s3r_target_init(&target,fb,sizeof fb,depth,sizeof depth,workers[0],workers[1],sizeof workers[0]));
    cells=world;cache_memory=cache;textures=atlas;
    scene_init();
    if(argc>1 && argv[1][0]=='a'){
        tour_begin(0);
        for(int i=0;i<6;i++){
            char name[32];
            tour_begin(i);
            int peak=0,over=0,held=0;
            int steps=i==5?360:i==3?270:180;
            for(int j=0;j<steps;j++){
                update((Input){0},1.f/18);
                if(drops_count()>held)held=drops_count();
                if(j%9==0){
                    render(fb);over+=g.overflow;
                    if(peak<g.faces)peak=g.faces;
                }
                if(j==27||j==40||j==62||j==69||j==81||j==117||j==225||j==247||j==308){
                    sprintf(name,"auto%d-%d.raw",i,j);
                    snap(name);
                }
            }
            printf("chapter %d boss=%d drops=%d now=%d overflow=%d peak=%d pages=%d loads=%u\n",i,g.boss,held,drops_count(),over,peak,world_resident(),world_loads());
            assert(!dirty_save());
        }return 0;
    }
    if(argc>1){capture();return 0;}
    startup();step(0);snap("title.raw");g.cursor=6;step(A);assert(g.english);snap("english.raw");step(A);assert(!g.english);g.cursor=1;
    step(A);step(0);assert(g.screen==PLAY&&g.hp==100);snap("spawn.raw");
    step(Y);snap("bag.raw");step(B);
    g.weapon=2;g.x=128.5f;g.z=173.5f;g.y=21;g.pitch=-.23f;fauna_tick(.06f);assert(g.battle);
    for(int i=0;i<46;i++){g.time+=.06667f;fauna_tick(.06667f);}
    g.pitch=-.32f;g.yaw=.55f;snap("boss.raw");
    g.battle=0;g.toast=0;
    g.x=114.5f;g.z=132.5f;g.y=surface(114,132)+1;g.pitch=.5f;g.yaw=3.14159f;
    snap("cave.raw");
    g.x=114.5f;g.y=5.1f;g.z=104.5f;g.pitch=.03f;snap("vault.raw");
    int peak=0,over=0;
    for(int m=0;m<3;m++){
        start_map(m,0,74191+7919*m);assert(block(128,19,128)&&!block(128,20,128));
        assert(block(128,19,188)==CRYSTAL);
        int wet=0,caves=0,ore=0;
        for(int x=0;x<256;x++)for(int z=0;z<256;z++){
            wet+=block(x,14,z)==WATER;caves+=block(x,6,z)==AIR;
            for(int y=1;y<18;y++)ore+=block(x,y,z)==ORE;
        }
        printf("map %d water=%d cave=%d ore=%d\n",m,wet,caves,ore);
        assert(wet && caves && ore);
        g.y=34;g.pitch=.34f;
        for(int i=0;i<24;i++){
            g.x=128+80*rsin(.61f*i);g.z=128+78*rcos(.56f*i);g.yaw=i*.37f;
            render(fb);if(g.faces>peak)peak=g.faces;over+=g.overflow;
        }
        g.x=128;g.z=119;g.y=30;g.yaw=0;g.pitch=.30f;
        snap(m==0?"bay.raw":m==1?"isles.raw":"mesa.raw");
    }
    printf("72 views, peak %d, overflow %d\n",peak,over);
    start_map(0,0,74191);
    g.pitch=1.25f;aim();assert(g.highlight);int x=g.tx,y=g.ty,z=g.tz;
    step(X);assert(!block(x,y,z)&&drops_count()==1);step(0);snap("drop.raw");
    g.cooldown=0;g.pitch=1.25f;step(B);assert(block(x,y,z)==PLANK);
    g.bag[WOOD]=1;step(Y);step(A);assert(g.bag[WOOD]==0&&g.bag[PLANK]==11);step(B);
    snapshot();unsigned n;const void *buf=save_bytes(&n);assert(n>0);
    static unsigned char saved[20000];memcpy(saved,buf,n);acknowledge_save();
    assert(recover(saved,n));g.screen=TITLE;g.cursor=0;step(A);
    assert(g.bag[PLANK]==11&&block(x,y,z)==PLANK);
    saved[n-1]^=1;assert(!recover(saved,n));
    puts("play, edits, recipe, save/restore and checksum OK");journey_checks();stream_checks();trail_checks();return 0;
}
