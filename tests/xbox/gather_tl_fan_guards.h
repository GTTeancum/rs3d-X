// Included only in the donor-free producer oracle after the real Fan definition.
static bool gather_fan_guard_tests(void)
{
    _Static_assert(sizeof(ModernVert)==36 && offsetof(ModernVert,row)==32,"actual native queue layout");
    if(s_out || s_draws || s_outMax || s_drawMax)return false;
    _Alignas(16) ModernVert actual[40],expected[40];
    _Alignas(16) D3DTLVERTEX src[8],saved[8];
    ModernDraw states[4],key={0};
    LitCorner lit[8]={0};
    static const int labels[]={-3,-1,0,1,37,1023};
    unsigned cases=0,corners=0;uint32_t seed0=0x2844d9b1;
    for(unsigned n=3;n<=8;n++)for(unsigned offset=0;offset<4;offset++)
      for(unsigned present=0;present<2;present++)for(unsigned id=0;id<sizeof labels/sizeof *labels;id++){
        memset(actual,0x63,sizeof actual);memcpy(expected,actual,sizeof expected);
        for(unsigned j=0;j<8;j++){
            uint32_t raw[8];
            for(unsigned k=0;k<8;k++){seed0^=seed0<<13;seed0^=seed0>>17;seed0^=seed0<<5;raw[k]=seed0;}
            memcpy(&src[j],raw,sizeof raw);
        }
        memcpy(saved,src,sizeof saved);memset(states,0x81,sizeof states);
        s_out=actual+1;s_outMax=32;s_outCount=offset;
        s_draws=states+1;s_drawMax=2;s_drawCount=0;
        unsigned write=1+offset;
        const float row=present?(float)labels[id]:-1.0f;
        for(unsigned i=2;i<n;i++){
            const unsigned ix[]={0,i-1,i};
            for(unsigned c=0;c<3;c++,write++){
                memcpy(&expected[write].tl,&src[ix[c]],32);
                expected[write].row=row;
            }
        }
        Fan(&key,src,n,present?lit:NULL,labels[id],NULL);
        if(s_outCount!=offset+3*(n-2) || s_drawCount!=1 || states[1].first!=offset || states[1].count!=3*(n-2) ||
           memcmp(expected,actual,sizeof expected) || memcmp(src,saved,sizeof src))return false;
        ++cases;corners+=3*(n-2);
      }
    s_out=NULL;s_draws=NULL;s_outCount=s_drawCount=s_outMax=s_drawMax=0;
    fprintf(stderr,"actual Fan full 36-byte+guards cases=%u emitted=%u all four output alignments\n",cases,corners);
    return true;
}
