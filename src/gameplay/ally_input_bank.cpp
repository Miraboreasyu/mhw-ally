#include "mhw_ally/gameplay/ally_input.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/core/player_banks.h"
#include "mhw_ally/core/player_context.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>

namespace mhw_ally {
namespace {

// Only the logical input payload travels through a scope. Vtables, bindings for
// physical KB/Mouse, device polling, and the vibration queue stay on the native objects.
struct BankRange { std::size_t begin, end; };

constexpr BankRange kPadRanges[] = {
    {0xBACU, 0xBB4U}, {0xC30U, 0xCE0U}, {0xCE8U, 0xD98U}, {0xDA0U, 0xE50U},
    {kOffSMhPadLayerMaskCur, 0xE5CU}, {kOffSMhPadMenuBlockA, 0xE6CU}, {kOffSMhPadLayerMaskPrev, 0xE7CU}, {kOffSMhPadMenuBlockB, 0xE8CU},
    {0xE90U, 0x11F0U}, {0x11F8U, 0x14F8U},
};
constexpr BankRange kKeyboardRanges[] = {
    {0x13E0U, 0x15A0U}, {0x26C8U, 0x26F0U}, {0x27A8U, 0x27D0U},
};
constexpr BankRange kMouseRanges[] = {
    {0x108U, 0x114U}, {0x160U, 0x198U}, {0x2A0U, 0x420U}, {0x1548U, 0x1550U},
};
constexpr BankRange kGuiInputRanges[] = {
    {0x146C8U, 0x146CBU}, {0x146D0U, 0x146D1U}, {0x146D5U, 0x146D7U},
    {0x146E7U, 0x146E8U}, {0x146EAU, 0x146ECU}, {0x146F3U, 0x146F7U},
    {0x146F8U, 0x146F9U}, {0x14716U, 0x14717U}, {0x14726U, 0x14730U}, {0x14733U, 0x14734U},
    {0x14777U, 0x1477AU}, {0x14787U, 0x14789U}, {0x1478DU, 0x1478EU}, {0x14791U, 0x14793U}, {0x14797U, 0x14798U},
    {0x14780U, 0x14781U}, {0x147A4U, 0x147A5U},
    {0x14795U, 0x14796U}, {0x147A0U, 0x147A1U}, {0x147ACU, 0x147B0U},
    {0x14770U, 0x14771U}, {0x1497CU, 0x14980U}, {0x15068U, 0x15070U},
};

std::recursive_mutex g_bank_mutex;
thread_local unsigned g_bank_depth = 0;
thread_local InputBank* g_staged_input = nullptr;
thread_local PlayerTransientBank* g_staged_player = nullptr;
InputBank g_physical_input;
PlayerTransientBank g_host_transient;
PlayerContextRef g_physical_owner;
std::uint64_t g_input_frame = 0;

template <std::size_t N, std::size_t Ranges>
void TransferBankRanges(void* singleton, std::array<std::uint8_t, N>& bank, std::size_t first,
                        const BankRange (&ranges)[Ranges], bool restore) {
    if (!singleton) return;
    auto* native = static_cast<std::uint8_t*>(singleton);
    for (const auto& range : ranges) {
        auto* saved = bank.data() + range.begin - first;
        auto* current = native + range.begin;
        if (restore) std::memcpy(current, saved, range.end - range.begin);
        else std::memcpy(saved, current, range.end - range.begin);
    }
}

void TransferPadBank(void* pad, InputBank& bank, bool restore) {
    TransferBankRanges(pad, bank.pad, 0xBACU, kPadRanges, restore);
}

void TransferGuiBank(InputBank& bank, bool restore) {
    TransferBankRanges(ReadGlobalPtr(g_base, kRvaGlobalSMhGui), bank.gui, 0x146C8U, kGuiInputRanges, restore);
}

void TransferInputBank(InputBank& bank, bool restore) {
    TransferPadBank(ReadGlobalPtr(g_base, kRvaGlobalSMhPad), bank, restore);
    TransferBankRanges(ReadGlobalPtr(g_base, kRvaGlobalSMhKb), bank.keyboard, 0x13E0U, kKeyboardRanges, restore);
    TransferBankRanges(ReadGlobalPtr(g_base, kRvaGlobalSMhMouse), bank.mouse, 0x108U, kMouseRanges, restore);
    TransferGuiBank(bank, restore);
}

void InitVirtualPadBank(InputBank& bank, InputBank& sampled) {
    constexpr std::size_t first = 0xBACU;
    const auto copy = [&](std::size_t start, std::size_t end) {
        std::memcpy(bank.pad.data() + start - first, sampled.pad.data() + start - first, end - start);
    };
    copy(0xBACU, 0xBB4U);
    copy(0xE90U, 0x11F0U);
    copy(0x11F8U, 0x1210U);
    bank.initialized = true;
}

void StageInputBank(InputBank* target) {
    if (target == g_staged_input) return;
    auto& previous = g_staged_input ? *g_staged_input : g_physical_input;
    TransferInputBank(previous, false);
    if (target && !target->initialized) InitVirtualPadBank(*target, g_physical_input);
    TransferInputBank(target ? *target : g_physical_input, true);
    g_staged_input = target;
}

void TransferPlayerTransient(PlayerTransientBank& bank, bool restore) {
    auto* player = static_cast<std::uint8_t*>(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
    if (!player) return;
    const auto transfer = [player, restore](std::size_t offset, void* field, std::size_t size) {
        if (restore) std::memcpy(player + offset, field, size);
        else std::memcpy(field, player + offset, size);
    };
    transfer(0xAF28U, &bank.controller_update_latch, sizeof(bank.controller_update_latch));
    transfer(0xAFECU, bank.sequences, sizeof(bank.sequences));
    transfer(0xB004U, &bank.latch, sizeof(bank.latch));
    transfer(0xB005U, &bank.pending, sizeof(bank.pending));
    transfer(0xB008U, bank.timers, sizeof(bank.timers));
    transfer(kOffSPlayerMountStamHud, &bank.mount_stamina, sizeof(bank.mount_stamina));
}

void StagePlayerTransient(PlayerTransientBank* target) {
    if (target == g_staged_player) return;
    TransferPlayerTransient(g_staged_player ? *g_staged_player : g_host_transient, false);
    TransferPlayerTransient(target ? *target : g_host_transient, true);
    g_staged_player = target;
}

void RotatePadMasks(void* pad) {
    RefAt<std::uint32_t>(pad, kOffSMhPadLayerMaskPrev) = RefAt<std::uint32_t>(pad, kOffSMhPadLayerMaskCur);
    RefAt<std::uint32_t>(pad, kOffSMhPadMenuBlockB) = RefAt<std::uint32_t>(pad, kOffSMhPadMenuBlockA);
    RefAt<std::uint32_t>(pad, kOffSMhPadLayerMaskCur) = 0U;
    RefAt<std::uint32_t>(pad, kOffSMhPadMenuBlockA) = 0U;
}

void RebasePhysicalKeyboardMouse(const InputBank& prior) {
    if (void* kb = ReadGlobalPtr(g_base, kRvaGlobalSMhKb)) {
        for (std::size_t i = 0; i < 4U; ++i) {
            const auto word = i * 4U;
            const auto oldDown = CRefAt<std::uint32_t>(prior.keyboard.data(), word);
            const auto down = CRefAt<std::uint32_t>(kb, 0x13E0U + word);
            RefAt<std::uint32_t>(kb, 0x13F0U + word) = down & ~oldDown;
            RefAt<std::uint32_t>(kb, 0x1400U + word) = oldDown & ~down;
        }
        const auto oldUiDown = CRefAt<std::uint64_t>(prior.keyboard.data(), 0x26C8U - 0x13E0U);
        const auto uiDown = CRefAt<std::uint64_t>(kb, 0x26C8U);
        RefAt<std::uint64_t>(kb, 0x26D0U) = uiDown & ~oldUiDown;
    }
    if (void* mouse = ReadGlobalPtr(g_base, kRvaGlobalSMhMouse)) {
        const auto oldDown = CRefAt<std::uint32_t>(prior.mouse.data(), 0x180U - 0x108U);
        const auto down = CRefAt<std::uint32_t>(mouse, 0x180U);
        RefAt<std::uint32_t>(mouse, 0x188U) = down & ~oldDown;
        RefAt<std::uint32_t>(mouse, 0x18CU) = oldDown & ~down;
    }
}

void ReleasePhysicalKeyboardMouse(InputBank& bank) {
    // The public input feed supplies pad actions. On loss of physical focus,
    // retain the last physical key/button release for one logical frame.
    if (void* kb = ReadGlobalPtr(g_base, kRvaGlobalSMhKb)) {
        std::uint32_t down[4]{};
        if (bank.lost_physical_focus) {
            std::memcpy(down, static_cast<std::uint8_t*>(kb) + 0x13E0U, sizeof(down));
        }
        for (const auto& range : kKeyboardRanges) {
            std::memset(static_cast<std::uint8_t*>(kb) + range.begin, 0, range.end - range.begin);
        }
        std::memcpy(static_cast<std::uint8_t*>(kb) + 0x1400U, down, sizeof(down));
    }
    if (void* mouse = ReadGlobalPtr(g_base, kRvaGlobalSMhMouse)) {
        const auto down = bank.lost_physical_focus ? CRefAt<std::uint32_t>(mouse, 0x180U) : 0U;
        for (const auto& range : kMouseRanges) {
            std::memset(static_cast<std::uint8_t*>(mouse) + range.begin, 0, range.end - range.begin);
        }
        RefAt<std::uint32_t>(mouse, 0x18CU) = down;
    }
    bank.lost_physical_focus = false;
}

void BuildVirtualPadFrame(void* pad, InputBank& bank, const AllyFrameInput& input, float dt) {
    auto* source = static_cast<std::uint8_t*>(pad) + 0xC28U;
    void* kb = ReadGlobalPtr(g_base, kRvaGlobalSMhKb);
    const auto previousUi = kb && !bank.lost_physical_focus ? CRefAt<std::uint64_t>(kb, 0x26C8U) : 0U;
    ReleasePhysicalKeyboardMouse(bank);
    std::uint32_t rawDown = input.has_raw_pad ? input.raw_pad_bits : 0U;
    std::uint64_t specialActions = 0;
    float lTrigger = input.has_raw_pad ? std::clamp(input.l_trigger, 0.0f, 1.0f) : 0.0f;
    float rTrigger = input.has_raw_pad ? std::clamp(input.r_trigger, 0.0f, 1.0f) : 0.0f;
    for (std::size_t action = 0; action < 46U; ++action) {
        const auto actionBit = std::uint64_t{1} << action;
        if ((input.vpad_bits & actionBit) == 0) continue;
        const auto binding = CRefAt<std::uint32_t>(pad, 0xE90U + 4U * action);
        if ((binding & 0xFFFFU) != 0xFFFFU) {
            rawDown |= binding;
        } else {
            specialActions |= actionBit;
            switch (binding >> 16U) {
                case 0U: rawDown |= 0x0400U; lTrigger = 1.0f; break;
                case 1U: rawDown |= 0x0800U; rTrigger = 1.0f; break;
                default: break;
            }
        }
    }
    if (!input.has_raw_pad) {
        if ((rawDown & 0x0400U) != 0U) lTrigger = 1.0f;
        if ((rawDown & 0x0800U) != 0U) rTrigger = 1.0f;
    }
    if (input.mash_trigger) rawDown |= 0xF000U;
    if (kb) {
        RefAt<std::uint64_t>(kb, 0x26D0U) = specialActions & ~previousUi;
        RefAt<std::uint64_t>(kb, 0x26C8U) = specialActions;
    }

    const auto previous = CRefAt<std::uint32_t>(source, 8U);
    RefAt<std::uint32_t>(source, 8U) = rawDown;
    RefAt<std::uint32_t>(source, 0xCU) = rawDown & ~previous;
    RefAt<std::uint32_t>(source, 0x10U) = previous & ~rawDown;
    RefAt<std::uint32_t>(source, 0x14U) = rawDown & ~previous;
    if (input.mash_trigger) {
        bank.mash_phase = !bank.mash_phase;
        RefAt<std::uint32_t>(source, 0xCU) |= 0xF000U;
    }
    const float leftMagnitude = std::hypot(input.lx, input.ly);
    const float leftX = input.mash_trigger && leftMagnitude < 0.5f ?
        (bank.mash_phase ? 1.0f : -1.0f) : input.lx;
    const float axes[] = {
        leftX, input.ly, input.rx, input.ry, std::hypot(leftX, input.ly),
        std::hypot(input.rx, input.ry), lTrigger, rTrigger,
    };
    std::memcpy(source + 0x18U, axes, sizeof(axes));
    for (std::size_t bit = 0; bit < 32U; ++bit) {
        auto& held = RefAt<float>(source, 0x38U + bit * 4U);
        held = (rawDown & (1U << bit)) != 0U ? held + dt : 0.0f;
    }

    using FnCopyFrame = void(__fastcall*)(void*, void*);
    const auto clear = EngineFn<FnVoidPtr_t>(g_base, kRvaFnPadClearFrame);
    const auto copy = EngineFn<FnCopyFrame>(g_base, kRvaFnPadCopyFrame);
    const auto layers = CRefAt<std::uint32_t>(pad, kOffSMhPadLayerMaskCur);
    for (std::size_t i = 0; i < 2U; ++i) {
        void* layer = source + (i + 1U) * 0xB8U;
        if ((layers & (1U << i)) != 0U) clear(layer);
        else copy(layer, source);
    }
    if ((CRefAt<std::uint32_t>(pad, kOffSMhPadMenuBlockA) & 1U) == 0U) {
        EngineFn<FnCopyFrame>(g_base, kRvaFnPadBlendInput)(pad, source);
    }
    EngineFn<FnCopyFrame>(g_base, kRvaFnPadUpdateRepeat)(pad, source);
    const auto repeat = CRefAt<std::uint32_t>(pad, 0xDACU);
    RefAt<std::uint32_t>(source, 0x14U) |= repeat;
    if ((layers & 1U) == 0U) {
        RefAt<std::uint32_t>(pad, 0xCF4U) |= repeat & CRefAt<std::uint32_t>(pad, 0xCE8U);
    }
    RotatePadMasks(pad);
}

} // namespace

void PlayerBankScope::Enter(LocalPlayerContext* owner, LocalPlayerContext* controlFocus, bool inputQuery) noexcept {
    if (!g_base || (g_bank_depth == 0U && !g_players.AnyNonIdleAlly())) return;
    if (inputQuery && g_bank_depth != 0U) return;
    if (!inputQuery && !owner && g_bank_depth == 0U) return;
    g_bank_mutex.lock();
    ++g_bank_depth;
    previous_input_ = g_staged_input;
    previous_player_ = g_staged_player;
    auto* physicalOwner = g_physical_owner.Get();
    if (!physicalOwner) physicalOwner = controlFocus;
    StageInputBank(owner && owner != physicalOwner ? &owner->input.bank : nullptr);
    StagePlayerTransient(owner && !owner->ResidesInNativeSingletons() ? &owner->transient : nullptr);
    entered_ = true;
}

void PlayerBankScope::Leave() noexcept {
    if (!entered_) return;
    entered_ = false;
    StagePlayerTransient(previous_player_);
    StageInputBank(previous_input_);
    --g_bank_depth;
    g_bank_mutex.unlock();
}

InputQueryScope::InputQueryScope() noexcept {
    banks_.Enter(CurrentSimContext(), CurrentControlFocusContext(), true);
}

InputQueryScope::~InputQueryScope() { banks_.Leave(); }

std::int32_t ReadScopeMouseWheel(void* mouse) {
    if (auto* actor = CurrentSimContext(); actor && actor != CurrentControlFocusContext()) return 0;
    using ReadWheel = std::int32_t(__fastcall*)(void*);
    return EngineFn<ReadWheel>(g_base, kRvaFnScopeMouseWheel)(mouse);
}

void TickPhysicalKeyboard(void* keyboard, void(__fastcall* move)(void*)) {
    std::lock_guard<std::recursive_mutex> lock(g_bank_mutex);
    move(keyboard);
}

void TickPhysicalInput(void* pad, void(__fastcall* move)(void*)) {
    std::lock_guard<std::recursive_mutex> lock(g_bank_mutex);
    auto& focus = *g_focus.GetControlFocusContext();
    auto* previous = g_physical_owner.Get();
    std::uint32_t priorPadDown[3]{};
    const bool focusChanged = previous != &focus && (previous || focus.input.bank.initialized);
    if (focusChanged) {
        auto& oldBank = previous ? previous->input.bank : g_physical_input;
        TransferInputBank(oldBank, false);
        oldBank.initialized = true;
        oldBank.lost_physical_focus = true;

        auto& newBank = focus.input.bank;
        if (!newBank.initialized) InitVirtualPadBank(newBank, oldBank);
        TransferPadBank(pad, newBank, true);
        TransferGuiBank(newBank, true);
        for (std::size_t i = 0; i < 3U; ++i) {
            priorPadDown[i] = CRefAt<std::uint32_t>(pad, 0xC30U + i * 0xB8U);
        }
        newBank.lost_physical_focus = false;
    }
    g_physical_owner = PlayerContextRef(&focus);
    ++g_input_frame;
    {
        SimContextScope scope(&focus);
        move(pad);
    }
    if (focusChanged) {
        RebasePhysicalKeyboardMouse(focus.input.bank);
        for (std::size_t i = 0; i < 3U; ++i) {
            const auto offset = 0xC30U + i * 0xB8U;
            const auto down = CRefAt<std::uint32_t>(pad, offset);
            const auto edges = down & ~priorPadDown[i];
            RefAt<std::uint32_t>(pad, offset + 4U) = edges;
            RefAt<std::uint32_t>(pad, offset + 8U) = priorPadDown[i] & ~down;
            RefAt<std::uint32_t>(pad, offset + 12U) |= edges;
        }
    }
    if (!focus.UsesNativeHardwareDriver()) {
        HostSimContextScope scope;
        const auto* clock = ReadGlobalPtr(g_base, kRvaGlobalSMhTelemetryClock);
        AdvanceVirtualInput(g_players.Host(), {}, CRefAt<float>(clock, 0xA0U));
    }
}

void AdvanceVirtualInput(LocalPlayerContext& ctx, const AllyFrameInput& input, float dt) {
    auto& bank = ctx.input.bank;
    if (g_staged_input != &bank || bank.frame == g_input_frame) return;
    void* pad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad);
    if (!pad) return;
    if (void* userData = ReadGlobalPtr(g_base, kRvaGlobalSUserData)) {
        const auto* save = EngineFn<FnSUserDataGetSave_t>(g_base, kRvaFnSUserDataGetSave)(userData);
        const auto scheme = CRefAt<std::uint8_t>(save, 0x1403DAU);
        const auto shoulder = CRefAt<std::uint8_t>(save, 0x1403F7U);
        if (CRefAt<std::uint32_t>(pad, 0x11E8U) != scheme ||
            CRefAt<std::uint32_t>(pad, 0x11ECU) != shoulder) {
            using FnBindings = void(__fastcall*)(void*, std::uint32_t, std::uint32_t, std::uint32_t);
            EngineFn<FnBindings>(g_base, kRvaFnPadUpdateBindings)(pad, scheme, shoulder, 0U);
        }
    }
    BuildVirtualPadFrame(pad, bank, input, std::max(dt, 0.0f));
    bank.frame = g_input_frame;
}

std::uint32_t ReadInputBlockMask() noexcept {
    const auto* pad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad);
    return pad ? CRefAt<std::uint32_t>(pad, kOffSMhPadMenuBlockA) | CRefAt<std::uint32_t>(pad, kOffSMhPadMenuBlockB) : 0U;
}

