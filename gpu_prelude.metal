#include <metal_stdlib>
#include <metal_raytracing>
#define sqrtf metal::sqrt
#define fabsf metal::abs
#define powf metal::pow
#define floorf metal::floor
#define roundf metal::round
#define cosf metal::cos
#define sinf metal::sin
#define atan2f metal::atan2
constant float storeyHeight=10;
inline float fminf(float a,float b) {return metal::min(a,b);}
inline float fmaxf(float a,float b) {return metal::max(a,b);}
