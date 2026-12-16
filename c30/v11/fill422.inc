enum { W=5568, H=128, BANDS=29, PLANE=W*H, MCUS=W/16*(H/8),
       LIMIT=1024*1024, SOF=556, SOS=575, HEADER422=589 };
_Static_assert(H*BANDS==3712 && MCUS<=65535,"whole MCU rows");
#if C30_STRIPES
static __attribute__((noinline,noclone,optimize("O3"))) int fill422(struct u10_jpg *j,const uint8_t *raw,const struct u10_color *c,
#else
static __attribute__((noinline)) int fill422(struct u10_jpg *j,const uint8_t *raw,const struct u10_color *c,
#endif
                   uint8_t *yc,unsigned band){
    if(band>=BANDS)return 0;
    for(unsigned y=0;y<H;y+=2){
        unsigned row=band*H+y;
        if(!(y&15)){
            if(!software_idle())return 0;
            preview_progress(row,3712);
        }
        for(unsigned x=0;x<W;x+=2){
            int t[3],dy[4];
            c30_cell(raw,x+16,row+8,0,c,j,t,dy);
            int l=(77*t[0]+150*t[1]+29*t[2]+128)>>8;
            uint8_t *p=yc+y*W+x;
            p[0]=clamp8(l+dy[0]);p[1]=clamp8(l+dy[1]);
            p[W]=clamp8(l+dy[2]);p[W+1]=clamp8(l+dy[3]);
            p+=PLANE;
            /* Same chroma sample as v10.2, expanded vertically.
             * Cb,Cr order validated against the v11.0 physical stripe. */
            p[0]=p[W]=128+((-43*t[0]-85*t[1]+128*t[2])>>8);
            p[1]=p[W+1]=128+((128*t[0]-107*t[1]-21*t[2])>>8);
        }
    }
    return 1;
}
