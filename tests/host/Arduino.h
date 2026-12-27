#pragma once
// Minimal host substitutes for Arduino/ESP32 APIs used by DeviceConfig.cpp.
// These never touch a network, hardware, NVS, or real credentials.
#include <cstdint>
#include <cstdio>
#include <cctype>
#include <string>
#include <utility>

class String {
  std::string text;
public:
  String() = default;
  String(const char* value) : text(value ? value : "") {}
  String(std::string value) : text(std::move(value)) {}
  String(int value) : text(std::to_string(value)) {}
  String& operator=(const char* value) { text = value ? value : ""; return *this; }
  size_t length() const { return text.size(); }
  bool isEmpty() const { return text.empty(); }
  const char* c_str() const { return text.c_str(); }
  bool startsWith(const char* prefix) const { return text.rfind(prefix,0)==0; }
  bool endsWith(const char* suffix) const {
    std::string s(suffix); return text.size()>=s.size() && text.compare(text.size()-s.size(),s.size(),s)==0;
  }
  auto begin() const { return text.begin(); }
  auto end() const { return text.end(); }
  bool concat(const char* value) { text += value; return true; }
  String& operator+=(const char* value) { concat(value); return *this; }
  friend String operator+(const String& a,const String& b) { return String(a.text+b.text); }
  friend bool operator==(const String& a,const String& b) { return a.text==b.text; }
  friend bool operator!=(const String& a,const String& b) { return !(a==b); }
};

#define PROGMEM
constexpr int INPUT_PULLUP=1,LOW=0,HIGH=1;
using SemaphoreHandle_t=int;
constexpr int portMAX_DELAY=0;
inline SemaphoreHandle_t xSemaphoreCreateMutex(){return 1;}
inline void xSemaphoreTake(SemaphoreHandle_t,int){}
inline void xSemaphoreGive(SemaphoreHandle_t){}
namespace fake {
inline uint32_t now=0;
inline unsigned restartCount=0;
inline uint8_t brightness=0;
}
inline uint32_t millis(){return fake::now;}
inline void pinMode(int,int){}
inline int digitalRead(int){return HIGH;}
inline void analogWrite(int,uint8_t value){fake::brightness=value;}
class FakeESP {
public:
 uint32_t getFreeHeap(){return 100000;}
 uint64_t getEfuseMac(){return 0xABCDEF;}
 void restart(){fake::restartCount++;}
};
inline FakeESP ESP;
struct FakeSerial { void println(const char*){} };
inline FakeSerial Serial;
