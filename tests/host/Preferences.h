#pragma once
#include "Arduino.h"
#include <map>
namespace fake {
inline std::map<std::string,String> nvs;
inline bool failWrites=false;
inline unsigned recordWrites=0;
}
class Preferences {
public:
 bool begin(const char*,bool){return true;}
 String getString(const char* key,const char* defaultValue){
   auto it=fake::nvs.find(key); return it==fake::nvs.end()?String(defaultValue):it->second;
 }
 size_t putString(const char* key,const String& value){
   if(fake::failWrites)return 0;
   fake::nvs[key]=value;
   if(std::string(key)=="record")fake::recordWrites++;
   return value.length();
 }
};
