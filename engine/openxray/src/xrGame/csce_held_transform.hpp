#pragma once
#include <cmath>

namespace csce_equipment {
template<class Vector>
bool finite_vector(const Vector& value){
    return std::isfinite(value.x)&&std::isfinite(value.y)&&std::isfinite(value.z);
}

// CWeapon builds a frame at the right hand, looking towards the supporting
// finger. An incomplete skeleton keeps the right-hand frame for this sample.
template<class Matrix>
void held_transform(Matrix& out,const Matrix& hand,const Matrix* guide,
                    const Matrix& actor,const Matrix& offset){
    out.set(hand);
    if(guide){
        auto forward=guide->c;
        forward.sub(hand.c);
        const auto length=forward.square_magnitude();
        if(std::isfinite(length)&&length>1e-10f){
            forward.normalize();
            auto right=hand.i;
            right.crossproduct(hand.j,forward);
            const auto width=right.square_magnitude();
            if(std::isfinite(width)&&width>1e-10f){
                auto up=hand.j;
                up.crossproduct(forward,right);
                up.normalize();
                out.set(right,up,forward,hand.c);
            }
        }
    }
    out.mulA_43(actor);
    out.mulB_43(offset);
}
}
