// Simulate the QNX boundary, including failed writes and process start.
#include <cassert>
#include <initializer_list>
#include <cstring>
#define fopen mock_open
#define fclose mock_close
#define fread mock_read
#define fwrite mock_write
#define rename mock_rename
#define unlink mock_unlink
#define spawn mock_spawn
#define sigemptyset mock_empty
#define sigfillset mock_fill
#define open mock_null
#define close mock_release
#include "consumer.hpp"
using namespace live;
static int fault,err=13,launches,lastCode;
static const char* stage;
static bool wanted;
static Request req;
static Frame sample;
void live::trace(const char* label,int code){stage=label;lastCode=code;}
extern "C" int* __get_errno_ptr(){return &err;}
extern "C" void* mock_open(const char* p,const char*){
    if(!strcmp(p,requestTmp))return fault==1?nullptr:&req;
    assert(!strcmp(p,reply));return &sample;
}
extern "C" int mock_close(void* p){return p==&req && fault==3?-1:0;}
extern "C" unsigned mock_read(void* buf,unsigned size,unsigned n,void* p){
    assert(p==&sample && size==sizeof(sample) && n==1);
    memcpy(buf,p,size);return 1;
}
extern "C" unsigned mock_write(const void* buf,unsigned size,unsigned n,void* p){
    assert(p==&req && size==sizeof(req) && n==1);
    memcpy(p,buf,size);return fault==2?0:1;
}
extern "C" int mock_rename(const char* a,const char* b){
    assert(!strcmp(a,requestTmp)&&!strcmp(b,demand));
    if(fault==4)return -1;
    wanted=true;return 0;
}
extern "C" int mock_unlink(const char* path){
    if(!strcmp(path,demand))wanted=false;
    else assert(!strcmp(path,requestTmp));
    return 0;
}
static int acquired,released;
extern "C" int mock_empty(isolated::Signals* p){memset(p,0,sizeof(*p));return fault==6?-1:0;}
extern "C" int mock_fill(isolated::Signals* p){memset(p,255,sizeof(*p));return fault==7?-1:0;}
extern "C" int mock_null(const char* path,int flags,...){
    assert(flags==2 && !strcmp(path,"/dev/null"));
    if(fault==8)return -1;
    ++acquired;return 13;
}
extern "C" int mock_release(int fd){assert(fd==13);++released;err=9;return 0;}
extern "C" int mock_spawn(const char* path,int n,const int* fds,const isolated::Inherit* attr,
                           char* const* args,char* const* env){
    assert(wanted && req.version==magic && n==3);
    for(int i=0;i<3;i++)assert(fds[i]==13);
    assert(attr->flags==0x2007 && !attr->group);
    for(int i=0;i<2;++i)assert(!attr->mask.bits[i] && attr->defaults.bits[i]==~0u);
    for(auto v:attr->reserved)assert(!v);
    assert(!strcmp(path,"/bin/sh") && !strcmp(path,args[0]) && !strcmp(args[1],"-c"));
    assert(args[2]==script && !strcmp(args[3],"PerformancePanel") && !strcmp(args[4],reader) && !args[5]);
    assert(!strcmp(env[0],"PATH=/bin:/usr/bin:/boot/bin:/sbin:/usr/sbin"));
    assert(!strcmp(env[1],"LD_LIBRARY_PATH=/opt/sys/lib:/lib:/usr/lib:/boot/lib") && !env[2]);
    ++launches;return fault==5?-1:123;
}
int main(){
    const char* failures[]={"","want open","want write","want close","want rename","spawn errno"
        ,"signals errno","signals errno","stdio errno"
    };
    for(fault=1;fault<int(sizeof failures/sizeof *failures);++fault){
        err=13;Consumer c={};
        assert(!c.tick(1,100).version && !c.running && !wanted);
        assert(!strcmp(stage,failures[fault]) && lastCode==13);
        c.tick(1,5099);assert(c.attempts==1);
        c.tick(1,5100);assert(c.attempts==2);
        c.tick(1,15099);assert(c.attempts==2);
        c.tick(1,15100);assert(c.attempts==3);
        c.tick(1,35099);assert(c.attempts==3);
        c.tick(1,35100);c.tick(1,99999);assert(c.attempts==4 && !wanted);
        assert(acquired==released);
    }
    {
        // A delayed frame can blank all six DME cells before the process timeout.
        fault=0;Consumer a={};
        a.tick(1,100);
        sample={magic,100,1000,1,{}};
        for(auto& channel:sample.field)channel={1,1000};
        // The snapshot lands just after the dispatcher sampled its clock.
        assert(a.tick(1,998,[](){return 1001u;}).cycles==1);
        unsigned ids[extra];
        auto visible=[&](unsigned at){
            models(ids,a.tick(1,at),at);
            return (ids[0]!=56100)+(ids[1]!=56100)+(ids[2]!=missing)+
                   (ids[8]!=missing)+(ids[14]!=missing)+(ids[20]!=missing);
        };
        assert(visible(1000)==6 && visible(1949)==6);
        assert(visible(1950)==3 && a.running && a.attempts==1);
        assert(ids[2]==missing && ids[8]==missing && ids[20]==missing);
        sample.token=99;assert(visible(1951)==0);sample.token=100;
        sample.when=2136;
        // First successful result only refreshes its own timestamp.
        sample.field[boost].when=2136;
        assert(visible(2200)==4 && a.attempts==1);
        for(auto& channel:sample.field)channel.when=2336;
        sample.when=2336;
        assert(visible(2400)==6 && a.attempts==1);
        assert(visible(5835)==3 && visible(5836)==1);
        assert(visible(6836)==0);
        assert(visible(7336)==0 && a.attempts==1);
        assert(visible(7337)==0 && a.attempts==2 && a.token==7337);
        sample.token=7337;
        for(unsigned t=7537;t<=37537;t+=200){
            sample.when=t;++sample.cycles;
            for(auto& channel:sample.field)channel.when=t;
            assert(visible(t)==6 && a.attempts==(t==37537?1u:2u));
        }
        assert(!visible(42737) && a.running && a.attempts==2);
        a.stop();sample=Frame{};
    }
    {
        fault=0;Consumer a={};
        a.tick(1,100);
        sample={magic,100,250,1,{}};
        unsigned ids[extra];
        for(int flag : {0,1,2,-1}){
            sample.field[timing]={flag,250};
            models(ids,a.tick(1,300),300);
            assert(ids[20]==(flag==0?56523u:flag==1?56604u:missing));
            assert(ids[21]==empty && ids[25]==empty);
        }
        sample.field[timing]={1,250};
        sample.version=0x33505046;
        assert(!a.tick(1,300).field[timing].when);
        sample.version=magic;
        sample.field[timing]={};sample.when=350;
        assert(!a.tick(1,350).field[timing].when);
        a.stop();sample=Frame{};
    }
    fault=launches=0;
    Consumer c={};
    c.tick(1,100);assert(c.running && wanted && launches==1);
    sample={magic,99,200,7,{}};
    assert(!c.tick(1,300).version);
    sample.token=req.token;
    assert(c.tick(1,500).cycles==7 && !strcmp(stage,"first frame"));
    assert(!c.tick(1,1150).version);
    c.tick(1,5300);assert(wanted && launches==2 && req.token==5300);
    c.tick(1,11100);assert(!wanted && !strcmp(stage,"reader timeout ms"));
    c.tick(1,15300);assert(wanted && launches==3);
    c.tick(3,15500);assert(wanted && launches==4 && req.token==15500);
    fault=4;c.tick(3,15700);assert(!wanted && !c.running && acquired==released);
}
