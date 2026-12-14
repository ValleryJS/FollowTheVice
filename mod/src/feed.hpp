#pragma once
#include <filesystem>
#include <fstream>
#include <string>
#include <array>
#include <charconv>
#include <optional>
#include <chrono>
namespace vice {
struct Feed { std::string beat,id,text,next,color; bool chorus=false; int sung=-1; std::string next_id; std::string timing_position,timing_start,timing_end,timing_source; };
inline std::optional<Feed> read_feed(const std::filesystem::path& path, bool* explicit_off=nullptr) {
    if(explicit_off)*explicit_off=false;
    std::error_code ec;
    auto stamp=std::filesystem::last_write_time(path,ec);
    if(ec || std::filesystem::file_time_type::clock::now()-stamp>std::chrono::seconds(3)) return {};
    auto size=std::filesystem::file_size(path,ec);
    if(ec || size>16384) return {};
    std::ifstream in(path,std::ios::binary);
    std::array<std::string,7> rows;
    for(auto& row:rows){ if(!std::getline(in,row)) return {}; if(!row.empty()&&row.back()=='\r') row.pop_back(); if(&row==&rows[0]&&row=="off"){if(explicit_off)*explicit_off=true;return {};} }
    if(rows[0].empty()||rows[0]=="off"||rows[4].empty()) return {};
    int sung=-1; auto [ptr,err]=std::from_chars(rows[3].data(),rows[3].data()+rows[3].size(),sung);
    if(err!=std::errc{}||ptr!=rows[3].data()+rows[3].size()) sung=-1;
    std::string next_id; if(std::getline(in,next_id)&&!next_id.empty()&&next_id.back()=='\r')next_id.pop_back();
    std::string pos,start,end,source;
    auto read_optional=[&](std::string& line){if(std::getline(in,line)&&!line.empty()&&line.back()=='\r')line.pop_back();};
    read_optional(pos);read_optional(start);read_optional(end);read_optional(source);
    return Feed{rows[0],rows[1],rows[4],rows[5],rows[6],rows[2]=="1",sung,next_id,pos,start,end,source};
}
inline std::array<float,3> rgb(const std::string& value){
    unsigned n=0; if(value.size()==7&&value[0]=='#'){
        auto [p,e]=std::from_chars(value.data()+1,value.data()+7,n,16);
        if(e==std::errc{}&&p==value.data()+7) return {float((n>>16)&255)/255,float((n>>8)&255)/255,float(n&255)/255};
    } return {1,1,1};
}
inline bool enabled(const std::filesystem::path& path){
    std::ifstream in(path); std::string line; while(std::getline(in,line)){ if(!line.empty()&&line.back()=='\r')line.pop_back(); if(line=="enabled=0")return false; } return true;
}
}
