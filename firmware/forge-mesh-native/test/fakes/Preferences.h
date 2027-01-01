#pragma once
#include <map>
#include <string>
#include <vector>
#include <cstring>
#include <cstdio>
class Preferences {
public:
    inline static std::map<std::string,std::vector<unsigned char>> data;
    inline static bool failWrite=false;
    std::string prefix;
    bool begin(const char* name,bool readOnly=false) {
        prefix=std::string(name)+"/";
        if (readOnly) {
            bool exists=false;
            for (auto& e:data) if (e.first.compare(0,prefix.size(),prefix)==0) exists=true;
            if (!exists) { prefix.clear(); return false; }
        }
        return true;
    }
    void end() { prefix.clear(); }
    size_t getBytesLength(const char* key) {
        auto i=data.find(prefix+key); return i==data.end()?0:i->second.size();
    }
    size_t getBytes(const char* key,void* out,size_t cap) {
        auto i=data.find(prefix+key);
        if (i==data.end() || i->second.size()>cap) return 0;
        memcpy(out,i->second.data(),i->second.size()); return i->second.size();
    }
    size_t putBytes(const char* key,const void* p,size_t n) {
        if (failWrite) return 0;
        const auto* b=static_cast<const unsigned char*>(p);
        data[prefix+key]={b,b+n}; return n;
    }
    bool remove(const char* key) { return data.erase(prefix+key)!=0; }
};
