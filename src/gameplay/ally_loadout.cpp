#include "mhw_ally/gameplay/ally_loadout.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/hooks/player_combat_rvas.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"
#include "mhw_ally/core/log.h"
#include "mhw_ally/core/player_context.h"

#include <array>
#include <cstring>
#include <utility>

namespace mhw_ally {
namespace {

constexpr std::uint32_t kLayeredArmorCount = 0x2F0U;
constexpr std::uint32_t kKinsectCount = 0xC9U;
thread_local const MhwAllyLoadoutSpec* g_ticket_loadout = nullptr;

const void* GetKinsectData(std::uint32_t id) {
    using GetKinsect = const void*(__fastcall*)(std::uint32_t);
    return id < kKinsectCount ? EngineFn<GetKinsect>(g_base, kRvaFnGetKinsectById)(id) : nullptr;
}

std::int32_t LayeredModelId(std::int32_t id, std::size_t slot) {
    if (id < 0 || static_cast<std::uint32_t>(id) >= kLayeredArmorCount) return -1;
    const auto* group = EngineFn<FnLayeredArmorGetEntry_t>(g_base, kRvaFnLayeredArmorGetEntry)(
        static_cast<std::uint32_t>(id));
    const auto* piece = group ? CRefAt<const void*>(group, 0x18U + slot * 8U) : nullptr;
    return piece ? CRefAt<std::uint16_t>(piece, 0x1EU) : -1;
}

void ApplyHostMySetToCreateInfo(void* ci, const void* save, const void* entry,
                                const std::uint8_t* wpWork, std::int32_t mySetIdx) {
    const auto* equipBox = reinterpret_cast<const std::uint8_t*>(save) + kOffSaveEquipBox;

    // Weapon core fields
    const std::uint32_t wpType = CRefAt<std::uint32_t>(wpWork, 0x20U);
    const std::uint32_t wpId   = CRefAt<std::uint32_t>(wpWork, 0x24U);
    RefAt<std::uint32_t>(ci, kOffCreateInfoWpType) = wpType;
    RefAt<std::uint32_t>(ci, kOffCreateInfoWpId)   = wpId;

    for (std::size_t j = 0; j < 3U; ++j) {
        RefAt<std::int32_t>(ci, kOffCreateInfoWpDecos + j * 4U) =
            CRefAt<std::int32_t>(entry, 0x130U + j * 4U);
    }

    if (wpType == 10U) {
        // Insect Glaive: MySet +0x19C holds Kinsect boxIdx in cEquipWork
        for (std::size_t m = 0; m < 5U; ++m) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoWpCustomMods + m * 4U) = 0xFFFFFFFFU;
        }
        const std::uint32_t kinBoxIdx = CRefAt<std::uint32_t>(entry, 0x19CU);
        if (kinBoxIdx < kMaxEquipBoxSlots) {
            const auto* kinWork = equipBox + static_cast<std::size_t>(kinBoxIdx) * kSizeCEquipWork;
            const auto* data = CRefAt<std::int32_t>(kinWork, 0x18U) == 4 ?
                GetKinsectData(CRefAt<std::uint32_t>(kinWork, 0x24U)) : nullptr;
            if (data) {
                RefAt<std::uint32_t>(ci, kOffCreateInfoWpCustomMods + 0U) =
                    CRefAt<std::uint16_t>(data, 0x1CU);
                const std::int32_t kinElem = CRefAt<std::int32_t>(kinWork, 0x3CU);
                RefAt<std::uint32_t>(ci, kOffCreateInfoWpCustomMods + 4U) =
                    (kinElem >= 0 && kinElem < 10) ? static_cast<std::uint32_t>(kinElem) : 0U;
            }
        }
    } else {
        for (std::size_t m = 0; m < 5U; ++m) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoWpCustomMods + m * 4U) =
                CRefAt<std::uint32_t>(entry, 0x19CU + m * 4U);
        }
    }

    for (std::size_t s = 0; s < 3U; ++s) {
        RefAt<std::uint32_t>(ci, kOffCreateInfoHrAugments + s * 4U) =
            CRefAt<std::uint32_t>(wpWork, 0x50U + s * 4U);
    }
    std::memcpy(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoMrAugments, wpWork + 0x68U, 8U);
    std::memcpy(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoCustomUpgrades, wpWork + 0x7AU, 12U);
    RefAt<std::int32_t>(ci, kOffCreateInfoLayeredWpBase) =
        static_cast<std::int32_t>(CRefAt<std::int16_t>(wpWork, 0x86U));
    RefAt<std::int32_t>(ci, kOffCreateInfoLayeredWpParts) =
        static_cast<std::int32_t>(CRefAt<std::int16_t>(wpWork, 0x88U));
    std::memcpy(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoSafiAwakenings, wpWork + 0x8AU, 12U);
    std::memset(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoSafiSetSkillId, 0, 20U);
    RefAt<std::uint32_t>(ci, kOffCreateInfoSafiSetSkillId) =
        EngineFn<FnSafiComputeSetSkillId_t>(g_base, kRvaFnSafiComputeSetSkillId)(wpWork);
    RefAt<std::int32_t>(ci, kOffCreateInfoPendantId) = CRefAt<std::int32_t>(entry, 0x2A8U);

    // Armor (slots 1..5 -> indices 0..4) & Charm (slot 6 -> index 5)
    std::uint32_t augMask = 0U;
    for (std::size_t a = 0; a < 6U; ++a) {
        const std::size_t slot = a + 1U;
        const std::uint32_t boxIdx = CRefAt<std::uint32_t>(entry, 0x10CU + slot * 4U);
        bool validPiece = false;
        if (boxIdx < kMaxEquipBoxSlots) {
            const auto* armWork = equipBox + static_cast<std::size_t>(boxIdx) * kSizeCEquipWork;
            const std::int32_t eqType = CRefAt<std::int32_t>(armWork, 0x18U);
            validPiece = (a < 5U) ? (eqType == 0) : (eqType == 2 || eqType == 0);
            if (validPiece) {
                RefAt<std::uint32_t>(ci, kOffCreateInfoArmorIds + a * 4U) =
                    CRefAt<std::uint32_t>(armWork, 0x24U);
                RefAt<std::uint32_t>(ci, kOffCreateInfoArmorLevels + a * 4U) =
                    CRefAt<std::uint32_t>(armWork, 0x28U);
                if (CRefAt<std::uint32_t>(armWork, 0x50U) != 0U ||
                    CRefAt<std::uint32_t>(armWork, 0x54U) != 0U ||
                    CRefAt<std::uint32_t>(armWork, 0x58U) != 0U) {
                    augMask |= (1U << a);
                }
            }
        }
        if (!validPiece) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoArmorIds + a * 4U)    = 0xFFFFFFFFU;
            RefAt<std::uint32_t>(ci, kOffCreateInfoArmorLevels + a * 4U) = 0U;
        }
        for (std::size_t j = 0; j < 3U; ++j) {
            RefAt<std::int32_t>(ci, kOffCreateInfoArmorDecos + (a * 3U + j) * 4U) =
                validPiece ? CRefAt<std::int32_t>(entry, 0x130U + slot * 12U + j * 4U) : -1;
        }
    }
    RefAt<std::uint32_t>(ci, kOffCreateInfoArmorAugMask) = augMask;

    // Layered armor (entry + 0x270[6]) -> cLayeredArmorGroup* (+0x18 + i*8 -> piecePtr -> +0x1E u16 modelId)
    for (std::size_t i = 0; i < 6U; ++i) {
        const std::int32_t layId = CRefAt<std::int32_t>(entry, 0x270U + i * 4U);
        RefAt<std::int32_t>(ci, kOffCreateInfoLayeredArmorIds + i * 4U) = LayeredModelId(layId, i);
    }

    // Specialized Tools / Mantles (entry + 0x128[2], decos at slots 7 & 8)
    auto mantleIsPlus = EngineFn<FnMantleIsPlus_t>(g_base, kRvaFnMantleIsPlus);
    for (std::size_t m = 0; m < 2U; ++m) {
        const std::int32_t rawToolId = CRefAt<std::int32_t>(entry, 0x128U + m * 4U);
        const std::int32_t toolId = (rawToolId >= 0 && rawToolId < 128) ? rawToolId : -1;
        RefAt<std::int32_t>(ci, kOffCreateInfoMantleIds + m * 4U) = toolId;
        RefAt<std::uint8_t>(ci, kOffCreateInfoMantleIsPlus + m) =
            (toolId >= 0) ? (mantleIsPlus(toolId) != 0U ? 1U : 0U) : 0U;
        const std::size_t slot = 7U + m;
        for (std::size_t j = 0; j < 3U; ++j) {
            RefAt<std::int32_t>(ci, kOffCreateInfoMantleDecos + (m * 3U + j) * 4U) =
                (toolId >= 0) ? CRefAt<std::int32_t>(entry, 0x130U + slot * 12U + j * 4U) : -1;
        }
    }

    Logf("[LOADOUT] Built Ally CreateInfo from Host MySet #%d (wpType=%u, wpId=%u).",
         mySetIdx, static_cast<unsigned>(wpType), static_cast<unsigned>(wpId));
}

