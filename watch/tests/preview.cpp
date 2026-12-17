#include "../SAIL/face.h"
#include <cstdio>
#include <cassert>
int main(){
  static uint16_t frame[Face::W*Face::H];
  Face f{frame};
  Study s;
  auto shot=[&](){
    f.draw(s);
    for(auto p:frame){putchar((p>>8)&248);putchar((p>>3)&252);putchar((p<<3)&248);}
  };
  f.time="08:24";f.status="已连接 · 学习手表";shot();
  s.begin(0,false);shot();s.page=Page::Answer;shot();
  s.grade(true,"");shot();
  assert(s.done==1 && s.right==1 && s.page==Page::Result);
  s.advance(false);assert(s.row==1);
  s.page=Page::Answer;s.grade(false,"abc");s.grade(true,"def");
  assert(!s.correct && s.pending=="abc" && s.done==1);
  s.accept();s.accept();assert(s.right==1 && s.done==2);
  s.row=5;s.page=Page::Question;shot();
  s.begin(1,false);s.page=Page::Answer;shot();
  s.done=8;s.right=6;s.advance(false);shot();
  f.ip="192.168.1.101";s.page=Page::Settings;shot();
  f.code="A641 2549 C038";s.page=Page::Update;shot();
}
