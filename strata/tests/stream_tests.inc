/* Desktop regression fixtures. Exercise the public game/save interfaces so
   the test also covers the page chains used when a column is regenerated. */
static void stream_checks(void) {
    enum { X0=1739, Z0=1671, Y0=HEIGHT-1, SHIFT=2*PAGE_GRID*PAGE_SIDE };
    unsigned packed[DROP_MAX], again[DROP_MAX];
    static unsigned char saved[20000];
    acknowledge_save();
    start_map(0,1,74191u);
    g.x=X0+.5f; g.y=Y0-1; g.z=Z0-2.5f;
    g.fly=1; g.yaw=g.pitch=0; g.selected=PLANK;
    /* One raw support in the same page. Only the block placed with B
       should survive an eviction. Both axes require all eleven bits. */
    assert(block(X0,Y0,Z0)==AIR && block(X0,Y0,Z0+1)==AIR);
    put_raw(X0,Y0,Z0+1,STONE);
    aim();
    assert(g.highlight==STONE && g.px==X0 && g.py==Y0 && g.pz==Z0);
    step(B);
    assert(block(X0,Y0,Z0)==PLANK);
    g.x-=SHIFT; g.z-=SHIFT;
    unsigned before=world_loads();
    (void)world_column(X0-SHIFT,Z0-SHIFT);
    assert(world_loads()==before+1);
    g.x+=SHIFT; g.z+=SHIFT;
    assert(block(X0,Y0,Z0)==PLANK && block(X0,Y0,Z0+1)==AIR);
    assert(world_loads()==before+2 && world_resident()<=PAGE_COUNT);

    /* Full pool, including world corner, maximum Y and material 15. */
    for (int i=0;i<DROP_MAX;i++) {
        int x=SIDE-1-i*3, z=SIDE-1-i*7, y=HEIGHT-1-i, id=15-i%15;
        int ok=drops_spawn(x,y,z,id);
        assert(ok);
        packed[i]=(unsigned)x|((unsigned)z<<11)|((unsigned)y<<22)|((unsigned)id<<28);
    }
    int over=drops_spawn(X0,Y0,Z0,STONE);
    assert(!over && drops_count()==DROP_MAX);
    before=world_loads();
    drops_tick(.1f);
    assert(drops_pack(again)==DROP_MAX && !memcmp(packed,again,sizeof packed));
    drops_reset();
    drops_unpack(packed,DROP_MAX);
    assert(world_loads()==before && drops_pack(again)==DROP_MAX);
    assert(!memcmp(packed,again,sizeof packed));
    snapshot();
    unsigned n=0;
    const void *buf=save_bytes(&n);
    assert(n && n<=sizeof saved);
    memcpy(saved,buf,n); acknowledge_save();
    start_map(1,0,82110u);
    assert(drops_count()==0);
    int recovered=recover(saved,n);
    assert(recovered);
    g.screen=TITLE; g.cursor=0; step(A);
    assert(g.screen==PLAY && g.x==X0+.5f && g.z==Z0-2.5f && g.y==Y0-1);
    assert(block(X0,Y0,Z0)==PLANK && drops_pack(again)==DROP_MAX);
    assert(!memcmp(packed,again,sizeof packed));
    /* A full cache of sleeping drops must not lock creative mode. */
    g.cooldown=0;
    step(X);
    assert(block(X0,Y0,Z0)==AIR);
    for(int i=0;i<30;i++)drops_tick(.1f);
    assert(drops_count()==0);

    /* Seal a 3x2x3 space underground. PAUSE excludes the weapon and
       interaction overlays, so even the corners must see the room. */
    drops_reset(); combat_reset(); g.screen=PAUSE; g.highlight=0;
    const int cx=1723,cz=1547;
    for (int z=-2;z<=2;z++) for (int x=-2;x<=2;x++) {
        for (int y=5;y<=8;y++) {
            int wall=x==-2 || x==2 || z==-2 || z==2 || y==5 || y==8;
            put_raw(cx+x,y,cz+z,wall?STONE:AIR);
        }
        invalidate(cx+x,cz+z);
    }
    g.x=cx+.5f; g.y=6.199f; g.z=cz+1.70f;
    scene_reset();
    static const float angles[][2]={
        {0,0},{.45f,-.48f},{-.7f,.28f},{0,-1.4f},{1.57f,-1.2f},
        {-1.57f,-1.38f},{3.14f,-.65f},{2.36f,1.35f}
    };
    unsigned count=(unsigned)(sizeof angles/sizeof angles[0]);
    for (unsigned j=0;j<count;j++) {
        g.yaw=angles[j][0]; g.pitch=angles[j][1];
        memset(depth,0,sizeof depth);
        render(fb);
        /* No point on the inner shell is over five blocks away.
           A far surface visible through a crack is a failure too. */
        for (int i=0;i<W*H;i++) if (depth[i]<1500) {
            fprintf(stderr,"room view %u pixel %d,%d depth %u\n",
                    j,i%W,i/W,(unsigned)depth[i]);
            assert(depth[i]>=1500);
        }
    }
    printf("page eviction, save/restore, %d packed drops and %u sealed room views OK\n",
           DROP_MAX,count);
}
