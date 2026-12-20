#ifndef F80_CONSUMER_HPP
#define F80_CONSUMER_HPP
#include "models.hpp"
#ifndef PANEL_HOST_TEST
#include "isolated.hpp"
#endif
namespace live {
#if defined(PANEL_TRACE) && !defined(PANEL_HOST_TEST)
void trace(const char*,int);
inline bool signalReader(unsigned token,unsigned now){
    Request r={magic,token,now};
    void* file=fopen(requestTmp,"wb");
    if(!file){trace("want open",*__get_errno_ptr());return false;}
    bool written=fwrite(&r,sizeof(r),1,file)==1;
    int error=written?0:*__get_errno_ptr();
    int closed=fclose(file);
    if(!written)trace("want write",error);
    else if(closed)trace("want close",*__get_errno_ptr());
    else if(rename(requestTmp,demand))trace("want rename",*__get_errno_ptr());
    else return true;
    unlink(requestTmp);
    return false;
}
#endif
struct Consumer{
    unsigned token,visit,started,lastReply,attempts;
    bool running;
    unsigned steadySince;
    void stop(){
        steadySince=0;
#ifndef PANEL_HOST_TEST
        if(running)unlink(demand);
#endif
        running=false;
    }
    Frame tick(unsigned current,unsigned now,unsigned (*readClock)()=nullptr){
        (void)readClock;
        Frame frame={};
        if(!now){stop();return frame;}
        if(visit!=current){stop();attempts=0;started=0;visit=current;}
#ifndef PANEL_HOST_TEST
        if(running && now-lastReply>5000){
            trace("reader timeout ms",now-lastReply);
            stop();
        }
        if(!running){
            // Bound consecutive starts. Only a sustained recovery renews the budget.
            if(attempts>=4 || (attempts && now-started<(5000u<<(attempts-1))))return frame;
            ++attempts;
            started=lastReply=token=now;
            trace("reader attempt",attempts);
            if(!signalReader(token,now))return frame;
            if(!launch()){unlink(demand);return frame;}
            running=true;
        }else if(!signalReader(token,now)){
            stop();return frame;
        }
        bool ok=load(reply,frame);
        // The worker can replace the snapshot during CDS or file I/O. Compare
        // against the clock after the read, never against a future sample.
        if(readClock)now=readClock();
        const bool same=ok && frame.token==token;
        if(!same||!fresh(now,frame.when,950)){
            steadySince=0;
            // The producer can stall mid-scan. Preserve only slow readings with
            // original, current-session timestamps. Reject foreign/truncated data.
            Frame partial={};
            if(same && fresh(now,frame.when,4500)){
                for(unsigned i=0;i<end;++i){
                    if(i!=air && i!=gear && i!=counts)continue;
                    const Measure& v=frame.field[i];
                    if(fresh(frame.when,v.when,4500) && fresh(now,v.when,i==counts?4500:3500))
                        partial.field[i]=v;
                }
            }
            return partial;
        }
        if(!frame.cycles || !fresh(now,lastReply,950))steadySince=0;
        if(frame.cycles && !steadySince)steadySince=frame.when;
        if(attempts>1 && steadySince && frame.when-steadySince>=30000u){
            attempts=1;
            trace("reader stable ms",frame.when-steadySince);
        }
        if(lastReply==started)trace("first frame",frame.cycles);
        lastReply=frame.when;
#endif
        return frame;
    }
};
}
#endif
