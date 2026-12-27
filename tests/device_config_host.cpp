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
static String sessionToken(WebServer* server){
 server->dispatch("/api/status",HTTP_GET);
 JsonDocument status;
 require(!deserializeJson(status,server->response)&&status["csrf"].is<const char*>(),"status response invalid");
 return status["csrf"].as<String>();
}
static JsonDocument pollScan(WebServer* server){
 server->dispatch("/api/scan",HTTP_GET);
 JsonDocument result;
 require(server->status==200&&!deserializeJson(result,server->response),"invalid scan state response");
 return result;
}
static void expectScanError(WebServer* server,const char* detail){
 auto result=pollScan(server);
 if(result["ok"]!=false||result["ready"]!=false||result["running"]!=false||
    !result["networks"].is<JsonArray>()||result["networks"].size()!=0)
  std::cerr<<"Scan failure actually returned: "<<server->response.c_str()<<'\n';
 require(result["ok"]==false&&result["ready"]==false&&result["running"]==false,"failed scan reported successful/ready");
 require(result["networks"].is<JsonArray>()&&result["networks"].size()==0,"failed scan exposed cached results");
 require(result["error"].is<const char*>()&&std::string(result["error"].as<const char*>()).find(detail)!=std::string::npos,
         "failure reason missing");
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
 }else if(scenario=="scan-start-failure"){
   configBegin();auto* server=WebServer::instance;auto csrf=sessionToken(server);
   fake::scanStartStatus=WIFI_SCAN_FAILED;server->dispatch("/api/scan",HTTP_POST,"{}",csrf);
   JsonDocument result;require(!deserializeJson(result,server->response),"invalid scan ack JSON");
   if(server->status!=503||result["ok"]!=false)std::cerr<<"Start failure actually returned: "<<server->status<<" "<<server->response.c_str()<<'\n';
   require(server->status==503&&result["ok"]==false,"failed scan start acknowledged as accepted");
   expectScanError(server,"start");
 }else if(scenario=="scan-async-failure"){
   configBegin();auto* server=WebServer::instance;auto csrf=sessionToken(server);
   server->dispatch("/api/scan",HTTP_POST,"{}",csrf);
   require(server->status==202,"scan not accepted");
   auto pending=pollScan(server);require(pending["running"]==true&&pending["ready"]==false,"pending scan misreported");
   fake::scanCompleteStatus=WIFI_SCAN_FAILED;configLoop();
   expectScanError(server,"failed");
 }else if(scenario=="scan-timeout"){
   configBegin();auto* server=WebServer::instance;auto csrf=sessionToken(server);
   server->dispatch("/api/scan",HTTP_POST,"{}",csrf);
   fake::now=20001;configLoop();expectScanError(server,"timed out");
 }else if(scenario=="scan-empty-success"){
   configBegin();auto* server=WebServer::instance;auto csrf=sessionToken(server);
   server->dispatch("/api/scan",HTTP_POST,"{}",csrf);
   fake::scanCompleteStatus=0;configLoop();auto result=pollScan(server);
   require(result["ready"]==true&&result["running"]==false&&result["ok"]!=false&&result["networks"].size()==0,"empty successful scan not ready");
 }else if(scenario=="scan-retry"){
   configBegin();auto* server=WebServer::instance;auto csrf=sessionToken(server);
   fake::scanStartStatus=WIFI_SCAN_FAILED;server->dispatch("/api/scan",HTTP_POST,"{}",csrf);
   require(server->status==503,"first scan should fail");
   fake::scanStartStatus=WIFI_SCAN_RUNNING;server->dispatch("/api/scan",HTTP_POST,"{}",csrf);
   require(server->status==202,"retry not accepted");
   auto pending=pollScan(server);require(pending["running"]==true&&pending["ready"]==false&&pending["ok"]!=false,"old error leaked into retry");
   server->dispatch("/api/scan",HTTP_POST,"{}",csrf);require(fake::scanCalls==2,"duplicate POST restarted scan");
   fake::scanCompleteStatus=1;fake::scanSSID="fixture-ap";configLoop();auto result=pollScan(server);
   require(result["ready"]==true&&result["networks"].size()==1&&result["networks"][0]["ssid"]=="fixture-ap","retry did not return new scan results");
 }else if(scenario=="scan-stale-results"){
   configBegin();auto* server=WebServer::instance;auto csrf=sessionToken(server);
   server->dispatch("/api/scan",HTTP_POST,"{}",csrf);
   fake::scanCompleteStatus=1;fake::scanSSID="fixture-ap";configLoop();auto result=pollScan(server);
   require(result["ready"]==true&&result["networks"].size()==1,"first scan did not complete");
   fake::scanCompleteStatus=WIFI_SCAN_RUNNING;server->dispatch("/api/scan",HTTP_POST,"{}",csrf);
   auto pending=pollScan(server);require(pending["running"]==true&&pending["ready"]==false&&pending["networks"].size()==0,"new scan exposed prior results");
   fake::scanCompleteStatus=WIFI_SCAN_FAILED;configLoop();expectScanError(server,"failed");
 }else{require(false,"unknown scenario");}
 std::cout<<"PASS "<<scenario<<'\n';
}