void TickLocalPlayerTransients() {
    std::lock_guard<std::recursive_mutex> lock(g_bank_mutex);
    const auto* clock = ReadGlobalPtr(g_base, kRvaGlobalSMhTelemetryClock);
    const auto delta = CRefAt<float>(clock, 0xA0U);
    const bool advanceSequences = CRefAt<std::uint8_t>(clock, 0x8DU) != 0U ||
                                  CRefAt<std::uint8_t>(clock, 0x8CU) == 0U;
    g_players.ForEachActiveAlly([&](LocalPlayerContext& ctx) {
        auto& state = ctx.transient;
        auto& seq = state.sequences;
        // sPlayer::update advances this latch even when the sequence tick is skipped.
        if (state.controller_update_latch == 1U) state.controller_update_latch = 2U;
        else if (state.controller_update_latch == 2U) state.controller_update_latch = 0U;
        if (advanceSequences) {
            if (seq[2] != -1) {
                seq[1] = seq[0];
                seq[4] = seq[3];
                seq[0] = seq[2];
                seq[3] = seq[5];
                seq[2] = seq[5] = -1;
                state.latch = 1U;
                state.pending = 0U;
            } else {
                state.latch = 0U;
                if (state.pending) {
                    state.pending = 0U;
                    seq[0] = seq[3] = -1;
                }
            }
        }
        for (float& timer : state.timers) {
            if (timer > 0.0f) timer -= delta;
        }
    });
}

} // namespace mhw_ally