void ApplyCustomSpecToCreateInfo(void* ci, const MhwAllyLoadoutSpec& spec) {
    if (!ci) return;

    if ((spec.flags & MHW_ALLY_LOADOUT_FLAG_WEAPON) != 0U) {
        if (spec.wpType <= 13U) {
            if (spec.wpType != CRefAt<std::uint32_t>(ci, kOffCreateInfoWpType)) {
                RefAt<std::int32_t>(ci, kOffCreateInfoLayeredWpBase) = -1;
                RefAt<std::int32_t>(ci, kOffCreateInfoLayeredWpParts) = -1;
            }
            RefAt<std::uint32_t>(ci, kOffCreateInfoWpType) = spec.wpType;
            RefAt<std::uint32_t>(ci, kOffCreateInfoWpId)   = spec.wpId;
        }
        for (std::size_t j = 0; j < 3U; ++j) {
            RefAt<std::int32_t>(ci, kOffCreateInfoWpDecos + j * 4U) = spec.wpDecos[j];
        }
        for (std::size_t m = 0; m < 5U; ++m) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoWpCustomMods + m * 4U) = spec.wpCustomMods[m];
        }
        for (std::size_t s = 0; s < 3U; ++s) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoHrAugments + s * 4U) = spec.hrAugments[s];
        }
        std::memcpy(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoMrAugments, spec.mrAugmentLevels, 8U);
        std::memcpy(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoCustomUpgrades, spec.customUpgradeSteps, 12U);
        std::memcpy(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoSafiAwakenings, spec.safiAwakenings, 12U);
        std::memset(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoSafiSetSkillId, 0, 20U);

        std::uint32_t safiSetSkill = spec.safiSetSkillId;
        if (safiSetSkill == 0U) {
            alignas(8) std::uint8_t tmpWork[kSizeCEquipWork]{};
            RefAt<std::int32_t>(tmpWork, 0x18U)  = 1; // mEquipType = Weapon (required by 0x140B1BF70)
            RefAt<std::uint32_t>(tmpWork, 0x20U) = CRefAt<std::uint32_t>(ci, kOffCreateInfoWpType);
            RefAt<std::uint32_t>(tmpWork, 0x24U) = CRefAt<std::uint32_t>(ci, kOffCreateInfoWpId);
            std::memcpy(tmpWork + 0x8AU, spec.safiAwakenings, 12U);
            safiSetSkill = EngineFn<FnSafiComputeSetSkillId_t>(g_base, kRvaFnSafiComputeSetSkillId)(tmpWork);
        }
        RefAt<std::uint32_t>(ci, kOffCreateInfoSafiSetSkillId) = safiSetSkill;
        if (spec.layeredWpBase >= -1) {
            RefAt<std::int32_t>(ci, kOffCreateInfoLayeredWpBase) = spec.layeredWpBase;
        }
        if (spec.layeredWpParts >= -1) {
            RefAt<std::int32_t>(ci, kOffCreateInfoLayeredWpParts) = spec.layeredWpParts;
        }
        if (spec.pendantId >= -1) {
            RefAt<std::int32_t>(ci, kOffCreateInfoPendantId) = spec.pendantId;
        }
    }

    if ((spec.flags & MHW_ALLY_LOADOUT_FLAG_ARMOR) != 0U) {
        for (std::size_t a = 0; a < 6U; ++a) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoArmorIds + a * 4U)    = spec.armorIds[a];
            RefAt<std::uint32_t>(ci, kOffCreateInfoArmorLevels + a * 4U) = spec.armorLevels[a];
            for (std::size_t j = 0; j < 3U; ++j) {
                RefAt<std::int32_t>(ci, kOffCreateInfoArmorDecos + (a * 3U + j) * 4U) = spec.armorDecos[a][j];
            }
        }
        RefAt<std::uint32_t>(ci, kOffCreateInfoArmorAugMask) = spec.armorAugmentMask & 0x3FU;
    }

    if ((spec.flags & MHW_ALLY_LOADOUT_FLAG_LAYERED_ARMOR) != 0U) {
        const bool explicitSaveIds = (spec.flags & MHW_ALLY_LOADOUT_FLAG_LAYERED_SAVE_IDS) != 0U;
        for (std::size_t i = 0; i < 6U; ++i) {
            const auto raw = static_cast<std::int32_t>(spec.layeredArmorIds[i]);
            std::int32_t modelId = -1;
            if (raw >= 0) {
                if (explicitSaveIds) {
                    modelId = LayeredModelId(raw, i);
                } else {
                    modelId = raw;
                }
            }
            RefAt<std::int32_t>(ci, kOffCreateInfoLayeredArmorIds + i * 4U) = modelId;
        }
    }

    if ((spec.flags & MHW_ALLY_LOADOUT_FLAG_MANTLES) != 0U) {
        for (std::size_t m = 0; m < 2U; ++m) {
            const std::int32_t toolId = (spec.mantleIds[m] >= 0 && spec.mantleIds[m] < 128)
                                            ? spec.mantleIds[m]
                                            : -1;
            RefAt<std::int32_t>(ci, kOffCreateInfoMantleIds + m * 4U) = toolId;
            RefAt<std::uint8_t>(ci, kOffCreateInfoMantleIsPlus + m) =
                (toolId >= 0 && spec.mantleIsPlus[m] != 0U) ? 1U : 0U;
            for (std::size_t j = 0; j < 3U; ++j) {
                RefAt<std::int32_t>(ci, kOffCreateInfoMantleDecos + (m * 3U + j) * 4U) =
                    (toolId >= 0) ? spec.mantleDecos[m][j] : -1;
            }
        }
    }

    Logf("[LOADOUT] Built Ally CreateInfo from CustomFields (flags=0x%X, wpType=%u, wpId=%u).",
         static_cast<unsigned>(spec.flags),
         static_cast<unsigned>(CRefAt<std::uint32_t>(ci, kOffCreateInfoWpType)),
         static_cast<unsigned>(CRefAt<std::uint32_t>(ci, kOffCreateInfoWpId)));
}

