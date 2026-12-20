/* Desktop-only inputs and fixtures. No game or renderer hooks are needed. */
static void journey_checks(void) {
    const Input idle = {0};
    acknowledge_save();
    start_map(0,0,74191u);

    /* A level, one-block-deep pool meets a sand bank. Keeping the fixture
       flat isolates swimming from the auto-jump on dry stairs. */
    for (int z=125; z<=140; ++z) for (int x=127; x<=129; ++x) {
        put_raw(x,SEA-1,z,SAND);
        put_raw(x,SEA,z,z<130 ? WATER : SAND);
        for (int y=SEA+1; y<HEIGHT; ++y) put_raw(x,y,z,AIR);
    }
    for (int fps=12; fps<=18; ++fps) {
        float dt=1.f/fps;
        g.x=128.5f; g.y=SEA; g.z=127.5f; g.yaw=0;
        g.vy=0; g.grounded=0;
        update(idle,dt);
        assert(g.wet && !g.under);
        for (int i=0; i<2*fps; ++i)
            update((Input){A,0,0,1000,0,0},dt);
        for (int i=0; i<fps; ++i) update(idle,dt);
        assert(g.screen==PLAY && g.z>130.5f && g.z<140);
        assert(g.grounded && !g.wet && g.y==SEA+1);
        acknowledge_save();
    }

    /* Isolate the final shot at the generated arena. The inventory and
       remaining boss HP are fixtures; the bow is made through the menu. */
    start_map(0,0,74191u);
    g.bag[CRYSTAL]=2;
    const unsigned recipe[]={Y,DOWN,DOWN,A,Y};
    const float dt=1.f/15.f;
    for (unsigned i=0; i<sizeof recipe/sizeof recipe[0]; ++i)
        update((Input){0,recipe[i],0,0,0,0},dt);
    assert(g.screen==PLAY && g.bow && !g.bag[CRYSTAL]);
    g.x=128.5f; g.y=20; g.z=188.5f; g.boss=15;
    /* Look back along the bridge at the incoming dragon above the water. */
    g.yaw=3.14159265f; g.pitch=-.44f;
    update(idle,dt);
    assert(g.battle && g.boss==15);
    int short_hit=fauna_attack(4.1f,17);
    assert(!short_hit && g.boss==15);
    for (int y=20; y<=27; ++y) put_raw(128,y,186,STONE);
    int obstructed=fauna_attack(44,15);
    assert(!obstructed && g.boss==15);
    for (int y=20; y<=27; ++y) put_raw(128,y,186,AIR);
    update((Input){RT,RT,0,0,0,0},dt);
    assert(g.screen==VICTORY && !g.boss && !g.battle);
    assert(g.kills==1 && g.bag[CRYSTAL]==12 && dirty_save());
    acknowledge_save();
    update((Input){0,A,0,0,0,0},dt);
    float before=g.z;
    update((Input){UP,0,0,0,0,0},dt);
    assert(g.screen==PLAY && g.z<before && !g.boss && !g.battle);
    puts("shore exit at 12-18 FPS, bow, reach, obstruction, victory and continued play OK");
}
