#pragma once
#include "study.h"
#include <cmath>
#include <algorithm>

// Draw the same RGB565 surface on the panel and in the desktop preview.
struct Face {
  using Text=std::string;
  static constexpr int W=410,H=502;
  static constexpr unsigned bg=0x190e1c, white=0xffffff, pink=0xf6a3d8,
    soft=0x422e46, ink=0xfbe1f8, accent=0x8e3489, muted=0xd4b9d6;
  uint16_t *pixels;
  Text time="--:--",ip,lock,status="离线体验",code;
  bool online=false,paired=false,playing=false;
  int percent=-1;
  static uint16_t color(unsigned c){
    return ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31);
  }
  void dot(int x,int y,unsigned c,int a=255){
    if(x<0||y<0||x>=W||y>=H||a<=0)return;
    uint16_t &p=pixels[y*W+x];
    if(a>=255){p=color(c);return;}
    int r=(((c>>16)&255)*a+((p>>8)&248)*(255-a))/255;
    int g=(((c>>8)&255)*a+((p>>3)&252)*(255-a))/255;
    int b=((c&255)*a+((p<<3)&248)*(255-a))/255;
    p=color((r<<16)|(g<<8)|b);
  }
  void line(int x,int y,int u,int v,unsigned c,int radius=2){
    int dx=u-x,dy=v-y,n=std::max(abs(dx),abs(dy));
    for(int i=0;i<=n;i++)
      for(int a=-radius;a<=radius;a++)for(int b=-radius;b<=radius;b++)
        if(a*a+b*b<=radius*radius)dot(x+a+i*dx/std::max(1,n),y+b+i*dy/std::max(1,n),c);
  }
  void arc(int x,int y,int r,float angle,unsigned c){
    for(int i=-r-3;i<=r+3;i++)for(int j=-r-3;j<=r+3;j++){
      if(angle<3.14f && (i<0||abs(j)>i*angle))continue;
      float d=std::fabs(std::sqrt(float(i*i+j*j))-r);
      dot(x+i,y+j,c,int((2.6f-d)*255));
    }
  }
  static uint32_t decode(const char *&p){
    unsigned a=uint8_t(*p++);
    if(a<128)return a;
    int n=a>=240?3:a>=224?2:1;
    a&=0x7f>>(n+1);
    while(n-- && (*p&0xc0)==0x80)a=a*64+(uint8_t(*p++)&63);
    return a;
  }
  int run(const Text &s,int x,int y,int size,unsigned c,bool paint){
    const auto *font=size==23?glyphs23:size==29?glyphs29:glyphs38;
    const auto *mask=size==23?mask23:size==29?mask29:mask38;
    const auto *end=font+sizeof(glyphs23)/sizeof(Glyph);
    int w=0;
    for(const char *p=s.c_str();*p;){
      unsigned codepoint=decode(p);
      auto g=std::lower_bound(font,end,codepoint,[](const Glyph& a,unsigned b){return a.code<b;});
      if(g==end||g->code!=codepoint)g=font+('?'-32);
      if(paint)for(int j=0;j<g->h;j++)for(int i=0;i<g->w;i++)
        dot(x+w+g->x+i,y+size*37/100+g->y+j,c,mask[g->offset+j*g->w+i]);
      w+=g->advance;
    }
    return w;
  }
  void label(const Text &s,int y,int size=29,unsigned c=white,int x=205,int maxWidth=370){
    int w=run(s,0,0,size,c,false);
    if(w>maxWidth&&size>23){label(s,y,size==38?29:23,c,x,maxWidth);return;}
    run(s,x-w/2,y,size,c,true);
  }
  void pill(const Text &s,int y,int width=258,unsigned fill=accent,int x=205,int h=76){
    int r=h/2;
    for(int j=-r;j<r;j++){
      float span=width/2-r+std::sqrt(r*r-(j+0.5f)*(j+0.5f));
      int b=int(span);
      std::fill_n(pixels+(y+j)*W+x-b,2*b,color(fill));
      dot(x-b-1,y+j,fill,int((span-b)*255));
      dot(x+b,y+j,fill,int((span-b)*255));
    }
    label(s,y,29,fill==soft?ink:white,x,width-24);
  }
  void speaker(){
    pill("",270,86,soft,205,86);
    for(int i=0;i<22;i++){
      int b=i<9?7:i-2;
      line(181+i,270-b,181+i,270+b,white,1);
    }
    arc(206,270,12,1.1f,white);
    arc(206,270,23,1.1f,playing?pink:white);
  }
  void header(const Study &s){
    label(std::to_string(s.done)+" / "+std::to_string(s.limit),62,23,pink,86);
    label(time,62,23,pink,321);
    line(194,58,205,69,muted); line(205,69,216,58,muted);
  }
  void draw(const Study &s){
    std::fill_n(pixels,W*H,color(bg));
    if(s.page==Page::Update){
      label("无线更新",83,38);
      label(ip,155,29,pink);
      if(percent<0){
        label("电脑输入一次性更新码",220,23,muted);
        label(code,281,38);
        pill("取消",404,210,soft);
      }else{
        label(std::to_string(percent)+"%",245,38);
        label("更新中，请保持供电",342,23,pink);
      }
    }else if(s.page==Page::Reset){
      label("清除连接？",128,38);
      label("将忘记 Wi-Fi 和学生绑定",206,23,muted);
      pill("确认清除",302); pill("取消",397,230,soft);
    }else if(s.page==Page::Settings){
      label("连接与更新",64,29);
      label(ip.empty()?"Wi-Fi 未连接":ip,124,29,pink);
      label(status,176,23);
      label("用电脑配对台通过 USB 绑定",218,23,muted);
      if(!ip.empty())pill("无线更新",287,258,accent,205,66);
      pill("清除连接",368,258,soft,205,66);
      label("返回",444,23,ink);
    }else if(paired&&(!online||!lock.empty())){
      label("练习已暂停",142,38);
      label(online?lock:status,230,29,pink);
      pill("连接与更新",362,258,soft);
    }else if(s.page==Page::Home){
      for(int y=0;y<103;y++)std::copy_n(sailLogo+y*80,80,pixels+W*(26+y)+165);
      label("抬腕复习",162,38);
      label(status,211,23,pink);
      pill("每日单词",280,294);
      pill("小数乘法",371,294,soft);
      label("连接与更新",449,23,muted);
    }else if(s.page==Page::Finish){
      arc(205,92,40,3.15f,pink);
      line(185,92,200,107,pink,3); line(200,107,225,78,pink,3);
      label("本组练习完成",188,38);
      label("共 "+std::to_string(s.done)+" 题，答对 "+std::to_string(s.right)+" 题",251,29,ink);
      pill("再练一组",346);label("回到首页",435,23);
    }else{
      header(s);
      label(s.side(0),164,38);
      if(s.page==Page::Question){
        if(!s.subject)speaker();
        else label("想好答案再翻卡",270,23,muted);
        pill("查看答案",399,234);
      }else{
        label(s.side(1),268,29);
        if(s.page==Page::Result)pill(s.correct?"正确 · 继续":"待复习 · 继续",399,276);
        else if(!s.pending.empty())label("正在同步…",399,29,pink);
        else {pill("再练一次",399,170,soft,111);pill("记住了",399,170,accent,299);}
      }
    }
  }
};
