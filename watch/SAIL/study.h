#pragma once
#include "generated.h"
#include <string>

enum class Page {Home, Question, Answer, Result, Finish, Settings, Reset, Update};
struct Study {
  Page page=Page::Home;
  int subject=0, row=0, done=0, right=0, limit=6;
  int next[2]={0,0}, left[2]={6,8}, offlineNext[2]={0,0};
  bool correct=false;
  std::string pending;

  static int length(int s) {
    return s ? sizeof(maths)/sizeof(*maths) : sizeof(english)/sizeof(*english);
  }
  const char *side(int i) const {return subject ? maths[row][i] : english[row][i];}
  bool practicing() const {
    return page==Page::Question || page==Page::Answer || page==Page::Result;
  }
  void begin(int s,bool bound) {
    subject=s;
    limit=bound ? left[s] : (s ? 8 : 6);
    done=right=0;
    advance(bound);
  }
  void advance(bool bound) {
    if(done>=limit){ page=Page::Finish; return; }
    row=bound ? next[subject] : offlineNext[subject];
    page=Page::Question;
  }
  void grade(bool ok,const std::string &id) {
    if(page!=Page::Answer || !pending.empty())return;
    correct=ok;
    pending=id;
    if(id.empty()){
      offlineNext[subject]=(row+1)%length(subject);
      accept();
    }
  }
  void accept(){
    if(page!=Page::Answer&&pending.empty())return;
    pending.clear();
    done++;
    if(correct)right++;
    if(page==Page::Answer)page=Page::Result;
  }
};
