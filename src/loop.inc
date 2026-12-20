/* Included by module.c. The deadline is on a fixed timeline, not relative
   to the end of the last frame. Carry at most one frame of lateness. */
static void pace_frame(uint32_t *deadline){
    *deadline+=FRAME_US;
    int32_t slack=(int32_t)(*deadline-usec());
    if(slack<=0){
        yield_ms(1);
        uint32_t now=usec();
        if((uint32_t)(now-*deadline)>FRAME_US)*deadline=now-FRAME_US;
        return;
    }
    do{
        yield_ms(((unsigned)slack+999u)/1000u);
        slack=(int32_t)(*deadline-usec());
    }while(slack>0 && !cancelled);
}
#ifdef MINECRAFT_TEST
static void drive(int scenario,int frame,float dt){
    float t=frame*(1.f/60.f);
    switch(scenario){
    case 0: /* play through the real controller and collision paths */
        update((Input){0,0,0,930,(int)(rsin(6.28f*t)*114),0},dt);return;
    case 1: /* controlled flight over the forest */
        g.x=160+15*t;g.z=81+17*t;g.y=34;g.yaw=.2f+t*2;g.pitch=.34f;break;
    case 2:
        g.x=128.5f;g.z=175+4*t;g.y=20;g.yaw=.34f*rsin(5*t);g.pitch=-.29f;break;
    case 3:
        g.x=86+26*t;g.z=108+14*t;g.y=28;g.yaw=-.65f+t;g.pitch=.39f;break;
    case 4:
        g.x=55+t*8;g.z=129;g.y=37;g.yaw=.77f+t;g.pitch=.5f;break;
    case 5:
        g.x=114.5f;g.z=134.5f-t*22;g.y=20-(134-(int)g.z)/2;
        g.yaw=3.14159f;g.pitch=.48f;break;
    case 9:
        g.x=566+16*t;g.z=513+32*t;g.y=35+5*t;g.yaw=.36f-.55f*t;g.pitch=.35f-.15f*t;break;
    case 10:
        g.x=1961+20*t;g.z=2008+12*t;g.y=39;g.yaw=3.2f+t;g.pitch=.36f;break;
    default: /* sustained combat using the normal game inputs */
        update((Input){RT,0,(int)(460*rsin(t*6.2831853f)),0,0,0},dt);return;
    }
    g.time+=dt;fauna_tick(dt);aim();
}
#endif
static void game_loop(void){
    scene_init();
    const int ids[2]={0,2};
    for(int k=0;k<2;k++){
        int idx=ids[k];for(int j=0;j<1024;j++)hot[k][j]=textures[idx][j];
        target.atlas[idx]=hot[k];
    }
    uint32_t before=usec();
    startup();
#ifndef MINECRAFT_TEST
    if(open_tour>0 && open_tour<=6)tour_begin(open_tour-1);
#endif
    char line[380],*p=field_uint(line,"MINECRAFT init_ms=",(usec()-before)/1000);
    p=field_uint(p," near=",NEAR_RADIUS);field_uint(p," far=",g.far);log_line(line);
    int slot=0;
    int scenario=0;
    unsigned count=0,triangles=0,drops=0,peak=0,busy=0,max_busy=0;
    unsigned costs[60],late=0,recovered=0,shortest=0,owed=0;
#ifndef MINECRAFT_TEST
    unsigned controller_stamp=usec();
    int attract=1;
    unsigned previous_chapter=255,chapter_frames=0,chapter_start=0;
#endif
    unsigned cpu=0;
    load_target=100;
    uint32_t last=usec()-FRAME_US,begin=usec(),deadline=begin;
#ifdef MINECRAFT_TEST
    g.screen=PLAY;g.creative=1;
#ifdef OPAQUE_LEAVES
    log_line("MINECRAFT foliage=solid");
#else
    log_line("MINECRAFT foliage=cutout");
#endif
    begin=deadline=last=usec();
#endif
    while(!cancelled){
        unsigned now=usec();
        float dt=(now-last)*.000001f;last=now;
        if(dt>.15f)dt=.15f;
#ifdef MINECRAFT_TEST
        drive(scenario,count,dt);
#else
        if(__atomic_exchange_n(&request_save,0,__ATOMIC_ACQ_REL))snapshot();
        unsigned locale=__atomic_load_n(&system_lang,__ATOMIC_ACQUIRE);
        if(applied_lang!=locale){applied_lang=locale;g.english=(int)locale;}
        Input input=take_input();
        if((input.pressed&(A|B|START|UP|DOWN|LEFT|RIGHT))||g.screen!=TITLE)attract=0;
        int from_title=g.screen==TITLE;
        if(attract && g.screen==TITLE && g.time>=6.f){
            attract=0;tour_begin(0);
        }else update(input,dt);
        scenario=g.screen;
        /* World creation and save restoration can both take several
           frame periods. Start their game clocks after the loading card. */
        if((g.screen==TOUR && previous_chapter!=(unsigned)g.chapter) ||
           (from_title && g.screen==PLAY)){
            if(previous_chapter!=255 && chapter_frames){
                p=field_uint(line,"MINECRAFT completed=",previous_chapter);
                p=field_uint(p," frames=",chapter_frames);
                field_uint(p," wall_us=",now-chapter_start);
                log_line(line);
            }
            previous_chapter=(unsigned)g.chapter;
            count=triangles=busy=max_busy=drops=peak=late=recovered=shortest=owed=0;
            now=last=begin=deadline=chapter_start=usec();
            chapter_frames=0;
        }
        if(g.screen==TOUR)chapter_frames++;
        else previous_chapter=255;
#endif
        if(cancelled)break;
        cpu=__atomic_load_n(&cpu_pair,__ATOMIC_ACQUIRE);
#ifndef MINECRAFT_TEST
        if(cpu && now-controller_stamp>=5000000u){
            controller_stamp=now;
            int c0=cpu&255,c1=(cpu>>8)&255;
            /* Fast seam tracking uses worker times. The slower loop uses
               the host idle counters so LCD, radio and audio are included. */
            if(c0>85 && load_target>65)load_target-=5;
            else if(c0<80 && load_target<111)load_target+=3;
            else if(c1<90 && c0>=83 && load_target>72)load_target-=2;
        }
#endif
        publish_screen(g.screen);
        render(frames[slot]);
        wait_lcd();submit_lcd(frames[slot]);slot^=1;
        unsigned elapsed=usec()-now;
#ifndef MINECRAFT_TEST
        tune_scenery(elapsed);
#endif
        costs[count]=elapsed;late+=elapsed>FRAME_US;
        count++;triangles+=g.faces;drops+=g.overflow;
        if(g.faces>(int)peak)peak=g.faces;
        busy+=elapsed;if(elapsed>max_busy)max_busy=elapsed;
        pace_frame(&deadline);
        unsigned period=usec()-now;
        if(owed && period<FRAME_US){
            recovered++;
            if(!shortest || period<shortest)shortest=period;
        }
        owed=elapsed>FRAME_US;
        if(count>=60){
#ifdef MINECRAFT_TEST
            wait_lcd();
#endif
            unsigned interval=usec()-begin;
            for(unsigned i=1;i<count;i++){
                unsigned j=i,key=costs[i];
                while(j&&costs[j-1]>key){costs[j]=costs[j-1];j--;}
                costs[j]=key;
            }
            g.rate=interval?600000000u/interval:0;
            p=field_uint(line,"MINECRAFT sample=",scenario);
            p=field_uint(p," map=",g.map);p=field_uint(p," n=",count);
            p=field_uint(p," wall_us=",interval);p=field_uint(p," fps100=",interval>9?600000000u/(interval/10u):0);
            p=field_uint(p," busy_us=",busy/count);p=field_uint(p," worst_us=",max_busy);
            p=field_uint(p," tris=",triangles/count);p=field_uint(p," peak=",peak);
            p=field_uint(p," overflow=",drops);p=field_uint(p," battle=",g.battle);
            p=field_uint(p," p95_busy=",costs[56]);p=field_uint(p," late=",late);
            p=field_uint(p," caught=",recovered);p=field_uint(p," min_catch_us=",shortest);
            p=field_uint(p," boss_hp=",g.boss);
            p=field_uint(p," core0=",cpu&255);
            p=field_uint(p," core1=",(cpu>>8)&255);
            p=field_uint(p," seam=",view.seam);
            p=field_uint(p," pages=",world_resident());
            p=field_uint(p," loaded=",world_loads());
            p=field_uint(p," chapter=",g.chapter);
            p=field_uint(p," radius=",scene_radius());
#ifndef MINECRAFT_TEST
            p=field_uint(p," target=",load_target);
#endif
            field_uint(p," items=",drops_count());
            log_line(line);sound_report();
            count=triangles=busy=max_busy=drops=peak=late=recovered=shortest=0;
#ifdef MINECRAFT_TEST
            if(++scenario==11){log_line("MINECRAFT TEST DONE");yield_ms(1300);return;}
            if(scenario==9||scenario==10){
                start_map(0,1,74191);
                g.x=scenario==9?566:1961;g.z=scenario==9?513:2008;g.y=39;
                scene_reset();fauna_reset();
            }else if(scenario==6){
                start_map(0,1,74191);g.x=128.5f;g.z=176.5f;g.y=20;g.pitch=-.26f;
            }else if(scenario>=3 && scenario<6){
                int m=scenario==3?1:scenario==4?2:0;
                start_map(m,1,74191+7919*m);
            }
            begin=deadline=usec();
            if(scenario<7||scenario>8)last=begin;
#else
            begin=usec();
#endif
        }
    }
}
