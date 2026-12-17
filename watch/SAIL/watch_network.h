#pragma once
#include <cJSON.h>
#include <memory>
#include "face.h"

// A provisioning frame arrives over native USB only. Never echo credentials.
class WatchNetwork {
  Preferences prefs;
  String ssid,pass,origin,ticket,token,line;
  uint32_t started=0,lastPoll=0,lastClock=0,seconds=0;
  bool waiting=false,haveClock=false,expired=false;
  using Json=std::unique_ptr<cJSON,decltype(&cJSON_Delete)>;
  static const char *field(cJSON *o,const char *key){
    auto value=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o,key));
    return value?value:"";
  }
  static bool keyOK(const String &s){
    if(s.length()!=32)return false;
    for(size_t i=0;i<s.length();i++)if(!isalnum((unsigned char)s[i])&&s[i]!='_'&&s[i]!='-')return false;
    return true;
  }
  void connectWifi(){
    started=millis();
    if(ssid.length()){
      WiFi.mode(WIFI_STA);
      WiFi.setAutoReconnect(true);
      WiFi.begin(ssid.c_str(),pass.c_str());
    }
  }
  void result(const char *message){
    if(waiting)Serial.printf("SAIL/1 %s\n",message);
    waiting=false;
  }
  bool configure(Study &s,Face &face){
    Json root(cJSON_Parse(line.c_str()),cJSON_Delete);
    auto obj=root.get();
    if(!obj)return false;
    String hello=field(obj,"hello");
    if(hello.length()==36){Serial.printf("SAIL/1 %s\n",hello.c_str());return false;}
    IPAddress host;
    auto port=cJSON_GetObjectItemCaseSensitive(obj,"port");
    String user=field(obj,"ssid"),pw=field(obj,"pass"),key=field(obj,"ticket");
    if(!keyOK(key)||!host.fromString(field(obj,"host"))||
       !(host[0]==10||(host[0]==192&&host[1]==168)||(host[0]==172&&host[1]>=16&&host[1]<=31))||
       !cJSON_IsNumber(port)||port->valueint<1||port->valueint>65535||
       user.length()>32||pw.length()>63||(!user.length()&&!ssid.length())){
      Serial.println("SAIL/1 WIFI");return false;
    }
    if(user.length()){
      WiFi.disconnect(false,false);
      ssid=user;pass=pw;
    }
    origin=String("http://")+host.toString()+":"+String(port->valueint);
    ticket=key;token="";
    expired=false;waiting=true;
    s=Study{};
    face.paired=true;face.online=false;face.lock.clear();face.status="正在连接";
    started=millis();
    if(user.length()||WiFi.status()!=WL_CONNECTED)connectWifi();
    lastPoll=millis()-2500;
    return true;
  }

  // Only small, versioned watch packets. Never request the entire student history.
  int exchange(Study &s,Face &face,bool awake){
    WiFiClient tcp;
    HTTPClient http;
    if(!http.begin(tcp,origin+"/sync"))return -1;
    http.setConnectTimeout(1100);http.setTimeout(1600);http.setReuse(false);
    http.addHeader("Origin",origin);
    http.addHeader("Content-Type","application/json");
    String body="{\"watch\":1,\"active\":";
    body+=(awake&&s.practicing()&&face.online&&face.lock.empty())?"true":"false";
    if(ticket.length())body+=",\"ticket\":\""+ticket+"\"";
    else http.addHeader("Authorization","Bearer "+token);
    if(!s.pending.empty()){
      body+=String(",\"version\":\"")+deckVersion+"\",\"id\":\""+s.pending.c_str()+"\",\"action\":{\"type\":\"attempt\",\"self\":true,";
      body+=s.subject?"\"deck\":\"decimal\",\"mode\":\"times\"":"\"deck\":\"earth\",\"mode\":\"meaning\"";
      body+=String(",\"row\":")+s.row+",\"ok\":"+(s.correct?"true":"false")+"}";
    }
    int status=http.POST(body+"}");
    if(status!=200||http.getSize()>2048){http.end();return status==200?400:status;}
    String reply=http.getString();
    http.end();
    Json root(cJSON_Parse(reply.c_str()),cJSON_Delete);
    auto obj=root.get();
    if(!obj)return -1;
    if(strcmp(field(obj,"version"),deckVersion))return 409;
    auto now=cJSON_GetObjectItemCaseSensitive(obj,"time");
    auto next=cJSON_GetObjectItemCaseSensitive(obj,"next");
    std::string lock=field(obj,"lock");
    if(!cJSON_IsNumber(now)||now->valueint<0||now->valueint>=86400)return 400;
    if(lock.empty())for(int i=0;i<2;i++){
      auto pair=cJSON_GetArrayItem(next,i);
      auto index=cJSON_GetArrayItem(pair,0),left=cJSON_GetArrayItem(pair,1);
      if(!cJSON_IsNumber(index)||index->valueint<0||index->valueint>=Study::length(i)||
         !cJSON_IsNumber(left)||left->valueint<1||left->valueint>100)return 400;
      s.next[i]=index->valueint;s.left[i]=left->valueint;
    }
    if(ticket.length()){
      token=field(obj,"token");
      if(!keyOK(token))return 400;
      ticket="";
      prefs.putString("ssid",ssid);prefs.putString("pw",pass);
      prefs.putString("url",origin);prefs.putString("token",token);
    }
    if(!s.pending.empty()){
      if(cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(obj,"accepted")))s.accept();
      else if(!lock.empty())s.pending.clear();
      else return 400;
    }
    seconds=now->valueint;lastClock=millis();haveClock=true;
    face.lock=lock;face.online=true;face.status="已连接 · 学习手表";
    result("OK");
    return 200;
  }
