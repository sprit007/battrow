// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "horizontal_art.h"
#include <istream>
#include <ostream>
#include <string>
namespace theme_preferences {
// One stable, human-readable key. Invalid, incomplete, or oversized files
// fall back to White and do not affect the battery monitor.
inline horizontal_art::Theme read(std::istream& in){
    char data[64]{};
    in.read(data,sizeof(data));
    const auto n=in.gcount();
    if(n<=0||n>=static_cast<std::streamsize>(sizeof(data))||in.bad())
        return horizontal_art::Theme::White;
    std::string key(data,static_cast<std::size_t>(n));
    if(!key.empty()&&key.back()=='\n')key.pop_back();
    if(!key.empty()&&key.back()=='\r')key.pop_back();
    return horizontal_art::parse_theme(key).value_or(horizontal_art::Theme::White);
}
inline bool write(std::ostream& out,horizontal_art::Theme theme){
    out<<horizontal_art::palette(theme).key<<'\n';
    out.flush();
    return bool(out);
}
}
