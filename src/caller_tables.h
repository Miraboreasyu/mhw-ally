#pragma once

// ============================================================================
//  Compile-Time Verified Exact E8 Call Return-Address Tables (MHW:I 15.23)
// ============================================================================

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace mhw_ally {

constexpr bool IsStrictlySortedU32(const std::uint32_t* arr, std::size_t n) {
    for (std::size_t i = 1; i < n; ++i) {
        if (!(arr[i - 1] < arr[i])) return false;
    }
    return true;
}

// 125 exact return-address RVAs (`call 0x1419A5610 + 5`) where uPlayer::getHmControllerIfMainPlayer
// MUST return nullptr for g_ally.player:
//  - Pure-camera cPlCameraController (+0x1410) & camera cActionController (+0x32D8) callers (55 entries)
//    are now unblocked because Ally owns a live off-screen uMhCamera + initialized cPlCameraController.
//  - Isolates screen filters, CL_player vignette/lights, controller rumble, sMhGUI/sChat/sQuest/save,
//    Yokuryu/hub cam, global sMhCamera/sMhCamera-dependent helpers (0x10A923DU, 0x2034DF2U, 0x2038346U,
//    0x2041C69U, 0x2041EBDU), reticle/fade (0x203C119U), bowgun recoil, DAT_14500DF70 writes, and net packets.
constexpr std::uint32_t kAllyNullHmCtrlRetRvas[] = {
    0x0283C82U, // fn 0x0283C50: UI/stage helper
    0x0286299U, // fn 0x0286270: sMhGUI area helper
    0x0544272U, // fn 0x0544170: sMhGUI pad helper
    0x0B4234BU, // fn 0x0B41F90: vignette/light 0x11a0dd0
    0x0B42732U, // fn 0x0B41F90: vignette/light 0x11a0dd0
    0x0EF6D9DU, // fn 0x0EF6D90: hub substate 0x11947a0
    0x10A923DU, // fn 0x10A9220: cam 0x129f800 (reads global sMhCamera+0x58)
    0x10AA28CU, // fn 0x10AA1A0: cam/GUI
    0x10B299CU, // fn 0x10B2970: status/proj (+0x4EF4)
    0x10BE544U, // fn 0x10BE4F0: cam/GUI
    0x11DFB04U, // fn 0x11DF9A0: chat/cam 0x12a8a20
    0x16BF455U, // fn 0x16BD7B0: net packet 0x119bc60
    0x172DD03U, // fn 0x172DCE0: direct sMhPad poll
    0x1734521U, // fn 0x1734430: hub 0x1194700
    0x1734948U, // fn 0x1734430: cam 0x1194700 -> 0x1296900(+0x1410, 0x66)
    0x1734B70U, // fn 0x1734430: cam 0x1194700 -> 0x1296900(+0x1410, 0x66)
    0x1734E2CU, // fn 0x1734430: cam 0x1194700 -> 0x1296900(+0x1410, 0x66)
    0x1734FB7U, // fn 0x1734EC0: hub 0x1194700
    0x173512FU, // fn 0x1734FF0: hub 0x1194700
    0x1736A4EU, // fn 0x17369D0: net 0x119fce0
    0x173D9EAU, // fn 0x173D990: GUI/chat 0x119f330
    0x1742960U, // fn 0x17428C0: BGM/light 0x11a0dd0
    0x17467F0U, // fn 0x17465D0: hub 0x1194700
    0x1747817U, // fn 0x17477E0: net 0x119fc50
    0x174817DU, // fn 0x1748170: hub 0x11947a0
    0x1754680U, // fn 0x17545D0: global DAT_14500DF70 +0x1050 clobber via 0x11a0720
    0x1754CF5U, // fn 0x17549E0: capture net save/GUI 0x119bf50
    0x17550B8U, // fn 0x17549E0: capture net save/GUI 0x119bf50
    0x17556FCU, // fn 0x1755640: pad vib
    0x1755882U, // fn 0x1755640: pad vib
    0x1757D6CU, // fn 0x1757CC0: net 0x119fce0
    0x1774B10U, // fn 0x1774900: BGM/light 0x11a0dd0
    0x17820ADU, // fn 0x17820A0: hub 0x11947a0
    0x1783C28U, // fn 0x1783BA0: GUI/hub 0x11947a0
    0x1784FA1U, // fn 0x1784EC0: GUI/hub 0x11947a0
    0x1786D51U, // fn 0x1786A80: cam/light +0x4700 0x1195190
    0x1786DFAU, // fn 0x1786A80: cam/light +0x4700 0x1195190
    0x1792B18U, // fn 0x17929D0: hub 0x1194700
    0x17971B5U, // fn 0x1797100: hub 0x11947a0
    0x17A3AA0U, // fn 0x17A3A10: Yokuryu cam +0x3B70=0xC
    0x17A3EF1U, // fn 0x17A3E60: Yokuryu cam +0x3B70=0xC
    0x17AAD7CU, // fn 0x17AAAA0: hub 0x11947a0
    0x17AB2DEU, // fn 0x17AB220: hub 0x11947a0
    0x18BC5A6U, // fn 0x18BC580: GUI/quest
    0x1A43359U, // fn 0x1A42F50: UI chunk_138
    0x1A52B81U, // fn 0x1A52AA0: chat UI
    0x1A52C51U, // fn 0x1A52C10: chat UI
    0x1A8CBC5U, // fn 0x1A8CB40: UI/pad chunk_139
    0x1A8CE3DU, // fn 0x1A8CE20: UI/pad chunk_139
    0x1A8D35DU, // fn 0x1A8D340: UI/pad chunk_139
    0x1A8D39DU, // fn 0x1A8D380: UI/pad chunk_139
    0x1A8D3FAU, // fn 0x1A8D3C0: UI/pad chunk_139
    0x1A8D51DU, // fn 0x1A8D500: UI/pad chunk_139
    0x1A8D652U, // fn 0x1A8D630: pad rumble
    0x1A8D6B3U, // fn 0x1A8D670: pad rumble
    0x1ADEDE5U, // fn 0x1ADECF0: sMhGUI chunk_140
    0x1ADFC6AU, // fn 0x1ADFC50: sMhGUI chunk_140
    0x1AE9BC2U, // fn 0x1AE99C0: sMhGUI chunk_140
    0x1AEA21CU, // fn 0x1AEA0F0: sMhGUI radial item
    0x1AEA2E9U, // fn 0x1AEA0F0: sMhGUI radial item
    0x1AEA333U, // fn 0x1AEA0F0: sMhGUI radial item
    0x1B19A4DU, // fn 0x1B19A30: render/filter chunk_141
    0x1B19B5DU, // fn 0x1B19B40: render/filter chunk_141
    0x1B19C7DU, // fn 0x1B19C60: filter event +0x10d8
    0x1B19D2AU, // fn 0x1B19D00: render/filter chunk_141
    0x1B19DCAU, // fn 0x1B19DA0: render/filter chunk_141
    0x1B28788U, // fn 0x1B28180: GUI/pad chunk_141
    0x1B3CEECU, // fn 0x1B3CE90: sPlayer UI chunk_141
    0x1BC2CC5U, // fn 0x1BC2A90: sMhGUI chunk_143
    0x1CB439AU, // fn 0x1CB4370: enemy UI chunk_146
    0x1CB939CU, // fn 0x1CB92D0: enemy UI chunk_146
    0x1CBE81BU, // fn 0x1CBD470: enemy UI chunk_146
    0x1D5C912U, // fn 0x1D5C8E0: UI chunk_148
    0x1D5CABFU, // fn 0x1D5C8E0: UI chunk_148
    0x1D8DDC4U, // fn 0x1D8DD10: UI chunk_148
    0x1D8E9EDU, // fn 0x1D8E9D0: UI chunk_148
    0x1D8EC70U, // fn 0x1D8EA10: UI chunk_148
    0x1D9EE2DU, // fn 0x1D9EBB0: UI chunk_148
    0x1E249B7U, // fn 0x1E24940: UI chunk_149
    0x1E27166U, // fn 0x1E27140: UI chunk_149
    0x1E2734BU, // fn 0x1E27300: UI chunk_149
    0x1E2B6B7U, // fn 0x1E2B660: UI chunk_149
    0x1E35A97U, // fn 0x1E359E0: UI chunk_149
    0x1E3B415U, // fn 0x1E3B1A0: UI chunk_149
    0x1E508B1U, // fn 0x1E50270: UI chunk_149
    0x1E55D8DU, // fn 0x1E55660: UI chunk_149
    0x1E5DD69U, // fn 0x1E5DD40: cam/UI chunk_150
    0x1E5DE7FU, // fn 0x1E5DE50: cam/UI chunk_150
    0x1E5EA76U, // fn 0x1E5EA50: UI chunk_150
    0x1E5EB4EU, // fn 0x1E5EB20: UI chunk_150
    0x1E5F7EEU, // fn 0x1E5F7C0: UI chunk_150
    0x1ECF59AU, // fn 0x1ECF4D0: uGUIStartMenu::isItemAvailable
    0x1F59E30U, // fn 0x1F59670: net sync
    0x1F5A84FU, // fn 0x1F5A7C0: status 1/3 shuffle bag (+0xAB10) -> use direct local re-roll (0x141F74210)
    0x1F61F23U, // fn 0x1F61E90: hub 0x11947a0
    0x1FB1CA0U, // fn 0x1FB12D0: cam +0x32d8 0x11947a0
    0x2034DF2U, // fn 0x2034C40: skips 0x1411938D0 -> mpCamera null write + sMhCamera + sPlayer+0xB005
    0x2035616U, // fn 0x2035020: uPlayer light 0x11a0dd0
    0x2037B04U, // fn 0x2037AC0: uPlayer::onDead -> skips PlMaster::vft[21] sMhGUI close + global DAT_1451D7340
    0x20380E3U, // fn 0x2037B50: uPlayer::init light 0x11a0dd0
    0x2038346U, // fn 0x2038330: skips PlMaster::vft[22] -> null *(ctrl+0x13d8) & sMhCamera
    0x2039AEEU, // fn 0x20397F0: uPlayer UI/pad
    0x203C119U, // fn 0x203C0E0: aim broadcast 0x11a6aa0
    0x203EAEBU, // fn 0x203EAB0: hub 0x11947a0
    0x203F69EU, // fn 0x203F5F0: hub 0x11947a0
    0x2041C69U, // fn 0x2041C60: reads global sMhCamera
    0x2041EBDU, // fn 0x2041EB0: reads global sMhCamera
    0x2042355U, // fn 0x2042140: uPlayer UI/net/pad
    0x2042C68U, // fn 0x2042140: uPlayer UI/net/pad
    0x2042D50U, // fn 0x2042140: uPlayer UI/net/pad
    0x2042E37U, // fn 0x2042140: uPlayer UI/net/pad
    0x2042E93U, // fn 0x2042140: uPlayer UI/net/pad
    0x2043042U, // fn 0x2042140: uPlayer UI/net/pad
    0x2044180U, // fn 0x2042140: uPlayer UI/net/pad
    0x204422FU, // fn 0x2042140: uPlayer UI/net/pad
    0x20445DEU, // fn 0x20445D0: net packet 0x119fd80
    0x2047FF9U, // fn 0x2047A70: filter/pad 0x11a9ab0
    0x2103F28U, // fn 0x2103EF0: net packet 0x11a02c0
    0x21041AAU, // fn 0x2104030: net packet 0x11a02c0
    0x2127FACU, // fn 0x2127D50: HH bubble net packet 0x11a01d0
    0x21283D9U, // fn 0x21280C0: HH song net packet 0x11a0350
    0x212E4B6U, // fn 0x212DED0: GL WSB net packet 0x11a03f0
    0x2148336U, // fn 0x2147FE0: Bowgun sight recoil
    0x214CFD6U, // fn 0x214BC20: Bowgun fire cam recoil
    0x214D2A1U, // fn 0x214D270: Bowgun sight recoil 2
};
static_assert(IsStrictlySortedU32(kAllyNullHmCtrlRetRvas, std::size(kAllyNullHmCtrlRetRvas)),
              "kAllyNullHmCtrlRetRvas must be strictly sorted");

// 17 exact return-address RVAs (`call 0x141B42DA0 + 5`) where `sPlayer::isMainPlayer(sPl, ally)`
// MUST return 1 even OUTSIDE AllyExecContext (e.g., monster/cloud/shell collision hits triggered
// from non-ally unit ticks).
constexpr std::uint32_t kAllyExternalAllowIsMainRetRvas[] = {
    0x04C6086U, 0x04D3413U, 0x1C38EE6U, 0x1CFC8D9U, 0x20864DBU,
    0x2097377U, 0x20976EEU, 0x20977FEU, 0x20995B5U, 0x20E5B62U,
    0x20E5C65U, 0x20EB3F9U, 0x20EFAE2U, 0x20FE521U, 0x20FE565U,
    0x20FE664U, 0x2104121U,
};
static_assert(IsStrictlySortedU32(kAllyExternalAllowIsMainRetRvas, std::size(kAllyExternalAllowIsMainRetRvas)),
              "kAllyExternalAllowIsMainRetRvas must be strictly sorted");

// 127 exact return-address RVAs (`call 0x141B42DA0 + 5`) audited to ALWAYS return 0 for ally
// even inside AllyExecContext (PlMaster::postCmd double-cmdCtrl::update guard 0x118E3C0U,
// host camera, unguarded lights/BGM/vignette/filters, sTime/sActBtn/sScene/unguarded global writes,
// uPlayer::init/postCreateSetup, slinger HUD 0x1322230 callers, hub/tent/NPC UI, direct host pad/save reads,
// Camp Wingdrake Yokuryu fade/cam/GUI/rumble, Wedge Beetle HUD, and Farcaster fade/GUI).
constexpr std::uint32_t kAllyDenyIsMainRetRvas[] = {
    0x0EED032U, 0x0EED387U, 0x0EEF629U, 0x0EEF8A9U, 0x0EF5B59U,
    0x118E3C0U, 0x1190D42U, 0x11A6D21U, 0x11B2B6CU, 0x11B2F61U,
    0x11B301AU, 0x11B3792U, 0x12190E0U, 0x121EE51U, 0x12597CAU,
    0x1259899U, 0x1259D94U, 0x1259F16U, 0x125A050U, 0x125A1E5U,
    0x125A23EU, 0x125A27DU, 0x125A374U, 0x125A3B5U, 0x125A507U,
    0x125A540U, 0x125AB23U, 0x128ED91U, 0x12F8268U, 0x12FDECDU,
    0x1322A1CU, 0x1323652U, 0x13236D6U, 0x132372CU, 0x1323C5FU,
    0x1323D40U, 0x172C3A8U, 0x172E64AU, 0x172E716U, 0x172EDC3U,
    0x173966FU, 0x173CF19U, 0x1740BD8U, 0x1742947U, 0x17429CEU,
    0x1746779U, 0x17489A8U, 0x174B390U, 0x17542DDU, 0x17543C8U,
    0x175B359U, 0x17637D9U, 0x176397CU, 0x1766257U, 0x17685E4U,
    0x1768636U, 0x1768665U, 0x1769FCFU, 0x17742C9U, 0x1774940U,
    0x177495EU, 0x17749A7U, 0x17749EDU, 0x1774A24U, 0x1774AADU,
    0x1777083U, 0x1783C85U, 0x1786D84U, 0x1786DE0U, 0x1792850U,
    0x1798603U, 0x17A34B1U, 0x17A3A93U, 0x17A3EE4U, 0x17A4979U,
    0x17A63CEU, 0x17A6411U, 0x17A6524U, 0x17A692CU, 0x17A7496U,
    0x17A7586U, 0x17A7652U, 0x17A772CU, 0x17A7945U, 0x17A7A6DU,
    0x17A8062U, 0x17A8917U, 0x17AB239U, 0x17AB2C7U, 0x18908F0U,
    0x1931E19U, 0x1935751U, 0x19390C9U, 0x1939119U, 0x19395F4U,
    0x19A6031U, 0x19A61BBU, 0x1D050D3U, 0x1F5A770U, 0x1F759FEU,
    0x1F75E50U, 0x1F762A3U, 0x1F764CEU, 0x1F778F5U, 0x1F79DC8U,
    0x2037D86U, 0x203802EU, 0x20380BEU, 0x2038151U, 0x2038287U,
    0x203878AU, 0x2039FB5U, 0x203A779U, 0x203A874U, 0x203C7A6U,
    0x204177BU, 0x20417B6U, 0x20423CCU, 0x20425C7U, 0x2042680U,
    0x2042887U, 0x2042E2BU, 0x2045EC3U, 0x204700FU, 0x204D4F0U,
    0x210E923U, 0x21181C7U,
};
static_assert(IsStrictlySortedU32(kAllyDenyIsMainRetRvas, std::size(kAllyDenyIsMainRetRvas)),
              "kAllyDenyIsMainRetRvas must be strictly sorted");

// 8 exact return-address RVAs (`call 0x141B8DBB0 + 5`) where `sUserData::getSelectedSave`
// returns Ally's sparse shadow control-profile save page (`+0x140000`) in non-mirror custom profile mode:
//  - 0x118E023U (0x14118DFC0), 0x1742CB7U (0x141742C60), 0x1788F5AU (0x141788D70): action-start facing (+0x1403EB)
//  - 0x1230BFCU, 0x12311ECU, 0x1231C83U (0x141230BB0 CmdCtrl::update): R-stick cam (+0x1403DD), Directional Type 1/2 (+0x1403F1), R1 shortcut (+0x1403DA)
//  - 0x17C1328U (0x1417C1290 mount move): Directional Type 1/2 (+0x1403F1)
//  - 0x203D2DBU (0x14203D000 aim/claw target): slingerAimAssist (+0x1403EE)
constexpr std::uint32_t kAllyCtrlSaveRetRvas[] = {
    0x118E023U,
    0x1230BFCU,
    0x12311ECU,
    0x1231C83U,
    0x1742CB7U,
    0x1788F5AU,
    0x17C1328U,
    0x203D2DBU,
};
static_assert(IsStrictlySortedU32(kAllyCtrlSaveRetRvas, std::size(kAllyCtrlSaveRetRvas)),
              "kAllyCtrlSaveRetRvas must be strictly sorted");

template <std::size_t N>
inline bool ContainsSortedRetRva(const std::uint32_t (&arr)[N], std::uintptr_t callerRva) {
    if (callerRva > 0xFFFFFFFFULL) return false;
    return std::binary_search(arr, arr + N, static_cast<std::uint32_t>(callerRva));
}

} // namespace mhw_ally
