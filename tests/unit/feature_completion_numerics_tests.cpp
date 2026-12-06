#include "camera_sensitivity.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
void Check(bool condition,const char* message) {
    if(!condition){
        std::fprintf(stderr,"FAIL: %s\n",message);
        std::exit(1);
    }
}
struct Routine {mif::CameraPath site;double yaw,pitch,balancedY;};
// Literal documented x87 coefficients and Y balancing factors are the oracle.
constexpr std::array<Routine,5> routines{{
    {mif::CameraPath::FirstPersonPed,3,4,.75}, {mif::CameraPath::FollowPed,2.5,4,.625},
    {mif::CameraPath::M16,3,3,1}, {mif::CameraPath::Rocket,3,4,.75},
    {mif::CameraPath::AimWeapon,2.5,4,.625}
}};
constexpr std::array<unsigned,11> cadence{{20,25,30,60,75,100,120,144,165,240,360}};
constexpr std::array<double,6> aspects{{4.0/3,5.0/4,16.0/10,16.0/9,21.0/9,32.0/9}};
constexpr std::array<double,6> fieldsOfView{{3,15,30,70,80,120}};
struct Counts {int x,y;};
constexpr std::array<Counts,8> headings{{{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}}};

struct Context { const Routine& routine; double horizontal,vertical,fov; };
struct Angle {long double yaw=0,pitch=0;};
struct GameCells {float horizontal,vertical;};
GameCells ExpectedCells(const mif::Settings& s,const Context& context,bool external) {
    const double independentY=(s.fixAxisImbalance||external)?context.horizontal:context.vertical;
    const double yScale=s.linkAxes?s.sensitivityX:s.sensitivityY;
    const double balancing=s.fixAxisImbalance?context.routine.balancedY:1;
    return {static_cast<float>(context.horizontal*s.sensitivityX),static_cast<float>(independentY*yScale*balancing)};
}
GameCells Cells(const mif::Settings& s,const Context& context,bool external) {
    mif::SensitivityTargets target{};
    Check(mif::CalculateCameraSensitivity(s,context.horizontal,context.vertical,external,context.routine.site,target),
          "valid independent horizontal/vertical reference produces both cells");
    const GameCells got{static_cast<float>(target.x),static_cast<float>(target.y)};
    const auto expected=ExpectedCells(s,context,external);
    Check(got.horizontal==expected.horizontal&&got.vertical==expected.vertical,
          "production sensitivity targets narrow to the independently predicted cells");
    return got;
}
void Apply(Angle& angle,const Context& context,const GameCells& cells,int dx,int dy) {
    const auto gain=mif::CameraCoefficients(context.routine.site);
    // This models the direct x87 blocks with the observed operand order and
    // float cells. Requested FOV is an input to the arithmetic.
    angle.yaw-=gain.x*static_cast<long double>(dx)*(context.fov/80)*cells.horizontal;
    angle.pitch+=gain.y*static_cast<long double>(dy)*(context.fov/80)*cells.vertical;
}
Angle ExpectedAngle(const Context& context,const GameCells& expected,int dx,int dy) {
    return {-static_cast<long double>(dx)*context.routine.yaw*context.fov*expected.horizontal/80,
            static_cast<long double>(dy)*context.routine.pitch*context.fov*expected.vertical/80};
}
bool Near(long double actual,long double expected,long double magnitude,unsigned additions) {
    // Bound ordered arithmetic and accumulation even when long double has
    // only double precision. Magnitude is zero for an untouched cardinal axis.
    const auto error=(8u+additions)*std::numeric_limits<double>::epsilon();
    return std::isfinite(actual)&&std::abs(actual-expected)<=error*magnitude;
}

