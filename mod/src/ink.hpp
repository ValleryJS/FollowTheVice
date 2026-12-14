#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <algorithm>
namespace vice {
struct InkRun{int x0,x1,y;};
struct Ink {
 std::string text;
 int width=0,height=0;
 std::vector<InkRun> runs;
 void update(const std::string& value){
  if(text==value)return;
  text=value;runs.clear();width=height=0;
  if(value.empty())return;
  int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),nullptr,0);
  if(count<=0)return;
  std::wstring wide(count,L'\0');
  MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),wide.data(),count);
  // A bold, slanted sign-painter face, using Windows' installed font.
  HDC dc=CreateCompatibleDC(nullptr);if(!dc)return;
  HFONT font=CreateFontW(-40,0,0,0,FW_HEAVY,TRUE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Arial Black");
  if(!font){DeleteDC(dc);return;}
  auto oldfont=SelectObject(dc,font);
  SIZE sz{};
  if(GetTextExtentPoint32W(dc,wide.data(),count,&sz)&&sz.cx>0&&sz.cy>0&&sz.cx<16000){
   width=sz.cx+16;height=sz.cy+8;
   BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=width;bi.bmiHeader.biHeight=-height;
   bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
   void* pixels=nullptr;HBITMAP bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
   if(bitmap&&pixels){
    auto oldbitmap=SelectObject(dc,bitmap);
    PatBlt(dc,0,0,width,height,BLACKNESS);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
    TextOutW(dc,4,4,wide.data(),count);GdiFlush();
    auto data=static_cast<const unsigned int*>(pixels);
    for(int y=0;y<height;++y){
     int x=0;while(x<width){
      while(x<width&&(data[y*width+x]&255)<120)++x;
      int start=x;
      while(x<width&&(data[y*width+x]&255)>=120)++x;
      if(x>start)runs.push_back({start,x,y});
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
