#pragma once
#include <algorithm>
#include <cmath>

namespace csce_presence {
struct Vec { float x,y,z; };
inline bool finite(Vec v) {return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline float height(unsigned motion) {return motion==4?1.15f:1.75f;}
inline Vec at(Vec a,Vec b,float t) {return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};}

// Intersection interval of a finite upright cylinder with a line segment
// expressed as origin + direction*t. The direction need not be normalized.
inline bool interval(Vec origin,Vec dir,Vec base,float radius,float bottom,float top,
                     float& enter,float& exit) {
    if(!finite(origin)||!finite(dir)||!finite(base)||radius<=0||bottom>=top)return false;
    const float x=origin.x-base.x,z=origin.z-base.z,y=origin.y-base.y;
    const float a=dir.x*dir.x+dir.z*dir.z,b=x*dir.x+z*dir.z,c=x*x+z*z-radius*radius;
    if(a<1e-10f) {if(c>0)return false;}
    else {
        const float disc=b*b-a*c;
        if(disc<0)return false;
        const float root=std::sqrt(disc);
        enter=std::max(enter,(-b-root)/a);exit=std::min(exit,(-b+root)/a);
    }
    if(std::abs(dir.y)<1e-7f) {if(y<bottom||y>top)return false;}
    else {
        const float t0=(bottom-y)/dir.y,t1=(top-y)/dir.y;
        enter=std::max(enter,std::min(t0,t1));exit=std::min(exit,std::max(t0,t1));
    }
    return enter<=exit;
}
inline bool aim(Vec eye,Vec direction,Vec peer,unsigned motion,float limit,float& distance) {
    float a=0,b=limit;
    if(limit<=0||!interval(eye,direction,peer,.34f,.04f,height(motion),a,b))return false;
    distance=a;return true;
}
// Swept horizontal body collision with vertical overlap. Local steps over
// 3m are discontinuities (teleport/load) and are intentionally not clamped.
// Existing spawn overlap can be escaped, without forcing a teleport.
inline bool clip(Vec from,Vec to,Vec peer,float self_height,unsigned peer_motion,float radius,float& fraction) {
    if(!finite(from)||!finite(to)||!finite(peer)||!std::isfinite(radius)||radius<.3f||radius>1.f)return false;
    Vec d{to.x-from.x,to.y-from.y,to.z-from.z};
    const float len2=d.x*d.x+d.y*d.y+d.z*d.z;
    if(len2>9.f||len2<1e-9f)return false;
    const float x=from.x-peer.x,z=from.z-peer.z,y=from.y-peer.y;
    const float bottom=-self_height+.12f,top=height(peer_motion)-.12f;
    if(x*x+z*z<radius*radius&&y>bottom&&y<top) {
        // Allow outward movement or vertical escape; never force a local
        // character deeper into an already overlapping remote body.
        if(x*d.x+z*d.z>=0 || to.y-peer.y<=bottom || to.y-peer.y>=top)return false;
        fraction=0;return true;
    }
    float a=0,b=1;
    if(!interval(from,d,peer,radius,bottom,top,a,b)||b<=1e-5f||a>=1.f)return false;
    // At a touching surface, don't block travel away or along it.
    if(a<=1e-5f&&x*d.x+z*d.z>=0&&std::abs(d.y)<.001f)return false;
    fraction=std::max(0.f,a-.006f/std::sqrt(len2));return true;
}
}
