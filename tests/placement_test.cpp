#include "surface.hpp"
int main(){using namespace vice;
 auto rays=building_rays({0,0,-1});if(rays[0].z<-.06f||rays[3].z<=rays[0].z)return 1;
 Smoother s;auto a=s.update({0,0,1},.016f);auto b=s.update({1,1,2},.016f);
 if(a.x!=0||b.x<=0||b.x>=1)return 2;
 s.reset();if(s.update({1,1,2},.016f).x!=1)return 3;
 SurfaceAnchor w{{0,10,2},{0,-1,0},Surface::wall},v{{4,10,2},{0,-1,0},Surface::wall};
 if(wall_score(w,{},w.position,.5f,.5f)>=wall_score(v,{},w.position,.6f,.5f))return 4;
 return 0;}