void Matrix() {
    unsigned cases=0;
    for(const auto& routine:routines)for(bool normalize:{false,true})for(bool linked:{false,true})for(bool external:{false,true}){
        mif::Settings s;
        s.fixAxisImbalance=normalize;
        s.linkAxes=linked;
        s.sensitivityX=.5;
        s.sensitivityY=2;
        for(double fov:fieldsOfView){
            const Context context{routine,.0025,.0015,fov};
            const auto cells=Cells(s,context,external);
            const auto expected=ExpectedCells(s,context,external);
            for(const auto& move:headings)for(unsigned fps:cadence)for(double aspect:aspects){
                Angle measured;
                unsigned delivered=0;
                for(unsigned frame=1;frame<=fps;++frame){
                    const unsigned next=frame*6000/fps;
                    const int counts=static_cast<int>(next-delivered);
                    delivered=next;
                    Apply(measured,context,cells,move.x*counts,move.y*counts);
                }
                const auto oracle=ExpectedAngle(context,expected,move.x*6000,move.y*6000);
                Check(delivered==6000&&Near(measured.yaw,oracle.yaw,std::abs(oracle.yaw),fps)&&
                      Near(measured.pitch,oracle.pitch,std::abs(oracle.pitch),fps),
                      "arithmetic preserves signed cardinal and diagonal response across frame partitions");
                // A rectilinear projection's tangent scales with aspect. This
                // independent calculation holds the requested angular FOV fixed.
                constexpr double degreesToRadians=.017453292519943295769;
                const double horizontalSlope=std::tan(fov*degreesToRadians/2);
                const double verticalFov=2*std::atan(horizontalSlope/aspect);
                Check(verticalFov>0&&std::abs(std::tan(verticalFov/2)*aspect-horizontalSlope)<1e-14,
                      "vertical projection aperture follows its own aspect calculation");
                ++cases;
            }
        }
    }
    std::printf("PASS: %u signed routine/settings/FPS/aspect/FOV combinations\n",cases);
}

Counts Report(unsigned i) {
    return {static_cast<int>((i*7)%19)-8,static_cast<int>((i*11)%23)-12};
}
void Transitions() {
    constexpr std::uint64_t second=1000000;
    constexpr std::array<std::array<unsigned,2>,4> pairs{{{20,360},{360,20},{30,144},{144,30}}};
    const std::array<Context,4> contexts{{
        {routines[0],.0025,.0015,70}, {routines[1],.0008,.0017,30},
        {routines[2],.0017,.0006,15}, {routines[0],.0025,.0015,70}
    }};
    unsigned cases=0;
    unsigned emptyReads=0;
    for(unsigned rate:{125u,250u,500u,1000u,2000u,4000u,8000u})for(unsigned schedule=0;schedule<7;++schedule){
        mif::Settings s;
        s.linkAxes=false;
        s.sensitivityX=.5;
        s.sensitivityY=2;
        std::uint32_t rng=490;
        Angle measured,peer,expected,magnitude;
        unsigned frame=0;
        for(std::size_t segment=0;segment<contexts.size();++segment){
            const auto& context=contexts[segment];
            const auto cells=Cells(s,context,false),oracleCells=ExpectedCells(s,context,false);
            Check(Cells(s,context,false).vertical==cells.vertical,"unchanged reference never scales a second time");
            int expectedX=0,expectedY=0;
            for(unsigned i=0;i<rate;++i){
                const auto packet=Report(static_cast<unsigned>(segment)*rate+i);
                expectedX+=packet.x;
                expectedY+=packet.y;
                const auto response=ExpectedAngle(context,oracleCells,packet.x,packet.y);
                magnitude.yaw+=std::abs(response.yaw);
                magnitude.pitch+=std::abs(response.pitch);
            }
            unsigned delivered=0;
            int gotX=0,gotY=0,peerX=0,peerY=0,pendingX=0,pendingY=0;
            for(std::uint64_t elapsed=0;elapsed<second;++frame){
                unsigned fps=60;
                if(schedule<pairs.size())fps=pairs[schedule][elapsed<second/2?0:1];
                if(schedule==4){rng=rng*1664525u+1013904223u;fps=20+rng%341;}
                if(schedule==5)fps=360;
                std::uint64_t duration=second/fps;
                if(schedule==5&&frame%53==0)duration=180000; // long stalled frame
                elapsed=(std::min)(elapsed+duration,second);
                const auto limit=static_cast<unsigned>(elapsed*rate/second);
                int x=0,y=0;
                while(delivered<limit){
                    const auto packet=Report(static_cast<unsigned>(segment)*rate+delivered++);
                    x+=packet.x;
                    y+=packet.y;
                }
                if(!x&&!y)++emptyReads;
                Apply(measured,context,cells,x,y);
                gotX+=x;
                gotY+=y;
                pendingX+=x;
                pendingY+=y;
                if(frame%7==0||elapsed==second){
                    Apply(peer,context,cells,pendingX,pendingY);
                    peerX+=pendingX;
                    peerY+=pendingY;
                    pendingX=pendingY=0;
                }
            }
            const auto segmentExpected=ExpectedAngle(context,oracleCells,expectedX,expectedY);
            expected.yaw+=segmentExpected.yaw;
            expected.pitch+=segmentExpected.pitch;
            Check(delivered==rate&&gotX==expectedX&&gotY==expectedY&&peerX==expectedX&&peerY==expectedY,
                  "independent consumer cadences conserve the same asymmetric reports in every context");
        }
        Check(Near(measured.yaw,expected.yaw,magnitude.yaw,frame)&&Near(measured.pitch,expected.pitch,magnitude.pitch,frame)&&
              Near(peer.yaw,expected.yaw,magnitude.yaw,frame)&&Near(peer.pitch,expected.pitch,magnitude.pitch,frame),
              "variable rate and pause schedules match the sum of independent reference and requested FOV contexts");
        ++cases;
    }
    Check(emptyReads!=0,"matrix includes empty reads");
    std::printf("PASS: %u variable schedule, pause and per-context accumulation cases\n",cases);
}

