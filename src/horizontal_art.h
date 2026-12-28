// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>
#include <string_view>
#include <array>
#include <optional>
namespace horizontal_art {
// Stable IDs match the original selection list, even if menu order changes.
enum class Theme : unsigned { White=1, Mint=2, Arctic=3, Cyan=4, Rose=6, Amber=7,
                              Lime=9, FrostedMint=13, Cyberpunk=16, NorthernLights=18 };
struct Palette {
    Theme theme;
    std::string_view key;
    const wchar_t* name;
    // order: mouse, keyboard; each has independent outline and numeral inks.
    std::array<std::uint32_t,2> icon;
    std::array<std::uint32_t,2> number;
};
constexpr std::array<Palette,10> palettes{{
    {Theme::White,"white",L"White",{{0xfff5f5f5,0xfff5f5f5}},{{0xffffffff,0xffffffff}}},
    {Theme::Mint,"mint",L"Mint Green",{{0xff70e3a5,0xff70e3a5}},{{0xff70e3a5,0xff70e3a5}}},
    {Theme::Arctic,"arctic-blue",L"Arctic Blue",{{0xffa8d8ff,0xffa8d8ff}},{{0xffa8d8ff,0xffa8d8ff}}},
    {Theme::Cyan,"electric-cyan",L"Electric Cyan",{{0xff55e0ef,0xff55e0ef}},{{0xff55e0ef,0xff55e0ef}}},
    {Theme::Rose,"rose-pink",L"Rose Pink",{{0xfff5a9c8,0xfff5a9c8}},{{0xfff5a9c8,0xfff5a9c8}}},
    {Theme::Amber,"golden-amber",L"Golden Amber",{{0xffffd078,0xffffd078}},{{0xffffd078,0xffffd078}}},
    {Theme::Lime,"lime",L"Lime",{{0xffc0ea80,0xffc0ea80}},{{0xffc0ea80,0xffc0ea80}}},
    {Theme::FrostedMint,"frosted-mint",L"Frosted Mint",{{0xffffffff,0xffffffff}},{{0xff70e3a5,0xff70e3a5}}},
    {Theme::Cyberpunk,"cyberpunk",L"Cyberpunk",{{0xfff5a9c8,0xff55e0ef}},{{0xfff5a9c8,0xff55e0ef}}},
    {Theme::NorthernLights,"northern-lights",L"Northern Lights",{{0xff70e3a5,0xffc7b3ff}},{{0xffffffff,0xffffffff}}}
}};
inline const Palette& palette(Theme theme){
    for(const auto& p:palettes)if(p.theme==theme)return p;
    return palettes[0];
}
inline std::optional<Theme> parse_theme(std::string_view key){
    for(const auto& p:palettes)if(p.key==key)return p.theme;
    return std::nullopt;
}
inline std::optional<Theme> theme_id(unsigned id){
    for(const auto& p:palettes)if(static_cast<unsigned>(p.theme)==id)return p.theme;
    return std::nullopt;
}
using Pixels=std::vector<std::uint32_t>;
// Match the real tray size. All geometry uses a 32-unit coordinate system;
// rasterization integrates subpixel coverage directly into the requested size.
struct Canvas {
    int size;
    static constexpr int aa=4;
    int n;
    Pixels p;
    explicit Canvas(int s):size(s),n(s*aa),p(n*n,0){}
    void rounded(double x,double y,double w,double h,double r,std::uint32_t c){
        for(int yy=0;yy<n;++yy){
            double py=(yy+.5)*32./n;
            if(py<y||py>=y+h)continue;
            for(int xx=0;xx<n;++xx){
                double px=(xx+.5)*32./n;
                if(px<x||px>=x+w)continue;
                double dx=std::max({x+r-px,px-(x+w-r),0.});
                double dy=std::max({y+r-py,py-(y+h-r),0.});
                if(dx*dx+dy*dy<=r*r)p[yy*n+xx]=c;
            }
        }
    }
    void rect(double x,double y,double w,double h,std::uint32_t c){rounded(x,y,w,h,0.,c);}
    void stroke(double x,double y,double w,double h,double r,double t,std::uint32_t c){
        rounded(x,y,w,h,r,c);
        rounded(x+t,y+t,w-2*t,h-2*t,std::max(0.,r-t),0);
    }
    Pixels finish() const {
        Pixels out(size*size,0);
        for(int y=0;y<size;++y)for(int x=0;x<size;++x){
            unsigned a=0,r=0,g=0,b=0;
            for(int yy=0;yy<aa;++yy)for(int xx=0;xx<aa;++xx){
                auto v=p[(y*aa+yy)*n+x*aa+xx];auto c=v>>24;
                a+=c;r+=(((v>>16)&255)*c+127)/255;g+=(((v>>8)&255)*c+127)/255;b+=((v&255)*c+127)/255;
            }
            constexpr auto d=aa*aa;
            out[y*size+x]=(((a+d/2)/d)<<24)|(((r+d/2)/d)<<16)|(((g+d/2)/d)<<8)|((b+d/2)/d);
        }
        return out;
    }
};
// Keep the two approved themes unchanged. The new themes are fixed palettes
// matching the preview, not additional battery-dependent color changes.
inline std::uint32_t icon_ink(int kind,int level,Theme theme){
    if(theme==Theme::Mint && level<=40)return level<=20?0xffff7979:0xffffce63;
    return palette(theme).icon[kind==1?1:0];
}
inline std::uint32_t number_ink(int kind,int level,Theme theme){
    if(theme==Theme::Mint && level<=40)return level<=20?0xffff7979:0xffffce63;
    return palette(theme).number[kind==1?1:0];
}
inline std::uint32_t premultiply(std::uint32_t color,unsigned alpha){
    auto c=[&](int shift){return (((color>>shift)&255u)*alpha+127)/255;};
    return (alpha<<24)|(c(16)<<16)|(c(8)<<8)|c(0);
}
// Layered Windows route alpha-zero pixels to the window behind them.
// One alpha step keeps empty space visually transparent but hit-testable.
inline std::uint32_t clickable_pixel(std::uint32_t pixel){
    return (pixel>>24)?pixel:0x01000000u;
}
inline Pixels device_art(int kind,int size,int level,Theme theme){
    Canvas p(size);
    if(level<0)return p.finish();
    const auto color=icon_ink(kind,level,theme);
    if(kind==0){
        p.stroke(8,2,16,28,7,2.1,color);
        p.rounded(15,3,2,10,1,color);
    }else{
        p.stroke(1,7,30,18,3,2,color);
        for(int y=12;y<=16;y+=4)for(int x=5;x<=25;x+=5)p.rect(x,y,2.5,2,color);
        p.rounded(10,21,12,1.5,.6,color);
    }
    return p.finish();
}
}
