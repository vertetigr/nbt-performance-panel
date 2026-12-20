#ifndef PANEL_DRIVER_HPP
#define PANEL_DRIVER_HPP
#include "cds.hpp"
namespace panel {
struct Poll {
    bool pending,stalled,answered,asked;
    unsigned sent,received;
    void expire(unsigned now){
        if(pending && now-sent>=5000){pending=false;stalled=true;}
    }
    bool ask(unsigned now,unsigned quiet,unsigned interval){
        expire(now);
        if(stalled||pending||(asked&&now-sent<interval)||(answered&&now-received<quiet))return false;
        asked=pending=true;sent=now;return true;
    }
    bool delivery(unsigned now){
        expire(now);
        pending=false;
        if(stalled)return false;
        received=now;answered=true;return true;
    }
};
struct Driver {
    Session session;
    Poll feeds[2];
    bool shown,closing,queued,subscribed;
    unsigned focusId;
    void focus(bool active){
        if(closing || active==shown) return;
        ++focusId;
        session.focus(active);
        shown=active;
        feeds[0].answered=feeds[1].answered=false;
    }
    void input(unsigned index,const Unit* text,unsigned length,unsigned now){
        if(!closing && feeds[index].delivery(now) && shown)
            session.receive(index==0?rpm50:temperature52,text,length,now);
    }
    void render(const Values& frame,unsigned *ids){
        ids[0]=frame.oil.valid ? 56141+frame.oil.value : 56100;
        ids[1]=frame.coolant.valid ? 56141+frame.coolant.value : 56100;
        ids[2]=frame.rpm.valid ? 56401 : 56400;
        unsigned n=frame.rpm.valid ? frame.rpm.value : 0;
        for(int i=6;i>=3;--i){
            ids[i]=frame.rpm.valid && (n || i==6) ? 56410+n%10 : 56420;
            n/=10;
        }
    }
};
}
#endif
