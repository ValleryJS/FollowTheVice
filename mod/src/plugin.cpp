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
auto last=std::chrono::steady_clock::time_point{},last_state=last;
struct Frame {std::optional<vice::Feed> lyrics;bool visible=false;float x=.5f,y=.72f,scale=6.0f;unsigned generation=0;std::optional<vice::Quad> plane;};
Frame frame;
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
 std::ofstream f(root/"state.txt",std::ios::trunc);f<<"version=0.7.0\nrenderer="<<renderer<<"\nstatus="<<status<<"\nworld_supported="<<(supported?1:0)<<"\n";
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
 if(now-last>=std::chrono::milliseconds(25)){last=now;control();feed=enabled?vice::read_feed(root/"live.txt"):std::nullopt;}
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
     if(dist){
      if(surfaces&&occlusion&&now-last_occlusion>=std::chrono::milliseconds(100)){
       last_occlusion=now;
       blocked=false;
       std::array<vice::Point,5> samples{*anchor,*anchor,*anchor,*anchor,*anchor};
       if(kind==vice::Surface::wall){
        auto right=vice::unit(vice::cross({0,0,1},normal));
        auto up=vice::unit(vice::cross(normal,right));
        samples[1]=*anchor+right*2.f; samples[2]=*anchor-right*2.f;
        samples[3]=*anchor+up*.8f; samples[4]=*anchor-up*.8f;
       }
       for(auto target:samples){
        auto sight=scene.raycast(vec(camera),vec(target),-1,ped.handle(),0);
        if(!sight||(sight->hit&&vice::distance(point(sight->coords),camera)+.25f<vice::distance(target,camera))){blocked=true;break;}
        if(kind!=vice::Surface::wall)break;
       }
      }
      if(!surfaces||!occlusion)blocked=false;
      auto pos=vise::game::Hud(inv).screen_position_from_world({anchor->x,anchor->y,anchor->z});
      if(!blocked&&pos&&pos->status==0&&vice::screen_visible(pos->x,pos->y)){next.x=pos->x;next.y=pos->y;next.scale=vice::scale_for(*dist)*2.5f;next.visible=true;}
     }
     if(next.visible&&surfaces&&kind!=vice::Surface::air){
      // A fixed tangent frame, never a camera-facing billboard.
      if(vice::dot(camera-*anchor,normal)<=.05f)next.visible=false;
      else if(auto corners=vice::plane(*anchor,normal,ground_right)){
       vice::Quad projected{};bool valid=true;
       for(size_t i=0;i<4;++i){
        auto pos=vise::game::Hud(inv).screen_position_from_world(vec((*corners)[i]));
        if(!pos||pos->status!=0||!vice::screen_visible(pos->x,pos->y)){valid=false;break;}
        projected[i]={pos->x,pos->y,0};
       }
       if(valid&&vice::Warp::make(projected))next.plane=projected;
       else next.visible=false;
      }else next.visible=false;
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
 static vice::Ink ink;
 static unsigned generation=0;
 static auto last_draw=std::chrono::steady_clock::now();
 auto now=std::chrono::steady_clock::now();
 float dt=std::chrono::duration<float>(now-last_draw).count();last_draw=now;
 if(!f.visible||!f.lyrics){smooth.reset();for(auto& x:plane_smooth)x.reset();return;}
 if(generation!=f.generation){smooth.reset();for(auto& x:plane_smooth)x.reset();generation=f.generation;}
 auto v=smooth.update({f.x,f.y,f.scale},dt);
 auto c=vice::rgb(f.lyrics->color);float x=d->viewport_width*v.x,y=d->viewport_height*v.y;
 float scale=v.z;
 if(f.plane&&d->draw_line){
  vice::Quad q=*f.plane;for(size_t i=0;i<4;++i)q[i]=plane_smooth[i].update(q[i],dt);
  auto warp=vice::Warp::make(q);
  ink.update(f.lyrics->text);
  const float reveal=ink.reveal_width(f.lyrics->sung);
  if(!warp||ink.runs.empty()||ink.height<=0||ink.width<=0)return;
  // Metres on the surface, not HUD font scale. Expand to large sign lettering.
  float height=std::min(3.2f,24.f*float(ink.height)/float(ink.width));
  float width=height*float(ink.width)/float(ink.height);
  auto project=[&](float x,float y){return warp->at(.5f+(x/ink.width-.5f)*width,.5f+(y/ink.height-.5f)*height);};
  for(auto run:ink.runs){
   if(run.x0>=reveal)continue;
   run.x1=std::min(run.x1,reveal);
   auto a=project(float(run.x0),run.y+.5f),b=project(float(run.x1),run.y+.5f),n=project(float(run.x0),run.y+1.5f);
   if(!a||!b||!n)continue;
   float dx=(n->x-a->x)*d->viewport_width,dy=(n->y-a->y)*d->viewport_height;
   float thickness=std::clamp(std::sqrt(dx*dx+dy*dy)*1.12f,.65f,32.f);
   d->draw_line(d->ctx,a->x*d->viewport_width,a->y*d->viewport_height,b->x*d->viewport_width,b->y*d->viewport_height,c[0],c[1],c[2],1,thickness);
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
 info->size=sizeof(*info);info->abi_major=1;info->abi_minor=4;info->name=view("FollowTheVice");info->version=view("0.7.0");info->author=view("Catalyst");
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
