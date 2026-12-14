#include "world.hpp"
int main(){using namespace vice;Point c{},f=forward({}),a=c+f*14.f;if(std::abs(a.y-14.f)>.001f||!visible_distance(a,c,f))return 1;if(visible_distance(a,c,{0,-1,0})||visible_distance(a,{0,-100,0},f))return 2;if(!screen_visible(.5f,.5f)||screen_visible(.1f,.5f)||scale_for(8.f)<=scale_for(30.f))return 3;return 0;}
