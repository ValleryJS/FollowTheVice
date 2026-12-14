#pragma once
#include "world.hpp"
namespace vice {
enum class Surface {air,wall,ground};
inline const char* surface_name(Surface s){switch(s){case Surface::wall:return "wall";case Surface::ground:return "ground";default:return "air";}}
inline float distance(Point a,Point b){auto d=a-b;return std::sqrt(dot(d,d));}
struct SurfaceAnchor {Point position,normal;Surface kind;};
inline std::optional<SurfaceAnchor> surface_anchor(Point hit,Point normal,Point camera){
 if(!finite(hit)||!finite(normal)||!finite(camera))return {};
 const float n=std::sqrt(dot(normal,normal));if(n<.5f||n>1.5f)return {};
 normal=normal*(1.f/n);
 const float d=distance(hit,camera);if(d<2.f||d>45.f)return {};
 Surface kind;
 if(normal.z>.65f)kind=Surface::ground;
 else if(std::abs(normal.z)<.35f&&dot(camera-hit,normal)>0.f)kind=Surface::wall;
 else return {};
 return SurfaceAnchor{hit+normal*.12f,normal,kind};
}
}
