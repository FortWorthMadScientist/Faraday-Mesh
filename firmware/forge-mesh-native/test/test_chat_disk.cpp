#include "forge/ChatArchive.h"
#include <Arduino.h>
#include <SD.h>
#include <cassert>
#include <cstring>
using namespace forge;
int main() {
    RoomChat a,b;
    assert(a.append("first"));
    assert(saveDiskChat(Network::MeshCore,"#room",a));
    assert(loadDiskChat(Network::MeshCore,"#room",b) && b.count==1);
    assert(a.append("second"));
    SD.failWrite=true;
    assert(!saveDiskChat(Network::MeshCore,"#room",a));
    SD.failWrite=false;
    assert(loadDiskChat(Network::MeshCore,"#room",b) && b.count==1);
    assert(saveDiskChat(Network::MeshCore,"#room",a));
    std::string path;
    for (auto& item:SD.files) if (item.first.find(".bin",item.first.size()-4)!=std::string::npos) path=item.first;
    assert(!path.empty());
    SD.files[path+".tmp"]={1,2,3};
    assert(saveDiskChat(Network::MeshCore,"#room",a));
    assert(SD.files.count(path+".tmp.bad"));
    assert(a.append("third"));
    SD.failCommit=true;
    assert(!saveDiskChat(Network::MeshCore,"#room",a));
    SD.failCommit=false;
    assert(loadDiskChat(Network::MeshCore,"#room",b) && b.count==3);
    removeDiskChat(Network::MeshCore,"#room");
    assert(!loadDiskChat(Network::MeshCore,"#room",b));
}
