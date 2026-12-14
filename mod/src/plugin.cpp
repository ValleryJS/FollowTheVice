#include <vise.h>
#include "feed.hpp"
#include <mutex>
#include <cstdlib>
#include <cstddef>
#include <string_view>
#include <algorithm>
namespace {
const vise_host_api_v1* host=nullptr;
vise_handle_t tick{},hud{};
std::mutex mutex;
std::optional<vice::Feed> snapshot;
std::filesystem::path root;
auto last=std::chrono::steady_clock::time_point{};
auto received=std::chrono::steady_clock::time_point{};
vise_str_view_t view(std::string_view s){return {s.data(),s.size()};}
void state(const char* status){std::ofstream f(root/"state.txt",std::ios::trunc); f<<"version=0.1.0\nrenderer=hud\nstatus="<<status<<"\nend\n";}
void VISE_CALL on_tick(void*,double){try{
    auto now=std::chrono::steady_clock::now(); if(now-last<std::chrono::milliseconds(100))return; last=now;
    auto feed=vice::enabled(root/"control.txt")?vice::read_feed(root/"live.txt"):std::nullopt;
    state(feed?"receiving":"waiting"); std::lock_guard lock(mutex); snapshot=std::move(feed); received=now;
}catch(...){std::lock_guard lock(mutex);snapshot.reset();}}
void VISE_CALL on_hud(void*,const vise_draw_api_v1* d){try{
    if(!d||d->size<offsetof(vise_draw_api_v1,measure_text)||!d->draw_text)return;
    std::optional<vice::Feed> f; {std::lock_guard lock(mutex);if(std::chrono::steady_clock::now()-received>std::chrono::seconds(3))return;f=snapshot;} if(!f)return;
    auto c=vice::rgb(f->color); float x=d->viewport_width*.5f,y=d->viewport_height*.72f;
    d->draw_text(d->ctx,x+2,y+2,view(f->text),1.6f,0,0,0,.8f,VISE_TEXT_ALIGN_CENTER);
    d->draw_text(d->ctx,x,y,view(f->text),1.6f,c[0],c[1],c[2],1,VISE_TEXT_ALIGN_CENTER);
    if(!f->next.empty())d->draw_text(d->ctx,x,y+44,view(f->next),1.0f,1,1,1,.65f,VISE_TEXT_ALIGN_CENTER);
}catch(...){}}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* api,vise_plugin_info_v1* info){try{
    if(!api||!info||api->abi_major!=1||api->abi_minor<4||api->size<offsetof(vise_host_api_v1,unregister_hud)+sizeof(api->unregister_hud))return VISE_ERR_ABI_MISMATCH;
    if(!api->register_tick||!api->unregister_tick||!api->register_hud||!api->unregister_hud)return VISE_ERR_NOT_SUPPORTED;
    if(host)return VISE_ERR_ALREADY_REGISTERED;
    const wchar_t* local=_wgetenv(L"LOCALAPPDATA"); if(!local)return VISE_ERR_UNAVAILABLE;
    root=std::filesystem::path(local)/"FollowTheVice";std::filesystem::create_directories(root);
    info->size=sizeof(*info);info->abi_major=1;info->abi_minor=4;info->name=view("FollowTheVice");info->version=view("0.1.0");info->author=view("Catalyst");
    auto result=api->register_tick(api->ctx,on_tick,nullptr,&tick);if(result!=VISE_OK)return result;
    result=api->register_hud(api->ctx,on_hud,nullptr,&hud);if(result!=VISE_OK){api->unregister_tick(api->ctx,tick);return result;}
    host=api;return VISE_OK;
}catch(...){return VISE_ERR_INTERNAL;}}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* api){try{if(host!=api)return;api->unregister_hud(api->ctx,hud);api->unregister_tick(api->ctx,tick);{std::lock_guard lock(mutex);snapshot.reset();}state("offline");host=nullptr;}catch(...){}}