void Boundaries() {
    constexpr double max=(std::numeric_limits<float>::max)();
    constexpr double tiny=(std::numeric_limits<float>::denorm_min)();
    constexpr double infinity=(std::numeric_limits<double>::infinity)();
    constexpr double nan=(std::numeric_limits<double>::quiet_NaN)();
    mif::Settings s;
    s.fixAxisImbalance=false;
    s.linkAxes=false;
    mif::SensitivityTargets targets;
    for(bool horizontal:{false,true}){
        auto targetFor=[&](double value){
            return mif::CalculateCameraSensitivity(s,horizontal?value:1,horizontal?1:value,
                false,mif::CameraPath::M16,targets);
        };
        for(double value:{0.,-0.,tiny,std::nextafter(tiny/2,tiny),max}){
            Check(targetFor(value),"per-axis zero, float subnormal, and exact maximum survive calculation");
            const auto cell=static_cast<float>(horizontal?targets.x:targets.y);
            Check(cell==static_cast<float>(value),"publication uses correct narrowed value");
        }
        for(double value:{tiny/2,std::nextafter(max,infinity),-1.,nan,infinity,-infinity}){
            targets={17,23};
            Check(!targetFor(value)&&targets.x==17&&targets.y==23,"a rejected axis leaves both previous targets intact");
        }
        for(double multiplier:{.01,10.,std::nextafter(.01,0.),std::nextafter(10.,infinity)}){
            (horizontal?s.sensitivityX:s.sensitivityY)=multiplier;
            Check(targetFor(.0025)==(multiplier==.01||multiplier==10.),"configured multiplier endpoints are inclusive on both axes");
        }
        s.sensitivityX=s.sensitivityY=1;
    }
    s.fixAxisImbalance=true;
    s.sensitivityX=.5;
    s.sensitivityY=2;
    const auto reduced=Cells(s,{routines[1],max*.75,.0015,3},false);
    Check(reduced.vertical==static_cast<float>(max*.9375),"range checks follow routine scale and admit a reduced Y target");
    targets={17,23};
    Check(!mif::CalculateCameraSensitivity(s,max*.75,.0015,false,mif::CameraPath::M16,targets)&&
          targets.x==17&&targets.y==23,"unreduced Y alone exceeds range without publishing valid X alone");
    s.linkAxes=true;
    const auto linked=Cells(s,{routines[0],.0025,.0015,70},false);
    s.sensitivityY=10;
    Check(Cells(s,{routines[0],.0025,.0015,70},false).vertical==linked.vertical,
          "linked Y ignores its valid alternate scale");
    s.fixAxisImbalance=false;
    Check(Cells(s,{routines[0],.0025,.0015,70},true).vertical==static_cast<float>(.0025*.5),
          "external vertical redirection keeps the horizontal reference");
    std::puts("PASS: both axes preserve finite/range/rounding transaction boundaries");
}
} // namespace

int main() {
    Matrix();
    Transitions();
    Boundaries();
    mif::Settings disabledDependency;
    disabledDependency.sensitivity=true;disabledDependency.rawInput=false;
    mif::ConfigureSensitivity(disabledDependency);
    Check(mif::CurrentSensitivityState()==mif::SensitivityState::Disabled,
          "host implementation exposes Raw-disabled sensitivity as effectively disabled");
    mif::UpdateSensitivity();
    Check(mif::CurrentSensitivityState()==mif::SensitivityState::Disabled,
          "no processing path leaves no pending activation");
}
