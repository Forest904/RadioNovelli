#define _POSIX_C_SOURCE 200809L
#include "microphone/microphone.h"
#include <mbedtls/sha256.h>
#include <math.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static unsigned get(const unsigned char *p,unsigned n)
{ unsigned v=0; for(unsigned i=0;i<n;i++) v|=(unsigned)p[i]<<(8*i); return v; }
static void put(unsigned char *p,unsigned v,unsigned n)
{ for(unsigned i=0;i<n;i++) p[i]=(unsigned char)(v>>(8*i)); }
void mic_hash(const void *data,unsigned size,char out[65])
{
    unsigned char hash[32]; static const char hex[]="0123456789abcdef";
    if(mbedtls_sha256(data,size,hash,0)) { out[0]=0; return; }
    for(unsigned i=0;i<32;i++) { out[2*i]=hex[hash[i]>>4]; out[2*i+1]=hex[hash[i]&15]; } out[64]=0;
}
void mic_levels(const int16_t *p,unsigned frames,mic_level_t out[2])
{
    memset(out,0,2*sizeof(*out)); if(!frames) return;
    for(unsigned c=0;c<2;c++) {
        double sum=0,square=0,peak=0; unsigned clip=0;
        for(unsigned i=0;i<frames;i++) { double x=p[2*i+c]; sum+=x; square+=x*x;
            if(fabs(x)>peak) peak=fabs(x);
            if(x>=32760 || x<=-32760) clip++;
        }
        double dc=sum/frames,variance=fmax(0,square/frames-dc*dc);
        out[c]=(mic_level_t){dc,sqrt(square/frames),sqrt(variance),peak,clip};
    }
}
bool mic_wav_read(const char *path,mic_record_t *r,int16_t **samples)
{
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW); struct stat st;
    if(fd<0) return false;
    bool ok=!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size>=48 && st.st_size<=44+MIC_RATE*MIC_SECONDS*4;
    unsigned n=ok?(unsigned)st.st_size:0; unsigned char *data=ok?malloc(n):NULL;
    if(!data) ok=false;
    unsigned pos=0;
    while(ok && pos<n) { ssize_t got=read(fd,data+pos,n-pos); if(got<=0) ok=false; else pos+=(unsigned)got; }
    close(fd);
    if(ok) ok=!memcmp(data,"RIFF",4) && get(data+4,4)==n-8 && !memcmp(data+8,"WAVEfmt ",8) &&
        get(data+16,4)==16 && get(data+20,2)==1 && get(data+22,2)==2 && get(data+24,4)==MIC_RATE &&
        get(data+28,4)==MIC_RATE*4 && get(data+32,2)==4 && get(data+34,2)==16 &&
        !memcmp(data+36,"data",4) && get(data+40,4)==n-44 && (n-44)%4==0;
    if(ok) {
        r->frames=(n-44)/4; mic_hash(data,n,r->hash); ok=r->hash[0]!=0;
        mic_levels((int16_t *)(data+44),r->frames,r->levels);
        if(ok && samples) { memmove(data,data+44,n-44); *samples=(int16_t *)data; data=NULL; }
    }
    free(data); return ok;
}
bool mic_wav_write(const char *path,const int16_t *samples,unsigned frames)
{
    if(!frames || frames>MIC_RATE*MIC_SECONDS) return false;
    unsigned n=44+frames*4; unsigned char *data=calloc(1,n); if(!data) return false;
    memcpy(data,"RIFF",4); put(data+4,n-8,4); memcpy(data+8,"WAVEfmt ",8); put(data+16,16,4);
    put(data+20,1,2); put(data+22,2,2); put(data+24,MIC_RATE,4); put(data+28,MIC_RATE*4,4);
    put(data+32,4,2); put(data+34,16,2); memcpy(data+36,"data",4); put(data+40,frames*4,4);
    memcpy(data+44,samples,frames*4);
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600); bool ok=fd>=0;
    unsigned pos=0;
    while(ok && pos<n) { ssize_t written=write(fd,data+pos,n-pos); if(written<=0) ok=false; else pos+=(unsigned)written; }
    if(fd>=0) { if(fsync(fd)) ok=false; if(close(fd)) ok=false; }
    if(!ok && fd>=0) unlink(path);
    free(data); return ok;
}