constexpr std::size_t kEquipArenaFirst = kMaxEquipBoxSlots;
constexpr std::size_t kEquipBoxCount = kEquipArenaFirst + 10U;
constexpr std::size_t kArmorPieceCount = 6U;
constexpr std::size_t kMantleCount = 2U;
constexpr std::size_t kPigmentSize = 0x20U;

const std::uint8_t* EquipWork(const void* save, std::uint32_t index) {
    if (index >= kEquipBoxCount) return nullptr;
    return static_cast<const std::uint8_t*>(save) + kOffSaveEquipBox + index * kSizeCEquipWork;
}

std::uint32_t ActiveEquipIndex(const void* save, std::uint32_t slot) {
    using GetIndex = std::uint32_t(__fastcall*)(const void*, std::uint32_t);
    return EngineFn<GetIndex>(g_base, kRvaFnActiveEquipBoxIndex)(save, slot);
}

void CopyEquipWork(void* dst, const void* src) {
    if (!src) {
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnEquipWorkCtor)(dst);
        return;
    }
    auto* out = static_cast<std::uint8_t*>(dst);
    const auto* in = static_cast<const std::uint8_t*>(src);
    std::memcpy(out + 8U, in + 8U, 8U);
    std::memcpy(out + 0x18U, in + 0x18U, 0x7EU);
}

