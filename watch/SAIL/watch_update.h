#pragma once
#include <mbedtls/md.h>
#include <mbedtls/sha256.h>
#include <esp_ota_ops.h>
#include <esp_random.h>
#include "face.h"

// One local confirmation opens one upload window. Authenticate the size
// and SHA-256 before erasing the inactive slot. Verify bytes before activation.
class WirelessUpdate {
  WiFiServer server{3232,1};
  uint32_t opened=0;
  char key[13]={};
  static bool same(const uint8_t *a,const uint8_t *b){
    unsigned diff=0;
    for(int i=0;i<32;i++)diff|=a[i]^b[i];
    return !diff;
  }
  static bool readAll(WiFiClient &client,uint8_t *dst,size_t n){
    uint32_t start=millis();
    while(n){
      int got=client.read(dst,n);
      if(got>0){n-=got;dst+=got;}
      else if(!client.connected()||millis()-start>5000)return false;
      else delay(2);
    }
    return true;
  }
  bool receive(WiFiClient &client,Face &face,void (*paint)()){
    uint8_t header[68],mac[32],digest[32];
    if(!readAll(client,header,sizeof(header)))return false;
    auto md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if(!md||mbedtls_md_hmac(md,(uint8_t*)key,12,header,36,mac)||!same(mac,header+36))return false;
    uint32_t bytes=0;
    for(int i=0;i<4;i++)bytes=bytes*256+header[i];
    auto partition=esp_ota_get_next_update_partition(nullptr);
    if(!partition||bytes<65536||bytes>partition->size||!Update.begin(bytes,U_FLASH))return false;
    face.percent=0;paint();
    client.print("READY\n");
    static uint8_t block[4096];
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    bool ok=mbedtls_sha256_starts(&sha,0)==0;
    uint32_t received=0;
    while(ok&&received<bytes){
      size_t n=std::min(uint32_t(sizeof(block)),bytes-received);
      ok=readAll(client,block,n)&&!mbedtls_sha256_update(&sha,block,n)&&Update.write(block,n)==n;
      if(!ok)break;
      received+=n;
      int progress=received*100/bytes;
      if(progress>=face.percent+5){face.percent=progress;paint();}
      delay(1);
    }
    ok=ok&&!mbedtls_sha256_finish(&sha,digest)&&same(digest,header+4);
    mbedtls_sha256_free(&sha);
    if(ok&&Update.end())return true;
    Update.abort();
    return false;
  }
public:
  void start(Study &s,Face &face){
    snprintf(key,sizeof(key),"%08lX%04X",(unsigned long)esp_random(),unsigned(esp_random()&65535));
    face.code=std::string(key,4)+" "+std::string(key+4,4)+" "+std::string(key+8,4);
    face.percent=-1;s.page=Page::Update;
    server.begin();opened=millis();
  }
  void stop(Study &s,Face &face){
    server.end();memset(key,0,sizeof(key));face.code.clear();s.page=Page::Settings;
  }
  bool tick(Study &s,Face &face,void (*paint)()){
    if(millis()-opened>=180000||WiFi.status()!=WL_CONNECTED){
      stop(s,face);return true;
    }
    WiFiClient client=server.accept();
    if(!client)return false;
    bool ok=receive(client,face,paint);
    client.print(ok?"OK\n":"FAIL\n");delay(200);client.stop();
    stop(s,face);
    if(ok){delay(300);ESP.restart();}
    face.status="更新失败，请重试";
    paint();delay(1800);
    return true;
  }
};
