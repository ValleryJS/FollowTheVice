#pragma once
#include "world.hpp"
#include <array>
namespace vice {
using Quad=std::array<Point,4>;
inline Point cross(Point a,Point b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Point unit(Point a){float n=std::sqrt(dot(a,a));return n>.0001f?a*(1.f/n):Point{};}
inline std::optional<Quad> plane(Point center,Point normal,Point ground_right){
 auto right=std::abs(normal.z)>.65f?unit(ground_right):unit(cross({0,0,1},normal));
 auto up=unit(cross(normal,right));
 if(dot(right,right)<.5f||dot(up,up)<.5f)return {};
 return Quad{center-right*.5f+up*.5f,center+right*.5f+up*.5f,center+right*.5f-up*.5f,center-right*.5f-up*.5f};
}
// Projective interpolation of a plane from four screen-space samples.
struct Warp {
 float a{},b{},c{},d{},e{},f{},g{},h{};
 static std::optional<Warp> make(const Quad& q){
  auto p=q[0],r=q[1],s=q[2],t=q[3];
  float dx=r.x-s.x,dy=r.y-s.y,ex=t.x-s.x,ey=t.y-s.y;
  float sx=p.x-r.x+s.x-t.x,sy=p.y-r.y+s.y-t.y;
  float det=dx*ey-ex*dy;if(std::abs(det)<1e-10f)return {};
  float g=(sx*ey-ex*sy)/det,h=(dx*sy-sx*dy)/det;
  return Warp{r.x-p.x+g*r.x,t.x-p.x+h*t.x,p.x,r.y-p.y+g*r.y,t.y-p.y+h*t.y,p.y,g,h};
 }
 std::optional<Point> at(float u,float v)const{
  float w=g*u+h*v+1;if(w<.15f||!std::isfinite(w))return {};
  Point p{(a*u+b*v+c)/w,(d*u+e*v+f)/w,0};
  if(!finite(p)||std::abs(p.x)>4||std::abs(p.y)>4)return {};return p;
 }
};
}
