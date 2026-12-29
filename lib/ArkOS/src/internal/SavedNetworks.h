#pragma once
namespace Ark { namespace SavedNetworks {
bool save(const char* ssid,const char* pass);
bool load(unsigned slot,char* ssid,char* pass);
bool clear();
} }
