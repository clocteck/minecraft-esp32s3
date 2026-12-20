#include "minecraft.h"

enum { BAY, SHIP, FJORD, MINE, RIDGE, DUEL, CHAPTERS };
static const unsigned char duration[CHAPTERS]={10,10,10,15,10,20};
static float elapsed,next_sound;
static int cue;

static float ease_between(float t,float a,float b){
    if(t<=a)return 0;
    if(t>=b)return 1;
    float f=(t-a)/(b-a);
    return f*f*(3-2*f);
}
static void camera(float x,float y,float z,float yaw,float pitch){
    g.x=x;g.y=y;g.z=z;g.yaw=yaw;g.pitch=pitch;
}

/* At the seventh stair, the three exposed crystal/stone blocks are on
   x=111 at (y,z)=(17,126),(18,127),(18,128). The eye is at y=18.87.
   Centre the real DDA on each face before invoking the mining action. */
static void mining(float t){
    static const float strike[]={4.35f,5.26f,6.17f};
    float stop=ease_between(t,0,2.65f);
    float descend=t>8.80f?(t-8.80f)*4.74f:0;
    float depth=7*stop+descend;
    float turn=ease_between(t,2.43f,4.04f);
    float mid=ease_between(t,4.63f,5.13f);
    float last=ease_between(t,5.54f,6.05f);
    float back=ease_between(t,7.32f,8.87f);
    float take=ease_between(t,6.58f,7.51f)-ease_between(t,7.82f,8.81f);
    float look=1.1903f*turn+.3805f*(mid+last);
    float pitch=.45f+.021f*turn-.325f*mid+.19f*take;
    float vault=ease_between(depth,28,33);
    float path=depth>30?depth-30:0;
    pitch+=(.45f-pitch)*back;
    pitch-=.23f*vault;
    /* Follow the southeast branch through the chamber instead of
       drifting off the boardwalk into a rock face at the last cut. */
    camera(114.5f-1.51f*take+.69f*path,20.75f-.5f*(depth<30?depth:30),
           134.5f-depth+.28f*path,3.141593f+look*(1-back)-.77f*vault,pitch);
    if((t<2.48f||t>8.8f)&&t>=next_sound){fx(FX_STEP);next_sound=t+.42f;}
    if(cue<3&&t>=strike[cue]){
        tour_dig();
        cue++;
    }
}

static void flight(int chapter,float t){
    float u=t*.1f;
    /* Slight easing without a complete stop at either cut. */
    float v=.54f*u+.46f*ease_between(t,0,10);
    if(chapter==BAY){
        camera(130-3*v,27-5*v,119+24*v,.26f*rsin(4.37f*v),.33f-.16f*v);
    }else if(chapter==SHIP){
        camera(136-8*v,31-6*v,121+17*v,-.41f-.12f*v,.34f);
    }else if(chapter==FJORD){
        camera(127+4*v,33-7*v,119+20*v,.21f-.73f*v,.33f-.14f*v);
    }else{
        /* The forest opens onto a bay east of the small snowy outcrop.
           The peak beyond it reaches y=38 around (576,640). */
        camera(566+16*v,35+5*v,513+32*v,.36f-.55f*v,.35f-.15f*v);
    }
    if(t>=next_sound){
        fx(chapter==SHIP||(chapter==BAY&&t>5)?FX_SURF:FX_WIND);
        next_sound=t+3.52f;
    }
}

static void battle(float t,float dt){
    /* Fire the bow during the first charge, then use the sword against
       the lowered head. Leave time for a second pass before the finisher. */
    static const float strike[]={1.44f,2.73f,3.93f,5.84f,6.76f,7.70f,10.5f,13.1f,16.7f};
    g.weapon=t<5.12f?2:t<8.68f?1:3;
    if(t>.36f&&g.boss>0)follow_crown(dt);
    if(g.warning>0 && g.warning<.66f && g.warning>.18f){
        g.pitch+=dt*2.05f;
        if(g.pitch>.60f)g.pitch=.60f;
    }
    unsigned trigger=0;
    if(g.boss>0){
        if(cue<9&&t>=strike[cue]&&g.cooldown<=0){trigger=RT;cue++;}
        else if((t>=14.3f&&g.boss>30)||t>=17.6f)trigger=RT;
    }else{
        g.pitch+=(.11f-g.pitch)*dt*1.7f;
    }
    /* Suppression remains active even on a frame that wins the fight.
       The normal controller, hit test, AI and effects run exactly once. */
    g.screen=PLAY;
    update((Input){trigger,0,0,0,0,0},dt);
    g.screen=TOUR;
}

void tour_begin(int chapter){
    if((unsigned)chapter>=CHAPTERS)chapter=BAY;
    int map=chapter==SHIP?1:chapter==FJORD?2:0;
    tour_world(map,74191u+7919u*map);
    g.chapter=chapter;
    g.screen=TOUR;
    g.fly=1;
    g.weapon=chapter==DUEL?2:0;
    cue=0;elapsed=next_sound=0;
    if(chapter==DUEL)camera(128.5f,22,172.25f,0,-.32f);
    else if(chapter==MINE){
        /* Free a few inventory slots for the pull-in animation. */
        g.bag[STONE]=g.bag[CRYSTAL]=g.bag[ORE]=0;
        mining(0);
    }else flight(chapter,0);
    /* Populate just the camera's initial neighbourhood under the loading
       card. An excursion hundreds of blocks away need not warm spawn first. */
    scene_reset();fauna_reset();
}

void tour_step(float dt){
    int chapter=g.chapter;
    if((unsigned)chapter>=CHAPTERS){tour_begin(BAY);return;}
    if(dt<0)dt=0;
    if(dt>.15f)dt=.15f;
    elapsed+=dt;
    /* A late attack can finish under a long frame. Don't cut mid-shot. */
    if(elapsed>=duration[chapter]&&(chapter!=DUEL||!g.boss||elapsed>=24)){
        tour_begin(chapter+1);
        return;
    }
    if(chapter==DUEL){battle(elapsed,dt);return;}
    g.time+=dt;
    g.cooldown-=dt;
    g.swing-=dt*2.86f;if(g.swing<0)g.swing=0;
    combat_tick(dt);
    drops_tick(dt);
    if(chapter==MINE)mining(elapsed);
    else flight(chapter,elapsed);
    aim();
    fauna_tick(dt);
}
