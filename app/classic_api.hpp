#ifndef PERFORMANCE_CLASSIC_API_HPP
#define PERFORMANCE_CLASSIC_API_HPP
// Minimal declarations for the NBT Classic application framework, not the Evo ABI.
// See README for the public interface references and validation limitations.
namespace bmw {
class IDispatcher;
class Bundle;
class IPluginApp;

template<class Char> class BasicString {
    Char* storage;
public:
    explicit BasicString(const Char*);
    ~BasicString();
    const Char* data() const { return storage; }
};

class PluginApp {
public:
    PluginApp(IDispatcher&, BasicString<char>, const Bundle&, const Bundle&);
    void stop();
#ifdef PANEL_CDS_BUILD
    bool start();
    void post(Runnable*,unsigned);
    void addHandler(unsigned,unsigned,const Focus&);
    void addHandler(unsigned,const Focus&);
    bool updateModel(unsigned,const ImageID&);
    void cdsAddPropertyChangedEventHandler(BasicString<char>&,unsigned,const Sink&);
    void cdsGetPropertyAsync(BasicString<char>&,const Sink&);
#endif
    ~PluginApp();
private:
    // Only the framework accesses this area. This is reserved capacity,
    // not a verified sizeof(PluginApp) or a description of its members.
    unsigned char opaque[4096] __attribute__((unused));
};
}

struct ClassicDescriptor {
    unsigned short major;
    unsigned short minor;
    const char* name;
    const char* vendor;
    bmw::IPluginApp* (*open)(bmw::IDispatcher&,const char*,const bmw::Bundle&,const bmw::Bundle&);
    void (*close)(bmw::IPluginApp*);
};

#ifndef PANEL_HOST_TEST
#if !defined(__i386__) || __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error NBT Classic requires little-endian i386
#endif
static_assert(sizeof(void*)==4 && sizeof(bmw::BasicString<char>)==4, "Classic pointer ABI");
static_assert(sizeof(ClassicDescriptor)==20, "Classic descriptor");
static_assert(__builtin_offsetof(ClassicDescriptor,open)==12, "factory offset");
static_assert(__builtin_offsetof(ClassicDescriptor,close)==16, "destroy offset");
#endif
extern "C" ClassicDescriptor pluginAppInfo;
#endif
