#pragma once
class FakeMDNS{public:bool begin(const char*){return true;}};
inline FakeMDNS MDNS;
