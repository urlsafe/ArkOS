#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------------
// Aurora palette - RGB565 colours and colour helpers
// ---------------------------------------------------------------------------
namespace Ark {
namespace Color {

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3));
}

// Base
constexpr uint16_t Black      = 0x0000;
constexpr uint16_t White      = 0xFFFF;
constexpr uint16_t Void       = rgb(4, 7, 18);

// Brand accents
constexpr uint16_t Cyan       = rgb(34, 211, 238);   // #22D3EE
constexpr uint16_t CyanLight  = rgb(103, 232, 249);  // #67E8F9
constexpr uint16_t Sky        = rgb(56, 189, 248);   // #38BDF8
constexpr uint16_t Blue       = rgb(59, 130, 246);   // #3B82F6
constexpr uint16_t Indigo     = rgb(99, 102, 241);   // #6366F1
constexpr uint16_t Violet     = rgb(139, 92, 246);   // #8B5CF6
constexpr uint16_t VioletLight= rgb(167, 139, 250);  // #A78BFA
constexpr uint16_t Fuchsia    = rgb(217, 70, 239);   // #D946EF
constexpr uint16_t Emerald    = rgb(52, 211, 153);   // #34D399
constexpr uint16_t Teal       = rgb(45, 212, 191);   // #2DD4BF
constexpr uint16_t Amber      = rgb(251, 191, 36);   // #FBBF24
constexpr uint16_t Orange     = rgb(249, 115, 22);   // #F97316
constexpr uint16_t Rose       = rgb(244, 63, 94);    // #F43F5E
constexpr uint16_t RoseDark   = rgb(225, 29, 72);    // #E11D48

// Text
constexpr uint16_t TextHi     = rgb(242, 246, 255);  // #F2F6FF
constexpr uint16_t TextMid    = rgb(190, 203, 232);  // #BECBE8
constexpr uint16_t TextMuted  = rgb(132, 148, 188);  // #8494BC
constexpr uint16_t TextDim    = rgb(92, 106, 146);   // #5C6A92

// Boot screen
constexpr uint16_t BootTop    = rgb(5, 8, 22);       // #050816
constexpr uint16_t BootBottom = rgb(11, 17, 46);     // #0B112E
constexpr uint16_t BootTrack  = rgb(27, 39, 80);     // #1B2750

// Panel
constexpr uint16_t PanelTop   = rgb(15, 23, 54);     // #0F1736
constexpr uint16_t PanelBot   = rgb(8, 13, 31);      // #080D1F
constexpr uint16_t PanelEdge  = rgb(38, 55, 103);    // #263767
constexpr uint16_t PanelShadow= rgb(3, 5, 13);
constexpr uint16_t PanelSplit = rgb(34, 49, 94);     // #22315E
constexpr uint16_t ChipBg     = rgb(18, 29, 66);     // #121D42
constexpr uint16_t ChipEdge   = rgb(40, 57, 108);    // #28396C
constexpr uint16_t GearIdle   = rgb(24, 36, 75);     // #18244B
constexpr uint16_t GearIdleHi = rgb(44, 61, 114);    // #2C3D72
constexpr uint16_t GearDown   = rgb(34, 52, 106);    // #22346A

// Window (Settings)
constexpr uint16_t WinTitle   = rgb(30, 48, 104);    // #1E3068
constexpr uint16_t WinTitleLo = rgb(20, 33, 76);     // #14214C
constexpr uint16_t WinBodyTop = rgb(16, 27, 60);     // #101B3C
constexpr uint16_t WinBodyBot = rgb(10, 16, 36);     // #0A1024
constexpr uint16_t WinEdge    = rgb(52, 72, 132);    // #344884
constexpr uint16_t WinEdgeDim = rgb(34, 50, 98);     // #223262
constexpr uint16_t WinCard    = rgb(9, 15, 34);      // #090F22
constexpr uint16_t WinCardEdge= rgb(32, 48, 96);     // #203060
constexpr uint16_t WinSeparator = rgb(44, 63, 120);  // #2C3F78
constexpr uint16_t CloseIdle  = rgb(27, 42, 85);     // #1B2A55
constexpr uint16_t CloseEdge  = rgb(54, 75, 132);    // #364B84

// Toast
constexpr uint16_t ToastBg    = rgb(17, 28, 62);     // #111C3E
constexpr uint16_t ToastEdge  = rgb(50, 70, 128);    // #324680

// Wallpaper
constexpr uint16_t WallBase   = rgb(8, 13, 36);      // rough average, used as AA text bg

}  // namespace Color
}  // namespace Ark