void SetCreateInfoPigments(void* ci, const void* save) {
    auto& pigment = RefAt<std::uint32_t>(ci, kOffCreateInfoPigmentMask);
    auto& rainbow = RefAt<std::uint32_t>(ci, kOffCreateInfoRainbowMask);
    pigment = rainbow = 0U;
    for (std::size_t i = 0U; i < kArmorPieceCount; ++i) {
        auto& color = RefAt<std::array<float, 4>>(ci, kOffCreateInfoArmorColors + i * 16U);
        color.fill(1.0f);
        if (i == 5U || CRefAt<std::int32_t>(ci, kOffCreateInfoArmorIds + i * 4U) < 0) continue;
        const bool layered = CRefAt<std::int32_t>(ci, kOffCreateInfoLayeredArmorIds + i * 4U) >= 0;
        const auto offset = layered ? kOffSaveLayeredPigment : kOffSaveArmorPigment;
        const auto bit = 1U << i;
        if ((CRefAt<std::uint32_t>(save, offset + 4U) & bit) != 0U) rainbow |= bit;
        if ((CRefAt<std::uint32_t>(save, offset) & bit) == 0U) continue;
        pigment |= bit;
        const auto rgba = CRefAt<std::uint32_t>(save, offset + 8U + i * 4U);
        for (std::size_t c = 0U; c < color.size(); ++c) {
            color[c] = static_cast<float>((rgba >> (c * 8U)) & 0xFFU) / 255.0f;
        }
    }
}