public:
  void begin(Face &face){
    prefs.begin("sail",false);
    ssid=prefs.getString("ssid","");pass=prefs.getString("pw","");
    origin=prefs.getString("url","");token=prefs.getString("token","");
    face.paired=token.length()>0;
    if(face.paired)face.status="正在连接";
    WiFi.persistent(false);
    connectWifi();
  }
  void reset(){
    prefs.clear();prefs.end();
    WiFi.disconnect(true,true);delay(100);ESP.restart();
  }
  void submit(Study &s,Face &face,bool correct){
    char id[17]={};
    if(face.paired)snprintf(id,sizeof(id),"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());
    s.grade(correct,id);
    lastPoll=millis()-2500;
  }
  bool tick(Study &s,Face &face,bool awake){
    auto oldStatus=face.status,oldIP=face.ip,oldLock=face.lock,oldTime=face.time;
    bool changed=false;
    while(Serial.available()){
      char c=Serial.read();
      if(c=='\n'){
        if(configure(s,face))changed=true;
        line="";
      }else if(line.length()<768)line+=c;
    }
    bool wifi=WiFi.status()==WL_CONNECTED;
    face.ip=wifi?WiFi.localIP().toString().c_str():"";
    if(face.paired&&!expired){
      if(!wifi){
        face.online=false;face.status="正在连接 Wi-Fi";
        if(millis()-started>20000){
          result("WIFI");started=millis();WiFi.reconnect();
          face.status="请检查网络或密码";
        }
      }else if(millis()-lastPoll>=(face.online?1400u:2300u)){
        bool grading=!s.pending.empty();
        int status=exchange(s,face,awake);
        lastPoll=millis();
        if(status!=200){
          face.online=false;
          expired=status==400||status==401||status==409||status==403;
          face.status=status==409?"请更新题库固件":expired?"请重新绑定手表":"正在重连配对台";
          if(expired||millis()-started>22000)result(status==409?"VERSION":"LINK");
        }
        changed|=grading&&s.pending.empty();
      }
    }
    if(haveClock){
      unsigned n=(seconds+(millis()-lastClock)/1000)%86400;
      char stamp[8];snprintf(stamp,sizeof(stamp),"%02u:%02u",n/3600,n%3600/60);
      face.time=stamp;
    }
    return changed||oldStatus!=face.status||oldIP!=face.ip||oldLock!=face.lock||oldTime!=face.time;
  }
};
