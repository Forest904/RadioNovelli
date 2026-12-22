#include "src/services/connected/connected_catalog.h"
#include "src/services/media/music_clip.h"
#include "src/services/connected/web_directory_client.h"
#include <cJSON.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(expr) do { if(!(expr)) { fprintf(stderr,"Failure at line %d\n",__LINE__); return 1; } } while(0)
static bool recognize(const connected_config_t *cfg,const char *filename,const char *expected)
{
    FILE *f=fopen(filename,"rb");
    if(!f) return false;
    unsigned char *data=malloc(716801);
    if(!data) { fclose(f); return false; }
    size_t n=fread(data,1,716801,f); fclose(f);
    connected_reply_t r={0};
    bool ok=n<=716800 && connected_post(cfg,"/api/v1/music/recognize","audio/wav",data,n,NULL,&r);
    free(data);
    if(expected && ok) {
        cJSON *obj=cJSON_Parse((const char *)r.data);
        const char *title=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj,"title"));
        ok=r.status==200 && title && !strcmp(expected,title); cJSON_Delete(obj);
    } else ok=ok && r.status==204;
    connected_reply_close(&r); return ok;
}
static int capture_fixture(const char *input,const char *output)
{
    char query[256];
    music_search_query(query,sizeof(query),"Lucky Man","The Verve");
    CHECK(!strcmp(query,"Lucky Man The Verve"));
    music_search_query(query,sizeof(query),"Once in a Lifetime","Talking Heads");
    CHECK(!strcmp(query,"Once in a Lifetime Talking Heads"));
    music_search_query(query,sizeof(query),NULL,"Talking Heads");
    CHECK(!strcmp(query,"Talking Heads"));
    FILE *f=fopen(input,"rb"); CHECK(f);
    unsigned char *wav=malloc(MUSIC_WAV_BYTES); CHECK(wav);
    for(unsigned source=0;source<RADIO_SOURCE_COUNT;++source) {
        bool supported=source<=RADIO_SD;
        CHECK(music_clip_begin((radio_source_t)source)==supported);
        if(!supported) continue;
        rewind(f);
        int16_t samples[2048];
        size_t n;
        while((n=fread(samples,4,1024,f))>0)
            music_clip_feed((radio_source_t)source,samples,(unsigned)n,48000);
        CHECK(music_clip_take(wav));
        CHECK(!music_clip_take(wav));
    }
    fclose(f); f=fopen(output,"wb"); CHECK(f);
    CHECK(fwrite(wav,1,MUSIC_WAV_BYTES,f)==MUSIC_WAV_BYTES && fclose(f)==0);
    free(wav); return 0;
}
static int directory_fixture(const char *profile,const char *name)
{
    connected_config_t config;
    CHECK(connected_config_read(profile,&config));
    web_directory_page_t page={0};
    strcpy(page.query.filter[WEB_FILTER_COUNTRY],"IT");
    strcpy(page.query.filter[WEB_FILTER_REGION],"Lazio");
    strcpy(page.query.filter[WEB_FILTER_GENRE],"jazz");
    CHECK(web_directory_fetch(&config,NULL,&page));
    CHECK(page.status==WEB_DIRECTORY_READY && page.count==1 && page.total==1);
    CHECK(!strcmp(page.stations[0].name,name));
    CHECK(page.facet_count[0]==1 && !strcmp(page.facets[0][0].value,"IT"));
    CHECK(page.logo_size && page.logo_width==32 && page.logo_height==32);
    puts("Web directory HTTP, combined filters, facets and logo passed");
    return 0;
}
int main(int argc,char **argv)
{
    if(argc==4 && !strcmp(argv[1],"--device-status-fixture")) {
        connected_config_t cfg;
        CHECK(connected_config_read(argv[2],&cfg));
        CHECK(connected_device_status(&cfg,argv[3],NULL));
        CHECK(connected_device_status(&cfg,"",NULL));
        puts("Device status HTTPS: download and running version reported");
        return 0;
    }
    if(argc==4 && !strcmp(argv[1],"--youtube-fixture")) {
        connected_config_t cfg;
        CHECK(connected_config_read(argv[2],&cfg));
        youtube_search_result_t result=connected_youtube_search(&cfg,"musica",NULL);
        CHECK(result.state==YOUTUBE_FOUND && !strcmp(result.video_id,argv[3]));
        CHECK(connected_youtube_search(&cfg,"empty",NULL).state==YOUTUBE_EMPTY);
        CHECK(connected_youtube_search(&cfg,"quota",NULL).state==YOUTUBE_LIMITED);
        puts("YouTube search HTTPS: match, empty and quota passed");
        return 0;
    }
    if(argc==4 && !strcmp(argv[1],"--directory-fixture")) return directory_fixture(argv[2],argv[3]);
    if(argc==4 && !strcmp(argv[1],"--capture-fixture")) return capture_fixture(argv[2],argv[3]);
    CHECK(argc==5);
    connected_config_t config; CHECK(connected_config_read(argv[1],&config));
    connected_reply_t reply={0}; connected_offer_t offer;
    CHECK(connected_sync(&config,NULL,NULL,&offer,&reply) && reply.status==200);
    char tag[80]; strcpy(tag,reply.etag); connected_reply_close(&reply);
    connected_catalog_t *catalog=connected_catalog_fetch(&config,&offer,NULL); CHECK(catalog);
    CHECK(connected_catalog_web(catalog)->count>0);
    FILE *f=tmpfile(); CHECK(f && connected_catalog_write(catalog,fileno(f)));
    connected_catalog_free(catalog); rewind(f); catalog=connected_catalog_read(fileno(f)); CHECK(catalog);
    CHECK(!connected_catalog_fm(catalog,"  TEST   RADIO",0,0,NULL));
    CHECK(connected_catalog_fm(catalog," test  Radio ",0x1001,87900,NULL));
    connected_catalog_free(catalog); fclose(f);
    connected_release_t release; CHECK(connected_release_offer(&config,&offer,NULL,&release));
    config.public_key[0]^=1; CHECK(!connected_release_offer(&config,&offer,NULL,&release));
    CHECK(connected_sync(&config,tag,NULL,&offer,&reply) && reply.status==304); connected_reply_close(&reply);
    CHECK(recognize(&config,argv[2],argv[3])); CHECK(recognize(&config,argv[4],NULL));
    const char counters[]="{\"catalog_failed\":1}";
    CHECK(connected_post(&config,"/api/v1/diagnostics","application/json",counters,sizeof(counters)-1,NULL,&reply));
    CHECK(reply.status==204); connected_reply_close(&reply);
    strcpy(config.token,"revoked");
    CHECK(connected_post(&config,"/api/v1/diagnostics","application/json",counters,sizeof(counters)-1,NULL,&reply));
    CHECK(reply.status==401); connected_reply_close(&reply);
    puts("Connected staging contracts passed"); return 0;
}