std::int32_t ResolveLayeredSaveId(std::int32_t preferred, std::int32_t model, std::size_t slot) {
    if (model < 0) return -1;
    if (LayeredModelId(preferred, slot) == model) return preferred;
    for (std::int32_t id = 0; id < static_cast<std::int32_t>(kLayeredArmorCount); ++id) {
        if (LayeredModelId(id, slot) == model) return id;
    }
    return -1;
}

std::int32_t KinsectBoxId(std::int32_t model) {
    for (std::uint32_t id = 0U; id < kKinsectCount; ++id) {
        const auto* entry = GetKinsectData(id);
        if (entry && CRefAt<std::uint16_t>(entry, 0x1CU) == model) return static_cast<std::int32_t>(id);
    }
    return -1;
}

void MirrorSpawnEquipment(void* save, const void* host, const void* mySet, void* ci,
                          bool customLayered, bool customWeapon, bool customArmor, bool customMantles) {
    auto* data = static_cast<std::uint8_t*>(save);
    const auto* source = static_cast<const std::uint8_t*>(host);
    const auto sourceSlot = [=](std::uint32_t slot) {
        return mySet ? CRefAt<std::uint32_t>(mySet, 0x10CU + slot * 4U) : ActiveEquipIndex(host, slot);
    };
    const bool arena = !mySet && (CRefAt<std::uint8_t>(host, kOffSaveArenaEquip) != 0U ||
                                  CRefAt<std::uint8_t>(ci, kOffCreateInfoIsArenaPreset) != 0U);
    RefAt<std::uint8_t>(save, kOffSaveArenaEquip) = 0U;
    // Reserve the first eight private box entries for the equipped items and linked kinsect.
    auto* box = data + kOffSaveEquipBox;
    const auto* sourceWeapon = EquipWork(host, sourceSlot(0U));
    auto* weapon = box;
    CopyEquipWork(weapon, customWeapon ? nullptr : sourceWeapon);
    RefAt<std::int32_t>(save, kOffSaveEquipped) = 0;
    RefAt<std::int32_t>(weapon, 8U) = 0;
    RefAt<std::int32_t>(weapon, 0x18U) = 1;
    const auto wpType = CRefAt<std::uint32_t>(ci, kOffCreateInfoWpType);
    RefAt<std::uint32_t>(weapon, 0x20U) = wpType;
    RefAt<std::uint32_t>(weapon, 0x24U) = CRefAt<std::uint32_t>(ci, kOffCreateInfoWpId);

    const auto copyInfo = [ci](void* work, std::size_t dst, std::size_t src, std::size_t count) {
        std::memcpy(static_cast<std::uint8_t*>(work) + dst,
                    static_cast<const std::uint8_t*>(ci) + src, count);
    };
    copyInfo(weapon, 0x30U, kOffCreateInfoWpDecos, 12U);
    copyInfo(weapon, 0x3CU, kOffCreateInfoWpCustomMods, 20U);
    copyInfo(weapon, 0x50U, kOffCreateInfoHrAugments, 12U);
    copyInfo(weapon, 0x64U, kOffCreateInfoPendantId, 4U);
    copyInfo(weapon, 0x68U, kOffCreateInfoMrAugments, 8U);
    copyInfo(weapon, 0x7AU, kOffCreateInfoCustomUpgrades, 12U);
    copyInfo(weapon, 0x8AU, kOffCreateInfoSafiAwakenings, 12U);
    RefAt<std::int16_t>(weapon, 0x86U) = static_cast<std::int16_t>(CRefAt<std::int32_t>(ci, kOffCreateInfoLayeredWpBase));
    RefAt<std::int16_t>(weapon, 0x88U) = static_cast<std::int16_t>(CRefAt<std::int32_t>(ci, kOffCreateInfoLayeredWpParts));
    if (wpType == 10U) {
        constexpr std::int32_t kinSlot = 7;
        auto* kinsect = box + kinSlot * kSizeCEquipWork;
        const auto* sourceKinsect = !customWeapon && sourceWeapon ? EquipWork(host,
            mySet ? CRefAt<std::uint32_t>(mySet, 0x19CU) : CRefAt<std::uint32_t>(sourceWeapon, 0x3CU)) : nullptr;
        const auto model = CRefAt<std::int32_t>(ci, kOffCreateInfoWpCustomMods);
        std::int32_t kinsectId = sourceKinsect && CRefAt<std::int32_t>(sourceKinsect, 0x18U) == 4 ?
            CRefAt<std::int32_t>(sourceKinsect, 0x24U) : (model >= 0 ? KinsectBoxId(model) : -1);
        if (kinsectId < 0 || !GetKinsectData(static_cast<std::uint32_t>(kinsectId))) {
            kinsectId = GetKinsectData(0U) ? 0 : -1;
        }
        const auto* kinData = kinsectId >= 0 ? GetKinsectData(static_cast<std::uint32_t>(kinsectId)) : nullptr;
        RefAt<std::int32_t>(ci, kOffCreateInfoWpCustomMods) =
            kinData ? static_cast<std::int32_t>(CRefAt<std::uint16_t>(kinData, 0x1CU)) : -1;
        RefAt<std::int32_t>(weapon, 0x3CU) = kinData ? kinSlot : -1;
        if (kinData) {
            CopyEquipWork(kinsect, sourceKinsect);
            RefAt<std::int32_t>(kinsect, 8U) = kinSlot;
            RefAt<std::int32_t>(kinsect, 0x18U) = 4;
            RefAt<std::int32_t>(kinsect, 0x24U) = kinsectId;
            const std::int32_t kinElem = CRefAt<std::int32_t>(ci, kOffCreateInfoWpCustomMods + 4U);
            const std::int32_t safeElem = (kinElem >= 0 && kinElem < 10) ? kinElem : 0;
            RefAt<std::int32_t>(ci, kOffCreateInfoWpCustomMods + 4U) = safeElem;
            RefAt<std::int32_t>(kinsect, 0x3CU) = safeElem;
        }
    }

    const auto* layered = mySet ? static_cast<const std::uint8_t*>(mySet) + 0x270U : source + kOffSaveLayeredArmor;
    for (std::size_t i = 0U; i < kArmorPieceCount; ++i) {
        const auto layer = arena ? -1 : CRefAt<std::int32_t>(layered, i * 4U);
        std::int32_t resolvedLayer = layer;
        if (customLayered) {
            const auto ciLayered = CRefAt<std::int32_t>(ci, kOffCreateInfoLayeredArmorIds + i * 4U);
            resolvedLayer = ResolveLayeredSaveId(layer, ciLayered, i);
            if (resolvedLayer < 0 && ciLayered >= 0) {
                const auto fallbackModel = LayeredModelId(ciLayered, i);
                if (fallbackModel >= 0) {
                    RefAt<std::int32_t>(ci, kOffCreateInfoLayeredArmorIds + i * 4U) = fallbackModel;
                    resolvedLayer = ciLayered;
                }
            }
        }
        RefAt<std::int32_t>(save, kOffSaveLayeredArmor + i * 4U) = resolvedLayer;
        const auto id = CRefAt<std::int32_t>(ci, kOffCreateInfoArmorIds + i * 4U);
        const auto slot = static_cast<std::uint32_t>(i + 1U);
        auto& index = RefAt<std::int32_t>(save, kOffSaveEquipped + slot * 4U);
        index = -1;
        if (id < 0) continue;
        index = static_cast<std::int32_t>(slot);
        auto* armor = box + slot * kSizeCEquipWork;
        CopyEquipWork(armor, customArmor ? nullptr : EquipWork(host, sourceSlot(slot)));
        RefAt<std::int32_t>(armor, 8U) = index;
        RefAt<std::int32_t>(armor, 0x18U) = i == 5U ? 2 : 0;
        RefAt<std::uint32_t>(armor, 0x20U) = static_cast<std::uint32_t>(i);
        RefAt<std::int32_t>(armor, 0x24U) = id;
        copyInfo(armor, 0x28U, kOffCreateInfoArmorLevels + i * 4U, 4U);
        copyInfo(armor, 0x30U, kOffCreateInfoArmorDecos + i * 12U, 12U);
        const bool augmented = (CRefAt<std::uint32_t>(ci, kOffCreateInfoArmorAugMask) & (1U << i)) != 0U;
        if (!augmented) std::memset(armor + 0x50U, 0, 12U);
        else if ((CRefAt<std::uint32_t>(armor, 0x50U) | CRefAt<std::uint32_t>(armor, 0x54U) |
                  CRefAt<std::uint32_t>(armor, 0x58U)) == 0U) RefAt<std::uint32_t>(armor, 0x50U) = 1U;
    }
    for (std::size_t i = 0U; i < kMantleCount; ++i) {
        const auto id = CRefAt<std::int32_t>(ci, kOffCreateInfoMantleIds + i * 4U);
        RefAt<std::int32_t>(save, kOffSaveEquippedTools + i * 4U) = id;
        if (id < 0 || id >= 128) continue;
        const auto offset = kOffSaveMantleBox + static_cast<std::size_t>(id) * kSizeCEquipWork;
        auto* tool = data + offset;
        CopyEquipWork(tool, customMantles ? nullptr
                                          : (arena ? EquipWork(host, static_cast<std::uint32_t>(kEquipArenaFirst + 7U + i))
                                                   : source + offset));
        RefAt<std::int32_t>(tool, 0x18U) = 3;
        RefAt<std::int32_t>(tool, 0x24U) = id;
        RefAt<std::uint32_t>(tool, 0x28U) = CRefAt<std::uint8_t>(ci, kOffCreateInfoMantleIsPlus + i) != 0U ? 1U : 0U;
        copyInfo(tool, 0x30U, kOffCreateInfoMantleDecos + i * 12U, 12U);
    }
    if (arena && !customLayered) {
        std::memset(data + kOffSaveArmorPigment, 0, kPigmentSize);
        std::memset(data + kOffSaveLayeredPigment, 0, kPigmentSize);
    } else {
        std::memcpy(data + kOffSaveArmorPigment,
                    mySet ? static_cast<const std::uint8_t*>(mySet) + 0x250U : source + kOffSaveArmorPigment,
                    kPigmentSize);
        std::memcpy(data + kOffSaveLayeredPigment,
                    mySet ? static_cast<const std::uint8_t*>(mySet) + 0x288U : source + kOffSaveLayeredPigment,
                    kPigmentSize);
    }
    SetCreateInfoPigments(ci, save);
}

