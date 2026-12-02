#include "config.h"
#include <charconv>
#include <cmath>
#include <cstdint>
namespace mif {
namespace {
std::string_view Trim(std::string_view s) noexcept {
    while (!s.empty() && (s.front()==' ' || s.front()=='\t' || s.front()=='\r')) s.remove_prefix(1);
    while (!s.empty() && (s.back()==' ' || s.back()=='\t' || s.back()=='\r')) s.remove_suffix(1);
    return s;
}
char Lower(char c) noexcept { return c>='A' && c<='Z' ? static_cast<char>(c+('a'-'A')) : c; }
bool Equal(std::string_view a,std::string_view b) noexcept {
    if(a.size()!=b.size()) return false;
    for(std::size_t i=0;i<a.size();++i) if(Lower(a[i])!=Lower(b[i])) return false;
    return true;
}
}
Settings ParseSettings(std::string_view text) noexcept {
    Settings s;
    if(text.size()>kMaxConfigBytes || text.find('\0')!=text.npos) { s.enabled=false;s.issues=1;return s; }
    if(text.substr(0,3)=="\xEF\xBB\xBF") text.remove_prefix(3);
    std::string_view section;
    std::uint64_t seen=0;
    while(!text.empty()) {
        const auto end=text.find('\n'); auto line=Trim(text.substr(0,end));
        text=end==text.npos?std::string_view{}:text.substr(end+1);
        if(line.empty() || line.front()==';' || line.front()=='#') continue;
        if(line.front()=='[') {
            if(line.size()<2 || line.back()!=']') { section={};++s.malformedLines; }
            else section=Trim(line.substr(1,line.size()-2));
            continue;
        }
        const auto eq=line.find('=');
        if(eq==line.npos || Trim(line.substr(0,eq)).empty()) { ++s.malformedLines;continue; }
        const auto key=Trim(line.substr(0,eq)),value=Trim(line.substr(eq+1));
        unsigned id=0;
        if(Equal(section,"General") && Equal(key,"SchemaVersion")) id=1;
        else if(Equal(section,"General") && Equal(key,"Enabled")) id=2;
        else if(Equal(section,"RawInput") && Equal(key,"Enabled")) id=3;
        else if(Equal(section,"Debug") && Equal(key,"Enabled")) id=4;
        else if(Equal(section,"Debug") && Equal(key,"LogErrors")) id=5;
        else if(Equal(section,"RawInput") && Equal(key,"BufferedInput")) id=6;
        else if(Equal(section,"RawInput") && Equal(key,"ButtonLatch")) id=7;
        else if(Equal(section,"RawInput") && Equal(key,"HotPlugSupport")) id=8;
        else if(Equal(section,"Sensitivity") && Equal(key,"Enabled")) id=9;
        else if(Equal(section,"Sensitivity") && Equal(key,"FixAxisImbalance")) id=10;
        else if(Equal(section,"Sensitivity") && Equal(key,"SensitivityX")) id=11;
        else if(Equal(section,"Sensitivity") && Equal(key,"SensitivityY")) id=12;
        else if(Equal(section,"Sensitivity") && Equal(key,"LinkAxes")) id=13;
        else if(Equal(section,"Sensitivity") && Equal(key,"PreserveGameSensitivity")) id=14;
        else if(Equal(section,"DPI") && Equal(key,"Enabled")) id=15;
        else if(Equal(section,"DPI") && Equal(key,"Mode")) id=16;
        else if(Equal(section,"Mouse") && Equal(key,"FixAltTab")) id=17;
        else if(Equal(section,"Mouse") && Equal(key,"FixStuckButtons")) id=18;
        else if(Equal(section,"Mouse") && Equal(key,"FixCursorPosition")) id=19;
        else if(Equal(section,"Mouse") && Equal(key,"FixCursorClip")) id=20;
        else if(Equal(section,"Compatibility") && Equal(key,"OverlaySupport")) id=21;
        else if(Equal(section,"Compatibility") && Equal(key,"SafeFallback")) id=22;
        else if(Equal(section,"Debug") && Equal(key,"LogInputStatistics")) id=23;
        else if(Equal(section,"Debug") && Equal(key,"LogCameraSamples")) id=24;
        else if(Equal(section,"Performance") && Equal(key,"LowLatencyMode")) id=25;
        else if(Equal(section,"Debug") && Equal(key,"LogLatencyStatistics")) id=26;
        if(!id) { ++s.unknownKeys;continue; }
        if(seen&(std::uint64_t{1}<<id)) { ++s.duplicateKeys;continue; }
        seen|=std::uint64_t{1}<<id;
        if(id==1) {
            unsigned version=0;
            const auto parsed=std::from_chars(value.data(),value.data()+value.size(),version);
            s.schemaSupported=parsed.ec==std::errc{} && parsed.ptr==value.data()+value.size() && (version==1 || version==2);
            if(!s.schemaSupported) ++s.invalidValues;
            continue;
        }
        if(id==11 || id==12) {
            double number=1.0;
            const auto parsed=std::from_chars(value.data(),value.data()+value.size(),number);
            if(parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() || !std::isfinite(number) || number<0.01 || number>10.0) ++s.invalidValues;
            else if(id==11) s.sensitivityX=number; else s.sensitivityY=number;
            continue;
        }
        if(id==16) { if(!Equal(value,"Auto")) ++s.invalidValues; continue; }
        if(value!="0" && value!="1") { ++s.invalidValues;continue; }
        const bool enabled=value=="1";
        switch(id) {
            case 2:s.enabled=enabled;break;
            case 3:s.rawInput=enabled;break;
            case 4:s.debug=enabled;break;
            case 5:s.logErrors=enabled;break;
            case 6:s.bufferedInput=enabled;break;
            case 7:s.buttonLatch=enabled;break;
            case 8:s.hotPlugSupport=enabled;break;
            case 9:s.sensitivity=enabled;break;
            case 10:s.fixAxisImbalance=enabled;break;
            case 13:s.linkAxes=enabled;break;
            case 14:s.preserveGameSensitivity=enabled;break;
            case 15:s.dpi=enabled;break;
            case 17:s.fixAltTab=enabled;break;
            case 18:s.fixStuckButtons=enabled;break;
            case 19:s.fixCursorPosition=enabled;break;
            case 20:s.fixCursorClip=enabled;break;
            case 21:s.overlaySupport=enabled;break;
            case 22:s.safeFallback=enabled;break;
            case 23:s.logInputStatistics=enabled;break;
            case 24:s.logCameraSamples=enabled;break;
            case 25:s.lowLatencyMode=enabled;break;
            case 26:s.logLatencyStatistics=enabled;break;
            default:break;
        }
    }
    s.issues=s.invalidValues+s.unknownKeys+s.duplicateKeys+s.malformedLines;
    if(!s.schemaSupported) s.enabled=false;
    return s;
}
}
