#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include <cwctype>
#include <cmath>
namespace vice {
inline std::string revealed_text(const std::string& text,int sung){
 if(sung<0)return text;
 if(sung==0)return {};
 int words=0;bool inside=false;
 for(size_t i=0;i<text.size();++i){
  bool space=std::isspace(static_cast<unsigned char>(text[i]))!=0;
  if(!space&&!inside){if(++words>sung){auto end=i;while(end>0&&std::isspace(static_cast<unsigned char>(text[end-1])))--end;return text.substr(0,end);}}
  inside=!space;
 }
 return text;
}

struct InkRun{int x0,x1,y;float alpha;};
struct Ink {
 std::string text;
 int width=0,height=0;
 std::vector<InkRun> runs;
 std::vector<int> word_edges;
 int reveal_width(int sung)const{if(sung==0)return 0;if(sung<0||static_cast<size_t>(sung)>=word_edges.size())return width;return word_edges[static_cast<size_t>(sung-1)];}
 void update(const std::string& value){
  if(text==value)return;
  text=value;runs.clear();word_edges.clear();width=height=0;
  if(value.empty())return;
  int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),nullptr,0);
  if(count<=0)return;
  std::wstring wide(count,L'\0');
  MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),wide.data(),count);
  // A bold, slanted sign-painter face, using Windows' installed font.
  HDC dc=CreateCompatibleDC(nullptr);if(!dc)return;
  HFONT font=CreateFontW(-96,0,0,0,FW_HEAVY,TRUE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Arial Black");
  if(!font){DeleteDC(dc);return;}
  auto oldfont=SelectObject(dc,font);
  SIZE sz{};
  if(GetTextExtentPoint32W(dc,wide.data(),count,&sz)&&sz.cx>0&&sz.cy>0&&sz.cx<64000){
   width=sz.cx+48;height=sz.cy+16;
   for(int i=1;i<=count;++i){if(i==count||iswspace(wide[i])){if(!iswspace(wide[i-1])){SIZE edge{};if(GetTextExtentPoint32W(dc,wide.data(),i,&edge))word_edges.push_back(edge.cx+16);}}}
   BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=width;bi.bmiHeader.biHeight=-height;
   bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
   void* pixels=nullptr;HBITMAP bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
   if(bitmap&&pixels){
    auto oldbitmap=SelectObject(dc,bitmap);
    PatBlt(dc,0,0,width,height,BLACKNESS);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
    TextOutW(dc,8,4,wide.data(),count);GdiFlush();
    auto data=static_cast<const unsigned int*>(pixels);
    for(int y=0;y<height;++y){
     int x=0;while(x<width){
      while(x<width&&(data[y*width+x]&255)<16)++x;
      if(x==width)break;
      int start=x;
      unsigned coverage=((data[y*width+x]&255)+15)/32;
      while(x<width&&((data[y*width+x]&255)+15)/32==coverage)++x;
      if(x>start)runs.push_back({start,x,y,std::min(1.f,float(coverage)/8.f)});
     }
    }
    SelectObject(dc,oldbitmap);
   }
   if(bitmap)DeleteObject(bitmap);
  }
  SelectObject(dc,oldfont);DeleteObject(font);DeleteDC(dc);
 }
};
}
