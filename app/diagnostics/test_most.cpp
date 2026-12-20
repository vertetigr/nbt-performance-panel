#define PANEL_HOST_TEST
#define PANEL_DME_ONLY
#include "most/protocol.hpp"
#include "models.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace f80;
    Byte q[11]={};
    most::Request tx={};
    for(unsigned i=0;i<channels;i++){
        unsigned n=pack(Id(i),q);
        assert(i==gear ? !n : (n && q[7]==18));
        bool sent=most::request(Id(i),1,2,3,tx);
        assert(sent==(i>=air && i!=gear));
        if(sent)assert(tx.words[10]==0x120b0f && (tx.words[11]&65535)==0x2203);
    }
    assert(pack(dmeGear,q)==11 && q[8]==34 && word(q+9)==0x4650);
    assert(most::request(dmeGear,1,2,3,tx) && tx.words[11]==0x50462203);
    Byte conflict[]={2,0,0,0,5,0,240,6,6,0,240,6};
    assert(!most::route(conflict,12) && !most::route(conflict,8));
    conflict[0]=1;
    assert(most::route(conflict,8)==5);
    int val=0;
    Byte egs[43]={24,244,98,222,49};
    assert(parse(gear,egs,sizeof egs,val)==invalid && parse(dmeGear,egs,sizeof egs,val)==ignore);
    Byte reply[]={240,99,113,1,15,11,18,0,4,98,70,80,0};
    for(unsigned i=0;i<sizeof reply;i++)
        assert(most::decode(dmeGear,reply,i,val)!=most::valid);
    assert(most::decode(dmeGear,reply,sizeof reply,val)==most::bad);
    reply[12]=255;
    assert(most::decode(dmeGear,reply,sizeof reply,val)==most::bad);
    reply[12]=109;
    assert(most::decode(dmeGear,reply,sizeof reply,val)==most::valid && val==34);
    assert(most::decode(air,reply,sizeof reply,val)==most::waiting);
    most::Readings r={};
    r.update(baro,true,25732,100);
    r.update(lube,true,2609,3100);
    assert(!r.data.field[live::oil].when);
    for(unsigned i=0;i<6;i++)r.update(Id(mis1+i),true,1,100+600*i);
    assert(!r.data.field[live::counts].when);
    r.update(dmeGear,true,86,200);
    assert(live::temperature(r.data.field[live::gear],3699)==56227);
    assert(live::temperature(r.data.field[live::gear],3700)==56100);

    unsigned did,raw;
    while(scanf("%x %x",&did,&raw)==2){
        assert((did==0x4650 || did==0x580f) && raw<256);
        Id id=did==0x4650?dmeGear:air;
        reply[10]=did>>8;reply[11]=did&255;reply[12]=raw;
        assert(most::decode(id,reply,sizeof reply,val)==most::valid);
        if(id==dmeGear){
            Byte hsfz[]={18,244,98,70,80,Byte(raw)};
            int temp=0;
            assert(parse(id,hsfz,6,temp)==ok && most::roundedCelsius(temp,temp) && temp==val);
        }
        printf("%d\n",val);
    }
}
