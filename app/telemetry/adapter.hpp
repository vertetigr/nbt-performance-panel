#ifndef PANEL_ADAPTER_HPP
#define PANEL_ADAPTER_HPP
namespace bmw {
class Parcel {
public:
    bool readBool(bool&) const;
private:
    unsigned words[5] __attribute__((unused));
};
class ImageID {
public:
    explicit ImageID(unsigned);
private:
    unsigned words[2] __attribute__((unused));
};
template<class T,class Arg,class A,class B,class C> struct Delegate {
    void* context;
    T (*invoke)(void*,Arg);
};
template<class T> class BasicString;
using Focus=Delegate<bool,const Parcel&,void,void,void>;
using Sink=Delegate<bool,const BasicString<unsigned short>&,void,void,void>;
class Runnable {
public:
    virtual ~Runnable() {}
    virtual void run()=0;
    // The dispatcher borrows the task. Its storage is owned by the page.
    static void operator delete(void*) noexcept {}
};
}
#endif
