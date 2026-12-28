#include "protocol.h"
#include "presence.h"
#include "horizontal_art.h"
#include "theme_preferences.h"
#include "placement_policy.h"
#include <sstream>
#include <cassert>
#include <iostream>
using namespace battery;
int main(){
    auto m=mouse_request();
    assert(m[1]==0x24 && m[3]==0x48 && m.size()==33);
    m[4]=0xd1; m[5]=3; // 977 raw, approx 4030 mV -> 83%
    m[8]=1; m[9]=0xfb; m[10]=7;
    m[1]=Byte(sum(m,2,8)^0x66);
    assert(mouse_reply(m.data(),m.size())==83);
    m[6]=1; assert(!mouse_reply(m.data(),m.size())); m[6]=0;
    m[1]^=1; assert(!mouse_reply(m.data(),m.size()));
    // Original Pegasus Control regression cases.
    assert(mouse_percent(981)==85); assert(mouse_percent(983)==85);
    assert(mouse_percent(984)==86); assert(mouse_percent(998)==92);
    assert(mouse_percent(1019)==100); assert(mouse_percent(1017)==99);
    assert(!mouse_percent(775)); assert(mouse_percent(776)==20);
    assert(!mouse_percent(0)); assert(!mouse_percent(50));
    for(unsigned raw=776;raw<1022;++raw){
        assert(mouse_percent(raw)<=mouse_percent(raw+1));
        assert(mouse_percent(raw+1)<=100);
    }
    auto k=keyboard_request();
    assert(k[19]==0x5d && keyboard_request(true)[19]==0x5e);
    k[1]=0xca; k[5]=73; k[6]=1; k[19]=Byte(sum(k,0,19));
    assert(keyboard_reply(k.data(),k.size())==73);
    k[6]=0x10; k[19]=Byte(sum(k,0,19)); assert(!keyboard_reply(k.data(),k.size()));
    k[6]=1; k[19]=0; assert(!keyboard_reply(k.data(),k.size()));
    assert(!keyboard_reply(k.data(),19));
    PresenceTracker mouse, keyboard;
    assert(mouse.observe(60)==60 && keyboard.observe(91)==91);
    assert(mouse.observe(unavailable)==60);
    assert(mouse.observe(unavailable)==unavailable);
    assert(keyboard.level==91);
    assert(mouse.observe(59)==59);
    assert(mouse.observe(absent)==unavailable);
    assert(mouse.observe(58)==58);
    assert(keyboard.observe(unavailable)==91);
    assert(keyboard.observe(92)==92);
    assert(keyboard.observe(unavailable)==92);
    assert(keyboard.observe(unavailable)==unavailable);
    assert(keyboard.observe(93)==93);
    using horizontal_art::Theme;
    for(int size:{16,20,22,24,32,48,64}){
        for(int kind=0;kind<2;++kind){
            for(int level:{-1,0,9,20,40,58,92,99,100}){
                const auto white=horizontal_art::device_art(kind,size,level,Theme::White);
                assert(white.size()==size_t(size*size));
                unsigned count=0;
                for(auto v:white)count+=(v>>24)>0;
                assert(level<0?count==0:count>0);
                for(const auto& palette:horizontal_art::palettes){
                    const auto art=horizontal_art::device_art(kind,size,level,palette.theme);
                    assert(art.size()==white.size());
                    for(size_t i=0;i<white.size();++i){
                        const auto v=art[i], a=v>>24;
                        assert(a==(white[i]>>24));
                        assert(((v>>16)&255)<=a && ((v>>8)&255)<=a && (v&255)<=a);
                    }
                }
            }
        }
    }
    using horizontal_art::icon_ink;
    using horizontal_art::number_ink;
    const unsigned ids[]={1,2,3,4,6,7,9,13,16,18};
    size_t index=0;
    for(const auto& palette:horizontal_art::palettes){
        assert(static_cast<unsigned>(palette.theme)==ids[index++]);
        assert(horizontal_art::theme_id(static_cast<unsigned>(palette.theme))==palette.theme);
        assert(horizontal_art::parse_theme(palette.key)==palette.theme);
        std::stringstream config;
        assert(theme_preferences::write(config,palette.theme));
        assert(config.str()==std::string(palette.key)+"\n");
        assert(theme_preferences::read(config)==palette.theme);
        std::istringstream crlf(std::string(palette.key)+"\r\n");
        assert(theme_preferences::read(crlf)==palette.theme);
        for(int kind=0;kind<2;++kind){
            assert(icon_ink(kind,58,palette.theme)==palette.icon[kind]);
            assert(number_ink(kind,58,palette.theme)==palette.number[kind]);
            if(palette.theme!=Theme::Mint){
                assert(icon_ink(kind,0,palette.theme)==palette.icon[kind]);
                assert(number_ink(kind,0,palette.theme)==palette.number[kind]);
            }
        }
    }
    assert(index==10);
    for(const auto& invalid:{std::string{},std::string("invalid"),std::string("mint\nwhite"),std::string(128,'a')}){
        std::istringstream config(invalid);
        assert(theme_preferences::read(config)==Theme::White);
    }
    assert(!horizontal_art::theme_id(5));
    assert(!horizontal_art::parse_theme("purple"));
    assert(icon_ink(0,58,Theme::Mint)==0xff70e3a5);
    assert(icon_ink(1,40,Theme::Mint)==0xffffce63);
    assert(number_ink(0,20,Theme::Mint)==0xffff7979);
    assert(icon_ink(0,0,Theme::White)==0xfff5f5f5);
    assert(number_ink(1,0,Theme::White)==0xffffffff);
    assert(icon_ink(1,58,Theme::Cyberpunk)==0xff55e0ef);
    assert(icon_ink(0,58,Theme::Cyberpunk)==0xfff5a9c8);
    assert(icon_ink(1,58,Theme::NorthernLights)==0xffc7b3ff);
    assert(icon_ink(0,58,Theme::NorthernLights)==0xff70e3a5);
    assert(number_ink(1,58,Theme::NorthernLights)==0xffffffff);
    assert(icon_ink(0,58,Theme::FrostedMint)==0xffffffff);
    assert(number_ink(0,58,Theme::FrostedMint)==0xff70e3a5);
    assert(horizontal_art::premultiply(0xff70e3a5,255)==0xff70e3a5);
    assert(horizontal_art::premultiply(0xff70e3a5,0)==0);
    assert(horizontal_art::premultiply(0xff70e3a5,128)==0x80387253);
    assert(horizontal_art::clickable_pixel(0)==0x01000000u);
    assert(horizontal_art::clickable_pixel(0xff70e3a5)==0xff70e3a5u);
    assert(horizontal_art::clickable_pixel(0x80387253)==0x80387253u);
    // Normal legacy tray changes are confirmed after a quarter second.
    horizontal::StableAnchor anchor;
    assert(anchor.observe(2250,false,0)==2250);
    assert(anchor.observe(2200,false,100)==2250);
    assert(anchor.observe(2200,false,349)==2250);
    assert(anchor.observe(2200,false,350)==2200);
    assert(anchor.observe(2250,false,400)==2200);
    assert(anchor.observe(2250,false,650)==2250);
    assert(!horizontal::keep_slot(true,true,2250,2200,false));
    assert(!horizontal::keep_slot(false,true,2200,2250,false));
    assert(horizontal::keep_slot(true,true,2250,2250,false));
    assert(horizontal::reclaim_tray_space(true,true,false,2250,2200,2195,5));
    assert(!horizontal::reclaim_tray_space(true,true,false,2250,2200,2150,5));
    assert(!horizontal::reclaim_tray_space(true,true,false,2200,2250,2245,5));
    assert(!horizontal::reclaim_tray_space(true,true,true,2250,2200,2195,5));
    // A real overflow popup interrupts the debounce. Retained Explorer
    // focus alone does not freeze layout in the Windows caller.
    assert(anchor.observe(2100,false,800)==2250);
    assert(anchor.observe(2100,true,1200)==2250);
    assert(anchor.observe(2100,false,1300)==2250);
    assert(anchor.observe(0,false,1400)==2250);
    assert(anchor.observe(2250,false,1600)==2250);
    assert(anchor.observe(0,false,1800)==2250);
    assert(anchor.observe(0,false,2549)==2250);
    assert(anchor.observe(0,false,2550)==0);
    assert(anchor.observe(2250,false,2600)==2250);
    assert(horizontal::keep_slot(true,true,2100,2250,true));
    assert(horizontal::keep_slot(true,false,0,0,true));
    assert(!horizontal::keep_slot(true,false,0,0,false));
    // UIA-only taskbars: require distinct agreeing scans.
    horizontal::StableGap gap;
    assert(!gap.observe(2250,1,true));
    assert(!gap.observe(2250,1,true));
    assert(gap.observe(2250,2,true));
    assert(!gap.observe(2210,3,true));
    assert(!gap.observe(2230,4,true));
    assert(!gap.observe(2230,5,false));
    assert(!gap.observe(2230,6,true));
    assert(gap.observe(2230,7,true));
    std::cout<<"Protocol, presence, horizontal artwork, theme preference and placement tests passed\n";
}
