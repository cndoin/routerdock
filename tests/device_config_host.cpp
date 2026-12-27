// Compile the actual DeviceConfig.cpp using the pinned ArduinoJson library and
// minimal host hardware doubles. All NVS/SSID/password values are synthetic.
#include "DeviceConfig.h"
#include "Preferences.h"
#include "WiFi.h"
#include "WebServer.h"
#include <ArduinoJson.h>
#include <cstdlib>
#include <iostream>
#include <string>

static void require(bool ok,const char* message){
 if(!ok){std::cerr<<message<<'\n';std::exit(1);}
}
static const char* validRecord = R"({"ssid":"synthetic-ssid","wifiPassword":"fixture-pass","routerHost":"example.test","routerPort":8080,"routerToken":"fixture-token-12345","refreshMs":3000,"brightness":180,"adminPassword":"fixture-admin-123"})";
static const char* validRequest = R"({"ssid":"new-fixture","wifiPassword":"fixture-pass","openNetwork":false,"routerHost":"example.test","routerPort":8080,"routerToken":"fixture-token-12345","refreshMs":3000,"brightness":180,"adminPassword":"fixture-admin-123"})";
static void expectRecovery(){
 auto cfg=configSnapshot();
 require(cfg.ssid.isEmpty(),"invalid record must not start with partial SSID");
 require(cfg.routerPort==80 && cfg.refreshMs==2000 && cfg.brightness==220,"invalid record must use default config");
 require(fake::beginCalls==0 && fake::apCalls==1 && configPortalActive(),"invalid record must use setup portal rather than partial Wi-Fi");
 require(fake::recordWrites==0,"boot recovery must not overwrite stored record");
}
int main(int argc,char** argv){
 require(argc==2,"scenario required");
 std::string scenario=argv[1];
 if(scenario=="truncated"){
   fake::nvs["record"]=R"({"ssid":"synthetic-ssid","wifiPassword":"fixture-pass","routerHost":"example.test","routerPort":8080)";
   configBegin(); expectRecovery();
 }else if(scenario=="trailing-record"){
   fake::nvs["record"]=String(validRecord)+" garbage";
   configBegin(); expectRecovery();
 }else if(scenario=="invalid-range"){
   fake::nvs["record"]=R"({"ssid":"synthetic-ssid","wifiPassword":"fixture-pass","routerHost":"example.test","routerPort":70000,"routerToken":"","refreshMs":1,"brightness":999,"adminPassword":"fixture-admin-123"})";
   configBegin(); expectRecovery();
 }else if(scenario=="valid-whitespace"){
   fake::nvs["record"]=String(validRecord)+" \r\n\t";
   configBegin();
   require(configSnapshot().ssid=="synthetic-ssid" && fake::beginCalls==1,"valid trailing whitespace was rejected");
 }else if(scenario=="oversized"){
   configBegin();
   require(!configSerialProvision(String(validRequest)+String(std::string(2048,' '))),"oversized serial config accepted");
   require(fake::recordWrites==0,"oversized serial config wrote NVS");
 }else if(scenario=="valid"){
   fake::nvs["record"]=validRecord;
   configBegin(); auto cfg=configSnapshot();
   require(cfg.ssid=="synthetic-ssid" && cfg.routerPort==8080 && cfg.refreshMs==3000 && cfg.brightness==180,"valid record changed");
   require(fake::beginCalls==1 && fake::lastPassword=="fixture-pass" && !configPortalActive(),"valid saved Wi-Fi not used");
   require(configAdminPassword()=="fixture-admin-123","valid admin was not preserved");
 }else if(scenario=="open-legacy"){
   JsonDocument record;deserializeJson(record,validRecord);record["wifiPassword"]="";record["routerToken"]="";record.remove("adminPassword");
   String raw;serializeJson(record,raw);
   fake::nvs["record"]=raw;fake::nvs["admin"]="fixture-legacy-admin";
   configBegin();auto cfg=configSnapshot();
   require(cfg.ssid=="synthetic-ssid" && cfg.wifiPassword.isEmpty() && cfg.routerToken.isEmpty(),"valid open-network/blank token record changed");
   require(fake::beginCalls==1 && fake::lastPassword.isEmpty() && !configPortalActive(),"valid open saved Wi-Fi not used");
   require(configAdminPassword()=="fixture-legacy-admin","legacy admin fallback changed");
 }else if(scenario=="invalid-admin-fallback"){
   fake::nvs["admin"]=String(std::string(80,'a'));
   configBegin();expectRecovery();
   require(configAdminPassword().length()==16,"invalid legacy admin should be replaced by valid setup password");
 }else if(scenario=="save-failure"){
   fake::nvs["record"]=validRecord;
   configBegin(); fake::failWrites=true;
   require(!configSerialProvision(validRequest),"failed persistence falsely reported success");
   require(configSnapshot().ssid=="synthetic-ssid" && fake::nvs["record"]==validRecord,"failed persistence changed state");
   fake::now=2000;configLoop();
   require(fake::restartCount==0,"failed persistence scheduled restart");
 }else if(scenario=="serial"){
   configBegin();
   require(configSerialProvision(validRequest),"serial provision valid request rejected");
   require(configSnapshot().ssid=="new-fixture" && fake::recordWrites==1,"serial save did not persist/apply");
   fake::now=2000; configLoop();require(fake::restartCount==1,"serial save did not schedule restart");
 }else if(scenario=="http"){
   configBegin();
   auto* server=WebServer::instance;
   server->dispatch("/api/status",HTTP_GET);
   JsonDocument status;
   require(!deserializeJson(status,server->response) && status["csrf"].is<const char*>(),"status response invalid");
   String csrf=status["csrf"].as<String>();
   server->dispatch("/api/config",HTTP_POST,validRequest,csrf);
   JsonDocument result;
   require(server->status==200 && !deserializeJson(result,server->response) && result["ok"]==true,"HTTP save did not acknowledge valid record");
   require(configSnapshot().ssid=="new-fixture" && fake::recordWrites==1,"HTTP save did not persist/apply");
 }else if(scenario=="invalid-request-types"){
   fake::nvs["record"]=validRecord;configBegin();
   JsonDocument req; deserializeJson(req,validRequest);req["ssid"]="synthetic-ssid";req["wifiPassword"]=123;req["routerToken"]=false;req["adminPassword"]=4;
   String raw;serializeJson(req,raw);
   require(!configSerialProvision(raw),"wrong-typed optional secret fields silently accepted");
   require(fake::recordWrites==0 && fake::nvs["record"]==validRecord,"invalid request changed NVS");
 }else if(scenario=="trailing-request"){
   configBegin();
   require(!configSerialProvision(String(validRequest)+" {}"),"trailing request content falsely accepted");
   require(fake::recordWrites==0,"trailing request wrote NVS");
 }else if(scenario=="embedded-nul"){
   configBegin();
   JsonDocument req;deserializeJson(req,validRequest);
   req["routerHost"]=std::string("example.test\0.invalid",21);
   String raw;serializeJson(req,raw);
   require(!configSerialProvision(raw),"embedded NUL host silently truncated");
   require(fake::recordWrites==0,"embedded NUL wrote NVS");
 }else if(scenario=="retain"){
   fake::nvs["record"]=validRecord;configBegin();
   JsonDocument req;deserializeJson(req,validRequest);req["ssid"]="synthetic-ssid";req.remove("wifiPassword");req.remove("routerToken");req.remove("adminPassword");req.remove("openNetwork");
   String raw;serializeJson(req,raw);
   require(configSerialProvision(raw),"missing optional fields broke existing retain behavior");
   auto cfg=configSnapshot();
   require(cfg.wifiPassword=="fixture-pass" && cfg.routerToken=="fixture-token-12345","existing credentials were not retained");
   require(fake::recordWrites==1,"valid retained credentials not persisted");
 }else if(scenario=="explicit-open"){
   fake::nvs["record"]=validRecord;configBegin();
   JsonDocument req;deserializeJson(req,validRequest);req["ssid"]="synthetic-ssid";req["openNetwork"]=true;req["wifiPassword"]="";
   String raw;serializeJson(req,raw);
   require(configSerialProvision(raw),"explicit open request rejected");
   require(configSnapshot().wifiPassword.isEmpty() && fake::recordWrites==1,"explicit open did not clear credential");
 }else if(scenario=="invalid-http"){
   configBegin();auto* server=WebServer::instance;
   server->dispatch("/api/status",HTTP_GET);
   JsonDocument status;require(!deserializeJson(status,server->response),"status response malformed");
   JsonDocument req;deserializeJson(req,validRequest);req["routerToken"]=false;
   String raw;serializeJson(req,raw);
   server->dispatch("/api/config",HTTP_POST,raw,status["csrf"].as<String>());
   JsonDocument result;
   require(server->status==400 && !deserializeJson(result,server->response)&&result["ok"]==false,"HTTP wrong-typed credential falsely acknowledged");
   require(fake::recordWrites==0,"invalid HTTP request changed NVS");
 }else if(scenario=="null-credential"){
   fake::nvs["record"]=validRecord;configBegin();
   JsonDocument req;deserializeJson(req,validRequest);req["routerToken"]=nullptr;
   String raw;serializeJson(req,raw);
   require(!configSerialProvision(raw),"explicit null credential silently retained");
   require(fake::recordWrites==0,"null credential wrote NVS");
 }else if(scenario=="invalid-open"){
   fake::nvs["record"]=validRecord;configBegin();
   JsonDocument req; deserializeJson(req,validRequest);req["ssid"]="synthetic-ssid";req["openNetwork"]="false";
   String raw;serializeJson(req,raw);
   require(!configSerialProvision(raw),"wrong-typed openNetwork silently accepted");
   require(fake::recordWrites==0 && fake::nvs["record"]==validRecord,"invalid request changed NVS");
 }else{require(false,"unknown scenario");}
 std::cout<<"PASS "<<scenario<<'\n';
}
