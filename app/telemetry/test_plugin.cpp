#include <cassert>
#include <initializer_list>
#include <cstring>
#include <cstdio>
#define PANEL_HOST_TEST
#include "plugin.cpp"
namespace {
unsigned now=100;
unsigned clockMs(){return now;}
void record(const char*){}
unsigned draws[modelCount], calls, subscribed, queries[3], stopped;
unsigned background;
constexpr unsigned subscriptions=3;
bool visible, fail;
bmw::Focus focus, manual;
bmw::Sink sinks[3];
bmw::Runnable *next;
unsigned image;
int route(const char* key){
    if(!strcmp(key,"vehicle.language"))return 2;
    if(!strcmp(key,"engine.RPMSpeed"))return 0;
    assert(!strcmp(key,"engine.temperature"));return 1;
}
}
namespace bmw {
class IDispatcher{};
class Bundle{};
template<class T> BasicString<T>::BasicString(const T* text):storage(const_cast<T*>(text)){}
template<class T> BasicString<T>::~BasicString(){}
bool Parcel::readBool(bool& out)const{out=visible;return true;}
ImageID::ImageID(unsigned x){image=x;}
PluginApp::PluginApp(IDispatcher&,BasicString<char>,const Bundle&,const Bundle&){}
bool PluginApp::start(){return true;}
void PluginApp::stop(){++stopped;}
void PluginApp::post(Runnable* job,unsigned ms){assert(!next && (ms==0||ms==200));next=job;}
void PluginApp::addHandler(unsigned a,unsigned b,const Focus& f){assert(a==10 && b==1);focus=f;}
void PluginApp::addHandler(unsigned a,const Focus& f){assert(a==21);manual=f;}
void PluginApp::cdsAddPropertyChangedEventHandler(BasicString<char>& key,unsigned period,const Sink& sink){
    int i=route(key.data());assert(period==(i?1000:200));sinks[i]=sink;++subscribed;
}
void PluginApp::cdsGetPropertyAsync(BasicString<char>& key,const Sink& sink){
    int i=route(key.data());assert(sink.context==sinks[i].context);++queries[i];
}
bool PluginApp::updateModel(unsigned m,const ImageID&){
    if(m==31){background=image;++calls;return true;}
    assert(m>=40 && m<40+modelCount);
    ++calls;if(fail)return false;
    draws[m-40]=image;return true;
}
}
void deliver(int i,const char* msg){
    unsigned short s[256]={};
    for(unsigned n=0;msg[n];++n)s[n]=msg[n];
    bmw::BasicString<unsigned short> data(s);
    assert(sinks[i].invoke(sinks[i].context,data));
}
void tick(unsigned ms){assert(next);auto* task=next;next=nullptr;now+=ms;task->run();}
void show(bool a){visible=a;assert(focus.invoke(focus.context,bmw::Parcel{}));}
int main(){
    bmw::IDispatcher d;bmw::Bundle cfg;
    auto* a=pluginAppInfo.open(d,"PerformancePanel",cfg,cfg);
    assert(a && !next && !calls && !subscribed);
    show(true);tick(0);
    assert(draws[0]==56100 && draws[2]==56400 && !subscribed);
    tick(3000);assert(subscribed==subscriptions && queries[0]==1 && queries[1]==1);
    deliver(0,R"({"RPMSpeed":735})");
    deliver(1,R"({"temperature":{"engine":89,"oil":96}})");
    tick(200);
    assert(draws[0]==56237 && draws[1]==56230 && draws[2]==56401);
    assert(draws[3]==56420 && draws[4]==56417 && draws[5]==56413 && draws[6]==56415);
    auto previous=calls;tick(200);assert(calls==previous);
    deliver(0,R"({"RPMSpeed":0})");tick(200);
    assert(draws[6]==56410 && draws[5]==56420);
    assert(manual.invoke(manual.context,bmw::Parcel{}));
    tick(200);assert(queries[0]==2 && queries[1]==1);
    tick(200);assert(queries[1]==2);
    deliver(0,"bad");tick(200);assert(draws[2]==56400);
    assert(background==56000 && queries[2]==1 && !ctx->languageReceived);
    deliver(2,R"({"language":2})");tick(200);
    assert(background==56600 && draws[2]==56601 && ctx->languageLogged);
    deliver(0,R"({"RPMSpeed":735})");tick(200);
    assert(draws[2]==56602 && draws[6]==56415);
    previous=calls;
    for(auto invalid : {"{}", "{\"language\":14.1}", "{\"language\":14,\"language\":3}",
                        "{\"language\":null}", "{\"language\":14}x", "{\"language\":0}",
                        "{\"language\":255}", "{\"language\":\"14\"}"}){
        deliver(2,invalid);
    }
    tick(200);assert(calls==previous && background==56600 && queries[2]==1);
    deliver(2,R"({ "language" : 14 })");tick(200);
    assert(background==56000 && draws[2]==56401);
    deliver(2,R"({"language":3})");tick(200);
    assert(background==56600 && draws[2]==56602);
    assert(translated(56521)==56603 && translated(56523)==56523 && translated(56604)==56604);
    assert(translated(56520)==56520 && translated(56511)==56511);
    show(false);tick(200);
    deliver(2,R"({"language":14})");
    show(true);tick(200);
    assert(background==56000 && draws[2]==56400 && queries[2]==2);
    show(false);tick(200);assert(!next);
    previous=calls;deliver(1,R"({"temperature":{"engine":75,"oil":50}})");assert(previous==calls);
    for(int i=0;i<1000;++i){
        show(true);show(true);tick(200);assert(draws[0]==56100 && draws[1]==56100);
        show(false);tick(200);assert(!next);
    }
    assert(subscribed==subscriptions);
    assert(queries[2]==1002);
    show(true);tick(200);
    pluginAppInfo.close(a);pluginAppInfo.close(a);
    deliver(2,R"({"language":3})");
    assert(!ctx->english);
    previous=calls;deliver(0,R"({"RPMSpeed":900})");tick(200);
    assert(stopped==1 && !next && calls==previous);
    puts("1000 focus/Back cycles, RPM zero, stale data, refresh, late callbacks OK");
}
