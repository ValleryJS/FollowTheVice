#include <vise_game.hpp>
#include "feed.hpp"
#include "world.hpp"
#include "surface.hpp"
#include "plane.hpp"
#include "ink.hpp"
#include <atomic>
#include <mutex>
#include <cstdlib>
#include <cstddef>
#include <string_view>
namespace {
const vise_host_api_v1* host=nullptr;
vise_handle_t tick{},hud{},key{};
std::mutex mutex;
std::filesystem::path root;
std::atomic<bool> reanchor{false};
bool supported=false,world=false,enabled=true,surfaces=false,occlusion=true;
vice::Surface kind=vice::Surface::air;
vice::Point normal{}, ground_right{};
bool blocked=false;
auto last_probe=std::chrono::steady_clock::time_point{},last_occlusion=last_probe;
std::string active_id, reserved_id;
std::optional<vice::SurfaceAnchor> reserved;
unsigned placement_generation=0;

std::optional<vice::Feed> feed;
std::optional<vice::Point> anchor;
auto last=std::chrono::steady_clock::time_point{},last_state=last,last_good_feed=last;
struct Frame {std::optional<vice::Feed> lyrics;bool visible=false;float x=.5f,y=.72f,scale=6.0f;unsigned generation=0;std::optional<vice::Quad> plane;std::array<std::optional<vice::Quad>,8> strips{};bool curved=false;};
Frame frame;
std::array<std::optional<vice::Quad>,8> mesh{};
std::array<bool,8> strip_blocked{};
unsigned mesh_generation=~0u;
unsigned occlusion_cursor=0;
float mesh_width=0,mesh_height=0;
vice::Ink layout_ink;
auto published=last;
vise_str_view_t view(std::string_view s){return {s.data(),s.size()};}
vice::Point point(vise::Vec3 p){return {p.x,p.y,p.z};}
void reset_placement(){
 anchor.reset();reserved.reset();active_id.clear();reserved_id.clear();blocked=false;
 last_probe={};last_occlusion={};++placement_generation;
}
void control(){
 bool e=true,w=false,s=false,o=true;std::ifstream in(root/"control.txt");std::string line;
 while(std::getline(in,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line=="enabled=0")e=false;if(line=="world=1")w=true;if(line=="surfaces=1")s=true;if(line=="occlusion=0")o=false;}
 if(w!=world||e!=enabled||s!=surfaces)reset_placement();world=w;enabled=e;surfaces=s;occlusion=o;
}
void state(const char* status,const char* renderer){
 std::ofstream f(root/"state.txt",std::ios::trunc);f<<"version=0.8.0\nrenderer="<<renderer<<"\nstatus="<<status<<"\nworld_supported="<<(supported?1:0)<<"\n";
 f<<"surface="<<vice::surface_name(kind)<<"\nblocked="<<(blocked?1:0)<<"\nnormal="<<normal.x<<","<<normal.y<<","<<normal.z<<"\n";
 f<<"active_id="<<active_id<<"\n";
 if(feed)f<<"sung="<<feed->sung<<"\ntiming_source="<<feed->timing_source<<"\n";
 f<<"next_reserved="<<(reserved?1:0)<<"\n";
 if(anchor)f<<"anchor="<<anchor->x<<","<<anchor->y<<","<<anchor->z<<"\n";f<<"end\n";
}
void VISE_CALL on_key(void*,uint32_t vk,int32_t down,uint32_t mods){if(vk==0x77&&down&&(mods&VISE_KEY_MOD_CTRL)&&!(mods&VISE_KEY_MOD_REPEAT))reanchor.store(true);}
vice::SurfaceAnchor choose_surface(const vise::game::NativeInvoker& inv,vise::NativeHandle ignore,
 vice::Point camera,vice::Point direction,const std::optional<vice::Point>& previous){
 const vise::game::World scene(inv);
 auto vec=[](vice::Point p){return vise::Vec3{p.x,p.y,p.z};};
 const auto rays=vice::building_rays(direction);
 std::optional<vice::SurfaceAnchor> wall;
 float best=-1e9f;
 for(auto ray:rays){
  auto hit=scene.raycast(vec(camera),vec(camera+ray*48.f),17,ignore,4);
  if(!hit||!hit->hit)continue;
  auto c=vice::surface_anchor(point(hit->coords),point(hit->normal),camera);
  if(!c)continue;
  auto pos=vise::game::Hud(inv).screen_position_from_world(vec(c->position));
  if(!pos||pos->status!=0||!vice::screen_visible(pos->x,pos->y))continue;
  if(c->kind==vice::Surface::wall){
   float score=vice::wall_score(*c,camera,previous,pos->x,pos->y);
   if(score>best){best=score;wall=c;}
  }
 }
 if(wall)return *wall;
 // No ground anchors: use a fixed, elevated sky position.
 auto sky=vice::unit(vice::Point{direction.x,direction.y,std::max(.12f,direction.z+.22f)});
 return {camera+sky*24.f,{},vice::Surface::air};
}
void VISE_CALL on_tick(void*,double){try{
 auto now=std::chrono::steady_clock::now();
 if(now-last>=std::chrono::milliseconds(25)){last=now;control();bool off=false;auto fresh=enabled?vice::read_feed(root/"live.txt",&off):std::nullopt;if(fresh){feed=std::move(fresh);last_good_feed=now;}else if(off||!enabled||now-last_good_feed>std::chrono::milliseconds(120))feed.reset();}
 if(reanchor.exchange(false))reset_placement();
 if(!feed)blocked=false;
 Frame next;next.lyrics=feed;const char* status=feed?"receiving":"waiting";const char* renderer="hud";
 if(feed){
  if((!world&&!surfaces)||!supported){next.visible=true;if(world||surfaces)status="world_unavailable";}
  else{
   renderer="world_anchor";vise::game::NativeInvoker inv(host);
   if(!inv.ready()){renderer="hud";status="natives_unavailable";next.visible=true;}
   else{
    auto ped=vise::game::Player::local(inv).ped();
    auto cam=inv.try_call<vise::Vec3>(vise::natives::CAMERA::GET_FINAL_RENDERED_CAM_COORD);
    auto rot=inv.try_call<vise::Vec3>(vise::natives::CAMERA::GET_FINAL_RENDERED_CAM_ROT,int32_t{2});
    if(ped.valid()&&ped.exists()&&cam&&rot&&vice::finite(point(*cam))&&vice::finite(point(*rot))){
     auto camera=point(*cam),direction=vice::forward(point(*rot));
     const vise::game::World scene(inv);
     auto vec=[](vice::Point p){return vise::Vec3{p.x,p.y,p.z};};
     if((surfaces||world)&&active_id!=feed->id){
      auto previous=anchor;
      ground_right=vice::unit(vice::cross(direction,{0,0,1}));
      if(reserved&&reserved_id==feed->id){
       anchor=reserved->position;kind=reserved->kind;normal=reserved->normal;
      }else{
       auto c=surfaces?choose_surface(inv,ped.handle(),camera,direction,previous):vice::SurfaceAnchor{camera+direction*14.f,{},vice::Surface::air};
       anchor=c.position;kind=c.kind;normal=c.normal;
      }
      active_id=feed->id;reserved.reset();reserved_id.clear();blocked=false;last_occlusion={};
      last_probe=now;++placement_generation;
     }
     if(!anchor){
      ground_right=vice::unit(vice::cross(direction,{0,0,1}));
      auto c=surfaces?choose_surface(inv,ped.handle(),camera,direction,{}):vice::SurfaceAnchor{camera+direction*14.f,{},vice::Surface::air};
      anchor=c.position;kind=c.kind;normal=c.normal;last_probe=now;last_occlusion={};blocked=false;++placement_generation;
     }
     if(surfaces&&!feed->next.empty()&&!feed->next_id.empty()&&now-last_probe>=std::chrono::milliseconds(250)){
      bool refresh=!reserved||reserved_id!=feed->next_id;
      if(refresh){reserved=choose_surface(inv,ped.handle(),camera,direction,anchor);reserved_id=feed->next_id;last_probe=now;}
     }
     if(surfaces)renderer="surface_anchor";
     if(!anchor){status="searching_surface";}
     else {
     auto dist=vice::visible_distance(*anchor,camera,direction);
     if(surfaces&&kind==vice::Surface::wall){
      // Build a fixed collision-conforming mesh once for this lyric.
      if(mesh_generation!=placement_generation){
       mesh_generation=placement_generation;mesh={};strip_blocked.fill(false);occlusion_cursor=0;
       layout_ink.update(feed->text);
       auto right=vice::unit(vice::cross({0,0,1},normal));
       auto up=vice::unit(vice::cross(normal,right));
       mesh_height=layout_ink.width>0?std::min(3.2f,24.f*float(layout_ink.height)/float(layout_ink.width)):0.f;
       mesh_width=layout_ink.height>0?mesh_height*float(layout_ink.width)/float(layout_ink.height):0.f;
       std::array<std::optional<vice::Point>,9> top{},bottom{};
       if(mesh_width>0&&mesh_height>0){
        for(size_t i=0;i<9;++i){
         auto center=*anchor+right*((float(i)/8.f-.5f)*mesh_width);
         for(int row=0;row<2;++row){
          auto target=center+up*((row==0?.5f:-.5f)*mesh_height);
          auto hit=scene.raycast(vec(target+normal*3.f),vec(target-normal*6.f),17,ped.handle(),4);
          if(hit&&hit->hit){
           auto n=vice::unit(point(hit->normal));auto hp=point(hit->coords);
           if(vice::finite(hp)&&vice::dot(n,normal)>.12f&&vice::distance(hp,target)<6.f){
            (row==0?top[i]:bottom[i])=hp+n*.10f;
           }
          }
         }
        }
        for(size_t i=0;i<8;++i)if(top[i]&&top[i+1]&&bottom[i]&&bottom[i+1])
         mesh[i]=vice::Quad{*top[i],*top[i+1],*bottom[i+1],*bottom[i]};
       }
       if(std::none_of(mesh.begin(),mesh.end(),[](const auto& patch){return patch.has_value();})){
        auto sky=vice::unit(vice::Point{direction.x,direction.y,std::max(.12f,direction.z+.22f)});
        anchor=camera+sky*24.f;kind=vice::Surface::air;normal={};blocked=false;++placement_generation;
       }
      }
      next.curved=true;
      if(occlusion&&now-last_occlusion>=std::chrono::milliseconds(30)){
       last_occlusion=now;
       for(unsigned k=0;k<2;++k){
        size_t i=occlusion_cursor++%8;if(!mesh[i])continue;
        auto& q=*mesh[i];auto center=(q[0]+q[1]+q[2]+q[3])*.25f;
        bool hit_block=false,known=false;
        for(auto target:{center,(q[0]+q[1])*.5f,(q[2]+q[3])*.5f}){
         auto sight=scene.raycast(vec(camera),vec(target),-1,ped.handle(),0);
         if(!sight)continue;
         known=true;
         if(sight->hit&&vice::distance(point(sight->coords),camera)+.20f<vice::distance(target,camera)){hit_block=true;break;}
        }
        if(known)strip_blocked[i]=hit_block;
       }
      }
      // Project each patch independently; a hidden edge must not hide the whole line.
      for(size_t i=0;i<8;++i){
       if(!mesh[i]||(occlusion&&strip_blocked[i]))continue;
       auto& q=*mesh[i];
       auto n=vice::unit(vice::cross(q[1]-q[0],q[0]-q[3]));
       auto center=(q[0]+q[1]+q[2]+q[3])*.25f;
       if(vice::dot(camera-center,n)<=0.f)continue;
       vice::Quad projected{};bool valid=true;
       for(size_t j=0;j<4;++j){
        if(vice::dot(q[j]-camera,direction)<=.1f){valid=false;break;}
        auto pos=vise::game::Hud(inv).screen_position_from_world(vec(q[j]));
        if(!pos||pos->status!=0||!std::isfinite(pos->x)||!std::isfinite(pos->y)){valid=false;break;}
        projected[j]={pos->x,pos->y,0};
       }
       if(valid&&vice::Warp::make(projected)){next.strips[i]=projected;next.visible=true;}
      }
      blocked=!next.visible;
     }else if(dist){
      if(surfaces&&occlusion&&now-last_occlusion>=std::chrono::milliseconds(100)){
       last_occlusion=now;
       auto sight=scene.raycast(vec(camera),vec(*anchor),-1,ped.handle(),0);
       if(sight)blocked=sight->hit&&vice::distance(point(sight->coords),camera)+.25f<*dist;
      }
      if(!surfaces||!occlusion)blocked=false;
      auto pos=vise::game::Hud(inv).screen_position_from_world(vec(*anchor));
      if(!blocked&&pos&&pos->status==0&&vice::screen_visible(pos->x,pos->y)){next.x=pos->x;next.y=pos->y;next.scale=vice::scale_for(*dist)*2.5f;next.visible=true;}
     }
     status=next.visible?"anchor_visible":(blocked?"occluded":"anchor_out_of_view");
     }
    }else{status="waiting_for_camera";}
   }
  }
 }
 if(now-last_state>=std::chrono::milliseconds(250)){last_state=now;state(status,renderer);}
 {std::lock_guard lock(mutex);next.generation=placement_generation;frame=std::move(next);published=now;}
}catch(...){std::lock_guard lock(mutex);frame={};}}
void VISE_CALL on_hud(void*,const vise_draw_api_v1* d){try{
 if(!d||d->size<offsetof(vise_draw_api_v1,measure_text)||!d->draw_text)return;
 Frame f;{std::lock_guard lock(mutex);if(std::chrono::steady_clock::now()-published>std::chrono::seconds(3))return;f=frame;}
 static vice::Smoother smooth;
 static std::array<vice::Smoother,4> plane_smooth;
 static std::array<std::array<vice::Smoother,4>,8> strip_smooth;
 static vice::Ink ink;
 static unsigned generation=0;
 static auto last_draw=std::chrono::steady_clock::now();
 auto now=std::chrono::steady_clock::now();
 float dt=std::chrono::duration<float>(now-last_draw).count();last_draw=now;
 if(!f.visible||!f.lyrics){smooth.reset();for(auto& x:plane_smooth)x.reset();for(auto& strip:strip_smooth)for(auto& x:strip)x.reset();return;}
 if(generation!=f.generation){smooth.reset();for(auto& x:plane_smooth)x.reset();for(auto& strip:strip_smooth)for(auto& x:strip)x.reset();generation=f.generation;}
 auto v=smooth.update({f.x,f.y,f.scale},dt);
 auto c=vice::rgb(f.lyrics->color);float x=d->viewport_width*v.x,y=d->viewport_height*v.y;
 float scale=v.z;
 if(f.curved&&d->draw_line){
  ink.update(f.lyrics->text);
  if(ink.width<=0||ink.height<=0)return;
  int reveal=ink.reveal_width(f.lyrics->sung);
  for(size_t i=0;i<8;++i){
   if(!f.strips[i]){for(auto& sm:strip_smooth[i])sm.reset();continue;}
   auto q=*f.strips[i];for(size_t j=0;j<4;++j)q[j]=strip_smooth[i][j].update(q[j],dt);
   auto warp=vice::Warp::make(q);if(!warp)continue;
   float left=ink.width*float(i)/8.f,right=ink.width*float(i+1)/8.f;
   auto project=[&](float x,float y){return warp->at((x-left)/(right-left),y/ink.height);};
   for(const auto& run:ink.runs){
    float x0=std::max(float(run.x0),left),x1=std::min({float(run.x1),right,float(reveal)});
    if(x1<=x0)continue;
    auto a=project(x0,run.y+.5f),b=project(x1,run.y+.5f),n=project(x0,run.y+1.5f);
    if(!a||!b||!n)continue;
    float lx=(b->x-a->x)*d->viewport_width,ly=(b->y-a->y)*d->viewport_height;
    float dx=(n->x-a->x)*d->viewport_width,dy=(n->y-a->y)*d->viewport_height;
    float len=std::sqrt(lx*lx+ly*ly);if(len<.01f)continue;
    float thickness=std::abs(lx*dy-ly*dx)/len;
    if(thickness<.01f)continue;
    float alpha=run.alpha*std::min(1.f,thickness);
    d->draw_line(d->ctx,a->x*d->viewport_width,a->y*d->viewport_height,b->x*d->viewport_width,b->y*d->viewport_height,c[0],c[1],c[2],alpha,std::clamp(thickness,1.f,32.f));
   }
  }
  return;
 }
 const auto shown=vice::revealed_text(f.lyrics->text,f.lyrics->sung);
 if(shown.empty())return;
 if(d->size>=sizeof(vise_draw_api_v1)&&d->measure_text){
  float w=0,h=0;d->measure_text(d->ctx,view(f.lyrics->text),scale,&w,&h);
  if(w>d->viewport_width*.85f)scale*=d->viewport_width*.85f/w;
 }
 d->draw_text(d->ctx,x+2,y+2,view(shown),scale,0,0,0,.8f,VISE_TEXT_ALIGN_CENTER);
 d->draw_text(d->ctx,x,y,view(shown),scale,c[0],c[1],c[2],1,VISE_TEXT_ALIGN_CENTER);
}catch(...){}}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* api,vise_plugin_info_v1* info){try{
 if(!api||!info||api->abi_major!=1||api->abi_minor<4||api->size<offsetof(vise_host_api_v1,unregister_hud)+sizeof(api->unregister_hud))return VISE_ERR_ABI_MISMATCH;
 if(!api->register_tick||!api->unregister_tick||!api->register_hud||!api->unregister_hud)return VISE_ERR_NOT_SUPPORTED;
 if(host)return VISE_ERR_ALREADY_REGISTERED;
 const wchar_t* local=_wgetenv(L"LOCALAPPDATA");if(!local)return VISE_ERR_UNAVAILABLE;
 root=std::filesystem::path(local)/"FollowTheVice";std::filesystem::create_directories(root);
 info->size=sizeof(*info);info->abi_major=1;info->abi_minor=4;info->name=view("FollowTheVice");info->version=view("0.8.0");info->author=view("Catalyst");
 vise::Host sdk(api);vise_target_image_info_v1 image{};
 supported=sdk.target_image(&image)==VISE_OK&&image.build.data&&std::string_view(image.build.data,image.build.len)=="1.0.2.1";
 host=api;auto result=api->register_tick(api->ctx,on_tick,nullptr,&tick);if(result!=VISE_OK){host=nullptr;return result;}
 result=api->register_hud(api->ctx,on_hud,nullptr,&hud);if(result!=VISE_OK){api->unregister_tick(api->ctx,tick);host=nullptr;return result;}
 if(sdk.has_capability("keyboard"))(void)sdk.register_key(on_key,nullptr,&key);
 sdk.log(VISE_LOG_INFO,supported?"FollowTheVice: world anchor supported":"FollowTheVice: HUD only (unknown build)");return VISE_OK;
}catch(...){return VISE_ERR_INTERNAL;}}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* api){try{
 if(host!=api)return;if(vise_handle_valid(key))(void)vise::Host(api).unregister_key(key);
 api->unregister_hud(api->ctx,hud);api->unregister_tick(api->ctx,tick);
 {std::lock_guard lock(mutex);frame={};}feed.reset();reset_placement();state("offline","hud");host=nullptr;
}catch(...){}}
