#pragma once
#include "SPI.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <vector>
constexpr int CARD_NONE=0;
#define FILE_READ "r"
#define FILE_WRITE "w"
struct File {
    std::vector<uint8_t>* bytes=nullptr;
    size_t pos=0;
    bool shortWrite=false;
    explicit operator bool() const { return bytes!=nullptr; }
    size_t size() const { return bytes ? bytes->size() : 0; }
    size_t read(uint8_t* p,size_t n) {
        if (!bytes) return 0;
        n=std::min(n,bytes->size()-pos);
        memcpy(p,bytes->data()+pos,n); pos+=n; return n;
    }
    size_t write(const uint8_t* p,size_t n) {
        if (!bytes) return 0;
        if (shortWrite && n) --n;
        bytes->insert(bytes->end(),p,p+n); return n;
    }
    void flush() {}
    void close() { bytes=nullptr; }
};
struct FakeSD {
    std::map<std::string,std::vector<uint8_t>> files;
    bool failWrite=false,failCommit=false;
    bool begin(int,FakeSPI&,int) { return true; }
    int cardType() { return 1; }
    bool exists(const char* p) { return files.count(p); }
    bool mkdir(const char*) { return true; }
    File open(const char* p,const char* mode) {
        if (*mode=='w') { files[p].clear(); return {&files[p],0,failWrite}; }
        auto it=files.find(p);
        return it==files.end()?File{}:File{&it->second,0,false};
    }
    bool remove(const char* p) { return files.erase(p)!=0; }
    bool rename(const char* a,const char* b) {
        if (!files.count(a) || files.count(b) || (failCommit && std::string(a).find(".tmp")!=std::string::npos)) return false;
        files[b]=std::move(files[a]); files.erase(a); return true;
    }
};
inline FakeSD SD;
