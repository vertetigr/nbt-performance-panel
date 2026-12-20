#ifndef PANEL_CDS_HPP
#define PANEL_CDS_HPP
// Offline component for the first two CDS properties. No I/O or BMW ABI assumptions.
namespace panel {
typedef unsigned short Unit;
static_assert(sizeof(Unit)==2 && sizeof(unsigned)==4,"16-bit text, 32-bit ms");
enum Property { rpm50=50, temperature52=52 };
enum { rpmPeriod=200, temperaturePeriod=1000, rpmExpiry=2200, temperatureExpiry=5000 };

struct Reading {
    int value;
    bool valid;
};
struct Values {
    Reading rpm, oil, coolant;
};

// Accept only the two documented JSON shapes, optionally omitting a temperature.
// Fail closed for malformed messages, unknown keys, duplicate fields and fractions.
class Reader {
    const Unit *p, *end;
    void space() {
        while (p!=end && (*p==' ' || *p=='\n' || *p=='\r' || *p=='\t')) ++p;
    }
    bool take(char c) {
        space();
        if (p==end || *p!=static_cast<Unit>(c)) return false;
        ++p;
        return true;
    }
    bool literal(const char* s) {
        space();
        const Unit *q=p;
        while (*s) {
            if (q==end || *q!=static_cast<Unit>(*s)) return false;
            ++q;
            ++s;
        }
        p=q;
        return true;
    }
    bool sample(Reading& out,int low,int high) {
        if (literal("null")) return true;
        bool negative=take('-');
        if (p==end || *p<'0' || *p>'9') return false;
        bool zero=*p=='0';
        int v=0;
        unsigned digits=0;
        while (p!=end && *p>='0' && *p<='9') {
            if (++digits>5 || (zero && digits>1)) return false;
            v=v*10+(*p++-'0');
        }
        if (negative) v=-v;
        if (v>=low && v<=high) out={v,true};
        return true;
    }
    bool temperatures(Values& v) {
        if (!literal("\"temperature\"") || !take(':') || !take('{')) return false;
        unsigned seen=0;
        do {
            unsigned key=literal("\"engine\"")?1:literal("\"oil\"")?2:0;
            if (!key || (seen&key) || !take(':')) return false;
            seen|=key;
            if (!sample(key==1?v.coolant:v.oil,-40,200)) return false;
        } while (take(','));
        return take('}');
    }
public:
    Reader(const Unit* text,unsigned length):p(text),end(text+length){}
    // CDS 83 vehicle.language. Ignore no-language, invalid and unknown IDs.
    bool language(bool& english) {
        Reading code={};
        if(!take('{') || !literal("\"language\"") || !take(':') ||
           !sample(code,1,23) || !take('}') || !code.valid)return false;
        space();
        if(p!=end)return false;
        english=code.value!=14;
        return true;
    }
    bool parse(Property id,Values& v) {
        if (!take('{')) return false;
        if (id==rpm50) {
            if (!literal("\"RPMSpeed\"") || !take(':') || !sample(v.rpm,0,9999)) return false;
        } else if (id!=temperature52 || !temperatures(v)) return false;
        if (!take('}')) return false;
        space();
        return p==end;
    }
};

// Owned by the page dispatcher. Pass monotonic milliseconds modulo 2^32.
// Periods and age limits are display policies, not operating thresholds.
class Session {
    bool visible=false;
    unsigned rpmAt=0, tempAt=0, frameAt=0;
    bool emitted=false;
    Values last={};
public:
    void focus(bool active) {
        visible=active;
        emitted=false;
        last=Values{};
    }
    bool receive(Property id,const Unit* text,unsigned length,unsigned now) {
        if (!visible || (id!=rpm50 && id!=temperature52)) return false;
        Values next={};
        const bool ok=text && length && length<=256 && Reader(text,length).parse(id,next);
        if (!ok) next=Values{};
        if (id==rpm50) {
            last.rpm=next.rpm;
            rpmAt=now;
        } else {
            last.oil=next.oil;
            last.coolant=next.coolant;
            tempAt=now;
        }
        return ok;
    }
    bool frame(unsigned now,Values& out) {
        if (!visible || (emitted && now-frameAt<rpmPeriod)) return false;
        if (now-rpmAt>=rpmExpiry) last.rpm=Reading{};
        if (now-tempAt>=temperatureExpiry) last.oil=last.coolant=Reading{};
        out=last;
        emitted=true;
        frameAt=now;
        return true;
    }
};
}
#endif