void BuildAllyCreateInfoForSpawn(void* outCreateInfo, const void* hostCreateInfo, void* workingSave,
                                void* hostSave, const MhwAllyLoadoutSpec& spec) {
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnCreateInfoCtor)(outCreateInfo);
    EngineFn<FnCreateInfoCopyFrom_t>(g_base, kRvaFnCreateInfoCopyFrom)(outCreateInfo, hostCreateInfo);

    auto* hostLock = &RefAt<CRITICAL_SECTION>(hostSave, 8U);
    EnterCriticalSection(hostLock);
    const void* mySet = nullptr;
    if (spec.loadoutMode == MHW_ALLY_LOADOUT_MODE_HOST_MYSET &&
        spec.hostMySetIndex >= 0 && static_cast<std::size_t>(spec.hostMySetIndex) < kMaxEquipMySets) {
        const auto offset = kOffSaveEquipMySets + static_cast<std::size_t>(spec.hostMySetIndex) * kSizeCEquipMySetParam;
        const auto* entry = static_cast<const std::uint8_t*>(hostSave) + offset;
        const auto index = CRefAt<std::uint32_t>(entry, 0x10CU);
        const auto* weapon = EquipWork(hostSave, index);
        if (index < kMaxEquipBoxSlots && weapon && CRefAt<std::int32_t>(weapon, 0x18U) == 1) {
            mySet = entry;
            ApplyHostMySetToCreateInfo(outCreateInfo, hostSave, entry, weapon, spec.hostMySetIndex);
        }
    }
    if (!mySet) {
        // The Host's live create info can omit weapon extensions in quest/arena mode.
        alignas(16) std::uint8_t extras[kSizePlayerCreateInfo];
        std::memcpy(extras, outCreateInfo, sizeof(extras));
        EngineFn<FnUnitOnMessage_t>(g_base, kRvaFnFillCreateInfoExtras)(extras, hostSave);
        std::memcpy(static_cast<std::uint8_t*>(outCreateInfo) + kOffCreateInfoArmorDecos,
                    extras + kOffCreateInfoArmorDecos, 0x6CU);
        std::memcpy(static_cast<std::uint8_t*>(outCreateInfo) + kOffCreateInfoWpDecos,
                    extras + kOffCreateInfoWpDecos, kSizePlayerCreateInfo - kOffCreateInfoWpDecos);
        const bool arena = CRefAt<std::uint8_t>(hostSave, kOffSaveArenaEquip) != 0U ||
                           CRefAt<std::uint8_t>(outCreateInfo, kOffCreateInfoIsArenaPreset) != 0U;
        for (std::size_t i = 0U; i < kArmorPieceCount; ++i) {
            const auto layer = arena ? -1 : CRefAt<std::int32_t>(hostSave, kOffSaveLayeredArmor + i * 4U);
            RefAt<std::int32_t>(outCreateInfo, kOffCreateInfoLayeredArmorIds + i * 4U) = LayeredModelId(layer, i);
        }
        if (const auto* weapon = EquipWork(hostSave, ActiveEquipIndex(hostSave, 0U))) {
            RefAt<std::int32_t>(outCreateInfo, kOffCreateInfoLayeredWpBase) = CRefAt<std::int16_t>(weapon, 0x86U);
            RefAt<std::int32_t>(outCreateInfo, kOffCreateInfoLayeredWpParts) = CRefAt<std::int16_t>(weapon, 0x88U);
            RefAt<std::int32_t>(outCreateInfo, kOffCreateInfoPendantId) = CRefAt<std::int32_t>(weapon, 0x64U);
            std::memcpy(static_cast<std::uint8_t*>(outCreateInfo) + kOffCreateInfoCustomUpgrades, weapon + 0x7AU, 12U);
        }
    }
    const bool custom = spec.loadoutMode == MHW_ALLY_LOADOUT_MODE_CUSTOM_FIELDS;
    if (custom) {
        ApplyCustomSpecToCreateInfo(outCreateInfo, spec);
    }
    auto* workingLock = &RefAt<CRITICAL_SECTION>(workingSave, 8U);
    EnterCriticalSection(workingLock);
    MirrorSpawnEquipment(workingSave, hostSave, mySet, outCreateInfo,
        custom && (spec.flags & MHW_ALLY_LOADOUT_FLAG_LAYERED_ARMOR) != 0U,
        custom && (spec.flags & MHW_ALLY_LOADOUT_FLAG_WEAPON) != 0U,
        custom && (spec.flags & MHW_ALLY_LOADOUT_FLAG_ARMOR) != 0U,
        custom && (spec.flags & MHW_ALLY_LOADOUT_FLAG_MANTLES) != 0U);
    LeaveCriticalSection(workingLock);
    LeaveCriticalSection(hostLock);
}

} // namespace

