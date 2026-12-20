/* Follow the actual generated wood, requiring two blocks of headroom
   and an edge connection at every corner. No table of tunnel segments. */
static void trail_checks(void){
    static const int hubs[][2]={{114,104},{55,130},{197,80},{147,70},{171,137},{124,163}};
    static const int dx[]={1,0,-1,0},dz[]={0,1,0,-1};
    static uint8_t seen[256][256];
    static int queue[256*256];
    for(int map=0;map<3;map++){
        start_map(map,0,74191u+7919u*map);
        memset(seen,0,sizeof seen);
        queue[0]=104*256+114;seen[104][114]=1;
        int end=1;
        for(int k=0;k<end;k++)for(int dir=0;dir<4;dir++){
            int x=(queue[k]&255)+dx[dir],z=(queue[k]>>8)+dz[dir];
            if((unsigned)x>=256||(unsigned)z>=256||seen[z][x])continue;
            if(block(x,4,z)!=PLANK||solid(block(x,5,z))||solid(block(x,6,z)))continue;
            seen[z][x]=1;
            queue[end++]=z*256+x;
        }
        for(int j=0;j<6;j++){
            int x=hubs[j][0],z=hubs[j][1];
            assert(seen[z][x]);
            if(j>=3)continue;
            for(int k=0;k<=30;k++){
                int y=19-k/2;
                assert(block(x,y,z+30-k)==PLANK);
                for(int h=1;h<=3;h++)assert(!solid(block(x,y+h,z+30-k)));
            }
        }
        printf("map %d: six connected chambers, %d walkable boards, three stairways OK\n",map,end);
    }
    start_map(0,0,74191u);
    g.x=114.5f;g.z=127.5f;g.y=17;g.pitch=-.22f;g.yaw=0;
    aim();snap("uphill.raw");
    g.y=5;g.z=104.5f;g.pitch=.32f;g.yaw=2.37f;
    aim();snap("junction.raw");
    g.yaw=0;
    for(int i=0;i<320 && g.z<134.25f;i++)
        update((Input){0,0,0,1000,0,0},.05f);
    printf("walked back to %.1f %.1f %.1f\n",g.x,g.y,g.z);
    assert(g.screen==PLAY&&g.z>=134.25f&&g.y>=19.9f);
}
