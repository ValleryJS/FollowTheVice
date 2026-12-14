#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
namespace vice {
struct Point {float x{},y{},z{};};
inline bool finite(Point p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
inline Point operator+(Point a,Point b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Point operator-(Point a,Point b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Point operator*(Point a,float s){return {a.x*s,a.y*s,a.z*s};}
inline float dot(Point a,Point b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Point forward(Point r){return {-std::sin(r.z)*std::cos(r.x),std::cos(r.z)*std::cos(r.x),std::sin(r.x)};}
inline std::optional<float> visible_distance(Point a,Point c,Point f){
 auto d=a-c;float n=std::sqrt(dot(d,d));if(!finite(a)||!finite(c)||!finite(f)||!std::isfinite(n)||n<.7f||n>70.f||dot(d,f)<=.5f)return {};return n;
}
inline float scale_for(float d){return std::clamp(36.f/d,.7f,5.f);}
inline bool screen_visible(float x,float y){return std::isfinite(x)&&std::isfinite(y)&&x>.101f&&x<.899f&&y>.101f&&y<.899f;}
struct Smoother {
 std::optional<Point> value;
 void reset(){value.reset();}
 Point update(Point target,float dt){
  if(!value||!finite(*value)||!std::isfinite(dt)||dt>.25f){value=target;return target;}
  const float a=1.f-std::exp(-std::clamp(dt,0.f,.1f)*24.f);
  *value=*value+(target-*value)*a;return *value;
 }
};
}
