#pragma once
#include "Arduino.h"
constexpr int WIFI_AP_STA=3,WIFI_STA=1,WL_CONNECTED=3,WIFI_SCAN_RUNNING=-1,WIFI_SCAN_FAILED=-2,WIFI_AUTH_OPEN=0;
struct FakeIP { String toString() const {return "0.0.0.0";} };
namespace fake {
inline unsigned beginCalls=0,apCalls=0,reconnectCalls=0;
inline String lastSSID,lastPassword;
inline int scanStartStatus=WIFI_SCAN_RUNNING,scanCompleteStatus=WIFI_SCAN_RUNNING;
inline unsigned scanCalls=0,scanDeletes=0;
inline String scanSSID;
}
class FakeWiFi {
public:
 void persistent(bool){}
 void mode(int){}
 void setHostname(const char*){}
 void setSleep(bool){}
 void setAutoReconnect(bool){}
 void begin(const char* ssid,const char* password=""){fake::beginCalls++;fake::lastSSID=ssid;fake::lastPassword=password;}
 bool softAP(const char*,const char*,int,bool,int){fake::apCalls++;return true;}
 FakeIP softAPIP(){return {};}
 FakeIP localIP(){return {};}
 int status(){return 0;}
 int RSSI(){return 0;}
 void reconnect(){fake::reconnectCalls++;}
 void scanDelete(){fake::scanDeletes++;}
 int16_t scanNetworks(bool,bool){fake::scanCalls++;return fake::scanStartStatus;}
 int16_t scanComplete(){return fake::scanCompleteStatus;}
 String SSID(int i){return i==0?fake::scanSSID:String("");}
 int RSSI(int){return 0;}
 int encryptionType(int){return WIFI_AUTH_OPEN;}
 int channel(int){return 1;}
 void softAPdisconnect(bool){}
};
inline FakeWiFi WiFi;
