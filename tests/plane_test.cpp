#include "plane.hpp"
int main(){using namespace vice;auto q=plane({0,0,0},{0,-1,0},{});if(!q||(*q)[0].y!=0||(*q)[1].x<=(*q)[0].x)return 1;Quad s{{{.2f,.2f,0},{.8f,.3f,0},{.7f,.8f,0},{.3f,.7f,0}}};auto w=Warp::make(s);if(!w)return 2;for(int i=0;i<4;++i){auto p=w->at(i==1||i==2?1.f:0.f,i>=2?1.f:0.f);if(!p||std::abs(p->x-s[i].x)>.001f||std::abs(p->y-s[i].y)>.001f)return 3;}return 0;}
