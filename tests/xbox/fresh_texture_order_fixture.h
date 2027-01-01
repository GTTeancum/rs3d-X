// Donor-free NXDK extension of the existing texture fixture. Queue all draws
// and writes before reading any pixels. Enable on both control and candidate.
static void order_fill_bytes(uint8_t dst[4*4*4],uint32_t argb)
{
    for(unsigned i=0;i<16;i++){
        dst[i*4+0]=argb>>16;dst[i*4+1]=argb>>8;dst[i*4+2]=argb;dst[i*4+3]=argb>>24;
    }
}
static void order_update(XboxNvTexture *t,uint32_t argb)
{
    uint8_t data[4*4*4];order_fill_bytes(data,argb);
    if(!xbox_NvTextureUpdate(t,0,0,4,4,data,16))fail("native ordered texture update");
}
static void order_draw(unsigned slot,const XboxNvTexture *t)
{
    float left=8+72*slot,right=left+56,top=452,bottom=476;
    float p[6][2]={{left,top},{right,top},{left,bottom},{right,top},{right,bottom},{left,bottom}};
    D3DTLVERTEX v[6]={0};
    for(unsigned i=0;i<6;i++)v[i]=(D3DTLVERTEX){p[i][0],p[i][1],0.5f,1.0f,
        0xffffffff,0xff000000,0.25f,0.25f};
    XboxNvState s={.color=XBOX_NV_TEXTURE,.alpha=XBOX_NV_VERTEX,.rgba_write_mask=15,
        .clamp_u=true,.clamp_v=true,.scissor={0,0,640,480}};
    if(!xbox_NvDrawTL(v,6,&s,t))fail("native ordered texture draw");
}
static const uint32_t order_colors[]={0xffff0000,0xff00ff00,0xff0000ff,0xffffff00,
                                     0xff000000,0xff00ffff,0xffff00ff,0xffffffff};
static void verify_order_pixels(const uint32_t *fb,uint32_t pitch,unsigned presented_flag)
{
    if(!fb||pitch<640*4)fail("native ordered texture readback");
    uint32_t observed=0,guards=0;
    for(unsigned y=454;y<474;y++){
        const volatile uint32_t *row=(const uint32_t*)((const uint8_t*)fb+y*pitch);
        for(unsigned n=0;n<8;n++){
            for(unsigned x=10+72*n;x<62+72*n;x++,observed++)
                if(row[x]!=order_colors[n])fail("GPU sampled the wrong upload generation");
            if(row[68+72*n]!=0xff000000)fail("native texture order guard");
            guards++;
        }
    }
    xbox_tex_receipt[11+presented_flag]=observed;
    xbox_tex_receipt[13]|=guards<<(16*presented_flag);
}
static void check_texture_submission_order(void)
{
    XboxNvTexture a={0},b={0},c={0},d={0};
    uint8_t src[4*4*4];order_fill_bytes(src,order_colors[0]);
    if(!xbox_NvTextureCreate(&a,4,4,src,16))fail("native fresh filled allocation");
    XboxNvTexture alias_a=a;order_draw(0,&alias_a);
    if(!xbox_NvTextureCreate(&b,4,4,NULL,0))fail("native fresh empty allocation");
    order_update(&b,order_colors[1]);order_draw(1,&b);
    order_update(&a,order_colors[2]);order_draw(2,&a);
    order_update(&b,order_colors[3]);order_draw(3,&b);
    if(!xbox_NvTextureCreate(&c,4,4,NULL,0))fail("native fresh alias allocation");
    XboxNvTexture alias_c=c;order_draw(4,&alias_c); // zero backing, opaque vertex alpha
    order_update(&c,order_colors[5]);order_draw(5,&c);
    if(!xbox_NvTextureCreate(&d,4,4,NULL,0))fail("native unrelated allocation");
    order_update(&a,order_colors[6]);order_draw(6,&a);
    order_update(&d,order_colors[7]);order_draw(7,&d);
    // Nothing above asks for a GPU readback or target switch.
    uint32_t pitch=0;const uint32_t *fb=xbox_NvReadBack(&pitch);
    verify_order_pixels(fb,pitch,0);
    xbox_NvTextureDestroy(&d);xbox_NvTextureDestroy(&c);xbox_NvTextureDestroy(&b);xbox_NvTextureDestroy(&a);
}
