#ifndef NBT_VEHICLE_HPP
#define NBT_VEHICLE_HPP
#include "readings.hpp"
extern "C" {
unsigned alarm(unsigned);
int usleep(unsigned);
int write(int,const void*,unsigned);
void _exit(int) __attribute__((noreturn));
int clock_gettime(int,void*);
}
namespace f80 {
inline unsigned now(){
    unsigned t[4]={};
    return clock_gettime(2,t)?0:t[0]*1000u+t[1]/1000000u;
}
}
#endif
