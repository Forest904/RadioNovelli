#include "components/browser/frame_decode.h"
#include <string.h>

static void copy_rgb565(uint16_t *out,const unsigned char *rgb,unsigned count)
{
    for(unsigned x=0;x<count;++x,rgb+=3)
        out[x]=(uint16_t)(((rgb[0]&0xf8u)<<8)|((rgb[1]&0xfcu)<<3)|(rgb[2]>>3));
}

#ifdef RADIO_BROWSER_JPEG_TURBO
#include <setjmp.h>
#include <stdio.h>
#include <jpeglib.h>

typedef struct {
    struct jpeg_error_mgr base;
    jmp_buf failure;
} decoder_error_t;

static void decode_failed(j_common_ptr jpeg)
{
    decoder_error_t *error=(decoder_error_t *)jpeg->err;
    longjmp(error->failure,1);
}

bool browser_decode_rgb565(const unsigned char *data,size_t size,unsigned width,unsigned height,uint16_t *out)
{
    if(!width || width>1024 || !height || height>480) return false;
    struct jpeg_decompress_struct jpeg={0};
    decoder_error_t error;
    jpeg.err=jpeg_std_error(&error.base);
    error.base.error_exit=decode_failed;
    if(setjmp(error.failure)) { jpeg_destroy_decompress(&jpeg); return false; }
    jpeg_create_decompress(&jpeg);
    jpeg_mem_src(&jpeg,data,size);
    bool valid=jpeg_read_header(&jpeg,TRUE)==JPEG_HEADER_OK &&
        jpeg.image_width==width && jpeg.image_height==height && jpeg.num_components==3;
    if(valid) {
        jpeg.out_color_space=JCS_RGB;
        valid=jpeg_start_decompress(&jpeg);
    }
    unsigned char rgb[3*1024];
    while(valid && jpeg.output_scanline<height) {
        unsigned row=jpeg.output_scanline;
        JSAMPROW line=rgb;
        valid=jpeg_read_scanlines(&jpeg,&line,1)==1;
        if(valid) copy_rgb565(out+row*width,rgb,width);
    }
    if(valid) valid=jpeg_finish_decompress(&jpeg);
    jpeg_destroy_decompress(&jpeg);
    return valid;
}
#else
#include "src/libs/tjpgd/tjpgd.h"
typedef struct {
    const unsigned char *data;
    size_t size;
    uint16_t *out;
    unsigned width,height;
} decoder_t;

static size_t read_jpeg(JDEC *jpeg,uint8_t *buffer,size_t bytes)
{
    decoder_t *input=jpeg->device;
    if(bytes>input->size) bytes=input->size;
    if(buffer) memcpy(buffer,input->data,bytes);
    input->data+=bytes;
    input->size-=bytes;
    return bytes;
}

static int write_jpeg(JDEC *jpeg,void *pixels,JRECT *area)
{
    decoder_t *input=jpeg->device;
    if(area->left>area->right || area->top>area->bottom ||
       area->right>=input->width || area->bottom>=input->height) return 0;
    unsigned width=area->right-area->left+1u;
    const unsigned char *row=pixels;
    for(unsigned y=area->top;y<=area->bottom;++y,row+=width*3u)
        copy_rgb565(input->out+y*input->width+area->left,row,width);
    return 1;
}

bool browser_decode_rgb565(const unsigned char *data,size_t size,unsigned width,unsigned height,uint16_t *out)
{
    uint32_t workspace[4096/sizeof(uint32_t)];
    decoder_t input={data,size,out,width,height};
    JDEC jpeg;
    return jd_prepare(&jpeg,read_jpeg,workspace,sizeof(workspace),&input)==JDR_OK &&
           jpeg.width==width && jpeg.height==height && jd_decomp(&jpeg,write_jpeg,0)==JDR_OK;
}
#endif
