// Waveshare ESP32-S3-Touch-AMOLED-2.06 / 2.06-EN, 32 MB flash + 8 MB OPI.
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <Preferences.h>
#include <Update.h>
#include <ESP_I2S.h>
#include <Wire.h>
#include "es8311.h"
#include "face.h"
#include "watch_network.h"
#include "watch_update.h"
#include "generatedVoice.h"

Arduino_ESP32QSPI bus(12,11,4,5,6,7);
Arduino_CO5300 display(&bus,8,0,410,502,22,0,0,0);
I2SClass audio;
WatchNetwork host;
WirelessUpdate updater;
Study study;
Face face{};
bool dirty=true,awake=true,audioReady=false;
uint32_t lastTap=0;

void paint(){
  face.draw(study);
  display.draw16bitRGBBitmap(0,0,face.pixels,410,502);
  dirty=false;
}

bool startAudio(){
  audio.setPins(41,45,40,42,16);
  if(!audio.begin(I2S_MODE_STD,16000,I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO,I2S_STD_SLOT_BOTH))return false;
  auto dev=es8311_create(0,ES8311_ADDRESS_0);
  es8311_clock_config_t clock={false,false,true,16000*256,16000};
  return dev&&es8311_init(dev,&clock,ES8311_RESOLUTION_16,ES8311_RESOLUTION_16)==ESP_OK&&
    es8311_sample_frequency_config(dev,clock.mclk_frequency,16000)==ESP_OK&&
    es8311_microphone_config(dev,false)==ESP_OK&&es8311_voice_volume_set(dev,72,nullptr)==ESP_OK;
}

void speak(){
  if(!audioReady){
    face.label("音频未就绪",328,23,Face::pink);
    display.draw16bitRGBBitmap(0,0,face.pixels,410,502);
    delay(850);return;
  }
  face.playing=true;paint();digitalWrite(46,HIGH);delay(20);
  uint8_t samples[1024]={};
  uint32_t offset=pcmOffset[study.row],end=pcmOffset[study.row+1];
  while(offset<end){
    size_t used=0;
    while(used<sizeof(samples)&&offset<end){
      samples[used]=samples[used+2]=pcm[offset++];
      samples[used+1]=samples[used+3]=pcm[offset++];
      used+=4;
    }
    audio.write(samples,used);
  }
  memset(samples,0,sizeof(samples));
  for(int i=0;i<8;i++)audio.write(samples,sizeof(samples));
  delay(80);digitalWrite(46,LOW);face.playing=false;
}

void tap(int x,int y){
  lastTap=millis();dirty=true;
  if(!awake){display.setBrightness(160);awake=true;return;}
  auto hit=[&](int cx,int cy,int w,int h=80){return abs(x-cx)<=w/2&&abs(y-cy)<=h/2;};
  auto &p=study.page;
  if(p==Page::Update){
    if(hit(205,404,220))updater.stop(study,face);
  }else if(p==Page::Reset){
    if(hit(205,302,260))host.reset();
    if(hit(205,397,235))p=Page::Settings;
  }else if(p==Page::Settings){
    if(hit(205,444,240,65))p=study.pending.empty()?Page::Home:Page::Answer;
    else if(hit(205,368,260,68))p=Page::Reset;
    else if(!face.ip.empty()&&hit(205,287,260,68))updater.start(study,face);
  }else if(face.paired&&(!face.online||!face.lock.empty())){
    if(hit(205,362,260))p=Page::Settings;
  }else if(p==Page::Home){
    if(hit(205,280,300))study.begin(0,face.paired);
    else if(hit(205,371,300))study.begin(1,face.paired);
    else if(hit(205,449,290,65))p=Page::Settings;
  }else if(p==Page::Finish){
    if(hit(205,346,270))study.begin(study.subject,face.paired);
    else if(hit(205,435,260))p=Page::Home;
  }else if(study.pending.empty()){
    if(hit(205,62,140,90))p=Page::Home;
    else if(p==Page::Question){
      if(!study.subject&&hit(205,270,100,100))speak();
      if(hit(205,399,240))p=Page::Answer;
    }else if(p==Page::Answer){
      if(hit(111,399,175)||hit(299,399,175))host.submit(study,face,x>205);
    }else if(p==Page::Result&&hit(205,399,280))study.advance(face.paired);
  }
}

// FT3168: read count and both coordinates in one I2C transaction.
// Require a release between taps so a held finger cannot self-grade.
void touch(){
  static bool held=false;
  static int released=0;
  Wire.beginTransmission(0x38);Wire.write(0x02);
  if(Wire.endTransmission(false)!=0||Wire.requestFrom(0x38,5)!=5)return;
  int count=Wire.read()&15;
  int x=(Wire.read()&15)<<8;x|=Wire.read();
  int y=(Wire.read()&15)<<8;y|=Wire.read();
  if(!count){
    if(++released>=3){held=false;released=3;}
    return;
  }
  released=0;
  if(!held&&count==1&&x<410&&y<502&&millis()-lastTap>160){
    held=true;tap(x,y);
  }
}

void setup(){
  Serial.setRxBufferSize(1024);
  Serial.begin(115200);
  pinMode(46,OUTPUT);digitalWrite(46,LOW);
  face.pixels=(uint16_t*)ps_malloc(Face::W*Face::H*2);
  if(!face.pixels||!display.begin()){
    while(true){Serial.println("SAIL: check OPI PSRAM and CO5300");delay(2000);}
  }
  display.setBrightness(160);
  Wire.begin(15,14,400000);
  pinMode(9,OUTPUT);digitalWrite(9,LOW);delay(20);digitalWrite(9,HIGH);delay(150);
  Wire.beginTransmission(0x38);Wire.write(0xA5);Wire.write(0x01);
  if(Wire.endTransmission())Serial.println("SAIL: FT3168 not found");
  host.begin(face);paint();
  audioReady=startAudio();
  if(!audioReady)Serial.println("SAIL: ES8311 not ready");
  lastTap=millis();
}
void loop(){
  touch();
  if(study.page==Page::Update){
    dirty|=updater.tick(study,face,paint);lastTap=millis();
  }else{
    if(awake&&millis()-lastTap>=60000){display.setBrightness(0);awake=false;}
    dirty|=host.tick(study,face,awake);
  }
  if(dirty&&awake)paint();
  delay(12);
}
