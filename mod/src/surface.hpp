#pragma once
#include "world.hpp"
#include <array>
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
inline std::array<Point,7> building_rays(Point forward_dir){
 float yaw=std::atan2(-forward_dir.x,forward_dir.y);
 float pitch=std::clamp(std::asin(std::clamp(forward_dir.z,-1.f,1.f)),-.05f,.25f);
 return {forward({pitch,0,yaw}),forward({pitch,0,yaw-.24f}),forward({pitch,0,yaw+.24f}),
 forward({pitch+.13f,0,yaw}),forward({pitch+.13f,0,yaw-.43f}),forward({pitch+.13f,0,yaw+.43f}),forward_dir};
}
inline float wall_score(SurfaceAnchor c,Point camera,const std::optional<Point>& previous,float x,float y){
 float score= -distance(c.position,camera)*.35f-std::abs(x-.5f)*14.f-std::abs(y-.45f)*10.f;
 if(previous){float d=distance(c.position,*previous);score+=std::min(d,12.f)*1.5f;if(d<2.f)score-=35.f;}
 return score;
}
}
