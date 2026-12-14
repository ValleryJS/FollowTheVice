#include <vise_game.hpp>
#include "feed.hpp"
#include "world.hpp"
#include "surface.hpp"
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
vice::Point normal{};
bool blocked=false;
auto last_probe=std::chrono::steady_clock::time_point{},last_occlusion=last_probe;
int invisible_ticks=0;
std::optional<vice::Feed> feed;
std::optional<vice::Point> anchor;
auto last=std::chrono::steady_clock::time_point{},last_state=last;
struct Frame {std::optional<vice::Feed> lyrics;bool visible=false;float x=.5f,y=.72f,scale=1.6f;};
Frame frame;
auto published=last;
vise_str_view_t view(std::string_view s){return {s.data(),s.size()};}
vice::Point point(vise::Vec3 p){return {p.x,p.y,p.z};}
void control(){
 bool e=true,w=false,s=false,o=true;std::ifstream in(root/"control.txt");std::string line;
 while(std::getline(in,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line=="enabled=0")e=false;if(line=="world=1")w=true;if(line=="surfaces=1")s=true;if(line=="occlusion=0")o=false;}
 if(w!=world||e!=enabled||s!=surfaces){anchor.reset();blocked=false;}world=w;enabled=e;surfaces=s;occlusion=o;
}
void state(const char* status,const char* renderer){
 std::ofstream f(root/"state.txt",std::ios::trunc);f<<"version=0.3.0\nrenderer="<<renderer<<"\nstatus="<<status<<"\nworld_supported="<<(supported?1:0)<<"\n";
 f<<"surface="<<vice::surface_name(kind)<<"\nblocked="<<(blocked?1:0)<<"\nnormal="<<normal.x<<","<<normal.y<<","<<normal.z<<"\n";
 if(anchor)f<<"anchor="<<anchor->x<<","<<anchor->y<<","<<anchor->z<<"\n";f<<"end\n";
}
void VISE_CALL on_key(void*,uint32_t vk,int32_t down,uint32_t mods){if(vk==0x77&&down&&(mods&VISE_KEY_MOD_CTRL)&&!(mods&VISE_KEY_MOD_REPEAT))reanchor.store(true);}
void VISE_CALL on_tick(void*,double){try{
 auto now=std::chrono::steady_clock::now();
 if(now-last>=std::chrono::milliseconds(100)){last=now;control();feed=enabled?vice::read_feed(root/"live.txt"):std::nullopt;}
 if(reanchor.exchange(false)){anchor.reset();last_probe={};blocked=false;}
 if(!feed){invisible_ticks=0;blocked=false;}
 Frame next;next.lyrics=feed;const char* status=feed?"receiving":"waiting";const char* renderer="hud";
 if(feed){
  if((!world&&!surfaces)||!supported){next.visible=true;if(world||surfaces)status="world_unavailable";}
  else{
   renderer="world_anchor";vise::game::NativeInvoker inv(host);
   if(!inv.ready()){renderer="hud";status="natives_unavailable";next.visible=true;}
   else{
    auto ped=vise::game::Player::local(inv).ped();
    auto cam=inv.try_call<vise::Vec3>(vise::natives::CAMERA::GET_GAMEPLAY_CAM_COORD);
    auto rot=inv.try_call<vise::Vec3>(vise::natives::CAMERA::GET_GAMEPLAY_CAM_ROT,int32_t{2});
    if(ped.valid()&&ped.exists()&&cam&&rot&&vice::finite(point(*cam))&&vice::finite(point(*rot))){
     auto camera=point(*cam),direction=vice::forward(point(*rot));
     const vise::game::World scene(inv);
     auto vec=[](vice::Point p){return vise::Vec3{p.x,p.y,p.z};};
     if(!anchor && (!surfaces||now-last_probe>=std::chrono::milliseconds(750))){
      last_probe=now;last_occlusion={};blocked=false;kind=vice::Surface::air;normal={};
      if(surfaces){
       // Static world geometry only; never anchor to moving cars or pedestrians.
       const auto hit=scene.raycast(vec(camera),vec(camera+direction*35.f),1,ped.handle(),4);
       if(hit&&hit->hit){
        auto candidate=vice::surface_anchor(point(hit->coords),point(hit->normal),camera);
        if(candidate){anchor=candidate->position;normal=candidate->normal;kind=candidate->kind;}
       }
       if(!anchor){
        auto ahead=camera+direction*14.f;
        const auto ground=scene.raycast(vec(ahead+vice::Point{0,0,3}),vec(ahead-vice::Point{0,0,18}),1,ped.handle(),4);
        if(ground&&ground->hit){
         auto candidate=vice::surface_anchor(point(ground->coords),point(ground->normal),camera);
         if(candidate&&candidate->kind==vice::Surface::ground){anchor=candidate->position;normal=candidate->normal;kind=candidate->kind;}
        }
       }
      }
      if(!anchor)anchor=camera+direction*14.f;
     }
     if(surfaces)renderer="surface_anchor";
     if(!anchor){status="searching_surface";}
     else {
     auto dist=vice::visible_distance(*anchor,camera,direction);
     if(dist){
      if(surfaces&&occlusion&&now-last_occlusion>=std::chrono::milliseconds(400)){
       last_occlusion=now;
       const auto sight=scene.raycast(vec(camera),vec(*anchor),1,ped.handle(),4);
       // Fail closed on an unavailable collision query.
       blocked=!sight||(sight->hit&&vice::distance(point(sight->coords),camera)+.20f<*dist);
      }
      if(!surfaces||!occlusion)blocked=false;
      auto pos=vise::game::Hud(inv).screen_position_from_world({anchor->x,anchor->y,anchor->z});
      if(!blocked&&pos&&pos->status==0&&vice::screen_visible(pos->x,pos->y)){next.x=pos->x;next.y=pos->y;next.scale=vice::scale_for(*dist);next.visible=true;}
     }
     status=next.visible?"anchor_visible":(blocked?"occluded":"anchor_out_of_view");
     if(next.visible)invisible_ticks=0;
     else if(surfaces&&++invisible_ticks>=30&&now-last_probe>=std::chrono::seconds(2)){anchor.reset();invisible_ticks=0;}
     }
    }else{status="waiting_for_camera";anchor.reset();}
   }
  }
 }
 if(now-last_state>=std::chrono::milliseconds(250)){last_state=now;state(status,renderer);}
 {std::lock_guard lock(mutex);frame=std::move(next);published=now;}
}catch(...){std::lock_guard lock(mutex);frame={};}}
void VISE_CALL on_hud(void*,const vise_draw_api_v1* d){try{
 if(!d||d->size<offsetof(vise_draw_api_v1,measure_text)||!d->draw_text)return;
 Frame f;{std::lock_guard lock(mutex);if(std::chrono::steady_clock::now()-published>std::chrono::seconds(3))return;f=frame;}
 if(!f.visible||!f.lyrics)return;
 auto c=vice::rgb(f.lyrics->color);float x=d->viewport_width*f.x,y=d->viewport_height*f.y;
 d->draw_text(d->ctx,x+2,y+2,view(f.lyrics->text),f.scale,0,0,0,.8f,VISE_TEXT_ALIGN_CENTER);
 d->draw_text(d->ctx,x,y,view(f.lyrics->text),f.scale,c[0],c[1],c[2],1,VISE_TEXT_ALIGN_CENTER);
 if(!f.lyrics->next.empty())d->draw_text(d->ctx,x,y+27.5f*f.scale,view(f.lyrics->next),f.scale*.625f,1,1,1,.65f,VISE_TEXT_ALIGN_CENTER);
}catch(...){}}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* api,vise_plugin_info_v1* info){try{
 if(!api||!info||api->abi_major!=1||api->abi_minor<4||api->size<offsetof(vise_host_api_v1,unregister_hud)+sizeof(api->unregister_hud))return VISE_ERR_ABI_MISMATCH;
 if(!api->register_tick||!api->unregister_tick||!api->register_hud||!api->unregister_hud)return VISE_ERR_NOT_SUPPORTED;
 if(host)return VISE_ERR_ALREADY_REGISTERED;
 const wchar_t* local=_wgetenv(L"LOCALAPPDATA");if(!local)return VISE_ERR_UNAVAILABLE;
 root=std::filesystem::path(local)/"FollowTheVice";std::filesystem::create_directories(root);
 info->size=sizeof(*info);info->abi_major=1;info->abi_minor=4;info->name=view("FollowTheVice");info->version=view("0.3.0");info->author=view("Catalyst");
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
 {std::lock_guard lock(mutex);frame={};}feed.reset();anchor.reset();state("offline","hud");host=nullptr;
}catch(...){}}
