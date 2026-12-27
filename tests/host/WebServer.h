#pragma once
#include "Arduino.h"
#include <functional>
#include <map>
enum HTTPMethod{HTTP_GET,HTTP_POST};
constexpr int BASIC_AUTH=0;
class WebServer {
 std::map<std::pair<std::string,HTTPMethod>,std::function<void()>> routes;
 String body,csrf;
public:
 inline static WebServer* instance=nullptr;
 int status=0;
 String response;
 explicit WebServer(int){instance=this;}
 void sendHeader(const char*,const char*){}
 void send(int code,const char*,const String& value){status=code;response=value;}
 void send_P(int code,const char*,const char* value){send(code,"",value);}
 bool authenticate(const char*,const char*){return true;}
 void requestAuthentication(int,const char*){status=401;}
 String header(const char*){return csrf;}
 String arg(const char*){return body;}
 void collectHeaders(const char*[],int){}
 void on(const char* route,HTTPMethod method,std::function<void()> handler){routes[{route,method}]=std::move(handler);}
 void onNotFound(std::function<void()>){}
 void begin(){}
 void handleClient(){}
 void dispatch(const char* route,HTTPMethod method,const String& request="",const String& token=""){
   status=0; response=""; body=request; csrf=token;
   routes.at({route,method})();
 }
};
