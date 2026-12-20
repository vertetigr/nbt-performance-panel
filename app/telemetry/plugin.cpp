// Version 2 uses only CDS. Version 3 feeds the extra fields from a separate local reader.
#include "../diagnostics/consumer.hpp"
#define PANEL_CDS_BUILD
#include "adapter.hpp"
#include "../classic_api.hpp"
#include "driver.hpp"
#ifdef PANEL_HOST_TEST
#include <new>
#else
inline void* operator new(__SIZE_TYPE__,void* p) noexcept {return p;}
#endif
namespace {
#ifdef PANEL_HOST_TEST
unsigned clockMs();
void record(const char*);
struct Lock{bool init(){return true;} void acquire(){} void release(){}};
#else
struct Clock {unsigned sec,nsec;};
extern "C" int clock_gettime(int,Clock*);
extern "C" int pthread_mutex_init(void*,const void*);
extern "C" int pthread_mutex_lock(void*);
extern "C" int pthread_mutex_unlock(void*);
extern "C" void* fopen(const char*,const char*);
extern "C" int fputs(const char*,void*);
extern "C" int fclose(void*);
unsigned clockMs(){
    Clock time={};
    if(clock_gettime(2,&time) || time.nsec>=1000000000) return 0;
    return time.sec*1000u+time.nsec/1000000u;
}
void record(const char* line){
    // Called from the sole dispatcher, at most 32 short lines in volatile RAM.
    static unsigned count;
    if(count>=32)return;
    void* f=fopen("/fs/ram3/PerformancePanel-cds.log",count++?"a":"w");
    if(f){fputs(line,f);fclose(f);}
}
struct Lock{
    alignas(16) unsigned words[16];
    bool init(){return pthread_mutex_init(words,nullptr)==0;}
    void acquire(){pthread_mutex_lock(words);}
    void release(){pthread_mutex_unlock(words);}
};
#endif
struct Guard {
    Lock& m;
    explicit Guard(Lock& l):m(l){m.acquire();}
    ~Guard(){m.release();}
};
struct Job final:bmw::Runnable {void run() override;};
struct Source{
    unsigned index;
    const char* key;
    unsigned period,quiet;
};
Source rpm={0,"engine.RPMSpeed",200,1000}, temp={1,"engine.temperature",1000,2500};
Source language={2,"vehicle.language",1000,0};
// English variants for background, two footers, pressure and timing.
unsigned translated(unsigned id){
    switch(id){
        case 56000:return 56600;
        case 56400:return 56601;
        case 56401:return 56602;
        case 56521:return 56603;
        default:return id;
    }
}
constexpr unsigned modelCount=7+live::extra;
struct Context {
    Lock lock;
    panel::Driver driver;
    bmw::PluginApp* app;
    Job job;
    unsigned created;
    unsigned last[modelCount];
    bool english,languageReceived,languageLogged;
    unsigned background;
    live::Consumer consumer;
    bool complete;
    unsigned seen;
    unsigned failures;
    bool aborted;
    unsigned previousFocus;
    bool logged;
};
alignas(16) unsigned char storage[sizeof(bmw::PluginApp)];
alignas(16) unsigned char state[sizeof(Context)];
Context* ctx;
// Never hold a mutex across a call to a framework function.
bool onFocus(void* object,const bmw::Parcel& parcel){
    auto& c=*static_cast<Context*>(object);
    bool visible=false;
    bool ok=parcel.readBool(visible);
    bool schedule=false;
    {
        Guard g(c.lock);
        c.driver.focus(visible&&ok);
        if(c.driver.shown && !c.driver.queued && !c.driver.closing && !c.aborted){
            c.driver.queued=schedule=true;
        }
    }
#if defined(WITH_F80) && !defined(PANEL_HOST_TEST)
    if(!visible || !ok)unlink(live::demand);
#endif
    if(schedule)c.app->post(&c.job,0);
    return ok;
}
bool refresh(void* object,const bmw::Parcel&){
    auto& c=*static_cast<Context*>(object);
    Guard g(c.lock);
    if(!c.driver.shown || c.driver.closing)return false;
    c.driver.feeds[0].answered=c.driver.feeds[1].answered=false;
    return true;
}
bool delivery(void* object,const bmw::BasicString<unsigned short>& value){
    auto& route=*static_cast<Source*>(object);
    const auto* src=value.data();
    unsigned length=0;
    while(src && length<256 && src[length])++length;
    auto& c=*ctx;
    Guard g(c.lock);
    if(route.index==2){
        if(!c.driver.closing && src && length && length<256 &&
           panel::Reader(src,length).language(c.english))
            c.languageReceived=true;
        return true;
    }
    unsigned now=clockMs();
    if(now)c.driver.input(route.index,src,length==256?0:length,now);
    return true;
}
void connect(Source& source,bool initial){
    bmw::BasicString<char> key(source.key);
    bmw::Sink sink={&source,delivery};
    if(initial)ctx->app->cdsAddPropertyChangedEventHandler(key,source.period,sink);
    else ctx->app->cdsGetPropertyAsync(key,sink);
}
void ask(Source& source){
    auto& c=*ctx;
    {
        Guard g(c.lock);
        auto& d=c.driver;
        if(d.closing || !d.shown || !d.feeds[source.index].ask(clockMs(),source.quiet,source.period))return;
    }
    connect(source,false);
}
void Job::run(){
    auto& c=*ctx;
    auto& d=c.driver;
    unsigned now=clockMs();
    unsigned visit;
    bool initial=false,active=false;
    {
        Guard g(c.lock);
        if(d.closing || !d.shown || c.aborted){d.queued=false;return;}
        visit=d.focusId;
        active=now && now-c.created>=3000;
        if(active && !d.subscribed)d.subscribed=initial=true;
    }
    const bool newVisit=visit!=c.previousFocus;
    if(newVisit){
        c.background=0;
        for(unsigned& id:c.last)id=0;
        c.complete=false;
        record("focus v3.1.1\n");
        c.previousFocus=visit;
    }
    if(initial){
        connect(rpm,true);
        connect(temp,true);
        connect(language,true);
        record("CDS subscribed\n");
    }
    // Fetch on first subscription and once per later visit, never at the UI tick rate.
    if(active && (initial || newVisit))connect(language,false);
    if(active){ask(rpm);ask(temp);}
    panel::Values frame={};
    bool render=false;
    bool english=false,received=false;
    {
        Guard g(c.lock);
        english=c.english;
        received=c.languageReceived;
        if(!d.closing && d.shown && d.focusId==visit)
            render=!now || d.session.frame(now,frame);
    }
    if(render){
        unsigned ids[modelCount];
        d.render(frame,ids);
        const auto extra=active?c.consumer.tick(visit,clockMs(),clockMs):live::Frame{};
        live::models(ids+7,extra,clockMs());
        const bool full=ids[7]!=56100 && ids[8]!=56100 && ids[9]!=live::missing &&
             ids[15]!=live::missing && ids[21]!=live::missing && ids[27]!=live::missing;
        // Blur may have raced the file write. Only the dispatcher mutates Consumer.
        bool samePage;
        {Guard g(c.lock);samePage=!d.closing && d.shown && d.focusId==visit;}
        if(!samePage)c.consumer.stop();
        unsigned valid=(frame.oil.valid?1u:0u)|(frame.coolant.valid?2u:0u)|(frame.rpm.valid?4u:0u);
        if((valid&1) && !(c.seen&1))record("engine.temperature.oil OK\n");
        if((valid&2) && !(c.seen&2))record("engine.temperature.engine OK\n");
        if((valid&4) && !(c.seen&4))record("engine.RPMSpeed OK\n");
        c.seen|=valid;
        bool good=true;
        if(received && !c.languageLogged){
            record("vehicle.language OK\n");
            c.languageLogged=true;
        }
        if(english)for(unsigned i=0;i<modelCount;++i)ids[i]=translated(ids[i]);
        unsigned background=english?translated(56000):56000;
        if(background!=c.background){
            bool shown;
            {Guard g(c.lock);shown=!d.closing && d.shown && d.focusId==visit;}
            if(shown && c.app->updateModel(31,bmw::ImageID(background))){
                c.background=background;
                record(english?"labels EN\n":"labels RU\n");
            }else if(shown)good=false;
        }
        for(unsigned i=0;good && i<modelCount;++i){
            if(ids[i]==c.last[i])continue;
            {
                Guard g(c.lock);
                if(d.closing || d.focusId!=visit)break;
            }
            if(c.app->updateModel(40+i,bmw::ImageID(ids[i])))c.last[i]=ids[i];
            else {good=false;break;}
        }
        {Guard g(c.lock);samePage=!d.closing && d.shown && d.focusId==visit;}
        const bool accepted=full && samePage && good;
        if(accepted && !c.complete)record("DME EGS all six OK\n");
        if(!accepted && c.complete)record("DME EGS waiting\n");
        c.complete=accepted;
        if(!samePage || (!good && c.failures>=2))c.consumer.stop();
        if(good && !c.logged){record("models OK\n");c.logged=true;}
        if(!good)record("update failed\n");
        c.failures=good?0:c.failures+1;
    }
    {
        Guard g(c.lock);
        if(c.failures>=3)c.aborted=true;
        if(d.closing || !d.shown || c.aborted){d.queued=false;return;}
    }
    c.app->post(this,200);
}
bmw::IPluginApp* create(bmw::IDispatcher& dispatcher,const char* name,const bmw::Bundle& params,const bmw::Bundle& config){
    if(ctx || !name || !*name)return nullptr;
    ctx=::new(static_cast<void*>(state))Context{};
    if(!ctx->lock.init() || !(ctx->created=clockMs()))return nullptr;
    auto* app=::new(static_cast<void*>(storage))bmw::PluginApp(dispatcher,bmw::BasicString<char>(name),params,config);
    ctx->app=app;
    bmw::Focus focus={ctx,onFocus},manual={ctx,refresh};
    app->addHandler(10,1,focus);
    app->addHandler(21,manual);
    if(!app->start())return nullptr;
    return reinterpret_cast<bmw::IPluginApp*>(app);
}
void closePage(bmw::IPluginApp* ptr){
    if(!ctx || !ptr || ptr!=reinterpret_cast<bmw::IPluginApp*>(ctx->app))return;
    {
        Guard g(ctx->lock);
        if(ctx->driver.closing)return;
        ctx->driver.focus(false);
        ctx->driver.closing=true;
    }
    // Keep callback targets alive through any late deliveries.
#if defined(WITH_F80) && !defined(PANEL_HOST_TEST)
    unlink(live::demand);
#endif
    ctx->app->stop();
}
}
extern "C" {
__attribute__((visibility("default"))) ClassicDescriptor pluginAppInfo={
    1,0,"PerformancePanel","Performance Panel",create,closePage
};
}

#if defined(PANEL_TRACE) && !defined(PANEL_HOST_TEST)
void live::trace(const char* stage,int code){
    char line[64],digits[10];
    unsigned n=0,k=0;
    while(*stage && n<45)line[n++]=*stage++;
    line[n++]=' ';
    if(code<0)line[n++]='-';
    unsigned m=code<0?0u-unsigned(code):unsigned(code);
    do{digits[k++]='0'+m%10;m/=10;}while(m);
    while(k)line[n++]=digits[--k];
    line[n++]='\n';line[n]=0;
    record(line);
}
#endif
