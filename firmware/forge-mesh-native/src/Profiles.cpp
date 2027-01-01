#include "forge/Profiles.h"
#include <cstring>
namespace forge {
bool validProfileName(const char* s, size_t max, bool core) {
    if (!s || !*s || strlen(s)>max) return false;
    for (; *s; ++s) {
        unsigned char c=*s;
        if (c<32 || c>126 || (core && strchr("[]\\:,?*",c))) return false;
    }
    return true;
}
}
