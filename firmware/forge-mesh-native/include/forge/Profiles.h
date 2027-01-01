#pragma once
#include "forge/Dashboard.h"
#include <cstddef>
namespace forge {
struct Profile {
    char name[32];
    char shortName[5];
    bool txEnabled;
    bool shareLocation;
};
inline constexpr Profile profileDefaults[] = {
    {"Forge Mesh","Frg",true,false}, {"Forge Mesh","Frg",true,false}
};
bool validProfileName(const char* name, size_t max, bool meshCore);
void loadProfiles(Profile (&profiles)[2]);
bool saveProfiles(const Profile (&profiles)[2]);
}
