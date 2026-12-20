#include <stdio.h>
#include "noise.c"
int main(void){
    static int16_t mono[40000];
    FILE *f=fopen("dry.pcm","wb");if(!f)return 1;
    for(int i=0;i<FX_COUNT;i++){
        int n=effects[i].points[effects[i].size-1].ms*16;
        if(n>40000)return 2;
        noise_reset();noise_play(i);noise_fill(mono,n);
        if(fwrite(&n,sizeof n,1,f)!=1 || fwrite(mono,2,n,f)!=(size_t)n)return 3;
    }
    return fclose(f);
}
