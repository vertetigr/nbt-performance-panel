#pragma once
#include "classic.hpp"
#if defined(PANEL_RECOVERY) && !defined(PANEL_MOST_TRIAL)
#define PANEL_RECOVERY_WORKER
#include "events.hpp"
#endif
namespace most {
template<unsigned N> inline void log(const char (&s)[N]){write(1,s,N-1);}
inline void detail(Id id,Result why){
    const char digits[]="0123456789ABCDEF";
    unsigned did=spec(id).key;
    char line[]="DME 0000 result 0\n";
    for(unsigned i=0;i<4;i++)line[7-i]=digits[(did>>(4*i))&15];
    line[16]=char('0'+why);
    write(1,line,sizeof(line)-1);
}
inline bool demand(unsigned token){
#ifdef PANEL_MOST_TRIAL
    return token!=0;
#else
    live::Request r={};
#ifdef PANEL_RECOVERY_WORKER
    if(!live::load(live::demand,r) || r.token!=token)return false;
    unsigned age=now()-r.when;
    if(!r.when || age>=1600){note(expiredUi,0,age);return false;}
    return true;
#else
    return live::load(live::demand,r) && r.token==token && live::fresh(now(),r.when,600);
#endif
#endif
}
#ifdef PANEL_RECOVERY_WORKER
// During a brief HMI stall keep the process alive but start no new reads.
// Back removes the lease or changes its token, both stop immediately.
inline void beforeRead(unsigned token){
    unsigned began=0;
    for(;;){
        live::Request r={};
        if(!live::load(live::demand,r)||r.token!=token)_exit(0);
        unsigned t=now(),age=t-r.when;
        if(!r.when || age>=1600){note(expiredUi,0,age);_exit(0);}
        if(age<600){
            if(began)note(resumeUi,0,t-began);
            return;
        }
        if(!began){began=t;note(pauseUi,0,age);}
        usleep(25000);
    }
}
#endif
inline void pause(unsigned token,unsigned ms){
    unsigned start=now();
    for(;;){
        unsigned age=now()-start;
        if(age>=ms)return;
        if(!demand(token))_exit(0);
        usleep((ms-age>50?50:ms-age)*1000);
    }
}
inline void publish(Readings& r){
    if(!demand(r.data.token))_exit(0);
    r.data.when=now();
#ifdef PANEL_RECOVERY_WORKER
    mask=0;
    for(unsigned i=0;i<live::end;++i){
        unsigned ttl=i<=live::air?3500:i==live::counts?4500:950;
        if(live::fresh(r.data.when,r.data.field[i].when,ttl))mask|=1u<<i;
    }
#endif
#ifndef PANEL_MOST_TRIAL
    if(!live::save(live::reply,live::replyTmp,r.data))_exit(9);
#endif
}
[[noreturn]] inline void run(unsigned token,unsigned lastRead=0){
    if(!demand(token))_exit(0);
#ifdef PANEL_RECOVERY_WORKER
    log("Panel 3.5 MOST DME start\n");
    note(online,1);
#else
    log("Panel 3.5 MOST DME start\n");
#endif
    alarm(4);
    Readings r={};
    r.data.version=live::magic;
    r.data.token=token;
    publish(r); // discard values from the previous transport
    if(lastRead && now()-lastRead<200)pause(token,200);
    if(!start())_exit(40);
    unsigned began=now();
    for(;;){
        Result link=ready();
        if(link==valid)break;
        if(link==failed)_exit(42);
        if(now()-began>2600)_exit(43);
        pause(token,25);
    }
    log("MOST registered\n");
    unsigned next=0,skip=0,reported=0,previous=0,previousDone=0;
    bool any=false;
    for(;;){
        alarm(5);
        Id id=sequence[next++];
        if(next==sizeof(sequence)/sizeof(*sequence))next=0;
        const unsigned bit=1u<<id;
        unsigned elapsed=now()-previous;
        if(previous && elapsed<120)pause(token,120-elapsed);
        elapsed=now()-previousDone;
        if(previousDone && elapsed<15)pause(token,15-elapsed);
#ifdef PANEL_RECOVERY_WORKER
        beforeRead(token);
#else
        if(!demand(token))_exit(0);
#endif
        previous=now();
        if(!(skip&bit)){
#ifdef PANEL_RECOVERY_WORKER
            if(!submit(id)){note(lostLink,spec(id).key,44);_exit(44);}
            // Wait for this same exchange to complete. Never overlap it or
            // assign its late reply to the next DID.
            unsigned limit=1800;
#else
            if(!submit(id))_exit(44);
            unsigned limit=1350;
#endif
            int value=0;
            Result state;
            for(;;){
                state=response(value);
                if(state==progress)limit=3000;
                if(now()-previous>=limit){
#ifdef PANEL_RECOVERY_WORKER
                    note(timeout,spec(id).key,now()-previous);
#endif
                    detail(id,failed);_exit(45);
                }
                if(state!=waiting && state!=progress)break;
                pause(token,8);
            }
            previousDone=now();
#ifdef PANEL_RECOVERY_WORKER
            const unsigned latency=previousDone-previous;
            if(latency>=400)note(delayed,spec(id).key,latency);
            if(state==failed || state==refused)note(lostLink,spec(id).key,46);
            else if(state!=valid)note(rejected,spec(id).key,state);
#endif
            if(!(reported&bit)){detail(id,state);reported|=bit;}
            if(state==failed || state==refused)_exit(46);
            if(state==unsupported)skip|=bit;
            if(state==valid)any=true;
#ifdef PANEL_MOST_TRIAL
            if(id==angle){
                if(state!=valid)_exit(48);
                if(value)log("4A36 sample 1\n");
                else log("4A36 sample 0\n");
            }
            if(id==dmeGear && state==valid){
                char line[]="DME 4650 +000 C\n";
                if(value<0)line[9]='-';
                unsigned n=value<0?-value:value;
                for(unsigned i=0;i<3;i++){line[12-i]=char('0'+n%10);n/=10;}
                write(1,line,sizeof(line)-1);
            }
#endif
#ifdef PANEL_RECOVERY_WORKER
            // Timestamp slow responses conservatively. Never refresh a pressure
            // or angle with an already expired measurement.
            bool timely=latency<950 || id==air || id==dmeGear || (id==baro && latency<3000);
            if((id==charge || id==lube) && !live::fresh(previousDone,r.pressureAt,3000))timely=false;
            // Temporary busy is a missed sample, never a fresh value. The UI
            // still expires the last good pressure/temperature at its original TTL.
            if(!(state==temporary && (id==charge || id==lube || id==air || id==dmeGear)))
                r.update(id,state==valid && timely,value,latency>=400?previous:previousDone);
#else
            r.update(id,state==valid,value,previousDone);
#endif
            publish(r);
        }
        if(!next){
            if(!any)_exit(47);
            any=false;
#ifdef PANEL_MOST_TRIAL
            unsigned mask=0;
            for(unsigned i=0;i<live::end;i++)if(r.data.field[i].when)mask|=1u<<i;
            log("MOST trial finished\n");
            _exit(mask==63?0:48);
#endif
        }
    }
}
}
