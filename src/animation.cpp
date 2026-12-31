#include "animation.h"
#include <QDebug>
#include <QStringList>

QStringList animationMotionNames(){
    return {"None (still artwork)","Rotate horizontally (Y)","Rotate vertically (X)","Swing horizontally (Y)","Swing vertically (X)",
        "Spin clockwise / counterclockwise (Z)","Rock side to side (Z)","3-axis tumble","Slide left","Slide right","Slide up","Slide down",
        "Zoom in","Zoom out","Pulse","Bounce","Orbit","Spiral","Perspective title crawl","Fly in and settle","Fly out","Rock and zoom",
        "Reverse perspective crawl","Side perspective crawl","Diagonal perspective crawl","Curved perspective crawl","Rolling credits","Tunnel crawl","Horizon sweep",
        "Barrel roll","Pendulum","Corkscrew","Gyroscope","Ocean wave","Ripple","Float","Elastic stretch","Shake","Flip reveal",
        "Drop and settle","Assembly","Scatter","Radial burst","Swing entrance","Swing exit","Pop entrance","Jump","Drift","Swoop",
        "Fade in","Fade out","Fade pulse","Typewriter","Erase","Cascading reveal","Fold","Accordion","Shine sweep","Colour cycle","Moving spotlight","Custom keyframes","Professional timeline"};
}
bool animationUsesAngles(MotionMode mode){
    return int(mode)>=int(MotionMode::RotateY)&&int(mode)<=int(MotionMode::Tumble);
}
bool animationIsCrawl(MotionMode m){return m==MotionMode::PerspectiveCrawl||(m>=MotionMode::ReverseCrawl&&m<=MotionMode::HorizonCrawl);}
bool animationRequiresGroups(MotionMode m){return m==MotionMode::Typewriter||m==MotionMode::Erase||m==MotionMode::Cascade;}
MotionScope animationScope(const AnimationSettings &a){
    if(a.mode==MotionMode::Timeline){
        for(const auto &t:a.tracks)if(t.enabled&&(t.target==TrackTarget::Character||t.target==TrackTarget::Word||t.target==TrackTarget::Line))return MotionScope::Character;
        return MotionScope::Artwork;
    }
    if(animationIsCrawl(a.mode)||a.mode==MotionMode::CustomKeys||a.mode==MotionMode::Shimmer||a.mode==MotionMode::ColourCycle||a.mode==MotionMode::Spotlight||a.mode==MotionMode::None)return MotionScope::Artwork;
    return a.scope==MotionScope::Artwork&&animationRequiresGroups(a.mode)?MotionScope::Character:a.scope;
}
bool validAnimation(const AnimationSettings &a){
    if(a.mode==MotionMode::Timeline){if(!a.keys.isEmpty()||!validTimeline(a.tracks))return false;}
    else if(!a.tracks.isEmpty())return false;
    if(int(a.scope)<0||int(a.scope)>3||a.stagger<0||a.stagger>90||a.cycles<1||a.cycles>8||
       a.crawlTilt<0||a.crawlTilt>75||a.crawlPerspective<0||a.crawlPerspective>45||a.keys.size()>64)return false;
    if(a.mode==MotionMode::CustomKeys&&(a.keys.size()<2||a.keys.first().time!=0||a.keys.last().time!=1000||a.scope!=MotionScope::Artwork))return false;
    int last=-1;
    for(const auto &k:a.keys){
        if(k.time<=last||k.time<0||k.time>1000||k.x < -250||k.x>250||k.y < -250||k.y>250||k.zoom<5||k.zoom>300||
           k.rx < -720||k.rx>720||k.ry < -720||k.ry>720||k.rz < -720||k.rz>720||k.opacity<0||k.opacity>100)return false;
        last=k.time;
    }
    return int(a.mode)>=0&&int(a.mode)<int(MotionMode::Count)&&a.durationMs>=250&&a.durationMs<=60000&&
        a.fps>=1&&a.fps<=60&&a.startAngle>=-720&&a.startAngle<=720&&a.endAngle>=-720&&a.endAngle<=720&&
        a.previewSpeed>=25&&a.previewSpeed<=200&&a.strength>=25&&a.strength<=200&&int(a.easing)>=0&&int(a.easing)<=3;
}
const QVector<AnimationPreset> &animationPresets(){
    using M=MotionMode;using E=MotionEasing;
    static const QVector<AnimationPreset> presets=[]{
        QVector<AnimationPreset> p;
        auto add=[&](QString name,QString description,M m,int ms,bool loop=true,int start=0,int end=360,int strength=100,E easing=E::Linear){
            p.push_back({name,description,{m,ms,30,start,end,loop,100,strength,easing},"Classic motion"});
        };
        add("Classic turntable","One complete horizontal revolution",M::RotateY,4000);
        add("Reverse turntable","Horizontal rotation in the opposite direction",M::RotateY,4000,true,360,0);
        add("Vertical roll","A complete vertical revolution",M::RotateX,4000);
        add("Double flip","Two vertical revolutions",M::RotateX,5000,true,0,720);
        add("Clockwise spin","Rotate in the face of the artwork",M::RotateZ,4000,true,0,-360);
        add("Counterclockwise spin","Rotate in the opposite direction",M::RotateZ,4000,true,0,360);
        add("Horizontal showcase","Smooth side-to-side inspection",M::SwingY,5000,true,-45,45);
        add("Vertical showcase","Smooth upward and downward tilt",M::SwingX,5000,true,-30,30);
        add("Gentle rocking","A small alternating roll",M::SwingZ,3500,true,-12,12);
        add("3D tumble","Combined horizontal, vertical and face rotation",M::Tumble,6000);
        add("Slide left to right","Travel across the canvas",M::SlideRight,4000,false);
        add("Slide right to left","Travel across the canvas in reverse",M::SlideLeft,4000,false);
        add("Rising title","Travel from below the canvas to above",M::SlideUp,5000,false);
        add("Falling title","Travel from above to below",M::SlideDown,5000,false);
        add("Cinematic zoom in","Grow toward the viewer and settle",M::ZoomIn,3000,false,0,360,100,E::EaseOut);
        add("Cinematic zoom out","Shrink away from the viewer",M::ZoomOut,3000,false,0,360,100,E::EaseIn);
        add("Breathing logo","A repeating gentle enlargement",M::Pulse,3000);
        add("Power pulse","A more dramatic repeating enlargement",M::Pulse,2000,true,0,360,180);
        add("Bouncing logo","A repeating soft vertical bounce",M::Bounce,3000);
        add("Orbital showcase","Circle the centre with a small tilt",M::Orbit,5000);
        add("Spiral entrance","Spin and grow into view",M::Spiral,4000,false,0,360,100,E::EaseOut);
        add("Perspective title crawl","Original receding text crawl — ideal for multiline opening titles",M::PerspectiveCrawl,12000,false);
        add("Fly in and settle","Arrive from the left with a gentle turn",M::FlyIn,3000,false,0,360,100,E::EaseOut);
        add("Fly out","Turn and depart to the right",M::FlyOut,3000,false,0,360,100,E::EaseIn);
        add("Rock and zoom","Repeating tilt with a breathing zoom",M::RockZoom,4500);
        auto studio=[&](QString name,QString description,M m,QString category,int ms,bool loop,MotionScope scope=MotionScope::Artwork,int stagger=40,bool alt=false,int strength=100,int cycles=1,bool rev=false){
            AnimationSettings a;a.mode=m;a.durationMs=ms;a.loop=loop;a.scope=scope;a.stagger=stagger;a.alternate=alt;a.strength=strength;a.cycles=cycles;a.reverse=rev;if(m==M::SwingZ||m==M::SwingX||m==M::SwingY){a.startAngle=-25;a.endAngle=25;}
            p.push_back({name,description,a,category});
        };
        using S=MotionScope;
        studio("Reverse title crawl","Reverse title crawl across the whole artwork",M::ReverseCrawl,"Perspective crawls",10000,false);
        studio("Lateral perspective crawl","Lateral perspective crawl across the whole artwork",M::SideCrawl,"Perspective crawls",12000,false);
        studio("Diagonal title crawl","Diagonal title crawl across the whole artwork",M::DiagonalCrawl,"Perspective crawls",12000,false);
        studio("Curved title crawl","Curved title crawl across the whole artwork",M::ArcCrawl,"Perspective crawls",12000,false);
        studio("Rolling credits","Rolling credits across the whole artwork",M::Credits,"Perspective crawls",15000,false);
        studio("Tunnel title crawl","Tunnel title crawl across the whole artwork",M::TunnelCrawl,"Perspective crawls",10000,false);
        studio("Horizon title sweep","Horizon title sweep across the whole artwork",M::HorizonCrawl,"Perspective crawls",10000,false);
        studio("Barrel roll","Barrel roll across the whole artwork",M::Roll,"Rotation",5000,true);
        studio("Pendulum","Pendulum across the whole artwork",M::Pendulum,"Rotation",4000,true);
        studio("Corkscrew","Corkscrew across the whole artwork",M::Corkscrew,"Rotation",5000,true);
        studio("Gyroscope","Gyroscope across the whole artwork",M::Gyroscope,"Rotation",6000,true);
        studio("Ocean swell","Ocean swell across the whole artwork",M::Wave,"Waves",4000,true);
        studio("Echo ripple","Echo ripple across the whole artwork",M::Ripple,"Waves",4000,true);
        studio("Zero gravity","Zero gravity across the whole artwork",M::Float,"Physics",5000,true);
        studio("Elastic rebound","Elastic rebound across the whole artwork",M::Elastic,"Physics",3500,false);
        studio("Vibration","Vibration across the whole artwork",M::Shake,"Physics",3500,true);
        studio("Flip to reveal","Flip to reveal across the whole artwork",M::FlipReveal,"Entrances",3000,false);
        studio("Drop and settle","Drop and settle across the whole artwork",M::Drop,"Entrances",3500,false);
        studio("Logo assembly","Logo assembly across the whole artwork",M::Assemble,"Entrances",4000,false);
        studio("Logo scatter","Logo scatter across the whole artwork",M::Scatter,"Exits",4000,false);
        studio("Radial burst","Radial burst across the whole artwork",M::Burst,"Exits",3000,false);
        studio("Swing through","Swing through across the whole artwork",M::SwingIn,"Entrances",3500,false);
        studio("Swing away","Swing away across the whole artwork",M::SwingOut,"Exits",3500,false);
        studio("Pop up","Pop up across the whole artwork",M::Pop,"Entrances",2500,false);
        studio("Jump and turn","Jump and turn across the whole artwork",M::Jump,"Physics",3000,true);
        studio("Slow drift","Slow drift across the whole artwork",M::Drift,"Camera motion",6000,true);
        studio("Cinematic swoop","Cinematic swoop across the whole artwork",M::Swoop,"Camera motion",5000,false);
        studio("Soft fade in","Soft fade in across the whole artwork",M::FadeIn,"Transitions",3500,false);
        studio("Soft fade out","Soft fade out across the whole artwork",M::FadeOut,"Transitions",3500,false);
        studio("Breathing opacity","Breathing opacity across the whole artwork",M::FadePulse,"Transitions",4000,true);
        studio("Fold open","Fold open across the whole artwork",M::Fold,"Transitions",3000,false);
        studio("Accordion","Accordion across the whole artwork",M::Accordion,"Transitions",4000,true);
        studio("Metallic shine sweep","Metallic shine sweep across the whole artwork",M::Shimmer,"Lighting",4000,true);
        studio("Colour cycle","Colour cycle across the whole artwork",M::ColourCycle,"Lighting",6000,true);
        studio("Moving spotlight","Moving spotlight across the whole artwork",M::Spotlight,"Lighting",5000,true);
        studio("Character pulsation","Staggered pulsation by character",M::Pulse,"Character motion",3500,true,S::Character,40,false);
        studio("Word pulsation","Staggered pulsation by word",M::Pulse,"Word motion",3500,true,S::Word,40,false);
        studio("Line pulsation","Staggered pulsation by line",M::Pulse,"Line motion",3500,true,S::Line,40,false);
        studio("Character horizontal turn","Staggered horizontal turn by character",M::RotateY,"Character motion",4500,true,S::Character,40,false);
        studio("Word horizontal turn","Staggered horizontal turn by word",M::RotateY,"Word motion",4500,true,S::Word,40,false);
        studio("Line horizontal turn","Staggered horizontal turn by line",M::RotateY,"Line motion",4500,true,S::Line,40,false);
        studio("Character vertical turn","Staggered vertical turn by character",M::RotateX,"Character motion",4500,true,S::Character,40,true);
        studio("Word vertical turn","Staggered vertical turn by word",M::RotateX,"Word motion",4500,true,S::Word,40,true);
        studio("Line vertical turn","Staggered vertical turn by line",M::RotateX,"Line motion",4500,true,S::Line,40,true);
        studio("Character rocking swing","Staggered rocking swing by character",M::SwingZ,"Character motion",4500,true,S::Character,40,true);
        studio("Word rocking swing","Staggered rocking swing by word",M::SwingZ,"Word motion",4500,true,S::Word,40,true);
        studio("Line rocking swing","Staggered rocking swing by line",M::SwingZ,"Line motion",4500,true,S::Line,40,true);
        studio("Character ocean wave","Staggered ocean wave by character",M::Wave,"Character motion",5000,true,S::Character,40,false);
        studio("Word ocean wave","Staggered ocean wave by word",M::Wave,"Word motion",5000,true,S::Word,40,false);
        studio("Line ocean wave","Staggered ocean wave by line",M::Wave,"Line motion",5000,true,S::Line,40,false);
        studio("Character ripple","Staggered ripple by character",M::Ripple,"Character motion",4500,true,S::Character,40,false);
        studio("Word ripple","Staggered ripple by word",M::Ripple,"Word motion",4500,true,S::Word,40,false);
        studio("Line ripple","Staggered ripple by line",M::Ripple,"Line motion",4500,true,S::Line,40,false);
        studio("Character alternating tumble","Staggered alternating tumble by character",M::Gyroscope,"Character motion",5500,true,S::Character,40,true);
        studio("Word alternating tumble","Staggered alternating tumble by word",M::Gyroscope,"Word motion",5500,true,S::Word,40,true);
        studio("Line alternating tumble","Staggered alternating tumble by line",M::Gyroscope,"Line motion",5500,true,S::Line,40,true);
        studio("Character bounce","Staggered bounce by character",M::Bounce,"Character motion",3500,true,S::Character,40,false);
        studio("Word bounce","Staggered bounce by word",M::Bounce,"Word motion",3500,true,S::Word,40,false);
        studio("Line bounce","Staggered bounce by line",M::Bounce,"Line motion",3500,true,S::Line,40,false);
        studio("Character float","Staggered float by character",M::Float,"Character motion",5000,true,S::Character,40,false);
        studio("Word float","Staggered float by word",M::Float,"Word motion",5000,true,S::Word,40,false);
        studio("Line float","Staggered float by line",M::Float,"Line motion",5000,true,S::Line,40,false);
        studio("Character corkscrew","Staggered corkscrew by character",M::Corkscrew,"Character motion",5000,true,S::Character,40,true);
        studio("Word corkscrew","Staggered corkscrew by word",M::Corkscrew,"Word motion",5000,true,S::Word,40,true);
        studio("Line corkscrew","Staggered corkscrew by line",M::Corkscrew,"Line motion",5000,true,S::Line,40,true);
        studio("Character pop entrance","Staggered pop entrance by character",M::Pop,"Character motion",3500,false,S::Character,40,false);
        studio("Word pop entrance","Staggered pop entrance by word",M::Pop,"Word motion",3500,false,S::Word,40,false);
        studio("Line pop entrance","Staggered pop entrance by line",M::Pop,"Line motion",3500,false,S::Line,40,false);
        studio("Character drop entrance","Staggered drop entrance by character",M::Drop,"Character motion",4500,false,S::Character,40,false);
        studio("Word drop entrance","Staggered drop entrance by word",M::Drop,"Word motion",4500,false,S::Word,40,false);
        studio("Line drop entrance","Staggered drop entrance by line",M::Drop,"Line motion",4500,false,S::Line,40,false);
        studio("Character assembly","Staggered assembly by character",M::Assemble,"Character motion",5000,false,S::Character,40,false);
        studio("Word assembly","Staggered assembly by word",M::Assemble,"Word motion",5000,false,S::Word,40,false);
        studio("Line assembly","Staggered assembly by line",M::Assemble,"Line motion",5000,false,S::Line,40,false);
        studio("Character scatter","Staggered scatter by character",M::Scatter,"Character motion",4000,false,S::Character,40,false);
        studio("Word scatter","Staggered scatter by word",M::Scatter,"Word motion",4000,false,S::Word,40,false);
        studio("Line scatter","Staggered scatter by line",M::Scatter,"Line motion",4000,false,S::Line,40,false);
        studio("Character radial burst","Staggered radial burst by character",M::Burst,"Character motion",4000,false,S::Character,40,false);
        studio("Word radial burst","Staggered radial burst by word",M::Burst,"Word motion",4000,false,S::Word,40,false);
        studio("Line radial burst","Staggered radial burst by line",M::Burst,"Line motion",4000,false,S::Line,40,false);
        studio("Character cascade","Staggered cascade by character",M::Cascade,"Character motion",4500,false,S::Character,40,false);
        studio("Word cascade","Staggered cascade by word",M::Cascade,"Word motion",4500,false,S::Word,40,false);
        studio("Line cascade","Staggered cascade by line",M::Cascade,"Line motion",4500,false,S::Line,40,false);
        studio("Character typewriter","Staggered typewriter by character",M::Typewriter,"Character motion",5000,false,S::Character,40,false);
        studio("Word typewriter","Staggered typewriter by word",M::Typewriter,"Word motion",5000,false,S::Word,40,false);
        studio("Line typewriter","Staggered typewriter by line",M::Typewriter,"Line motion",5000,false,S::Line,40,false);
        studio("Character erase","Staggered erase by character",M::Erase,"Character motion",5000,false,S::Character,40,false);
        studio("Word erase","Staggered erase by word",M::Erase,"Word motion",5000,false,S::Word,40,false);
        studio("Line erase","Staggered erase by line",M::Erase,"Line motion",5000,false,S::Line,40,false);
        studio("Character flip reveal","Staggered flip reveal by character",M::FlipReveal,"Character motion",4000,false,S::Character,40,true);
        studio("Word flip reveal","Staggered flip reveal by word",M::FlipReveal,"Word motion",4000,false,S::Word,40,true);
        studio("Line flip reveal","Staggered flip reveal by line",M::FlipReveal,"Line motion",4000,false,S::Line,40,true);
        studio("Character fold open","Staggered fold open by character",M::Fold,"Character motion",4500,false,S::Character,40,true);
        studio("Word fold open","Staggered fold open by word",M::Fold,"Word motion",4500,false,S::Word,40,true);
        studio("Line fold open","Staggered fold open by line",M::Fold,"Line motion",4500,false,S::Line,40,true);
        studio("Character accordion","Staggered accordion by character",M::Accordion,"Character motion",4500,true,S::Character,40,true);
        studio("Word accordion","Staggered accordion by word",M::Accordion,"Word motion",4500,true,S::Word,40,true);
        studio("Line accordion","Staggered accordion by line",M::Accordion,"Line motion",4500,true,S::Line,40,true);
        studio("Alternating character pulse","Odd and even characters pulse in opposition",M::Pulse,"Character motion",3500,true,S::Character,0,true);
        studio("Alternating line ripple","Adjacent lines ripple in opposition",M::Ripple,"Line motion",5000,true,S::Line,0,true);
        studio("Reverse typewriter","Reveal characters from the end",M::Typewriter,"Reveals",5000,false,S::Character,85,false,100,1,true);
        studio("Cinematic receding crawl","Long tilted title with a fade into the distance",M::PerspectiveCrawl,"Perspective crawls",14000,false);p.back().settings.crawlTilt=60;
        return p;
    }();
    return presets;
}
static AnimationSample evaluate(const AnimationSettings &a,double phase,int index=0,int groups=1){
    AnimationSample s;
    if(a.mode==MotionMode::None||!validAnimation(a))return s;
    s.active=true;
    double t=std::clamp(phase,0.,1.);
    switch(a.easing){
    case MotionEasing::Smooth:t=t*t*(3-2*t);break;
    case MotionEasing::EaseIn:t=t*t;break;
    case MotionEasing::EaseOut:t=1-(1-t)*(1-t);break;
    default:break;
    }
    constexpr double pi=3.14159265358979323846;
    const double wave=std::sin(2*pi*t*a.cycles),pulse=(1-std::cos(2*pi*t*a.cycles))*.5;
    const float k=a.strength/100.f;
    const bool swing=a.mode==MotionMode::SwingX||a.mode==MotionMode::SwingY||a.mode==MotionMode::SwingZ;
    const float v=float(a.startAngle+(a.endAngle-a.startAngle)*(swing?pulse:t*a.cycles));
    const double q=double(index)/std::max(1,groups-1),az=index*2.399963229728653;
    switch(a.mode){
    case MotionMode::RotateY:case MotionMode::SwingY:s.angles={0,v,0};break;
    case MotionMode::RotateX:case MotionMode::SwingX:s.angles={v,0,0};break;
    case MotionMode::RotateZ:case MotionMode::SwingZ:s.angles={0,0,v};break;
    case MotionMode::Tumble:s.angles={v,v*2,v};break;
    case MotionMode::SlideLeft:s.x=float(2.2*k*(1-2*t));break;
    case MotionMode::SlideRight:s.x=float(2.2*k*(2*t-1));break;
    case MotionMode::SlideUp:s.y=float(2.2*k*(2*t-1));break;
    case MotionMode::SlideDown:s.y=float(2.2*k*(1-2*t));break;
    case MotionMode::ZoomIn:s.scale=float(1-(.9*std::min(k,1.f))*(1-t));break;
    case MotionMode::ZoomOut:s.scale=float(1-(.9*std::min(k,1.f))*t);break;
    case MotionMode::Pulse:s.scale=float(1+.24*k*pulse);break;
    case MotionMode::Bounce:s.y=float(.40*k*std::abs(std::sin(3*pi*t)));break;
    case MotionMode::Orbit:s.x=float(.32*k*wave);s.y=float(.21*k*pulse);s.angles={float(12*k*wave),float(24*k*wave),0};break;
    case MotionMode::Spiral:s.scale=float(.10+.9*t);s.angles={0,float(35*k*(1-t)),float(-360*k*(1-t))};break;
    case MotionMode::PerspectiveCrawl:
        // A generic original opening-title movement. The title rises
        // through a receding projective plane; use face-on reference
        // framing so a previous orbit does not turn the crawl sideways.
        s.absolutePose=true;s.angles={float(-a.crawlTilt),0,0};
        s.scale=float(1.55-1.22*t);s.y=float((-1.65+2.95*t)*k);
        s.perspective=a.crawlPerspective/100.f;break;
    case MotionMode::FlyIn:s.x=float(-2.2*k*(1-t));s.scale=float(.50+.50*t);s.angles={0,float(-65*k*(1-t)),float(-10*k*(1-t))};break;
    case MotionMode::FlyOut:s.x=float(2.2*k*t);s.scale=float(1-.50*t);s.angles={0,float(65*k*t),float(10*k*t)};break;
    case MotionMode::RockZoom:s.angles={float(12*k*wave),0,float(10*k*wave)};s.scale=float(1+.18*k*pulse);break;
    case MotionMode::ReverseCrawl: s.absolutePose=true;s.angles={float(-a.crawlTilt),0,0};s.scale=float(.33+1.22*t);s.y=float((1.30-2.95*t)*k);s.perspective=a.crawlPerspective/100.f;s.opacity=a.crawlFade?float(std::min(1.,t*5)):1;break;
    case MotionMode::SideCrawl:case MotionMode::DiagonalCrawl:case MotionMode::ArcCrawl:case MotionMode::HorizonCrawl:{
        s.absolutePose=true;s.angles={float(-a.crawlTilt*.6),float(a.crawlTilt*.6),a.mode==MotionMode::DiagonalCrawl?-22.f:0.f};
        s.scale=float(1.45-1.13*t);s.x=float((-1.65+2.95*t)*k);
        s.y=a.mode==MotionMode::DiagonalCrawl?float(-1.1+2.1*t):a.mode==MotionMode::ArcCrawl?float(.55*std::sin(pi*t)):a.mode==MotionMode::HorizonCrawl?float(-.7+1.35*t):0;
        s.perspective=a.crawlPerspective/100.f;s.opacity=a.crawlFade?float(std::min(1.,(1-t)*5)):1;break;}
    case MotionMode::Credits:s.absolutePose=true;s.angles={0,0,0};s.scale=.8f;s.y=float((2*t-1)*2.4*k);break;
    case MotionMode::TunnelCrawl:s.absolutePose=true;s.angles={float(-a.crawlTilt*.3),float(35*wave),float(35*wave)};s.scale=float(1.75-1.6*t);s.perspective=a.crawlPerspective/100.f;s.opacity=a.crawlFade?float(std::min(1.,(1-t)*4)):1;break;
    case MotionMode::Roll:s.angles={float(22*k*wave),float(18*k*wave),float(360*t*a.cycles)};s.x=float(.4*k*wave);break;
    case MotionMode::Pendulum:s.angles={0,0,float(36*k*wave)};s.x=float(.33*k*wave);s.y=float(.13*pulse);break;
    case MotionMode::Corkscrew:s.angles={float(360*t*a.cycles),float(32*k*wave),float(360*t*a.cycles)};s.x=float(.27*k*wave);s.y=float(.21*k*pulse);break;
    case MotionMode::Gyroscope:s.angles={float(360*t*a.cycles),float(720*t*a.cycles),float(360*t*a.cycles)};break;
    case MotionMode::Wave:s.y=float(.35*k*wave);s.angles={0,float(18*k*wave),float(9*k*wave)};break;
    case MotionMode::Ripple:s.y=float(.17*k*wave);s.scale=float(1+.30*k*wave);break;
    case MotionMode::Float:s.y=float(.22*k*wave);s.x=float(.16*k*std::sin(4*pi*t*a.cycles));s.angles={float(12*k*wave),0,float(8*k*wave)};break;
    case MotionMode::Elastic:s.scale=float(std::max(.05,1-.85*std::exp(-5*t)*std::cos(5*pi*t)));break;
    case MotionMode::Shake:s.x=float(.14*k*std::sin(12*pi*t*a.cycles)*(1-.6*t));s.angles={0,0,float(6*k*std::sin(10*pi*t*a.cycles))};break;
    case MotionMode::FlipReveal:s.angles={0,float(-90*(1-t)),0};s.scale=float(.65+.35*t);break;
    case MotionMode::Drop:s.y=float(1.8*k*(1-t)*(1-t)*std::cos(3*pi*t));s.angles={float(20*(1-t)),0,0};break;
    case MotionMode::Assemble:case MotionMode::Scatter:case MotionMode::Burst:{
        const double f=a.mode==MotionMode::Assemble?1-t:t;
        const double theta=groups>1?az:pi/4;
        const double distance=(a.mode==MotionMode::Burst?2.3:1.5)*k*f;
        s.x=float(distance*std::cos(theta));s.y=float(distance*std::sin(theta));s.angles={float(100*f*std::sin(theta)),float(160*f*std::cos(theta)),float(100*f*(q-.5))};
        s.scale=float(1-.45*f);break;}
    case MotionMode::SwingIn:case MotionMode::SwingOut:{const double f=a.mode==MotionMode::SwingIn?1-t:t;s.x=float(-1.8*k*f);s.angles={0,float(-80*f),float(40*f)};break;}
    case MotionMode::Pop:s.scale=float(std::max(.06,1-.9*std::exp(-5*t)*std::cos(3*pi*t)));break;
    case MotionMode::Jump:s.y=float(.6*k*std::abs(std::sin(pi*t*a.cycles)));s.angles={0,float(15*k*wave),0};break;
    case MotionMode::Drift:s.x=float(.36*k*wave);s.y=float(.22*k*pulse);s.angles={0,float(12*k*wave),0};break;
    case MotionMode::Swoop:s.x=float(-1.7*k*(1-t));s.y=float(1.3*k*(1-t)*(1-t));s.scale=float(.35+.65*t);s.angles={float(35*(1-t)),float(-50*(1-t)),0};break;
    case MotionMode::FadeIn:s.opacity=float(t);break;
    case MotionMode::FadeOut:s.opacity=float(1-t);break;
    case MotionMode::FadePulse:s.opacity=float(.2+.8*pulse);break;
    case MotionMode::Typewriter:s.opacity=phase>q||phase>=1?1:0;break;
    case MotionMode::Erase:s.opacity=phase<=q&&phase<1?1:0;break;
    case MotionMode::Cascade:s.scale=float(.12+.88*t);s.y=float(-.65*k*(1-t));s.opacity=t>0?1:0;break;
    case MotionMode::Fold:s.angles={float(88*(1-t)),0,0};break;
    case MotionMode::Accordion:s.angles={0,float(70*k*wave),float(12*k*wave)};s.scale=float(1-.3*pulse);break;
    case MotionMode::Shimmer:s.lightSweep=float(wave);break;
    case MotionMode::ColourCycle:s.hue=float(t*a.cycles);break;
    case MotionMode::Spotlight:s.lightSweep=float(2*t-1);break;
    case MotionMode::CustomKeys:{
        const int pos=qRound(t*1000);int hi=1;
        while(hi+1<a.keys.size()&&a.keys[hi].time<pos)++hi;
        const auto &l=a.keys[hi-1],&r=a.keys[hi];
        const float f=std::clamp(float(pos-l.time)/float(r.time-l.time),0.f,1.f);
        auto lerp=[&](int x,int y){return (x+(y-x)*f);};
        s.x=lerp(l.x,r.x)/100;s.y=lerp(l.y,r.y)/100;s.scale=lerp(l.zoom,r.zoom)/100;
        s.angles={lerp(l.rx,r.rx),lerp(l.ry,r.ry),lerp(l.rz,r.rz)};s.opacity=lerp(l.opacity,r.opacity)/100;break;}
    default:break;
    }
    if(a.mode==MotionMode::PerspectiveCrawl&&a.studio()&&a.crawlFade)s.opacity=float(std::min(1.,(1-t)*5));
    return s;
}
AnimationSample animationSample(const AnimationSettings &a,int frame){
    if(!validAnimation(a)||a.mode==MotionMode::None)return {};
    double phase=double(std::clamp(frame,0,animationIntervals(a)))/animationIntervals(a);
    if(a.mode==MotionMode::Timeline){
        AnimationSample s;s.active=true;s.grouped=true;s.local=a;s.frame=frame;
        for(const auto &track:a.tracks)if(track.enabled)s.timelinePoses.append(evaluateTrack(track,phase*1000.));
        if(const auto *camera=findTimelinePose(s,TrackTarget::Camera)){
            s.angles=camera->angles;s.scale=camera->scale;s.x=camera->x;s.y=camera->y;s.perspective=camera->perspective;
        }
        return s;
    }
    if(animationScope(a)!=MotionScope::Artwork){AnimationSample s;s.active=true;s.grouped=true;s.local=a;s.frame=frame;return s;}
    if(a.reverse)phase=1-phase;
    return evaluate(a,phase);
}
AnimationSample groupAnimationSample(const AnimationSample &sample,int group,int groups){
    if(!sample.grouped||group<0)return {};
    auto a=sample.local;
    double phase=double(std::clamp(sample.frame,0,animationIntervals(a)))/animationIntervals(a);
    int idx=a.reverse?groups-1-group:group;
    if(animationRequiresGroups(a.mode)&&a.mode!=MotionMode::Cascade)return evaluate(a,phase,idx,groups);
    const double f=double(idx)/std::max(1,groups-1),delay=a.stagger/100.;
    if(a.loop) {phase=std::fmod(phase+1-delay*f+(a.alternate&&idx%2?.5:0),1.);}
    else {phase=std::clamp((phase-delay*f)/std::max(.1,1-delay),0.,1.);}
    auto s=evaluate(a,phase,idx,groups);
    if(a.alternate&&!a.loop&&idx%2){s.angles=-s.angles;s.x=-s.x;}
    return s;
}
QMatrix4x4 groupAnimationTransform(const AnimationSample &s,QVector3D pivot,float size){
    QMatrix4x4 m;
    m.translate(s.x*size,s.y*size,0);m.translate(pivot);
    m.rotate(s.angles.x(),1,0,0);m.rotate(s.angles.y(),0,1,0);m.rotate(s.angles.z(),0,0,1);
    m.scale(std::max(.05f,s.scale));m.translate(-pivot);return m;
}
QMatrix4x4 animationProjection(const AnimationSample &s){
    QMatrix4x4 projective,move;
    if(s.perspective!=0){
        // Foreshorten the upper part of a tilted title, preserving depth
        // order without a near-plane intersection in normally fitted art.
        projective(3,1)=s.perspective;projective(2,2)=.25f;
    }
    move.translate(s.x,s.y,0);move.scale(s.scale,s.scale,1);
    return move*projective;
}
int animationTest(){
    auto fail=[](const char *why){qCritical()<<"Animation math QA:"<<why;return 1;};
    AnimationSettings a;
    if(animationIntervals(a)!=120||!animationOffset(a,60).isNull())return fail("defaults");
    a.mode=MotionMode::RotateY;
    if(animationOffset(a,0)!=QVector3D()||animationOffset(a,30)!=QVector3D(0,90,0)||
       animationOffset(a,60)!=QVector3D(0,180,0)||animationOffset(a,120)!=QVector3D(0,360,0))
        return fail("full-turn samples");
    a.startAngle=135;a.endAngle=-225;a.mode=MotionMode::RotateX;
    if(animationOffset(a,60)!=QVector3D(-45,0,0)||animationOffset(a,-1)!=QVector3D(135,0,0)||
       animationOffset(a,200)!=QVector3D(-225,0,0))return fail("reverse motion and clamp");
    a.mode=MotionMode::SwingY;a.startAngle=-45;a.endAngle=65;
    if(animationOffset(a,0)!=QVector3D(0,-45,0)||animationOffset(a,60)!=QVector3D(0,65,0)||
       animationOffset(a,120)!=QVector3D(0,-45,0)||animationOffset(a,30)!=animationOffset(a,90))
        return fail("smooth swing cycle");
    a.mode=MotionMode::SwingX;
    if(animationOffset(a,60)!=QVector3D(65,0,0))return fail("vertical swing");
    if(animationFrameAt(a,0,1000)!=30||animationFrameAt(a,0,4000)!=0||
       animationFrameAt(a,110,1000)!=20||animationFrameAt(a,0,8000)!=0)return fail("elapsed loop");
    a.loop=false;
    if(animationFrameAt(a,110,1000)!=120||animationFrameAt(a,10,0)!=10)return fail("terminal/pause");
    a.previewSpeed=200;if(animationFrameAt(a,0,1000)!=60)return fail("preview speed");
    a.previewSpeed=25;if(animationFrameAt(a,0,2000)!=15)return fail("slow preview");
    a.durationMs=250;a.fps=1;if(animationIntervals(a)!=1)return fail("minimum interval");
    a.durationMs=60000;a.fps=60;if(animationIntervals(a)!=3600)return fail("maximum interval");
    if(animationPresets().size()<100||animationMotionNames().size()!=int(MotionMode::Count))return fail("preset catalogue");
    for(const auto &preset:animationPresets()){
        const auto &s=preset.settings;
        if(!validAnimation(s)||animationExportFrames(s)!=animationIntervals(s)+(s.loop?0:1))return fail("preset validation");
        for(int i=0;i<=animationIntervals(s);i+=std::max(1,animationIntervals(s)/5)){
            const auto f=animationSample(s,i);const auto m=animationProjection(f);
            if(!f.active||f.scale<=0||!std::isfinite(f.x)||!std::isfinite(f.y)||!std::isfinite(f.perspective))return fail("finite sampled motion");
            bool invertible=false;m.inverted(&invertible);if(!invertible)return fail("invertible clip transform");
            if(f.grouped)for(int group=0;group<7;++group){
                const auto g=groupAnimationSample(f,group,7);
                if(!g.active||g.scale<=0||!std::isfinite(g.x)||!std::isfinite(g.y)||g.opacity<0||g.opacity>1)return fail("finite grouped motion");
                groupAnimationTransform(g,{.2f,.1f,0}).inverted(&invertible);if(!invertible)return fail("group transform");
            }
        }
    }
    AnimationSettings crawl{MotionMode::PerspectiveCrawl,12000,30,0,360,false,100};
    const auto begin=animationSample(crawl,0),middle=animationSample(crawl,180),finish=animationSample(crawl,360);
    if(!begin.absolutePose||begin.perspective<=0||!(begin.y<middle.y&&middle.y<finish.y)||!(begin.scale>middle.scale&&middle.scale>finish.scale))
        return fail("rising receding perspective crawl");
    AnimationSettings slide{MotionMode::SlideRight,1000,30,0,360,false,100};
    if(animationSample(slide,0).x>=0||animationSample(slide,30).x<=0||std::abs(animationSample(slide,15).x)>1e-6)
        return fail("slide endpoints");
    slide.easing=MotionEasing::EaseIn;if(animationSample(slide,15).x>=0)return fail("easing");
    slide.previewSpeed=200;if(animationExportFrames(slide)!=31)return fail("preview speed affected export");
    slide.strength=201;if(validAnimation(slide))return fail("invalid strength");
    AnimationSettings reveal;reveal.mode=MotionMode::Typewriter;reveal.scope=MotionScope::Character;reveal.loop=false;
    const int n=animationIntervals(reveal);
    for(int g=0;g<5;++g)if(groupAnimationSample(animationSample(reveal,0),g,5).opacity!=0||
        groupAnimationSample(animationSample(reveal,n),g,5).opacity!=1)return fail("reveal endpoints");
    auto mid=animationSample(reveal,n/2);
    if(groupAnimationSample(mid,0,5).opacity!=1||groupAnimationSample(mid,4,5).opacity!=0)return fail("typewriter separation");
    reveal.reverse=true;mid=animationSample(reveal,n/2);
    if(groupAnimationSample(mid,4,5).opacity!=1||groupAnimationSample(mid,0,5).opacity!=0)return fail("reverse reveal");
    AnimationSettings keys;keys.mode=MotionMode::CustomKeys;keys.keys={{0,0,0,100,0,0,0,0},{1000,100,-100,200,0,90,0,100}};
    auto key=animationSample(keys,animationIntervals(keys)/2);
    if(key.x!=.5f||key.y!=-.5f||key.scale!=1.5f||key.angles.y()!=45||key.opacity!=.5f)return fail("keyframe interpolation");
    keys.keys[1].time=0;if(validAnimation(keys))return fail("invalid keyframe order");
    qInfo()<<"Animation QA passed: deterministic rotation/swing, independent axes and offsets, elapsed clock, loop/end, playback rate and frame bounds.";
    return 0;
}