void SubmitSpawnTickets(LocalPlayerContext& ctx, void* players, const void* hostCreateInfo,
                        void* workingSave, void* hostSave, const MhwAllyLoadoutSpec& spec) {
    alignas(16) std::uint8_t info[kSizePlayerCreateInfo]{};
    BuildAllyCreateInfoForSpawn(info, hostCreateInfo, workingSave, hostSave, spec);
    SimContextScope actor(&ctx);
    const auto* previous = std::exchange(g_ticket_loadout, &spec);
    EngineFn<FnSPlayerSubmitTickets_t>(g_base, kRvaFnSPlayerSubmitTickets)(
        players, ctx.identity.synthetic_steam_id, info, nullptr, workingSave);
    g_ticket_loadout = previous;
}

void FillTicketCreateInfoExtras(void* info, void* save) {
    const auto fill = EngineFn<FnUnitOnMessage_t>(g_base, kRvaFnFillCreateInfoExtras);
    const auto* owner = CurrentIsolatedSaveContext();
    const auto* spec = g_ticket_loadout;
    if (!owner || !owner->inventory.working_save.Owns(save) || !spec ||
        spec->loadoutMode != MHW_ALLY_LOADOUT_MODE_CUSTOM_FIELDS || (spec->flags & MHW_ALLY_LOADOUT_FLAG_WEAPON) == 0U) {
        fill(info, save);
        return;
    }
    const auto* area = ReadGlobalPtr(g_base, kRvaGlobalSMhArea);
    auto* players = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    const auto* main = players ? EngineFn<FnSPlayerGetMainPlayer_t>(g_base, kRvaHookSPlayerGetMainPlayer)(players) : nullptr;
    const bool arena = (area && CRefAt<std::uint8_t>(area, 0xD2EFU) != 0U) ||
        (main && CRefAt<std::uint8_t>(main, kOffUPlayerCreateInfo + kOffCreateInfoIsArenaPreset) != 0U);
    auto* bytes = static_cast<std::uint8_t*>(info);
    const auto pendant = CRefAt<std::int32_t>(info, kOffCreateInfoPendantId);
    const auto layeredBase = CRefAt<std::int32_t>(info, kOffCreateInfoLayeredWpBase);
    const auto layeredParts = CRefAt<std::int32_t>(info, kOffCreateInfoLayeredWpParts);
    fill(info, save);
    if (spec->safiSetSkillId != 0U) RefAt<std::uint32_t>(info, kOffCreateInfoSafiSetSkillId) = spec->safiSetSkillId;
    if (!arena) return;
    if (spec->pendantId >= -1) RefAt<std::int32_t>(info, kOffCreateInfoPendantId) = pendant;
    if (spec->layeredWpBase >= -1) RefAt<std::int32_t>(info, kOffCreateInfoLayeredWpBase) = layeredBase;
    if (spec->layeredWpParts >= -1) RefAt<std::int32_t>(info, kOffCreateInfoLayeredWpParts) = layeredParts;
    std::memcpy(bytes + kOffCreateInfoCustomUpgrades, spec->customUpgradeSteps, sizeof(spec->customUpgradeSteps));
}

} // namespace mhw_ally
