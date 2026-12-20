#include "services/pcm_equalizer.h"
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavutil/bprint.h>
#include <stdlib.h>
#include <string.h>

struct pcm_equalizer {
    AVFilterGraph *graph;
    AVFilterContext *source, *sink;
    AVFrame *frame;
    unsigned rate;
    eq_curve_t curve;
};

void pcm_equalizer_close(pcm_equalizer_t **owner)
{
    pcm_equalizer_t *eq=*owner;
    if(!eq) return;
    av_frame_free(&eq->frame);
    avfilter_graph_free(&eq->graph);
    free(eq);
    *owner=NULL;
}

static pcm_equalizer_t *create(unsigned rate, eq_curve_t curve)
{
    static const unsigned hz[EQ_BANDS]={80,250,1000,4000,10000};
    pcm_equalizer_t *eq=calloc(1,sizeof(*eq));
    if(!eq) return NULL;
    eq->rate=rate;
    eq->curve=curve;
    eq->graph=avfilter_graph_alloc();
    eq->frame=av_frame_alloc();
    if(!eq->graph || !eq->frame) goto failed;
    eq->graph->nb_threads=1;
    AVBPrint chain;
    av_bprint_init(&chain,512,AV_BPRINT_SIZE_AUTOMATIC);
    av_bprintf(&chain,"abuffer=sample_rate=%u:sample_fmt=s16:channel_layout=stereo:time_base=1/%u,"
               "aformat=sample_fmts=fltp",rate,rate);
    int margin=0;
    for(unsigned i=0;i<EQ_BANDS;++i) if(curve.db[i]>0) margin+=curve.db[i];
    if(margin) av_bprintf(&chain,",volume=-%ddB",margin);
    for(unsigned i=0;i<EQ_BANDS;++i) if(curve.db[i])
        av_bprintf(&chain,",equalizer=f=%u:t=o:w=1:g=%d",hz[i],curve.db[i]);
    av_bprintf(&chain,",aformat=sample_fmts=s16,abuffersink");
    AVFilterInOut *inputs=NULL,*outputs=NULL;
    int rc=av_bprint_is_complete(&chain)?
        avfilter_graph_parse2(eq->graph,chain.str,&inputs,&outputs):-1;
    av_bprint_finalize(&chain,NULL);
    avfilter_inout_free(&inputs);
    avfilter_inout_free(&outputs);
    if(rc<0 || avfilter_graph_config(eq->graph,NULL)<0) goto failed;
    for(unsigned i=0;i<eq->graph->nb_filters;++i) {
        AVFilterContext *filter=eq->graph->filters[i];
        if(!strcmp(filter->filter->name,"abuffer")) eq->source=filter;
        if(!strcmp(filter->filter->name,"abuffersink")) eq->sink=filter;
    }
    if(eq->source && eq->sink) return eq;
failed:
    pcm_equalizer_close(&eq);
    return NULL;
}

bool pcm_equalizer_process(pcm_equalizer_t **owner,unsigned rate,eq_curve_t curve,
                           void *samples,unsigned frames)
{
    const eq_curve_t flat={0};
    if(!owner || !samples || !frames || frames>8192 || (rate!=44100 && rate!=48000)) return false;
    for(unsigned i=0;i<EQ_BANDS;++i) if(curve.db[i]<-EQ_GAIN_LIMIT_DB || curve.db[i]>EQ_GAIN_LIMIT_DB) return false;
    if(!memcmp(&curve,&flat,sizeof(curve))) {
        pcm_equalizer_close(owner);
        return true;
    }
    pcm_equalizer_t *eq=*owner;
    if(!eq || eq->rate!=rate || memcmp(&eq->curve,&curve,sizeof(curve))) {
        eq=create(rate,curve);
        if(!eq) return false;
        pcm_equalizer_close(owner);
        *owner=eq;
    }
    AVFrame *frame=eq->frame;
    frame->format=AV_SAMPLE_FMT_S16;
    frame->sample_rate=(int)rate;
    frame->nb_samples=(int)frames;
    av_channel_layout_default(&frame->ch_layout,2);
    if(av_frame_get_buffer(frame,0)<0) goto failed;
    memcpy(frame->data[0],samples,frames*4);
    if(av_buffersrc_add_frame(eq->source,frame)<0 ||
       av_buffersink_get_frame(eq->sink,frame)<0 || frame->nb_samples!=(int)frames) goto failed;
    memcpy(samples,frame->data[0],frames*4);
    av_frame_unref(frame);
    return true;
failed:
    pcm_equalizer_close(owner);
    return false;
}
