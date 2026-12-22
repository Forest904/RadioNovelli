#define _GNU_SOURCE
#include "src/platform/storage/persistent_state.h"
#include <openssl/pem.h>
#include <openssl/x509v3.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* Bounded PEM import. No shell, passwords, arbitrary destination or overwrite. */
static unsigned char data[3][65537];
static size_t sizes[3];
static const char *names[]={"ca.pem","client.pem","key.pem"};
static int no_password(char *buf,int size,int rw,void *ctx)
{ (void)buf; (void)size; (void)rw; (void)ctx; return 0; }
static bool id_valid(const char *id)
{
    if(!*id || strlen(id)>32) return false;
    for(;*id;++id) if(!((*id>='a'&&*id<='z') || (*id>='0'&&*id<='9') || *id=='-' || *id=='_')) return false;
    return true;
}
static bool read_files(const char *path)
{
    int dir=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC); if(dir<0) return false;
    bool ok=true; struct stat st;
    for(unsigned i=0;i<3 && ok;++i) {
        int fd=openat(dir,names[i],O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
        if(fd<0) { if(i && errno==ENOENT) continue; ok=false; break; }
        ok=!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size>0 && st.st_size<=65536;
        if(ok) { sizes[i]=(size_t)st.st_size; ok=read(fd,data[i],sizes[i])==(ssize_t)sizes[i]; }
        close(fd);
    }
    close(dir); return ok && (!!sizes[1]==!!sizes[2]);
}
static bool certificates_valid(void)
{
    BIO *bio=BIO_new_mem_buf(data[0],(int)sizes[0]);
    STACK_OF(X509_INFO) *ca=PEM_X509_INFO_read_bio(bio,NULL,no_password,NULL); BIO_free(bio);
    X509_STORE *store=X509_STORE_new(); bool ok=ca && store && sk_X509_INFO_num(ca)>0;
    if(ok) for(int i=0;i<sk_X509_INFO_num(ca);++i) {
        X509 *x=sk_X509_INFO_value(ca,i)->x509;
        if(!x || X509_check_ca(x)<=0 || X509_cmp_current_time(X509_get0_notBefore(x))>=0 ||
           X509_cmp_current_time(X509_get0_notAfter(x))<=0 || !X509_STORE_add_cert(store,x)) ok=false;
    }
    if(ok && sizes[1]) {
        bio=BIO_new_mem_buf(data[1],(int)sizes[1]); X509 *client=PEM_read_bio_X509(bio,NULL,no_password,NULL); BIO_free(bio);
        bio=BIO_new_mem_buf(data[2],(int)sizes[2]); EVP_PKEY *key=PEM_read_bio_PrivateKey(bio,NULL,no_password,NULL); BIO_free(bio);
        X509_STORE_CTX *ctx=X509_STORE_CTX_new();
        ok=client && key && ctx && X509_check_private_key(client,key)==1 &&
            X509_STORE_CTX_init(ctx,store,client,NULL)==1;
        if(ok) { X509_STORE_CTX_set_purpose(ctx,X509_PURPOSE_SSL_CLIENT); ok=X509_verify_cert(ctx)==1; }
        X509_STORE_CTX_free(ctx); EVP_PKEY_free(key); X509_free(client);
    }
    sk_X509_INFO_pop_free(ca,X509_INFO_free); X509_STORE_free(store); return ok;
}
static bool install(const char *id)
{
    if(!radio_persist_begin()) return false;
    const char *root="/persist/radio4g-data/wifi-certificates";
    bool ok=mkdir(root,0700)==0 || errno==EEXIST;
    int dir=ok?open(root,O_DIRECTORY|O_RDONLY|O_NOFOLLOW|O_CLOEXEC):-1;
    struct stat st; char temp[48]; snprintf(temp,sizeof(temp),".%s.tmp",id);
    ok=dir>=0 && !fstat(dir,&st) && st.st_uid==geteuid() && !(st.st_mode&077);
    if(ok) ok=fstatat(dir,id,&st,AT_SYMLINK_NOFOLLOW)!=0 && errno==ENOENT;
    bool created=ok && mkdirat(dir,temp,0700)==0;
    int stage=created?openat(dir,temp,O_DIRECTORY|O_RDONLY|O_NOFOLLOW|O_CLOEXEC):-1;
    ok=stage>=0;
    for(unsigned i=0;i<3 && ok;++i) if(sizes[i]) {
        int fd=openat(stage,names[i],O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW|O_CLOEXEC,0600);
        ok=fd>=0 && write(fd,data[i],sizes[i])==(ssize_t)sizes[i] && fsync(fd)==0;
        if(fd>=0 && close(fd)) ok=false;
    }
    bool published=false;
    if(ok) { ok=fsync(stage)==0 && renameat(dir,temp,dir,id)==0; published=ok; }
    if(ok) ok=fsync(dir)==0;
    if(!ok && !published && stage>=0) for(unsigned i=0;i<3;++i) unlinkat(stage,names[i],0);
    if(stage>=0) close(stage);
    if(created && !ok && !published) unlinkat(dir,temp,AT_REMOVEDIR);
    if(dir>=0) close(dir);
    if(!radio_persist_end()) ok=false;
    return ok;
}
int main(int argc,char **argv)
{
    if(argc!=4 || (strcmp(argv[1],"--check") && strcmp(argv[1],"--import")) || !id_valid(argv[2])) {
        fprintf(stderr,"usage: radio4g-wifi-certificates --check|--import ID DIRECTORY\n"); return 2;
    }
    bool importing=!strcmp(argv[1],"--import"); char expected[128];
    snprintf(expected,sizeof(expected),"/run/radio4g-wifi-import/%s",argv[2]);
    bool ok=(!importing || !strcmp(expected,argv[3])) && read_files(argv[3]) && certificates_valid();
    if(ok && importing) ok=install(argv[2]);
    OPENSSL_cleanse(data,sizeof(data));
    puts(ok?(importing?"WIFI_CERTIFICATES imported":"WIFI_CERTIFICATES valid"):"WIFI_CERTIFICATES rejected (PEM, CA, key, validity, identity or storage)");
    return ok?0:1;
}
