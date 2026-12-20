#ifndef F80_MODELS_HPP
#define F80_MODELS_HPP
#include "link.hpp"
namespace live {
// IDs 47 and 48 switch the gearbox and air temperature images.
// Four lower cells each have one unit/dash model and five digit models.
constexpr unsigned extra=26;
constexpr unsigned missing=56520;
constexpr unsigned empty=56510;
constexpr unsigned minus=56511;
inline unsigned digit(unsigned n){return 56500+n%10;}
inline int temperature(const Measure& v,unsigned now) {
    return fresh(now,v.when,3500)&&v.value>=-40&&v.value<=200 ?56141+v.value:56100;
}
inline void lower(unsigned* dest,unsigned which,int value,bool valid){
    dest[0]=missing;
    for(unsigned i=1;i<=5;++i)dest[i]=empty;
    if(!valid)return;
    const unsigned n=value<0?0u-unsigned(value):unsigned(value);
    if(which<=1){
        // sign or tens, units, decimal comma in the unit image, two decimals
        if(n>9999||(value<0&&n>999))return;
        dest[0]=56521;
        dest[1]=value<0?minus:n>=1000?digit(n/1000):empty;
        dest[2]=digit(n/100);dest[3]=digit(n/10);dest[4]=digit(n);
    }else if(which==2){
        if(value<0||n>99999)return;
        dest[0]=56522;
        unsigned digits=1;
        for(unsigned tmp=n;tmp>=10;tmp/=10)++digits;
        // Center single values; for even lengths use a half-cell shift in the layout.
        unsigned last=(digits+1)/2+2;
        unsigned tmp=n;
        for(unsigned i=0;i<digits;++i){dest[last-i]=digit(tmp);tmp/=10;}
    }else{
        if(value==0 || value==1)dest[0]=value?56604:56523;
    }
}
inline void models(unsigned* out,const Frame& data,unsigned now){
    out[0]=temperature(data.field[gear],now);
    out[1]=temperature(data.field[air],now);
    for(unsigned i=0;i<4;i++){
        const Measure& v=data.field[boost+i];
        lower(out+2+i*6,i,v.value,fresh(now,v.when,i==2?4500:950));
    }
}
}
#endif
